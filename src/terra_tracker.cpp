/* Item and location tracker, see terra_tracker.h. */

#include "desktop/sdl_compat.h"     /* before SDL.h: the old names */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "terra_checklist.h"
#include "terra_tracker.h"
#include "terra_window.h"

extern "C" {
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "desktop/config.h"
#include "desktop/display_aspect.h"
#include "terra_checks.h"
#include "terra_gear.h"
#include "terra_icon.h"
#include "terra_revive.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"
#include "terra_ui.h"
#include "terra_wide.h"
}

TrackerSettings g_tracker;
const char *const kTrackerGroup[TRACK_GROUPS] = {"Rings and pins", "Consumables", "Weapons", "Armor",
                                                 "Other things", "Travel, continents and revivals"};

TrackerLayout &TrackerLayoutNow(void)
{
    TrackerLayout &now = g_tracker.over[TerraWideEnabled()];
    if (!now.used)                  /* the first time in this shape */
        TrackerLayoutCopy();
    return now;
}

void TrackerLayoutCopy(void)
{
    const bool wide = TerraWideEnabled();
    g_tracker.over[wide] = g_tracker.over[!wide];
    g_tracker.over[wide].used = true;
}

namespace {

const int kLines = 240;             /* of a window at scale 1 (host_main.c) */
const int kLeast = 60;              /* a panel is at least this wide */
const int kOverLeast = 5, kOverMost = 30;       /* an icon over the picture, in lines */

enum { STARSTONE = 0x4C, TIME_BOMB = 0x48, BOX = 0x7A, ROCSPEAR = 0x83, ELLECAPE = 0xBF, BOMBS = 7, LOG = 0x5E, LOGS = 9,
       FLOWER = 0x5A };

/* What opens the way through a seed: always shown. */
const int kKeys[] = {BOX, 0x7C, 0x3F, ROCSPEAR, 0x7D, 0x33, 0x35, 0x36, 0x43, 0x3E, 0x37, 0x38, 0x39, 0x3A,
                     0x4A, 0x7E, 0x49, 0x4B, 0x32, ELLECAPE,
                     STARSTONE, TIME_BOMB, LOG, FLOWER};

/* Items of the randomizer stand behind the game's as if they were $60 on, which
 * do not exist. */
enum { OURS_FIRST = 0x60, MAGIROCK = 0x60 + 3 };
const struct { int item, row; } kOurs[] = {
    {TERRA_ITEM_PORTAL, 0}, {TERRA_ITEM_SHIP, 0}, {TERRA_ITEM_PLANE, 0}, {TERRA_ITEM_MAGIROCK, 0},
    {TERRA_ITEM_CONTINENT | 1, 1}, {TERRA_ITEM_CONTINENT | 2, 1}, {TERRA_ITEM_CONTINENT | 3, 1},
    {TERRA_ITEM_CONTINENT | 4, 1}, {TERRA_ITEM_CONTINENT | 5, 1},
    {TERRA_ITEM_REVIVAL | 1, 2}, {TERRA_ITEM_REVIVAL | 2, 2}, {TERRA_ITEM_REVIVAL | 3, 2},
    {TERRA_ITEM_REVIVAL | 4, 2}, {TERRA_ITEM_REVIVAL | 5, 2},
    /* at the end: the settings count them */
    {TERRA_ITEM_CONTINENT | 6, 1}, {TERRA_ITEM_CONTINENT | 7, 1},
};
const int kOrder[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 14, 15, 9, 10, 11, 12, 13};     /* as they are shown */
static_assert(std::size(kOrder) == std::size(kOurs));

/* Icon of every item, 0 = none. */
const uint8_t kIcon[0xC0] = {
    0, 1, 2, 3, 4, 5, 6, 9, 10, 7, 8, 11, 12, 13, 14, 15,                            /* 00 */
    16, 17, 18, 19, 20, 21, 22, 23, 23, 23, 23, 0, 0, 0, 0, 0,                       /* 10 */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                                  /* 20 */
    27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42,                  /* 30 */
    26, 32, 45, 46, 47, 48, 49, 50, 51, 24, 25, 44, 66, 0, 43, 58,                   /* 40 */
    59, 60, 61, 62, 40, 65, 63, 64, 28, 32, 67, 39, 68, 69, 70, 0,                   /* 50 */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                                  /* 60 */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 52, 55, 53, 54, 56, 72,                            /* 70 */
    72, 73, 74, 75, 76, 77, 78, 80, 80, 81, 83, 83, 84, 85, 86, 87,                  /* 80 */
    88, 89, 90, 91, 92, 93, 97, 0, 0, 0, 0, 0, 95, 96, 98, 94,                       /* 90 */
    99, 100, 101, 102, 103, 104, 105, 107, 107, 108, 110, 111, 112, 114, 114, 115,   /* A0 */
    117, 118, 123, 119, 120, 122, 109, 0, 0, 0, 0, 0, 124, 121, 116, 125,            /* B0 */
};

ImVec4 s_panel[2];                  /* left and right, in pixels of the window */
ImVec4 s_picture;                   /* the game's picture, the same way */
int s_picture_w = 256;              /* so many of its pixels are in a line */

/* Width of a side in lines, 0: nothing there. */
int Units(int side)
{
    if ((side == 0) != g_tracker.swap)
        return g_tracker.checks && g_tracker.checks_place == TRACK_BESIDE ? g_tracker.checks_width : 0;
    return g_tracker.items && g_tracker.items_place == TRACK_BESIDE ? g_tracker.width : 0;
}

int Units()
{
    return Units(0) + Units(1);
}

const ImVec4 &Panel(bool checks)
{
    return s_panel[checks == g_tracker.swap];
}

bool IsKeyItem(int item)
{
    return std::find(std::begin(kKeys), std::end(kKeys), item) != std::end(kKeys);
}

std::vector<int> GroupItems(int group)
{
    static const int kRange[TRACK_GROUPS][2] = {{0x01, 0x0F}, {0x10, 0x1A}, {0x80, 0x9F}, {0xA0, 0xBF}, {0x30, 0x7F}};
    std::vector<int> out;
    if (group == TRACK_OURS) {
        for (int i : kOrder)
            out.push_back(OURS_FIRST + i);
        return out;
    }
    for (int i = kRange[group][0]; i <= kRange[group][1]; i++)
        if (kIcon[i] && TerraItemName(i)[0] && !IsKeyItem(i) && !(group == TRACK_OTHER && i == 0x7F))
            out.push_back(i);
    return out;
}

/* ---- icons --------------------------------------------------------------- */

enum { ICON = 16, ZOOM = 4, CELL = ICON * ZOOM, ACROSS = 16, DOWN = 0xC0 / ACROSS };

GLuint s_texture;                   /* that of the window that is drawn now */
std::vector<std::pair<SDL_GLContext, GLuint>> s_textures;

/* Every item in its colors, below them the same in gray; four times as large,
 * so that the edges stay sharp at any size. */
void MakeTexture()
{
    SDL_GLContext now = SDL_GL_GetCurrentContext();
    for (const auto &made : s_textures)
        if (made.first == now) {
            s_texture = made.second;
            return;
        }
    const int w = ACROSS * CELL, h = 2 * DOWN * CELL;
    std::vector<uint32_t> px((size_t)w * h);
    for (int item = 1; item < 0xC0; item++) {
        const int ours = item - OURS_FIRST;
        const bool is_ours = ours >= 0 && ours < (int)std::size(kOurs);
        const int icon = kIcon[item];
        unsigned char own[256];
        int palette = std::clamp<int>(*RomPtr(0xF3DFB2u + item), 1, 6);
        const bool drawn = is_ours && TerraIconPixels(kOurs[ours].item, own, &palette);
        if (!icon && !drawn)
            continue;
        uint32_t color[2][16];
        for (int c = 0; c < 16; c++) {
            const uint8_t *p = RomPtr(0xF2FF15u + (palette - 1) * 32 + c * 2);
            const int word = c < 2 ? 0 : p[0] | p[1] << 8;
            const int r = (word & 31) * 255 / 31, g = (word >> 5 & 31) * 255 / 31, b = (word >> 10 & 31) * 255 / 31;
            const int gray = (r * 3 + g * 6 + b) / 10;
            color[0][c] = c ? 0xFF000000u | (uint32_t)(b << 16 | g << 8 | r) : 0;
            color[1][c] = c ? 0xFF000000u | (uint32_t)(gray << 16 | gray << 8 | gray) : 0;
        }
        for (int y = 0; y < CELL; y++)
            for (int x = 0; x < CELL; x++) {
                const int ix = x / ZOOM, iy = y / ZOOM;
                const int tile = icon / 8 * 32 + icon % 8 * 2 + (iy >> 3) * 16 + (ix >> 3);
                const uint8_t *t = RomPtr(0xE48000u + tile * 32 + (iy & 7) * 2);
                const int bit = 7 - (ix & 7);
                const int c = drawn ? own[iy * ICON + ix] : (t[0] >> bit & 1) | (t[1] >> bit & 1) << 1 | (t[16] >> bit & 1) << 2 |
                              (t[17] >> bit & 1) << 3;
                const size_t at = (size_t)(item / ACROSS * CELL + y) * w + item % ACROSS * CELL + x;
                px[at] = color[0][c];
                px[at + (size_t)DOWN * CELL * w] = color[1][c];
            }
    }
#define GL(name) const auto name = (decltype(&::name))SDL_GL_GetProcAddress(#name)
    GL(glGenTextures); GL(glBindTexture); GL(glTexParameteri); GL(glTexImage2D); GL(glGetIntegerv);
    GL(glPixelStorei);
#undef GL
    const auto mipmaps = (PFNGLGENERATEMIPMAPPROC)SDL_GL_GetProcAddress("glGenerateMipmap");
    GLint before = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &before);
    glGenTextures(1, &s_texture);
    glBindTexture(GL_TEXTURE_2D, s_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    if (mipmaps)
        mipmaps(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, (GLuint)before);
    s_textures.emplace_back(now, s_texture);
}

/* A window closes, and its texture goes with it: the next one may get the same context. */
void DropTexture()
{
    const SDL_GLContext now = SDL_GL_GetCurrentContext();
    s_textures.erase(std::remove_if(s_textures.begin(), s_textures.end(),
                                    [&](const auto &made) { return made.first == now; }), s_textures.end());
}

void Icon(ImDrawList *draw, ImVec2 at, float size, int item, bool lit)
{
    const ImVec2 uv((float)(item % ACROSS) / ACROSS, (float)(item / ACROSS + (lit ? 0 : DOWN)) / (2 * DOWN));
    draw->AddImage((ImTextureID)(intptr_t)s_texture, at, ImVec2(at.x + size, at.y + size), uv,
                   ImVec2(uv.x + 1.0f / ACROSS, uv.y + 0.5f / DOWN),
                   lit ? IM_COL32_WHITE : IM_COL32(255, 255, 255, 100));
}

/* ---- what Ark has -------------------------------------------------------- */

struct Have {
    int count;      /* in the pack */
    bool lit;
};
Have s_have[0xC0];
bool s_ours[std::size(kOurs)];      /* this game has it as an item */
int s_stars, s_bombs, s_rocks;      /* found */
int s_logs;
int s_best[2];                      /* weapon and armor */

/* An item of the randomizer that the pack does not show. */
void LookOurs(int at, bool playing)
{
    const int item = kOurs[at].item, n = item & 7;
    int state = TerraSeedHas((uint16_t)item) ? 1 : TerraItemCollected((uint16_t)item);
    if (state < 0 && kOurs[at].row)
        state = kOurs[at].row == 1 ? TerraContinentPresent(n) : TerraReviveDone(n);
    s_ours[at] = !playing || (TerraSeedActive() && state >= 0);    /* the story has no such items */
    s_have[OURS_FIRST + at] = {0, playing && state == 1};
}

const char *NameOf(int item)
{
    const int at = item - OURS_FIRST;
    return at >= 0 && at < (int)std::size(kOurs) ? TerraOurItemName((uint16_t)kOurs[at].item) : TerraItemName(item);
}

void Look(bool playing)
{
    static int found[TERRA_ITEM_MAGIROCK + 1];
    const bool seed = playing && TerraSeedActive();
    std::memset(found, 0, sizeof found);
    if (seed)
        TerraRunFoundItems(found, (int)std::size(found));
    for (int i = 1; i < 0xC0; i++) {
        s_have[i].count = playing ? TerraInvCount(i) : 0;
        s_have[i].lit = s_have[i].count > 0 || (!(i >= 0x10 && i <= 0x1A) && (found[i] || (seed && TerraSeedHas((uint16_t)i))));
    }
    if (seed)       /* its item is in every pack, what opens it is the seed's */
        s_have[BOX].lit = TerraFlag(0x0FE);
    s_stars = std::max(found[STARSTONE], s_have[STARSTONE].count);
    s_bombs = std::max(found[TIME_BOMB], s_have[TIME_BOMB].count);
    if (seed && TerraItemCollected(TERRA_ITEM_BOMBS) == 1)
        s_bombs = BOMBS;
    s_have[TIME_BOMB].lit = s_bombs > 0;
    s_logs = 0;
    if (seed && TerraItemCollected(TERRA_ITEM_LOGS4) >= 0) {        /* the man at the bridge takes them */
        s_logs = 4 * (TerraItemCollected(TERRA_ITEM_LOGS4) == 1) + 5 * (TerraItemCollected(TERRA_ITEM_LOGS5) == 1);
        s_have[LOG].lit = s_logs > 0;
    }
    if (seed && TerraItemCollected(FLOWER) == 1)                    /* and the silent girl that */
        s_have[FLOWER].lit = true;
    if (seed)
        s_have[ROCSPEAR].lit = TerraGearBreaksRocks();

    for (int i = 0; i < 2; i++)
        s_best[i] = playing ? TerraGearBest(i != 0) : 0;
    for (size_t i = 0; i < std::size(kOurs); i++)
        LookOurs((int)i, playing);
    const int bcd = playing ? g_ram[0x7ED] | g_ram[0x7EE] << 8 : 0;
    const int rocks = (bcd >> 12) * 1000 + (bcd >> 8 & 15) * 100 + (bcd >> 4 & 15) * 10 + (bcd & 15);
    s_have[MAGIROCK] = {rocks, rocks > 0};
    s_rocks = std::max(found[TERRA_ITEM_MAGIROCK], rocks);
    s_ours[MAGIROCK - OURS_FIRST] = !playing || TerraSeedActive();
}

/* This game has it: else it would stay gray for ever. */
bool InGame(int item)
{
    const int ours = item - OURS_FIRST;
    if (ours >= 0 && ours < (int)std::size(kOurs))
        return s_ours[ours];
    if (item == TIME_BOMB && TerraSeedActive() && !TerraSeedBombs() && !s_have[item].lit)
        return false;               /* they lie in the airship */
    if (item == FLOWER)             /* else it is for sale */
        return TerraSeedActive() && TerraItemCollected(FLOWER) >= 0;
    if (item == LOG)                /* else they grow in the forest */
        return TerraSeedActive() && TerraItemCollected(TERRA_ITEM_LOGS4) >= 0;
    return !(item == STARSTONE && TerraSeedActive() && !TerraSeedStars() && !s_have[item].lit);
}

/* The keys this game needs, then the groups that are on. */
std::vector<std::vector<int>> Shown()
{
    std::vector<std::vector<int>> out;
    for (int i : kOrder) {
        if (!InGame(OURS_FIRST + i) || !g_tracker.group[TRACK_OURS] || g_tracker.hidden[OURS_FIRST + i])
            continue;
        if (out.empty() || kOurs[out.back().back() - OURS_FIRST].row != kOurs[i].row)
            out.emplace_back();
        out.back().push_back(OURS_FIRST + i);
    }
    out.emplace_back();
    std::vector<int> &keys = out.back();
    for (int item : kKeys)
        if (InGame(item))
            keys.push_back(item);
    if (g_tracker.best_gear) {      /* side by side in one row */
        std::vector<int> row;
        for (int armor = 0; armor < 2; armor++)
            if (s_best[armor] && g_tracker.group[armor ? TRACK_ARMOR : TRACK_WEAPONS])
                row.push_back(s_best[armor]);
        if (!row.empty())
            out.push_back(row);
    }
    for (int g = 0; g < TRACK_OURS; g++) {
        if (!g_tracker.group[g] || (g_tracker.best_gear && (g == TRACK_WEAPONS || g == TRACK_ARMOR)))
            continue;
        std::vector<int> row;
        for (int item : GroupItems(g))
            if (!g_tracker.hidden[item] && (s_have[item].lit || (g != TRACK_OTHER && !g_tracker.found_only)))
                row.push_back(item);
        if (!row.empty())
            out.push_back(row);
    }
    return out;
}

/* ---- panel --------------------------------------------------------------- */

void Number(ImDrawList *draw, ImVec2 at, float size, const char *text)
{
    const float fs = std::max(size * 0.46f, 9.0f);
    ImFont *font = ImGui::GetFont();
    const ImVec2 box = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, text);
    const ImVec2 p(at.x + size - box.x, at.y + size - box.y * 0.88f);
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++)
            draw->AddText(font, fs, ImVec2(p.x + dx, p.y + dy), IM_COL32(0, 0, 0, 255), text);
    draw->AddText(font, fs, p, IM_COL32(255, 255, 255, 255), text);
}

