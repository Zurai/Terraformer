/* Item tracker, see terra_tracker.h. */

#include "desktop/sdl_compat.h"     /* before SDL.h: the old names */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "terra_tracker.h"

extern "C" {
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "desktop/config.h"
#include "desktop/display_aspect.h"
#include "terra_revive.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"
#include "terra_ui.h"
}

TrackerSettings g_tracker;
const char *const kTrackerGroup[TRACK_GROUPS] = {"Rings and pins", "Consumables", "Weapons", "Armor",
                                                 "Other things"};

namespace {

const int kLines = 240;             /* of a window at scale 1 (host_main.c) */
const int kLeast = 60;              /* a panel is at least this wide */

enum { STARSTONE = 0x4C, TIME_BOMB = 0x48, BOX = 0x7A, BOMBS = 7 };

/* What opens the way through a seed: always shown. */
const int kKeys[] = {BOX, 0x7C, 0x3F, 0x7D, 0x33, 0x35, 0x36, 0x43, 0x3E, 0x4A, 0x7E, 0x49, 0x4B,
                     STARSTONE, TIME_BOMB};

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

ImVec4 s_picture(0, 0, 0, 0), s_panel(0, 0, 0, 0);     /* in pixels of the window */

int Units()
{
    return g_tracker.items ? g_tracker.width : 0;
}

bool IsKeyItem(int item)
{
    return std::find(std::begin(kKeys), std::end(kKeys), item) != std::end(kKeys);
}

std::vector<int> GroupItems(int group)
{
    static const int kRange[TRACK_GROUPS][2] = {{0x01, 0x0F}, {0x10, 0x1A}, {0x80, 0x9F}, {0xA0, 0xBF}, {0x30, 0x7F}};
    std::vector<int> out;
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
        const int icon = kIcon[item];
        if (!icon)
            continue;
        const int palette = std::clamp<int>(*RomPtr(0xF3DFB2u + item), 1, 6);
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
                const int c = (t[0] >> bit & 1) | (t[1] >> bit & 1) << 1 | (t[16] >> bit & 1) << 2 |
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
struct Chip {
    const char *name;
    int item;
    bool lit;
};
std::vector<Chip> s_chips;
int s_stars, s_bombs;               /* found */

/* An item of the randomizer that the pack does not show. */
void AddChip(int item, const char *name, int vanilla = -1)
{
    int state = TerraSeedHas((uint16_t)item) ? 1 : TerraItemCollected((uint16_t)item);
    if (state < 0)
        state = vanilla;
    if (state >= 0)
        s_chips.push_back({name, item, state == 1});
}

void Look(bool playing)
{
    static int found[0xC0];
    const bool seed = playing && TerraSeedActive();
    std::memset(found, 0, sizeof found);
    if (seed)
        TerraRunFoundItems(found, 0xC0);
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

    s_chips.clear();
    if (!TerraSeedActive())
        return;
    AddChip(TERRA_ITEM_PORTAL, "Portal");
    AddChip(TERRA_ITEM_SHIP, "Ship");
    AddChip(TERRA_ITEM_PLANE, "Airplane");
    for (int n = 1; n <= 5; n++)
        AddChip(TERRA_ITEM_CONTINENT | n, TerraContinentName(n), TerraContinentPresent(n));
    for (int n = 1; n <= 5; n++)
        AddChip(TERRA_ITEM_REVIVAL | n, TerraReviveName(n), TerraReviveDone(n));
    if (!playing)
        for (Chip &chip : s_chips)
            chip.lit = false;
}

/* The keys this game needs, then the groups that are on. */
std::vector<std::vector<int>> Shown()
{
    std::vector<std::vector<int>> out(1);
    for (int item : kKeys) {
        if (item == TIME_BOMB && TerraSeedActive() && !TerraSeedBombs() && !s_have[item].lit)
            continue;               /* they lie in the airship */
        if (item == STARSTONE && TerraSeedActive() && !TerraSeedStars() && !s_have[item].lit)
            continue;
        out[0].push_back(item);
    }
    for (int g = 0; g < TRACK_GROUPS; g++) {
        if (!g_tracker.group[g])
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
    else if (have.count > 1)
        std::snprintf(text, sizeof text, "%d", have.count);
    Icon(draw, at, size, item, have.lit);
    if (text[0])
        Number(draw, at, size, text);
    ImGui::Dummy(ImVec2(size, size));
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", TerraItemName(item));
}

void Chips(float width)
{
    const ImGuiStyle &style = ImGui::GetStyle();
    const float gap = style.ItemSpacing.y * 0.6f, pad = style.FramePadding.y;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    float x = 0.0f;
    for (size_t i = 0; i < s_chips.size(); i++) {
        const ImVec2 text = ImGui::CalcTextSize(s_chips[i].name);
        const ImVec2 size(text.x + pad * 2.0f, text.y + pad * 0.8f);
        /* travel, continents and life each begin a line */
        if (i && s_chips[i].item >> 4 == s_chips[i - 1].item >> 4 && x + gap + size.x <= width) {
            ImGui::SameLine(0.0f, gap);
            x += gap;
        } else
            x = 0.0f;
        x += size.x;
        const ImVec2 at = ImGui::GetCursorScreenPos(), to(at.x + size.x, at.y + size.y);
        const bool lit = s_chips[i].lit;
        draw->AddRectFilled(at, to, lit ? IM_COL32(0xF2, 0x8C, 0x28, 230) : IM_COL32(0x22, 0x22, 0x28, 255), style.FrameRounding);
        draw->AddText(ImVec2(at.x + pad, at.y + pad * 0.4f), lit ? IM_COL32(20, 12, 4, 255) : IM_COL32(120, 120, 130, 255),
                      s_chips[i].name);
        ImGui::Dummy(size);
    }
}

} // namespace

/* ---- window -------------------------------------------------------------- */

extern "C" int TerraTrackerBaseWidth(int frame_w)
{
    TerraUiLoadSettings();          /* the window is made before anything else of ours */
    return (frame_w * 5 + 2) / 4 + Units();
}

extern "C" void TerraTrackerViewport(int frame_w, int frame_h, int w, int h, SnesDisplayViewport *viewport)
{
    const SnesDisplayAspect aspect = SnesDisplayAspect_Clamp(g_config.display_aspect);
    float panel = 0.0f;
    if (Units() && w > 0 && h > 0) {
        panel = (float)h * Units() / kLines;
        if (!g_config.ignore_aspect_ratio) {
            SnesDisplayViewport full;       /* the picture as high as the window */
            SnesDisplayAspect_ComputeViewport(frame_w, frame_h, 1 << 16, h, aspect, false, false, &full);
            panel = std::min(panel, std::max((float)(w - full.width), (float)h * kLeast / kLines));
        }
        panel = std::floor(std::min(panel, w * 0.5f));
        SnesDisplayAspect_ComputeViewport(frame_w, frame_h, w - (int)panel, h, aspect,
                                          g_config.ignore_aspect_ratio, false, viewport);
    }
    s_picture = ImVec4((float)viewport->x, (float)viewport->y, (float)viewport->width, (float)viewport->height);
    s_panel = ImVec4(w - panel, 0.0f, panel, (float)h);
}

bool TrackerShown(void)
{
    return g_tracker.items;
}

ImVec4 TrackerPicture(void)
{
    const ImVec2 size = ImGui::GetMainViewport()->Size;
    if (!Units() || s_panel.z <= 0.0f)
        return ImVec4(0.0f, 0.0f, size.x, size.y);
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    return ImVec4(0.0f, 0.0f, s_panel.x / scale.x, size.y);
}

void TrackerFitWindow(SDL_Window *window)
{
    static int had = -1;
    static SDL_Window *of;
    const int units = Units();
    if (of != window) {                 /* made with TerraTrackerBaseWidth */
        of = window;
        had = units;
    }
    if (units == had || (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED))) {
        had = units;
        return;
    }
    int w, h, x, y;
    SDL_Rect screen;
    SDL_GetWindowSize(window, &w, &h);
    w += (units - had) * h / kLines;
    had = units;
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &screen)) {
        w = std::min(w, screen.w);
        if (SDL_GetWindowPosition(window, &x, &y) && x + w > screen.x + screen.w)
            SDL_SetWindowPosition(window, std::max(screen.x, screen.x + screen.w - w), y);
    }
    SDL_SetWindowSize(window, w, h);
}

