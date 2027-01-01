/* Item and location tracker, see terra_tracker.h. Its parts are listed in terra_tracker_internal.h. */

#include "terra_tracker_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "terra_checklist.h"
#include "terra_window.h"

extern "C" {
#include "desktop/config.h"
#include "desktop/display_aspect.h"
#include "terra_checks.h"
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

namespace tracker {

const int kLeast = 60;              /* a panel is at least this wide */

static ImVec4 s_panel[2];                  /* left and right, in pixels of the window */
ImVec4 g_picture;                   /* the game's picture, the same way */
int g_picture_w = 256;              /* so many of its pixels are in a line */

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

bool BeginPanel(const char *name, const ImVec4 &panel, ImGuiWindowFlags more)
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

} // namespace tracker

using namespace tracker;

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
    g_picture = ImVec4((float)shown.x, (float)shown.y, (float)shown.width, (float)shown.height);
    g_picture_w = frame_w;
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
    if (Over() && !TrackerLayoutNow().own && (g_drag || (x >= g_over.x && x < g_over.x + g_over.z && y >= g_over.y && y < g_over.y + g_over.w)))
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
        if (!g_arranging)
            PaintSpots(g_preview ? ImGui::GetForegroundDrawList() : ImGui::GetBackgroundDrawList());
        g_over = ImVec4();
        g_drag = g_preview = g_arranging = false;
    } else if (Over() && playing) {
        changed |= DrawOver(menu);
    } else {
        g_over = ImVec4();
        g_drag = g_preview = false;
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