void Paint(ImDrawList *draw, ImVec2 at, float size, int item)
{
    const Have &have = s_have[item];
    char text[16] = "";
    if (item == STARSTONE && TerraSeedActive())
        std::snprintf(text, sizeof text, "%d/%d", s_stars, TerraSeedStars());
    else if (item == TIME_BOMB && TerraSeedActive())
        std::snprintf(text, sizeof text, "%d/%d", s_bombs, BOMBS);
    else if (item == LOG && TerraSeedActive())
        std::snprintf(text, sizeof text, "%d/%d", s_logs, LOGS);
    else if (item == MAGIROCK)      /* now and in all */
        std::snprintf(text, sizeof text, "%d|%d", have.count, s_rocks);
    else if (have.count > 1)
        std::snprintf(text, sizeof text, "%d", have.count);
    Icon(draw, at, size, item, have.lit);
    if (text[0])
        Number(draw, at, size, text);
}

void Tell(int item)
{
    item == MAGIROCK ? ImGui::SetTooltip("Magirocks: %d now, %d found", s_have[item].count, s_rocks)
                     : ImGui::SetTooltip("%s", NameOf(item));
}

void Cell(int item, float size)
{
    Paint(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), size, item);
    ImGui::Dummy(ImVec2(size, size));
    if (ImGui::IsItemHovered())
        Tell(item);
}

/* ---- a grid of items ----------------------------------------------------- */

/* Where the player puts the items: whatever is the best of what is in the pack. */
enum { BEST_WEAPON = 0xC0, BEST_ARMOR = 0xC1 };

struct Grid {
    int across = 0, down = 0;
    std::vector<int> items;         /* 0: nothing there */
};

/* What stands there now for an item that the player put somewhere. */
int Now(int item)
{
    if (item == BEST_WEAPON || item == BEST_ARMOR)
        return s_best[item == BEST_ARMOR];
    if (item >= 0xC0 || !item || !InGame(item))
        return 0;
    return g_tracker.found_only && !s_have[item].lit && !IsKeyItem(item) ? 0 : item;
}

int Square(int count)
{
    return std::max(1, (int)std::ceil(std::sqrt((float)count)));
}

/* The items as they are shown, without the room between the groups. across 0: none is asked for. */
Grid MakeGrid(int across)
{
    Grid grid;
    for (const auto &group : Shown())
        grid.items.insert(grid.items.end(), group.begin(), group.end());
    const int count = std::max(1, (int)grid.items.size());
    grid.across = std::min(across ? across : Square(count), count);
    grid.down = (count + grid.across - 1) / grid.across;
    return grid;
}

