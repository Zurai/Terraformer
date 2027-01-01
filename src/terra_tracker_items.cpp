/* What Ark has, for the item tracker, see terra_tracker_internal.h. */

#include "terra_tracker_internal.h"
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <utility>

extern "C" {
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "desktop/display_aspect.h"
#include "terra_gear.h"
#include "terra_icon.h"
#include "terra_revive.h"
#include "terra_run.h"
#include "terra_state.h"
#include "terra_tower.h"
}

namespace tracker {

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

static GLuint s_texture;                   /* that of the window that is drawn now */
static std::vector<std::pair<SDL_GLContext, GLuint>> s_textures;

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
static Have s_have[0xC0];
static bool s_ours[std::size(kOurs)];      /* this game has it as an item */
static int s_stars, s_bombs, s_rocks;      /* found */
static int s_logs;
static int s_best[2];                      /* weapon and armor */

/* An item of the randomizer that the pack does not show. */
static void LookOurs(int at, bool playing)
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
static bool InGame(int item)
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
static std::vector<std::vector<int>> Shown()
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

static void Tell(int item)
{
    item == MAGIROCK ? ImGui::SetTooltip("Magirocks: %d now, %d found", s_have[item].count, s_rocks)
                     : ImGui::SetTooltip("%s", NameOf(item));
}

static void Cell(int item, float size)
{
    Paint(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), size, item);
    ImGui::Dummy(ImVec2(size, size));
    if (ImGui::IsItemHovered())
        Tell(item);
}

/* ---- a grid of items ----------------------------------------------------- */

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
static float FitIcon(const Grid &grid, ImVec2 room)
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
void PaintGrid(ImDrawList *draw, const Grid &grid, ImVec2 at, float icon, bool tell)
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
static void FillWith(int columns)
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

void DrawItems(const ImVec4 &panel, bool beside)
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

} // namespace tracker

using namespace tracker;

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
