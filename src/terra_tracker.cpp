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

namespace {

const int kLines = 240;             /* of a window at scale 1 (host_main.c) */
const int kLeast = 60;              /* a panel is at least this wide */

enum { STARSTONE = 0x4C, TIME_BOMB = 0x48, BOX = 0x7A, ROCSPEAR = 0x83, ELLECAPE = 0xBF, BOMBS = 7 };

/* What opens the way through a seed: always shown. */
const int kKeys[] = {BOX, 0x7C, 0x3F, ROCSPEAR, 0x7D, 0x33, 0x35, 0x36, 0x43, 0x3E, 0x37, 0x38, 0x39, 0x3A,
                     0x4A, 0x7E, 0x49, 0x4B, 0x32, ELLECAPE,
                     STARSTONE, TIME_BOMB};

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

/* Width of a side in lines, 0: nothing there. */
int Units(int side)
{
    if ((side == 0) != g_tracker.swap)
        return g_tracker.checks ? g_tracker.checks_width : 0;
    return g_tracker.items ? g_tracker.width : 0;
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

GLuint s_texture;
SDL_GLContext s_texture_in;

/* Every item in its colors, below them the same in gray; four times as large,
 * so that the edges stay sharp at any size. */
void MakeTexture()
{
    SDL_GLContext now = SDL_GL_GetCurrentContext();
    if (s_texture && s_texture_in == now)
        return;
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
    s_texture_in = now;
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
    if (seed && TerraItemCollected(TERRA_ITEM_BOX) == 1)
        s_have[BOX].lit = true;
    s_stars = std::max(found[STARSTONE], s_have[STARSTONE].count);
    s_bombs = std::max(found[TIME_BOMB], s_have[TIME_BOMB].count);
    if (seed && TerraItemCollected(TERRA_ITEM_BOMBS) == 1)
        s_bombs = BOMBS;
    s_have[TIME_BOMB].lit = s_bombs > 0;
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

/* The keys this game needs, then the groups that are on. */
std::vector<std::vector<int>> Shown()
{
    std::vector<std::vector<int>> out;
    for (int i : kOrder) {
        if (!s_ours[i] || !g_tracker.group[TRACK_OURS] || g_tracker.hidden[OURS_FIRST + i])
            continue;
        if (out.empty() || kOurs[out.back().back() - OURS_FIRST].row != kOurs[i].row)
            out.emplace_back();
        out.back().push_back(OURS_FIRST + i);
    }
    out.emplace_back();
    std::vector<int> &keys = out.back();
    for (int item : kKeys) {
        if (item == TIME_BOMB && TerraSeedActive() && !TerraSeedBombs() && !s_have[item].lit)
            continue;               /* they lie in the airship */
        if (item == STARSTONE && TerraSeedActive() && !TerraSeedStars() && !s_have[item].lit)
            continue;
        keys.push_back(item);
    }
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

void Cell(int item, float size)
{
    const Have &have = s_have[item];
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    char text[16] = "";
    if (item == STARSTONE && TerraSeedActive())
        std::snprintf(text, sizeof text, "%d/%d", s_stars, TerraSeedStars());
    else if (item == TIME_BOMB && TerraSeedActive())
        std::snprintf(text, sizeof text, "%d/%d", s_bombs, BOMBS);
    else if (item == MAGIROCK)      /* now and in all */
        std::snprintf(text, sizeof text, "%d|%d", have.count, s_rocks);
    else if (have.count > 1)
        std::snprintf(text, sizeof text, "%d", have.count);
    Icon(draw, at, size, item, have.lit);
    if (text[0])
        Number(draw, at, size, text);
    ImGui::Dummy(ImVec2(size, size));
    if (ImGui::IsItemHovered())
        item == MAGIROCK ? ImGui::SetTooltip("Magirocks: %d now, %d found", have.count, s_rocks)
                         : ImGui::SetTooltip("%s", NameOf(item));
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
    s_panel[0] = ImVec4(0.0f, 0.0f, left, (float)h);
    s_panel[1] = ImVec4(w - right, 0.0f, right, (float)h);
}

bool TrackerShown(void)
{
    return Units() > 0;
}

bool TrackerWantsMouse(float x, float y)
{
    const ImVec4 &p = Panel(true);
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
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
        if (TerraCheckAt(i)->done)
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
    case TERRA_CHECK_OPEN: return true;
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
                      : c.state == TERRA_CHECK_UNSURE ? IM_COL32(235, 200, 90, 255) : IM_COL32(130, 90, 90, 255);
    const char *mark = c.state == TERRA_CHECK_QUEST ? "!" : c.state == TERRA_CHECK_UNSURE ? "?" : nullptr;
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
    char text[96];
    std::snprintf(text, sizeof text, open || folded ? "%s (%d)" : "%s", name, open);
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

/* One area with what is shown of it. here: Ark is in it, then it always is. */
static bool DrawArea(const std::string &area, int count, bool here)
{
    const size_t n = (size_t)(std::find(Areas().begin(), Areas().end(), area) - Areas().begin());
    const bool known = n < Areas().size() && n < TRACK_AREAS;
    std::vector<int> rows;
    int reach = 0;
    for (int i = 0; i < count; i++)
        if (area == TerraCheckAt(i)->area && ShownHere(*TerraCheckAt(i))) {
            rows.push_back(i);
            reach += TerraCheckAt(i)->state == TERRA_CHECK_OPEN && !TerraCheckAt(i)->skipped && !TerraCheckAt(i)->done;
        }
    if (!here && (rows.empty() || !known || g_tracker.area_hidden[n]))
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

static bool DrawChecks(bool playing)
{
    bool changed = false;
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, std::floor(ImGui::GetFontSize() * 0.5f));
    if (BeginPanel("##checks", Panel(true), 0)) {
        const int count = playing ? TerraChecksCount() : 0;
        int done = 0, open = 0;
        for (int i = 0; i < count; i++) {
            const TerraCheck *c = TerraCheckAt(i);
            done += c->done;
            open += !c->done && !c->skipped && c->state == TERRA_CHECK_OPEN;
        }
        if (!count)
            ImGui::TextDisabled("%s", playing ? "This game has no seed" : "Locations");
        else {
            ImGui::Text("%d in reach", open);
            char text[32];
            std::snprintf(text, sizeof text, "%d/%d", done, count);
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

bool TrackerDraw(bool playing)
{
    static int frame;
    bool changed = false;
    if (!Units())
        return false;
    if (frame++ % 15 == 0) {
        Look(playing);
        if (g_tracker.checks && playing) {
            TerraChecksUpdate();
            FindLast(TerraChecksCount());
        }
    }
    if (g_tracker.checks && Panel(true).z >= 1.0f)
        changed = DrawChecks(playing);
    if (!g_tracker.items || Panel(false).z < 1.0f)
        return changed;
    MakeTexture();
    if (BeginPanel("##items", Panel(false), ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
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
    ImGui::End();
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
};

static const char *const kGroupKey[TRACK_GROUPS] = {"TrackerRings", "TrackerConsumables", "TrackerWeapons",
                                                    "TrackerArmor", "TrackerOther", "TrackerOurs"};

bool TrackerSettingSet(const char *key, const char *value)
{
    const int n = std::atoi(value);
    for (const auto &s : kSwitch)
        if (!std::strcmp(key, s.key)) {
            *s.on = n != 0;
            return true;
        }
    if (!std::strcmp(key, "TrackerWidth"))
        g_tracker.width = std::clamp(n, 60, 160);
    else if (!std::strcmp(key, "LocationsWidth"))
        g_tracker.checks_width = std::clamp(n, 70, 200);
    else if (!std::strcmp(key, "MapWindow")) {
        int r[4];
        if (std::sscanf(value, "%d,%d,%d,%d", &r[0], &r[1], &r[2], &r[3]) == 4)
            std::copy(r, r + 4, g_tracker.map_window);
    } else if (!std::strcmp(key, "GameWindow")) {
        int r[4];
        if (std::sscanf(value, "%d,%d,%d,%d", &r[0], &r[1], &r[2], &r[3]) == 4)
            std::copy(r, r + 4, g_tracker.game_window);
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
    const int *map = g_tracker.map_window;
    if (map[2] > 0)
        std::fprintf(f, "MapWindow = %d,%d,%d,%d\n", map[0], map[1], map[2], map[3]);
    const int *game = g_tracker.game_window;
    if (game[2] > 0)
        std::fprintf(f, "GameWindow = %d,%d,%d,%d\n", game[0], game[1], game[2], game[3]);
    std::fprintf(f, "# One bit for every item and every area that is hidden\nTrackerHidden = %s\nLocationsHidden = %s\n"
                    "LocationsFolded = %s\n",
                 WriteBits(g_tracker.hidden, 0xC0).c_str(), WriteBits(g_tracker.area_hidden, TRACK_AREAS).c_str(),
                 WriteBits(g_tracker.area_folded, TRACK_AREAS).c_str());
}