float GapOf(float icon)
{
    return std::floor(icon * 0.14f);
}

ImVec2 SizeOf(const Grid &grid, float icon)
{
    const float gap = GapOf(icon);
    return ImVec2(grid.across * (icon + gap) - gap, grid.down * (icon + gap) - gap);
}

/* How large the icons can be in this room. */
float FitIcon(const Grid &grid, ImVec2 room)
{
    float icon = std::floor(std::min(room.x / grid.across, room.y / grid.down));
    for (; icon > 8.0f; icon -= 1.0f) {
        const ImVec2 size = SizeOf(grid, icon);
        if (size.x <= room.x && size.y <= room.y)
            break;
    }
    return std::max(icon, 8.0f);
}

/* Draws it, and tells what is under the mouse. */
void PaintGrid(ImDrawList *draw, const Grid &grid, ImVec2 at, float icon, bool tell = true)
{
    const float step = icon + GapOf(icon);
    for (size_t i = 0; i < grid.items.size(); i++) {
        if (!grid.items[i])
            continue;
        const ImVec2 p(at.x + (float)((int)i % grid.across) * step, at.y + (float)((int)i / grid.across) * step);
        Paint(draw, p, icon, grid.items[i]);
        if (tell && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(p, ImVec2(p.x + icon, p.y + icon)))
            Tell(grid.items[i]);
    }
}

/* All of the window that is drawn now, as large as it fits. */
void FillWith(int columns)
{
    const ImVec2 at = ImGui::GetCursorScreenPos(), room = ImGui::GetContentRegionAvail();
    Grid grid = MakeGrid(columns);
    if (!columns) {       /* the number that makes them largest */
        float best = 0.0f;
        const int count = (int)grid.items.size();
        for (int n = 1; n <= count; n++) {
            Grid other;
            other.across = n;
            other.down = (count + n - 1) / n;
            const float icon = FitIcon(other, room);
            if (icon > best) {
                best = icon;
                grid.across = other.across;
                grid.down = other.down;
            }
        }
    }
    const float icon = FitIcon(grid, room);
    const ImVec2 size = SizeOf(grid, icon);
    PaintGrid(ImGui::GetWindowDrawList(), grid,
              ImVec2(std::floor(at.x + std::max(0.0f, room.x - size.x) * 0.5f),
                     std::floor(at.y + std::max(0.0f, room.y - size.y) * 0.5f)), icon);
}

/* ---- over the picture ---------------------------------------------------- */

ImVec4 s_over;                      /* where they are, in ImGui's units; no width: nowhere */
bool s_drag;                        /* the mouse moves them */
bool s_preview;
bool s_arranging;                   /* the player moves them now, that draws them too */

bool Over()
{
    return g_tracker.items && g_tracker.items_place == TRACK_OVER;
}

/* The game keeps so many pixels black on both sides, but for 16:9. */
int Black()
{
    return s_picture_w > 256 ? 0 : 8;
}

/* What is seen of the game's picture, in ImGui's units. */
ImVec4 Picture()
{
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    if (s_picture.w <= 0.0f)
        return TrackerPicture();
    const float black = s_picture.z * (float)Black() / (float)s_picture_w;
    return ImVec4((s_picture.x + black) / scale.x, s_picture.y / scale.y, (s_picture.z - 2.0f * black) / scale.x,
                  s_picture.w / scale.y);
}

float IconOver(const ImVec4 &picture, int lines)
{
    return std::max(8.0f, std::floor(lines * picture.w / kLines));
}

/* Where an item stands: x, y, size. In a narrower picture those at the sides move in. */
ImVec4 SpotAt(const ImVec4 &picture, const TrackerSpot &spot)
{
    const float size = IconOver(picture, spot.size ? spot.size : TrackerLayoutNow().size);
    const float x = picture.x + picture.z * 0.5f + spot.x * picture.w / 1000.0f, y = picture.y + spot.y * picture.w / 1000.0f;
    return ImVec4(std::floor(std::clamp(x, picture.x, std::max(picture.x, picture.x + picture.z - size))),
                  std::floor(std::clamp(y, picture.y, std::max(picture.y, picture.y + picture.w - size))), size, size);
}

void PaintSpots(ImDrawList *draw)
{
    const ImVec4 picture = Picture();
    for (int pass = 0; pass < 2; pass++)        /* the dark behind all of them first */
        for (const TrackerSpot &spot : TrackerLayoutNow().spots) {
            const int item = Now(spot.item);
            const ImVec4 at = SpotAt(picture, spot);
            const float pad = std::floor(at.z * 0.12f);
            if (!item)
                continue;
            if (pass)
                Paint(draw, ImVec2(at.x, at.y), at.z, item);
            else if (TrackerLayoutNow().back)
                draw->AddRectFilled(ImVec2(at.x - pad, at.y - pad), ImVec2(at.x + at.z + pad, at.y + at.z + pad),
                                    IM_COL32(0x0C, 0x0C, 0x10, TrackerLayoutNow().back * 255 / 100));
        }
}

} // namespace

/* ---- window -------------------------------------------------------------- */

extern "C" int TerraTrackerBaseWidth(int frame_w)
{
    TerraUiLoadSettings();          /* the window is made before anything else of ours */
    if (TerraWideEnabled())         /* the host does not know yet */
        frame_w = std::max(frame_w, (int)TERRA_WIDE_WIDTH);
    return (frame_w * 5 + 2) / 4 + Units();
}

extern "C" int TerraTrackerRoom(int w, int h)
{
    return w - (int)std::ceil(std::min((float)h * Units() / kLines, w * 0.6f));
}

extern "C" void TerraTrackerViewport(int frame_w, int frame_h, int w, int h, SnesDisplayViewport *viewport)
{
    const SnesDisplayAspect aspect = SnesDisplayAspect_Clamp(g_config.display_aspect);
    float left = 0.0f, right = 0.0f;
    if (Units() && w > 0 && h > 0) {
        const int panels = (Units(0) > 0) + (Units(1) > 0);
        float both = (float)h * Units() / kLines;
        if (!g_config.ignore_aspect_ratio) {
            SnesDisplayViewport full;       /* the picture as high as the window */
            SnesDisplayAspect_ComputeViewport(frame_w, frame_h, 1 << 16, h, aspect, false, false, &full);
            both = std::min(both, std::max((float)(w - full.width), (float)h * kLeast * panels / kLines));
        }
        both = std::min(both, w * 0.6f);
        left = std::floor(both * Units(0) / Units());
        right = std::floor(both * Units(1) / Units());
        SnesDisplayAspect_ComputeViewport(frame_w, frame_h, w - (int)left - (int)right, h, aspect,
                                          g_config.ignore_aspect_ratio, false, viewport);
        viewport->x += (int)left;
    }
    SnesDisplayViewport shown = *viewport;
    if (g_config.integer_scaling)       /* as the host does after this */
        SnesDisplayAspect_ApplyIntegerScaling(frame_w, frame_h, aspect, &shown);
    s_picture = ImVec4((float)shown.x, (float)shown.y, (float)shown.width, (float)shown.height);
    s_picture_w = frame_w;
    s_panel[0] = ImVec4(0.0f, 0.0f, left, (float)h);
    s_panel[1] = ImVec4(w - right, 0.0f, right, (float)h);
}

bool TrackerShown(void)
{
    return Units() > 0 || Over();
}

bool TrackerWantsMouse(float x, float y)
{
    const ImVec4 &p = Panel(true);
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    if (Over() && !TrackerLayoutNow().own && (s_drag || (x >= s_over.x && x < s_over.x + s_over.z && y >= s_over.y && y < s_over.y + s_over.w)))
        return true;
    return g_tracker.checks && x * scale.x >= p.x && x * scale.x < p.x + p.z && y >= 0.0f;
}

ImVec4 TrackerPicture(void)
{
    const ImVec2 size = ImGui::GetMainViewport()->Size;
    if (!Units() || s_panel[0].w <= 0.0f)
        return ImVec4(0.0f, 0.0f, size.x, size.y);
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    return ImVec4(s_panel[0].z / scale.x, 0.0f, (s_panel[1].x - s_panel[0].z) / scale.x, size.y);
}

bool TrackerKeepWindow(SDL_Window *window)
{
    static SDL_Window *of;
    static int seen[4];
    static Uint64 since;
    int *kept = g_tracker.game_window;
    const bool whole = (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED |
                                                      SDL_WINDOW_MINIMIZED)) != 0;
    if (of != window) {                 /* back where it was, if that is still on a screen */
        of = window;
        const SDL_Rect want = {kept[0], kept[1], std::clamp(kept[2], 200, 8000), std::clamp(kept[3], 150, 8000)};
        SDL_Rect screen, both;
        const SDL_DisplayID display = kept[2] > 0 && !whole ? SDL_GetDisplayForRect(&want) : 0;
        if (display && SDL_GetDisplayUsableBounds(display, &screen) && SDL_GetRectIntersection(&want, &screen, &both) &&
            both.w > 80 && both.h > 40 && want.y >= screen.y) {
            SDL_SetWindowSize(window, want.w, want.h);
            SDL_SetWindowPosition(window, want.x, want.y);
        }
        std::copy(kept, kept + 4, seen);
        return false;
    }
    int now[4];
    if (whole || !SDL_GetWindowPosition(window, &now[0], &now[1]) || !SDL_GetWindowSize(window, &now[2], &now[3]))
        return false;
    const Uint64 ticks = SDL_GetTicks();
    if (!std::equal(now, now + 4, seen)) {      /* still moving: wait until it rests a second */
        std::copy(now, now + 4, seen);
        since = ticks;
        return false;
    }
    if (std::equal(now, now + 4, kept) || ticks - since < 1000)
        return false;
    std::copy(now, now + 4, kept);
    return true;
}