/* ---- drawing ------------------------------------------------------------- */

void TrackerDraw(bool playing)
{
    static int frame;
    if (!Units() || s_panel.z < 1.0f)
        return;
    MakeTexture();
    if (frame++ % 15 == 0)
        Look(playing);

    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    const ImVec2 pos(s_panel.x / scale.x, 0.0f), size(s_panel.z / scale.x, s_panel.w / scale.y);
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0x0C, 0x0C, 0x10, 255));
    const bool drawn = ImGui::Begin("##items", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav |
        ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    if (drawn) {
        const std::vector<std::vector<int>> groups = Shown();
        const float width = ImGui::GetContentRegionAvail().x, fs = ImGui::GetFontSize();
        Chips(width);
        if (!s_chips.empty())
            ImGui::Dummy(ImVec2(1.0f, fs * 0.2f));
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
                ImGui::SetTooltip("%s%s", TerraItemName(item), g_tracker.hidden[item] ? " (hidden)" : "");
            ImGui::PopID();
        }
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
        ImGui::PopID();
    }
    return changed;
}

/* ---- settings file ------------------------------------------------------- */

static const char *const kGroupKey[TRACK_GROUPS] = {"TrackerRings", "TrackerConsumables", "TrackerWeapons",
                                                    "TrackerArmor", "TrackerOther"};

bool TrackerSettingSet(const char *key, const char *value)
{
    const int n = std::atoi(value);
    if (!std::strcmp(key, "ItemTracker"))
        g_tracker.items = n != 0;
    else if (!std::strcmp(key, "TrackerWidth"))
        g_tracker.width = std::clamp(n, 60, 160);
    else if (!std::strcmp(key, "TrackerFoundOnly"))
        g_tracker.found_only = n != 0;
    else if (!std::strcmp(key, "TrackerHidden")) {
        /* one hex digit for four items */
        for (int i = 0; i < 0xC0 && value[i / 4]; i++) {
            const char c = value[i / 4];
            const int digit = c >= 'A' ? (c & 0xDF) - 'A' + 10 : c - '0';
            g_tracker.hidden[i] = digit >> (i & 3) & 1;
        }
    } else {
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
    std::fprintf(f, "\n[Tracker]\nItemTracker = %d\nTrackerWidth = %d\nTrackerFoundOnly = %d\n", g_tracker.items,
                 g_tracker.width, g_tracker.found_only);
    for (int g = 0; g < TRACK_GROUPS; g++)
        std::fprintf(f, "%s = %d\n", kGroupKey[g], g_tracker.group[g]);
    char hidden[0xC0 / 4 + 1] = "";
    for (int i = 0; i < 0xC0; i += 4) {
        int digit = 0;
        for (int b = 0; b < 4; b++)
            digit |= g_tracker.hidden[i + b] << b;
        hidden[i / 4] = "0123456789ABCDEF"[digit];
    }
    std::fprintf(f, "# One bit for every item that is hidden\nTrackerHidden = %s\n", hidden);
}