void TrackerFitWindow(SDL_Window *window)
{
    static int had[2];
    static SDL_Window *of;
    static bool was_wide;
    const bool wide = TerraWideEnabled();
    const int now[2] = {Units(0), Units(1)};
    if (of != window) {                 /* made with TerraTrackerBaseWidth */
        of = window;
        std::copy(now, now + 2, had);
        was_wide = wide;
    }
    const int sides = ((TERRA_WIDE_WIDTH - 256) * 5 + 2) / 4 * ((int)wide - (int)was_wide);
    was_wide = wide;
    const int more = now[0] + now[1] - had[0] - had[1] + sides, more_left = now[0] - had[0] + sides / 2;
    std::copy(now, now + 2, had);
    if ((!more && !more_left) || (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED)))
        return;
    int w, h, x, y;
    SDL_Rect screen;
    SDL_GetWindowSize(window, &w, &h);
    w += more * h / kLines;
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &screen)) {
        w = std::min(w, screen.w);
        if (SDL_GetWindowPosition(window, &x, &y))      /* the picture stays where it is */
            SDL_SetWindowPosition(window, std::clamp(x - more_left * h / kLines, screen.x,
                                                     std::max(screen.x, screen.x + screen.w - w)), y);
    }
    SDL_SetWindowSize(window, w, h);
}

/* ---- drawing ------------------------------------------------------------- */

static bool BeginPanel(const char *name, const ImVec4 &panel, ImGuiWindowFlags more)
{
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    ImGui::SetNextWindowPos(ImVec2(panel.x / scale.x, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(panel.z / scale.x, panel.w / scale.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0x0C, 0x0C, 0x10, 255));
    const bool drawn = ImGui::Begin(name, nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav | more);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    return drawn;
}

/* The areas as they follow each other in kPlaceName; -> how many. */
static const std::vector<std::string> &Areas()
{
    static std::vector<std::string> areas;
    if (areas.empty())
        for (int i = 0; i < kPlaceNames; i++)
            if (areas.empty() || areas.back() != kPlaceName[i].area)
                areas.push_back(kPlaceName[i].area);
    return areas;
}

/* The place that gave its item last, as {place, ware}; place -1: none yet. */
static std::pair<int, int> s_last = {-1, 0};

static bool IsLast(const TerraCheck &c)
{
    return g_tracker.checks_last && c.done && c.place == s_last.first && c.ware == s_last.second;
}

/* After each update: a place that has just given its item. Many at once, or
 * fewer than before, come from a save that was loaded or another seed: then
 * none is "the last". Shops may list more wares or fewer; that changes nothing. */
static void FindLast(int count)
{
    static std::set<std::pair<int, int>> done;
    static bool started;
    std::vector<std::pair<int, int>> now;
    for (int i = 0; i < count; i++)
        if (TerraCheckAt(i)->done && !TerraCheckAt(i)->copy)
            now.emplace_back(TerraCheckAt(i)->place, TerraCheckAt(i)->ware);
    std::vector<std::pair<int, int>> fresh;
    for (const auto &k : now)
        if (!done.count(k))
            fresh.push_back(k);
    if (!started || fresh.size() > 1 || now.size() < done.size())
        s_last = {-1, 0};
    else if (fresh.size() == 1)
        s_last = fresh[0];
    started = true;
    done.clear();
    done.insert(now.begin(), now.end());
}

static bool ShownHere(const TerraCheck &c)
{
    if (c.done)
        return g_tracker.checks_done || IsLast(c);
    if (c.skipped && !g_tracker.checks_skipped)
        return false;
    switch (c.state) {
    case TERRA_CHECK_OPEN: case TERRA_CHECK_RISKY: return true;
    case TERRA_CHECK_QUEST: return g_tracker.checks_quest;
    case TERRA_CHECK_UNSURE: return g_tracker.checks_unsure;
    default: return g_tracker.checks_shut;
    }
}

/* One location, over as many lines as it needs. What a shop sells stands below it. */
static void CheckRow(int i, const TerraCheck &c)
{
    const float in = c.group[0] ? std::floor(ImGui::GetFontSize() * 0.9f) : 0.0f;
    if (in > 0.0f)
        ImGui::Indent(in);
    const float fs = ImGui::GetFontSize(), width = ImGui::GetContentRegionAvail().x, dent = std::floor(fs * 0.9f);
    const ImVec2 text = ImGui::CalcTextSize(c.label, nullptr, false, width - dent);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##check", ImVec2(std::max(width, 1.0f), text.y)) && !c.done)
        TerraCheckSkip(i, !c.skipped);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
        ChecklistRename(c.place);
    ImGui::PopID();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    if (ImGui::IsItemHovered()) {
        draw->AddRectFilled(at, ImVec2(at.x + width, at.y + text.y), IM_COL32(0xF2, 0x8C, 0x28, 60), 3.0f);
        const char *state = IsLast(c) ? "Done, the last one" : c.done ? "Done" :
                            c.state == TERRA_CHECK_SHUT ? "Out of reach" :
                            c.state == TERRA_CHECK_UNSURE ? "Not sure that this can be reached now" : "";
        if (ImGui::BeginTooltip()) {
            ImGui::PushTextWrapPos(fs * 20.0f);
            if (state[0])
                ImGui::TextUnformatted(state);
            if (c.hint[0] && !c.done)
                ImGui::TextUnformatted(c.hint);
            if (!c.done)
                ImGui::TextDisabled("%s", c.skipped ? "Click: no longer skipped" : "Click: skip");
            ImGui::TextDisabled("%s", c.group[0] ? "Right click: rename the shop" : "Right click: rename");
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }
    const ImU32 color = c.done ? IM_COL32(85, 85, 92, 255)
                      : c.skipped ? IM_COL32(105, 105, 112, 255)
                      : c.state == TERRA_CHECK_OPEN ? IM_COL32(235, 235, 240, 255)
                      : c.state == TERRA_CHECK_QUEST ? IM_COL32(120, 190, 240, 255)
                      : c.state == TERRA_CHECK_UNSURE ? IM_COL32(235, 200, 90, 255)
                      : c.state == TERRA_CHECK_RISKY ? IM_COL32(195, 125, 250, 255) : IM_COL32(130, 90, 90, 255);
    const char *mark = c.state == TERRA_CHECK_QUEST ? "!" : c.state == TERRA_CHECK_UNSURE || c.state == TERRA_CHECK_RISKY ? "?" : nullptr;
    if (mark)
        draw->AddText(ImVec2(at.x + fs * 0.25f, at.y), color, mark);
    else
        draw->AddCircleFilled(ImVec2(at.x + fs * 0.4f, at.y + fs * 0.55f), fs * 0.13f, color);
    draw->AddText(ImGui::GetFont(), fs, ImVec2(at.x + dent, at.y), color, c.label, nullptr, width - dent);
    if (c.skipped || IsLast(c)) {
        const float y = std::floor(at.y + fs * 0.55f);
        const bool last = IsLast(c);
        draw->AddLine(ImVec2(at.x + dent, y), ImVec2(at.x + dent + std::min(text.x, width - dent), y),
                      last ? IM_COL32(0xF2, 0x8C, 0x28, 255) : color, last ? std::max(2.0f, std::floor(fs * 0.12f)) : 1.0f);
    }
    if (in > 0.0f)
        ImGui::Unindent(in);
}

static std::string s_peek;          /* the area that a click opened, with only_here */

/* Name of an area and how much is open there; a click folds it. */
static bool AreaRow(size_t area, const char *name, int open, bool folded)
{
    const float fs = ImGui::GetFontSize(), width = ImGui::GetContentRegionAvail().x, dent = std::floor(fs * 0.9f);
    char text[96], levels[24] = "";
    int from, to;
    if (g_tracker.checks_levels && TerraSeedLevels(name, &from, &to))
        std::snprintf(levels, sizeof levels, ", Lv %d-%d", from, to);
    std::snprintf(text, sizeof text, open ? "%s%s (%d)" : "%s%s", name, levels, open);
    ImGui::Dummy(ImVec2(1.0f, fs * 0.2f));
    const ImVec2 at = ImGui::GetCursorScreenPos(), size = ImGui::CalcTextSize(text, nullptr, false, width - dent);
    ImGui::PushID(name);
    const bool click = ImGui::InvisibleButton("##area", ImVec2(std::max(width, 1.0f), size.y));
    ImGui::PopID();
    const ImU32 color = ImGui::IsItemHovered() ? IM_COL32(255, 190, 110, 255) : IM_COL32(0xF2, 0x8C, 0x28, 255);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const float x = at.x + fs * 0.12f, y = at.y + fs * 0.3f, s = fs * 0.5f;
    if (folded)
        draw->AddTriangleFilled(ImVec2(x, y), ImVec2(x + s * 0.8f, y + s * 0.5f), ImVec2(x, y + s), color);
    else
        draw->AddTriangleFilled(ImVec2(x, y), ImVec2(x + s, y), ImVec2(x + s * 0.5f, y + s * 0.8f), color);
    draw->AddText(ImGui::GetFont(), fs, ImVec2(at.x + dent, at.y), color, text, nullptr, width - dent);
    if (click && g_tracker.only_here) {
        s_peek = folded ? name : "";        /* not for good */
        return false;
    }
    if (click)
        g_tracker.area_folded[area] = !folded;
    return click;
}

/* One area with what is shown of it. here: Ark is in it, then it always is. Another one goes
 * once nothing is left to do there, whatever of it is done, and comes back with the next
 * thing that opens; with "Not in reach" on it stays. */
static bool DrawArea(const std::string &area, int count, bool here)
{
    const size_t n = (size_t)(std::find(Areas().begin(), Areas().end(), area) - Areas().begin());
    const bool known = n < Areas().size() && n < TRACK_AREAS;
    std::vector<int> rows;
    int reach = 0;
    bool left = here || g_tracker.checks_shut;
    for (int i = 0; i < count; i++)
        if (area == TerraCheckAt(i)->area && ShownHere(*TerraCheckAt(i))) {
            rows.push_back(i);
            left |= !TerraCheckAt(i)->done && !TerraCheckAt(i)->skipped;
            reach += TerraCheckAt(i)->state == TERRA_CHECK_OPEN && !TerraCheckAt(i)->skipped && !TerraCheckAt(i)->done;
        }
    if (!here && (rows.empty() || !left || !known || g_tracker.area_hidden[n]))
        return false;
    const bool folded = known && (g_tracker.only_here ? !here && s_peek != area : g_tracker.area_folded[n]);
    bool changed = false;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x, fs = ImGui::GetFontSize();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    if (here) {                     /* the frame behind it, once its height is known */
        draw->ChannelsSplit(2);
        draw->ChannelsSetCurrent(1);
    }
    if (known)
        changed = AreaRow(n, area.c_str(), reach, folded);
    else
        ImGui::TextColored(ImVec4(0.95f, 0.55f, 0.16f, 1.0f), "%s", area.c_str());
    if (here && rows.empty())
        ImGui::TextDisabled("Nothing to find here now");
    if (!folded)
        for (size_t r = 0; r < rows.size(); r++) {
            const TerraCheck &c = *TerraCheckAt(rows[r]);
            if (c.group[0] && (!r || std::strcmp(c.group, TerraCheckAt(rows[r - 1])->group) != 0)) {
                const float dent = std::floor(fs * 0.9f);
                ImGui::Indent(dent);
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const float width = ImGui::GetContentRegionAvail().x;
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(ImVec4(0.72f, 0.72f, 0.80f, 1.0f), "%s", c.group);
                ImGui::PopTextWrapPos();
                /* The whole row, as with the checks. */
                if (ImGui::IsWindowHovered() &&
                    ImGui::IsMouseHoveringRect(at, ImVec2(at.x + width, ImGui::GetItemRectMax().y))) {
                    ImGui::SetTooltip("Right click: rename the shop");
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                        ChecklistRename(c.place);
                }
                ImGui::Unindent(dent);
            }
            CheckRow(rows[r], c);
        }
    if (here) {
        const float pad = std::floor(fs * 0.25f), low = ImGui::GetCursorScreenPos().y;
        draw->ChannelsSetCurrent(0);
        draw->AddRectFilled(ImVec2(at.x - pad, at.y), ImVec2(at.x + width + pad, low + pad), IM_COL32(0x26, 0x2A, 0x3C, 255), 4.0f);
        draw->AddRectFilled(ImVec2(at.x - pad, at.y), ImVec2(at.x - pad + std::max(2.0f, fs * 0.12f), low + pad),
                            IM_COL32(0xF2, 0x8C, 0x28, 255));
        draw->ChannelsMerge();
        ImGui::Dummy(ImVec2(1.0f, fs * 0.35f));
    }
    return changed;
}

/* The locations: how many are in reach, then area by area. */
static bool DrawChecks(bool playing, const ImVec4 &panel)
{
    bool changed = false;
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, std::floor(ImGui::GetFontSize() * 0.5f));
    if (BeginPanel("##checks", panel, 0)) {
        const int count = playing ? TerraChecksCount() : 0;
        int done = 0, open = 0, all = 0;
        for (int i = 0; i < count; i++) {
            const TerraCheck *c = TerraCheckAt(i);
            if (c->copy)
                continue;
            all++;
            done += c->done;
            open += !c->done && !c->skipped && c->state == TERRA_CHECK_OPEN;
        }
        if (!count)
            ImGui::TextDisabled("%s", playing ? "This game has no seed" : "Locations");
        else {
            ImGui::Text("%d in reach", open);
            char text[32];
            std::snprintf(text, sizeof text, "%d/%d", done, all);
            const float x = ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(text).x;
            ImGui::SameLine(std::max(x, 0.0f));
            ImGui::TextDisabled("%s", text);
        }
        if (count && TerraChecksGoal())
            ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "The airship waits!");
        const ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(spacing.x, std::floor(ImGui::GetFontSize() * 0.15f)));
        const std::string here = count ? TerraChecksHere() : "";
        static std::string was;
        if (here != was) {          /* Ark went on */
            was = here;
            s_peek.clear();
        }
        if (!here.empty())
            changed |= DrawArea(here, count, true);
        for (const std::string &area : Areas())
            if (area != here)
                changed |= DrawArea(area, count, false);
        ImGui::PopStyleVar();
    }
    ImGui::End();
    ImGui::PopStyleVar();
    return changed;
}

/* Beside the picture: group by group. */
static void DrawGroups()
{
    const std::vector<std::vector<int>> groups = Shown();
    const float width = ImGui::GetContentRegionAvail().x, fs = ImGui::GetFontSize();
    /* As large as they fit. */
    const float room = ImGui::GetContentRegionAvail().y, between = fs * 0.55f;
    float icon = std::floor(fs * 2.2f), gap = 0.0f;
    int columns = 1;
    for (;; icon -= 1.0f) {
        gap = std::floor(icon * 0.14f);
        columns = std::max(1, (int)((width + gap) / (icon + gap)));
        float high = 0.0f;
        for (const auto &group : groups)
            high += (float)((group.size() + columns - 1) / columns) * (icon + gap) + between;
        if (high <= room || icon <= fs * 0.8f)
            break;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
    for (size_t g = 0; g < groups.size(); g++) {
        if (g)
            ImGui::Dummy(ImVec2(1.0f, between - gap));
        for (size_t i = 0; i < groups[g].size(); i++) {
            if (i % columns)
                ImGui::SameLine();
            Cell(groups[g][i], icon);
        }
    }
    ImGui::PopStyleVar();
}

static void DrawItems(const ImVec4 &panel, bool beside)
{
    MakeTexture();
    if (BeginPanel("##items", panel, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        if (beside)
            DrawGroups();
        else
            FillWith(g_tracker.columns);
    }
    ImGui::End();
}

/* Over the picture. The mouse moves them, the wheel changes their size. */
static bool DrawOver(bool menu)
{
    const ImVec4 picture = Picture();
    const float line = picture.w / kLines, icon = IconOver(picture, TrackerLayoutNow().size);
    const float pad = std::floor(icon * 0.25f), edge = std::floor(line * 3.0f);
    const Grid grid = MakeGrid(TrackerLayoutNow().columns);
    const ImVec2 inner = SizeOf(grid, icon), size(inner.x + 2.0f * pad, inner.y + 2.0f * pad);
    const ImVec2 room(std::max(0.0f, picture.z - size.x - 2.0f * edge), std::max(0.0f, picture.w - size.y - 2.0f * edge));
    const ImVec2 at(std::floor(picture.x + edge + room.x * TrackerLayoutNow().at[0] / 1000.0f),
                    std::floor(picture.y + edge + room.y * TrackerLayoutNow().at[1] / 1000.0f));
    static ImVec2 grip;             /* from their corner to the mouse */
    bool changed = false;
    s_over = ImVec4(at.x, at.y, size.x, size.y);
    MakeTexture();
    ImGui::SetNextWindowPos(at);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    if (ImGui::Begin("##over", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoScrollWithMouse | (menu ? ImGuiWindowFlags_NoInputs : 0))) {
        ImGuiIO &io = ImGui::GetIO();
        const bool hovered = ImGui::IsWindowHovered();
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            s_drag = true;
            grip = ImVec2(io.MousePos.x - at.x, io.MousePos.y - at.y);
        }
        s_drag &= !menu;
        if (s_drag) {
            const float x = io.MousePos.x - grip.x - picture.x - edge, y = io.MousePos.y - grip.y - picture.y - edge;
            if (ImGui::IsMousePosValid() && room.x > 0.0f)
                TrackerLayoutNow().at[0] = std::clamp((int)std::lround(x * 1000.0f / room.x), 0, 1000);
            if (ImGui::IsMousePosValid() && room.y > 0.0f)
                TrackerLayoutNow().at[1] = std::clamp((int)std::lround(y * 1000.0f / room.y), 0, 1000);
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                s_drag = false;
                changed = true;
            }
        } else if (hovered && io.MouseWheel != 0.0f) {
            TrackerLayoutNow().size = std::clamp(TrackerLayoutNow().size + (io.MouseWheel > 0.0f ? 1 : -1), kOverLeast, kOverMost);
            changed = true;
        }
        ImDrawList *draw = s_preview ? ImGui::GetForegroundDrawList()
                         : menu    ? ImGui::GetBackgroundDrawList() : ImGui::GetWindowDrawList();
        const ImVec2 end(at.x + size.x, at.y + size.y);
        if (TrackerLayoutNow().back)
            draw->AddRectFilled(at, end, IM_COL32(0x0C, 0x0C, 0x10, TrackerLayoutNow().back * 255 / 100), pad);
        if (hovered || s_drag || s_preview)     /* so far does it go */
            draw->AddRect(at, end, IM_COL32(0xF2, 0x8C, 0x28, 200), pad, 0, std::max(1.0f, std::floor(line * 0.5f)));
        PaintGrid(draw, grid, ImVec2(at.x + pad, at.y + pad), icon, !s_drag && !s_preview);
    } else {
        s_drag = false;
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    s_preview = false;
    return changed;
}

void TrackerPreview(void)
{
    s_preview = true;
}

void TrackerLook(bool playing)
{
    static int frame;
    if (!g_tracker.items && !g_tracker.checks) {
        frame = 0;
        return;
    }
    if (frame++ % 15)
        return;
    Look(playing);
    if (g_tracker.checks && playing) {
        TerraChecksUpdate();
        FindLast(TerraChecksCount());
    }
}

static void Arrange(const ImVec4 &picture);

bool TrackerDraw(bool playing, bool menu)
{
    bool changed = false;
    if (Units() && Panel(true).z >= 1.0f && g_tracker.checks_place == TRACK_BESIDE && g_tracker.checks)
        changed = DrawChecks(playing, Panel(true));
    if (Over() && playing && TrackerLayoutNow().own) {
        static bool laid[2];        /* the first time: a block, to begin with */
        bool &done = laid[TerraWideEnabled()];
        MakeTexture();
        if (!done && TrackerLayoutNow().spots.empty()) {
            Arrange(Picture());
            changed = true;
        }
        done = true;
        if (!s_arranging)
            PaintSpots(s_preview ? ImGui::GetForegroundDrawList() : ImGui::GetBackgroundDrawList());
        s_over = ImVec4();
        s_drag = s_preview = s_arranging = false;
    } else if (Over() && playing) {
        changed |= DrawOver(menu);
    } else {
        s_over = ImVec4();
        s_drag = s_preview = false;
        if (Units() && Panel(false).z >= 1.0f && g_tracker.items_place == TRACK_BESIDE && g_tracker.items)
            DrawItems(Panel(false), true);
    }
    return changed;
}

/* ---- windows of their own ------------------------------------------------ */

static bool s_changed;              /* a setting, by a click in one of them */

static ImVec4 Whole()
{
    const ImGuiIO &io = ImGui::GetIO();
    return ImVec4(0.0f, 0.0f, io.DisplaySize.x * io.DisplayFramebufferScale.x, io.DisplaySize.y * io.DisplayFramebufferScale.y);
}

static void ItemsAt(const SDL_Rect &screen, const SDL_Rect &game, SDL_Rect *at)
{
    const int side = 340;
    *at = {std::clamp(game.x + game.w + 12, screen.x, std::max(screen.x, screen.x + screen.w - side - 12)),
           std::clamp(game.y + game.h - side, screen.y + 32, std::max(screen.y + 32, screen.y + screen.h - side)), side, side};
}

/* On the left, where they are beside the picture too. */
static void ChecksAt(const SDL_Rect &screen, const SDL_Rect &game, SDL_Rect *at)
{
    const int w = 340, h = std::min(720, screen.h * 9 / 10);
    *at = {std::max(screen.x + 4, game.x - w - 12),
           std::clamp(game.y, screen.y + 32, std::max(screen.y + 32, screen.y + screen.h - h)), w, h};
}

static TerraWindow s_items_window = {"Terraformer - Item tracker", "items", g_tracker.items_window, 80, 80, ItemsAt,
                                     [](bool) { DrawItems(Whole(), false); }, DropTexture, nullptr};
static TerraWindow s_checks_window = {"Terraformer - Location tracker", "checks", g_tracker.checks_window, 160, 160, ChecksAt,
                                      [](bool playing) { s_changed |= DrawChecks(playing, Whole()); }, nullptr, nullptr};

static bool Window(TerraWindow *w, SDL_Window *game, bool *shown, int place, bool playing)
{
    bool on = *shown && place == TRACK_WINDOW;
    const bool was = on, changed = TerraWindowFrame(w, game, &on, playing);
    if (was && !on)                 /* closed with its X */
        *shown = false;
    return changed;
}

bool TrackerWindows(SDL_Window *game, bool playing)
{
    const bool renaming = ChecklistRenaming();
    bool changed = Window(&s_items_window, game, &g_tracker.items, g_tracker.items_place, playing);
    changed |= Window(&s_checks_window, game, &g_tracker.checks, g_tracker.checks_place, playing);
    if (!renaming && ChecklistRenaming())       /* the new name is typed into the game's window */
        SDL_RaiseWindow(game);
    changed |= s_changed;
    s_changed = false;
    return changed;
}

void TrackerWindowsClose(void)
{
    TerraWindowClose(&s_items_window);
    TerraWindowClose(&s_checks_window);
}

/* ---- the player's own arrangement ---------------------------------------- */

static const char *CellName(int item)
{
    return item == BEST_WEAPON ? "Best weapon in the pack" : item == BEST_ARMOR ? "Best armor in the pack" : NameOf(item);
}

/* All that can be put into a cell. */
static std::vector<int> AllItems()
{
    std::vector<int> out = GroupItems(TRACK_OURS);
    out.insert(out.end(), std::begin(kKeys), std::end(kKeys));
    out.push_back(BEST_WEAPON);
    out.push_back(BEST_ARMOR);
    for (int g = 0; g < TRACK_OURS; g++) {
        const std::vector<int> items = GroupItems(g);
        out.insert(out.end(), items.begin(), items.end());
    }
    return out;
}

static TrackerSpot *SpotOf(int item)
{
    for (TrackerSpot &spot : TrackerLayoutNow().spots)
        if (spot.item == item)
            return &spot;
    return nullptr;
}

/* A place of the window as one of a spot. */
static void SetSpot(TrackerSpot *spot, const ImVec4 &picture, float x, float y)
{
    spot->x = std::clamp((int)std::lround((x - picture.x - picture.z * 0.5f) * 1000.0f / picture.w), -1500, 1500);
    spot->y = std::clamp((int)std::lround((y - picture.y) * 1000.0f / picture.w), 0, 1000);
}

/* A block on the right: what opens the way, and the best gear. */
static void Arrange(const ImVec4 &picture)
{
    Grid grid;
    grid.items = GroupItems(TRACK_OURS);
    grid.items.insert(grid.items.end(), std::begin(kKeys), std::end(kKeys));
    grid.items.push_back(BEST_WEAPON);
    grid.items.push_back(BEST_ARMOR);
    const int count = (int)grid.items.size();
    grid.across = Square(count);
    grid.down = (count + grid.across - 1) / grid.across;
    const float icon = IconOver(picture, TrackerLayoutNow().size), step = icon + GapOf(icon), edge = std::floor(picture.w * 0.0125f);
    const ImVec2 size = SizeOf(grid, icon);
    TrackerLayoutNow().spots.clear();
    for (int i = 0; i < count; i++) {
        TrackerSpot spot = {grid.items[i], 0, 0, 0};
        SetSpot(&spot, picture, picture.x + picture.z - edge - size.x + (float)(i % grid.across) * step,
                picture.y + (picture.w - size.y) * 0.4f + (float)(i / grid.across) * step);
        TrackerLayoutNow().spots.push_back(spot);
    }
}

/* The best gear is a weapon or an armor that says so. */
static void EditorIcon(ImDrawList *draw, ImVec2 at, float size, int item)
{
    Icon(draw, at, size, item == BEST_WEAPON ? 0x80 : item == BEST_ARMOR ? 0xA0 : item, true);
    if (item == BEST_WEAPON || item == BEST_ARMOR)
        Number(draw, at, size, "best");
}

/* Where the game has its own things, for rooms without them: pixels from the middle of
 * the picture and from its top. */
static const struct { const char *name; float x0, y0, x1, y1; } kDisplay[] = {
    {"Level", -97, 6, -78, 32}, {"Item", -74, 6, -54, 32}, {"Life", 47, 6, 105, 32}, {"Gems", 64, 200, 122, 216},
    {"Text", -118, 149, 120, 218},
};

static void DrawDisplay(ImDrawList *draw, const ImVec4 &picture)
{
    const float sx = picture.z / (float)(s_picture_w - 2 * Black()), sy = picture.w / 224.0f, fs = ImGui::GetFontSize();
    const ImU32 color = IM_COL32(120, 220, 255, 220);
    for (const auto &part : kDisplay) {
        const ImVec2 a(picture.x + picture.z * 0.5f + part.x0 * sx, picture.y + part.y0 * sy);
        const ImVec2 b(picture.x + picture.z * 0.5f + part.x1 * sx, picture.y + part.y1 * sy);
        draw->AddRectFilled(a, b, IM_COL32(0x0C, 0x0C, 0x10, 70));
        draw->AddRect(a, b, color, 0.0f, 0, std::max(1.0f, std::floor(fs * 0.08f)));
        for (int d = 1; d >= 0; d--)
            draw->AddText(ImVec2(a.x + fs * 0.2f + d, a.y + d), d ? IM_COL32(0, 0, 0, 255) : color, part.name);
    }
}

bool TrackerArrange(bool *open)
{
    static std::vector<int> chosen;     /* items */
    static bool moving, choosing, snap = true, display = true;
    static int held;                    /* the item that the mouse has */
    static ImVec2 grip, from;           /* from its corner to the mouse; where the frame began */
    static bool moved;
    bool changed = false;
    const ImVec4 picture = Picture();
    const ImVec2 low(picture.x, picture.y), high(picture.x + picture.z, picture.y + picture.w);
    const float fs = ImGui::GetFontSize(), unit = picture.w / 1000.0f;
    ImGuiIO &io = ImGui::GetIO();
    std::vector<TrackerSpot> &spots = TrackerLayoutNow().spots;
    const auto is_chosen = [&](int item) { return std::find(chosen.begin(), chosen.end(), item) != chosen.end(); };
    const auto take = [&](int item, ImVec2 at) {    /* the mouse has it from now on */
        moving = true;
        moved = false;
        held = item;
        grip = at;
    };
    const auto drop = [&](const std::vector<int> &items) {
        spots.erase(std::remove_if(spots.begin(), spots.end(), [&](const TrackerSpot &spot) {
                        return std::find(items.begin(), items.end(), spot.item) != items.end();
                    }), spots.end());
        chosen.clear();
        changed = true;
    };
    s_arranging = true;
    MakeTexture();

    /* The items that are nowhere yet, and what else there is to do. */
    bool over_list = false;
    const ImVec4 room = TrackerPicture();
    ImGui::SetNextWindowPos(ImVec2(room.x + room.z * 0.5f, room.y + room.w * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.35f));
    ImGui::SetNextWindowSize(ImVec2(std::min(fs * 24.0f, room.z * 0.6f), std::min(fs * 19.0f, room.w * 0.6f)), ImGuiCond_Appearing);
    if (ImGui::Begin(TerraWideEnabled() ? "Items in 16:9 - drag them onto the picture###list"
                                       : "Items - drag them onto the picture###list", nullptr, ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::Button("Done"))
            *open = false;
        ImGui::SameLine();
        if (ImGui::Button("Start again")) {
            Arrange(picture);
            chosen.clear();
            changed = true;
        }
        ImGui::SetItemTooltip("All that opens the way through a seed, in one block.");
        ImGui::SameLine();
        if (ImGui::Button("Take all out")) {
            spots.clear();
            chosen.clear();
            changed = true;
        }
        ImGui::Checkbox("Snap to others", &snap);
        ImGui::SetItemTooltip("Items line up with those nearby. Shift: not now.");
        ImGui::SameLine();
        ImGui::Checkbox("Show the game's display", &display);
        ImGui::SetNextItemWidth(fs * 9.0f);
        ImGui::SliderInt("Size of the icons", &TrackerLayoutNow().size, kOverLeast, kOverMost, "%d", ImGuiSliderFlags_AlwaysClamp);
        changed |= ImGui::IsItemDeactivatedAfterEdit();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("Drag on the picture to choose several. The wheel changes the size of one or of those chosen, "
                            "a right click takes them out.");
        ImGui::PopTextWrapPos();
        const float size = std::floor(fs * 1.8f), gap = std::floor(fs * 0.15f), width = ImGui::GetContentRegionAvail().x;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
        float x = 0.0f;
        for (int item : AllItems()) {
            if (SpotOf(item))
                continue;
            if (x > 0.0f && x + size <= width)
                ImGui::SameLine();
            else
                x = 0.0f;
            x += size + gap;
            ImGui::PushID(item);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##item", ImVec2(size, size));
            if (ImGui::IsItemHovered()) {
                ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + size, at.y + size), IM_COL32(0xF2, 0x8C, 0x28, 70), 3.0f);
                ImGui::SetTooltip("%s", CellName(item));
            }
            EditorIcon(ImGui::GetWindowDrawList(), at, size, item);
            if (ImGui::IsItemActivated()) {     /* out of the list, under the mouse */
                const float half = IconOver(picture, TrackerLayoutNow().size) * 0.5f;
                spots.push_back({item, 0, 0, 0});
                SetSpot(&spots.back(), picture, io.MousePos.x - half, io.MousePos.y - half);
                chosen = {item};
                take(item, ImVec2(half, half));
            }
            ImGui::PopID();
        }
        ImGui::PopStyleVar();
        over_list = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    }
    ImGui::End();

    /* The picture. */
    ImGui::SetNextWindowPos(low);
    ImGui::SetNextWindowSize(ImVec2(picture.z, picture.w));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##arrange", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(3);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const bool hovered = ImGui::IsWindowHovered();
    int under = 0;                      /* the item under the mouse, the last drawn is on top */
    for (const TrackerSpot &spot : spots) {
        const ImVec4 at = SpotAt(picture, spot);
        if (hovered && ImGui::IsMouseHoveringRect(ImVec2(at.x, at.y), ImVec2(at.x + at.z, at.y + at.w)))
            under = spot.item;
    }
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (under) {
            if (!is_chosen(under))
                chosen = {under};
            const ImVec4 at = SpotAt(picture, *SpotOf(under));
            take(under, ImVec2(io.MousePos.x - at.x, io.MousePos.y - at.y));
        } else {
            chosen.clear();
            choosing = true;
            from = io.MousePos;
        }
    }
    if (hovered && under && !moving) {
        const std::vector<int> these = is_chosen(under) ? chosen : std::vector<int>{under};
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            drop(these);
        } else if (io.MouseWheel != 0.0f) {
            for (int item : these)
                if (TrackerSpot *spot = SpotOf(item))
                    spot->size = std::clamp((spot->size ? spot->size : TrackerLayoutNow().size) + (io.MouseWheel > 0.0f ? 1 : -1),
                                            kOverLeast, kOverMost);
            changed = true;
        } else {
            ImGui::SetTooltip("%s", CellName(under));
        }
    }
    if (moving && !SpotOf(held))
        moving = false;
    if (moving) {
        const ImVec4 at = SpotAt(picture, *SpotOf(held));
        float x = io.MousePos.x - grip.x, y = io.MousePos.y - grip.y;
        ImVec2 line(-1.0f, -1.0f);
        moved |= std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y) > 0.0f;
        if (moved && snap && !io.KeyShift) {        /* to the edges of others, and one gap beside them */
            const float reach = std::max(4.0f, picture.w * 0.012f), gap = GapOf(at.z), x0 = x, y0 = y;
            float best_x = reach, best_y = reach;
            const auto try_x = [&](float to, float mark) {
                if (std::fabs(to - x0) < best_x) {
                    best_x = std::fabs(to - x0);
                    x = to;
                    line.x = mark;
                }
            };
            const auto try_y = [&](float to, float mark) {
                if (std::fabs(to - y0) < best_y) {
                    best_y = std::fabs(to - y0);
                    y = to;
                    line.y = mark;
                }
            };
            for (const TrackerSpot &spot : spots) {
                if (spot.item == held || is_chosen(spot.item))
                    continue;
                const ImVec4 o = SpotAt(picture, spot);
                const bool close = std::fabs(o.x - x0) < 3.0f * o.z + at.z && std::fabs(o.y - y0) < 3.0f * o.z + at.z;
                if (!close)
                    continue;
                try_x(o.x, o.x);
                try_x(o.x + o.z + gap, o.x + o.z);
                try_x(o.x - at.z - gap, o.x);
                try_y(o.y, o.y);
                try_y(o.y + o.z + gap, o.y + o.z);
                try_y(o.y - at.z - gap, o.y);
            }
        }
        if (moved) {
            x = std::clamp(x, low.x, high.x - at.z);
            y = std::clamp(y, low.y, high.y - at.z);
            const TrackerSpot was = *SpotOf(held);
            SetSpot(SpotOf(held), picture, x, y);
            const int by_x = SpotOf(held)->x - was.x, by_y = SpotOf(held)->y - was.y;
            for (int item : chosen)
                if (item != held)
                    if (TrackerSpot *spot = SpotOf(item)) {
                        spot->x += by_x;
                        spot->y += by_y;
                    }
        }
        if (line.x >= 0.0f)
            draw->AddLine(ImVec2(line.x, low.y), ImVec2(line.x, high.y), IM_COL32(0xF2, 0x8C, 0x28, 120));
        if (line.y >= 0.0f)
            draw->AddLine(ImVec2(low.x, line.y), ImVec2(high.x, line.y), IM_COL32(0xF2, 0x8C, 0x28, 120));
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            moving = false;
            changed = true;
            if (over_list) {                        /* back into the list */
                drop(is_chosen(held) ? chosen : std::vector<int>{held});
            } else {
                for (TrackerSpot &spot : spots) {   /* none stays outside of the picture */
                    const ImVec4 now = SpotAt(picture, spot);
                    if (is_chosen(spot.item))
                        SetSpot(&spot, picture, now.x, now.y);
                }
            }
        }
    }
    if (display)
        DrawDisplay(draw, picture);
    for (const TrackerSpot &spot : spots) {
        const ImVec4 at = SpotAt(picture, spot);
        if (is_chosen(spot.item) || spot.item == under)
            draw->AddRectFilled(ImVec2(at.x - 1.0f, at.y - 1.0f), ImVec2(at.x + at.z + 1.0f, at.y + at.w + 1.0f),
                                IM_COL32(0xF2, 0x8C, 0x28, is_chosen(spot.item) ? 130 : 70), 3.0f);
        if (!(moving && over_list && spot.item == held))
            EditorIcon(draw, ImVec2(at.x, at.y), at.z, spot.item);
    }
    if (moving && over_list && SpotOf(held)) {      /* above the list */
        const ImVec4 at = SpotAt(picture, *SpotOf(held));
        EditorIcon(ImGui::GetForegroundDrawList(), ImVec2(at.x, at.y), at.z, held);
    }
    if (choosing) {
        const ImVec2 a(std::min(from.x, io.MousePos.x), std::min(from.y, io.MousePos.y));
        const ImVec2 b(std::max(from.x, io.MousePos.x), std::max(from.y, io.MousePos.y));
        draw->AddRectFilled(a, b, IM_COL32(0xF2, 0x8C, 0x28, 40));
        draw->AddRect(a, b, IM_COL32(0xF2, 0x8C, 0x28, 200));
        chosen.clear();
        for (const TrackerSpot &spot : spots) {
            const ImVec4 at = SpotAt(picture, spot);
            if (at.x < b.x && at.x + at.z > a.x && at.y < b.y && at.y + at.w > a.y && b.x - a.x + b.y - a.y > unit * 4.0f)
                chosen.push_back(spot.item);
        }
        choosing = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    }
    ImGui::End();
    if (!*open)
        moving = choosing = false;
    return changed;
}

bool TrackerPickItems(void)
{
    bool changed = false;
    const float size = std::floor(ImGui::GetFontSize() * 1.8f), gap = std::floor(size * 0.15f);
    MakeTexture();
    for (int g = 0; g < TRACK_GROUPS; g++) {
        const std::vector<int> items = GroupItems(g);
        ImGui::PushID(g);
        if (ImGui::Checkbox(kTrackerGroup[g], &g_tracker.group[g]))
            changed = true;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
        ImGui::BeginDisabled(!g_tracker.group[g]);
        float x = 0.0f;
        const float width = ImGui::GetContentRegionAvail().x;
        for (int item : items) {
            if (x > 0.0f && x + size <= width)
                ImGui::SameLine();
            else
                x = 0.0f;
            x += size + gap;
            ImGui::PushID(item);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##item", ImVec2(size, size), ImGuiButtonFlags_EnableNav)) {
                g_tracker.hidden[item] = !g_tracker.hidden[item];
                changed = true;
            }
            ImDrawList *draw = ImGui::GetWindowDrawList();
            const bool on = !g_tracker.hidden[item] && g_tracker.group[g];
            if (ImGui::IsItemHovered() || ImGui::IsItemFocused())
                draw->AddRectFilled(at, ImVec2(at.x + size, at.y + size), IM_COL32(0xF2, 0x8C, 0x28, 70), 3.0f);
            Icon(draw, at, size, item, on);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s%s", NameOf(item), g_tracker.hidden[item] ? " (hidden)" : "");
            ImGui::PopID();
        }
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
        ImGui::PopID();
    }
    return changed;
}

bool TrackerPickAreas(void)
{
    bool changed = false;
    const std::vector<std::string> &areas = Areas();
    const int columns = std::max(1, (int)(ImGui::GetContentRegionAvail().x / (ImGui::GetFontSize() * 13.0f)));
    auto all = [&](const char *label, bool hidden) {
        if (ImGui::SmallButton(label)) {
            std::fill(std::begin(g_tracker.area_hidden), std::end(g_tracker.area_hidden), hidden);
            changed = true;
        }
    };
    all("All areas", false);
    ImGui::SameLine();
    all("None", true);
    if (ImGui::BeginTable("##areas", columns)) {
        for (size_t i = 0; i < areas.size() && i < TRACK_AREAS; i++) {
            bool on = !g_tracker.area_hidden[i];
            ImGui::TableNextColumn();
            if (ImGui::Checkbox(areas[i].c_str(), &on)) {
                g_tracker.area_hidden[i] = !on;
                changed = true;
            }
        }
        ImGui::EndTable();
    }
    return changed;
}

/* ---- settings file ------------------------------------------------------- */

/* One hex digit for four switches. */
static void ReadBits(const char *value, bool *bits, int count)
{
    for (int i = 0; i < count && value[i / 4]; i++) {
        const char c = value[i / 4];
        const int digit = c >= 'A' ? (c & 0xDF) - 'A' + 10 : c - '0';
        bits[i] = digit >> (i & 3) & 1;
    }
}

static std::string WriteBits(const bool *bits, int count)
{
    std::string out;
    for (int i = 0; i < count; i += 4) {
        int digit = 0;
        for (int b = 0; b < 4; b++)
            digit |= bits[i + b] << b;
        out += "0123456789ABCDEF"[digit];
    }
    return out;
}

static const struct { const char *key; bool *on; } kSwitch[] = {
    {"ItemTracker", &g_tracker.items}, {"TrackerFoundOnly", &g_tracker.found_only},
    {"LocationTracker", &g_tracker.checks}, {"LocationsToDo", &g_tracker.checks_quest},
    {"LocationsUnsure", &g_tracker.checks_unsure}, {"LocationsOutOfReach", &g_tracker.checks_shut},
    {"LocationsSkipped", &g_tracker.checks_skipped}, {"TrackerSwap", &g_tracker.swap},
    {"TrackerBestGear", &g_tracker.best_gear}, {"LocationsOnlyHere", &g_tracker.only_here},
    {"MapTracker", &g_tracker.map}, {"MapFollowsArk", &g_tracker.map_follow}, {"MapFollowsInside", &g_tracker.map_inside},
    {"MapNames", &g_tracker.map_names}, {"MapDone", &g_tracker.map_done},
    {"MapRed", &g_tracker.map_red}, {"LocationsDone", &g_tracker.checks_done},
    {"LocationsLast", &g_tracker.checks_last},
    {"LocationsLevels", &g_tracker.checks_levels},
};

static const char *const kGroupKey[TRACK_GROUPS] = {"TrackerRings", "TrackerConsumables", "TrackerWeapons",
                                                    "TrackerArmor", "TrackerOther", "TrackerOurs"};

static const struct { const char *key; int *at; } kWindow[] = {
    {"MapWindow", g_tracker.map_window}, {"GameWindow", g_tracker.game_window},
    {"TrackerWindow", g_tracker.items_window}, {"LocationsWindow", g_tracker.checks_window},
};

static int *WindowOf(const char *key)
{
    for (const auto &w : kWindow)
        if (!std::strcmp(key, w.key))
            return w.at;
    return nullptr;
}

/* Those for 16:9 have "Wide" in front. */
static bool LayoutSet(const char *key, const char *value)
{
    const bool wide = !std::strncmp(key, "Wide", 4);
    TrackerLayout &to = g_tracker.over[wide];
    const int n = std::atoi(value);
    key += wide ? 4 : 0;
    if (!std::strcmp(key, "OverSize")) {
        to.size = std::clamp(n, kOverLeast, kOverMost);
    } else if (!std::strcmp(key, "OverColumns")) {
        to.columns = std::clamp(n, 0, 24);
    } else if (!std::strcmp(key, "OverBackground")) {
        to.back = std::clamp(n, 0, 100);
    } else if (!std::strcmp(key, "OverOwn")) {
        to.own = n != 0;
    } else if (!std::strcmp(key, "OverAt")) {
        int r[2];
        if (std::sscanf(value, "%d,%d", &r[0], &r[1]) == 2)
            for (int i = 0; i < 2; i++)
                to.at[i] = std::clamp(r[i], 0, 1000);
    } else if (!std::strcmp(key, "OverSpots")) {
        to.spots.clear();
        for (const char *p = value; p && *p; p = std::strchr(p, ';'), p = p ? p + 1 : p) {
            TrackerSpot spot;
            unsigned item;
            if (std::sscanf(p, "%x,%d,%d,%d", &item, &spot.x, &spot.y, &spot.size) != 4)
                continue;
            const int ours = (int)item - OURS_FIRST;    /* the ROM and its names are not read yet */
            const bool known = item == BEST_WEAPON || item == BEST_ARMOR ||
                               (item > 0 && item < 0xC0 && (kIcon[item] || (ours >= 0 && ours < (int)std::size(kOurs))));
            spot.item = (int)item;
            if (!known || std::any_of(to.spots.begin(), to.spots.end(), [&](const TrackerSpot &o) { return o.item == spot.item; }))
                continue;
            spot.x = std::clamp(spot.x, -1500, 1500);
            spot.y = std::clamp(spot.y, 0, 1000);
            spot.size = spot.size ? std::clamp(spot.size, kOverLeast, kOverMost) : 0;
            to.spots.push_back(spot);
        }
    } else {
        return false;
    }
    to.used = true;
    return true;
}

static void LayoutWrite(FILE *f, const TrackerLayout &from, const char *front)
{
    if (!from.used)
        return;
    std::fprintf(f, "%sOverSize = %d\n%sOverColumns = %d\n%sOverBackground = %d\n%sOverAt = %d,%d\n%sOverOwn = %d\n",
                 front, from.size, front, from.columns, front, from.back, front, from.at[0], from.at[1], front, from.own);
    if (from.spots.empty())
        return;
    std::fprintf(f, "%sOverSpots = ", front);
    for (const TrackerSpot &spot : from.spots)
        std::fprintf(f, "%02X,%d,%d,%d;", (unsigned)spot.item, spot.x, spot.y, spot.size);
    std::fprintf(f, "\n");
}

bool TrackerSettingSet(const char *key, const char *value)
{
    const int n = std::atoi(value);
    for (const auto &s : kSwitch)
        if (!std::strcmp(key, s.key)) {
            *s.on = n != 0;
            return true;
        }
    if (LayoutSet(key, value))
        return true;
    if (!std::strcmp(key, "TrackerWidth"))
        g_tracker.width = std::clamp(n, 60, 160);
    else if (!std::strcmp(key, "LocationsWidth"))
        g_tracker.checks_width = std::clamp(n, 70, 200);
    else if (!std::strcmp(key, "TrackerColumns"))
        g_tracker.columns = std::clamp(n, 0, 24);
    else if (!std::strcmp(key, "TrackerPlace"))
        g_tracker.items_place = std::clamp(n, 0, TRACK_PLACES - 1);
    else if (!std::strcmp(key, "LocationsPlace"))
        g_tracker.checks_place = std::clamp<int>(n, 0, TRACK_WINDOW);
    else if (WindowOf(key)) {
        int r[4];
        if (std::sscanf(value, "%d,%d,%d,%d", &r[0], &r[1], &r[2], &r[3]) == 4)
            std::copy(r, r + 4, WindowOf(key));
    } else if (!std::strcmp(key, "TrackerHidden"))
        ReadBits(value, g_tracker.hidden, 0xC0);
    else if (!std::strcmp(key, "LocationsHidden"))
        ReadBits(value, g_tracker.area_hidden, TRACK_AREAS);
    else if (!std::strcmp(key, "LocationsFolded"))
        ReadBits(value, g_tracker.area_folded, TRACK_AREAS);
    else {
        for (int g = 0; g < TRACK_GROUPS; g++)
            if (!std::strcmp(key, kGroupKey[g])) {
                g_tracker.group[g] = n != 0;
                return true;
            }
        return false;
    }
    return true;
}

void TrackerSettingsWrite(FILE *f)
{
    std::fprintf(f, "\n[Tracker]\n");
    for (const auto &s : kSwitch)
        std::fprintf(f, "%s = %d\n", s.key, *s.on);
    std::fprintf(f, "TrackerWidth = %d\nLocationsWidth = %d\n", g_tracker.width, g_tracker.checks_width);
    for (int g = 0; g < TRACK_GROUPS; g++)
        std::fprintf(f, "%s = %d\n", kGroupKey[g], g_tracker.group[g]);
    for (const auto &w : kWindow)
        if (w.at[2] > 0)
            std::fprintf(f, "%s = %d,%d,%d,%d\n", w.key, w.at[0], w.at[1], w.at[2], w.at[3]);
    std::fprintf(f, "# 0 beside the picture, 1 a window of its own, 2 over the picture\nTrackerPlace = %d\nLocationsPlace = %d\n",
                 g_tracker.items_place, g_tracker.checks_place);
    std::fprintf(f, "TrackerColumns = %d\n", g_tracker.columns);
    std::fprintf(f, "# Over the picture, Wide: in 16:9. Spots: item, from the middle, from the top, size\n");
    LayoutWrite(f, g_tracker.over[0], "");
    LayoutWrite(f, g_tracker.over[1], "Wide");
    std::fprintf(f, "# One bit for every item and every area that is hidden\nTrackerHidden = %s\nLocationsHidden = %s\n"
                    "LocationsFolded = %s\n",
                 WriteBits(g_tracker.hidden, 0xC0).c_str(), WriteBits(g_tracker.area_hidden, TRACK_AREAS).c_str(),
                 WriteBits(g_tracker.area_folded, TRACK_AREAS).c_str());
}
