/* The overlay: the menu around the pages, see terra_ui_internal.h. */

#include "terra_ui_internal.h"
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "imgui_internal.h"
#include "terra_testplan.h"
#include "terra_tracker.h"

extern "C" {
#include "common_rtl.h"
#include "desktop/host_api.h"
#include "terra_maps.h"
#include "terra_seed.h"
}

namespace ui {

const struct Page { const char *tab, *name, *path; void (*draw)(); } kPages[] = {
    {"Settings", "General", "Settings > General", GeneralPage},
    {"Settings", "Graphics", "Settings > Graphics", GraphicsPage},
    {"Settings", "Sound", "Settings > Sound", SoundPage},
    {"Settings", "Controls", "Settings > Controls", ControlsPage},
    {"Settings", "Shortcuts", "Settings > Shortcuts", ShortcutsPage},
    {"Enhancements", "Gameplay", "Enhancements > Gameplay", GameplayPage},
    {"Enhancements", "Cosmetics", "Enhancements > Cosmetics", CosmeticsPage},
    {"Enhancements", "Performance", "Enhancements > Performance", PerformancePage},
    {"Randomizer", "This game", "Randomizer > This game", ThisGamePage},
    {"Randomizer", "New games", "Randomizer > New games", NewGamePage},
    {"Randomizer", "Exclude checks", "Randomizer > Exclude checks", ExcludePage},
    {"Randomizer", "Location tracker", "Randomizer > Location tracker", LocationTrackerPage},
    {"Randomizer", "Map tracker", "Randomizer > Map tracker", MapTrackerPage},
    {"Randomizer", "Item tracker", "Randomizer > Item tracker", ItemTrackerPage},
    {"Randomizer", "Enemizer", "Randomizer > Enemizer", EnemizerPage},
    {"Dev Tools", "Map and warp", "Dev Tools > Map and warp", MapPage},
    {"Dev Tools", "Save and seed", "Dev Tools > Save and seed", SavePage},
    {"Dev Tools", "Logs", "Dev Tools > Logs", LogsPage},
    {"Dev Tools", "Test plan", "Dev Tools > Test plan", TestsPage},
};
const char *const kTabs[] = {"Settings", "Enhancements", "Randomizer", "Dev Tools"};
static int s_tab = 2;
static int s_page[IM_ARRAYSIZE(kTabs)] = {0, 5, 8, 15};     /* the one last seen of each */
static char s_search[48];

void OpenPage(const char *path)
{
    for (int i = 0; i < IM_ARRAYSIZE(kPages); i++)
        for (int t = 0; t < IM_ARRAYSIZE(kTabs); t++)
            if (!std::strcmp(kPages[i].path, path) && !std::strcmp(kPages[i].tab, kTabs[t])) {
                s_tab = t;
                s_page[t] = i;
            }
    s_search[0] = 0;
}

static void Draw(const Page &page)
{
    g_path = page.path;
    g_path_shown = false;
    ImGui::PushID(page.path);
    page.draw();
    ImGui::PopID();
}

/* A button that asks first. */
static bool Ask(const char *label, const char *question)
{
    bool yes = false;
    if (ImGui::Button(label))
        ImGui::OpenPopup(question);
    if (ImGui::BeginPopup(question)) {
        ImGui::TextUnformatted(question);
        ImGui::TextDisabled("What is not saved is lost.");
        yes = ImGui::Button("Yes");
        ImGui::SameLine();
        if (ImGui::Button("No") || yes)
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    return yes;
}

static void DrawTabs()
{
    const ImGuiStyle &style = ImGui::GetStyle();
    const ImVec4 none(0, 0, 0, 0);
    for (int i = 0; i < IM_ARRAYSIZE(kTabs); i++) {
        const bool on = i == s_tab && !s_search[0];
        ImGui::PushStyleColor(ImGuiCol_Button, on ? style.Colors[ImGuiCol_ButtonActive] : none);
        if (i == s_tab && g_focus_bar) { /* keys and controller start here */
            ImGui::SetKeyboardFocusHere();
            g_focus_bar = false;
        }
        if (ImGui::Button(kTabs[i])) {
            s_tab = i;
            s_search[0] = 0;
        }
        ImGui::PopStyleColor();
        ImGui::SameLine();
    }
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9.0f);
    ImGui::InputTextWithHint("##search", "Search ...", s_search, sizeof s_search);

    float w = style.ItemSpacing.x * 2.0f + style.FramePadding.x * 6.0f;
    for (const char *label : {"Quit", "Reset", "Close"})
        w += ImGui::CalcTextSize(label).x;
    ImGui::SameLine();
    ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - w));
    ImGui::PushStyleColor(ImGuiCol_Button, Rgb(0x98, 0x20, 0x20));
    if (Ask("Quit", "Quit the game?"))
        snesrecomp_request_exit();
    ImGui::SameLine();
    if (Ask("Reset", "Back to the title screen?")) {
        SetOpen(false);
        RtlReset(1);
    }
    ImGui::PopStyleColor();
    ImGui::SameLine();
    if (ImGui::Button("Close"))
        SetOpen(false);
    ImGui::SetItemTooltip("^, Insert or Escape");
}

/* The open menu: tabs, search, pages. */
void DrawMenu()
{
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    const float fs = ImGui::GetFontSize();
    const ImVec4 place = TrackerPicture();      /* the trackers stay in sight */
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + place.x, vp->Pos.y + place.y));
    ImGui::SetNextWindowSize(ImVec2(place.z, place.w));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        ImVec2(std::max(place.z * 0.03f, fs * 0.6f), std::max(vp->Size.y * 0.03f, fs * 0.6f)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Rgb(0x0C, 0x0C, 0x10, 0.90f));
    const bool drawn = ImGui::Begin("##menu", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (drawn) {
        /* L and R of the controller turn the tabs. */
        if (g_pad_ready && !g_wait) {
            const int n = IM_ARRAYSIZE(kTabs);
            const int step = ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) -
                             ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false);
            if (step) {
                s_tab = (s_tab + step + n) % n;
                s_search[0] = 0;
                g_focus_bar = true;
            }
        }
        DrawTabs();
        ImGui::Separator();
        TestPlanBar();
        g_query = s_search;
        for (char &c : g_query)
            c = (char)std::tolower((unsigned char)c);
        if (g_query.empty()) {
            const ImGuiStyle &style = ImGui::GetStyle();
            ImGui::BeginChild("##pages", ImVec2(fs * 8.5f, 0.0f), ImGuiChildFlags_NavFlattened);
            ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.5f, 0.5f));
            for (int i = 0; i < IM_ARRAYSIZE(kPages); i++) {
                if (std::strcmp(kPages[i].tab, kTabs[s_tab]) != 0 ||
                    (kPages[i].draw == TestsPage && !TestPlanAny()))
                    continue;
                ImGui::PushStyleColor(ImGuiCol_Button, i == s_page[s_tab] ? style.Colors[ImGuiCol_ButtonActive]
                                                                          : ImVec4(0, 0, 0, 0));
                if (ImGui::Button(kPages[i].name, ImVec2(-FLT_MIN, 0.0f))) {
                    s_page[s_tab] = i;
                    StopWaiting();
                }
                ImGui::PopStyleColor();
            }
            ImGui::PopStyleVar();
            ImGui::EndChild();
            ImGui::SameLine();
            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
            ImGui::SameLine();
        }
        ImGui::BeginChild("##page", ImVec2(0.0f, 0.0f), ImGuiChildFlags_NavFlattened);
        if (g_query.empty())
            Draw(kPages[s_page[s_tab]]);
        else
            for (const Page &page : kPages)
                Draw(page);
        g_query.clear();
        ImGui::EndChild();
        /* B closes, when it has nothing else to leave. */
        if (g_pad_ready && !g_wait && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
            !ImGui::IsAnyItemActive() && ImGui::IsKeyReleased(ImGuiKey_GamepadFaceDown) && !g_b_busy)
            SetOpen(false);
        g_b_busy = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) || ImGui::IsAnyItemActive() || g_wait;
    }
    ImGui::End();
}

/* ── The tour: pictures of every page ──────────────────────────────────── */

static void TourEnter(bool down)
{
    SDL_Event e = {};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.windowID = SDL_GetWindowID(g_game_window);
    e.key.scancode = SDL_SCANCODE_RETURN;
    e.key.key = SDLK_RETURN;
    e.key.down = down;
    SDL_PushEvent(&e);
}

static void TourPicture(const char *folder, const std::string &name, int w, int h)
{
    typedef void(APIENTRY * ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
    const ReadPixels read = (ReadPixels)SDL_GL_GetProcAddress("glReadPixels");
    SDL_Surface *shot = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ABGR8888);
    if (read && shot) {
        read(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, shot->pixels);
        SDL_FlipSurface(shot, SDL_FLIP_VERTICAL);
        SDL_SaveBMP(shot, (std::string(folder) + "/" + name + ".bmp").c_str());
    }
    SDL_DestroySurface(shot);
}

/* Developer switch TERRA_UI_TOUR=<folder>: opens the menu in the first randomizer game
 * (or on map TERRA_UI_TOUR_MAP in any game, 1 is the title), takes a picture of every page, of a
 * search (TERRA_UI_TOUR_SEARCH) and of the game without it, then goes on. TERRA_UI_TOUR_CLICK=x,y
 * clicks there before the last one, x,y,r with the right button, x,y,l,x2,y2 drags from there; TERRA_UI_TOUR_TYPE then types a
 * text and Enter and takes one more, and another after a second click. With TERRA_UI_TOUR_PAGE=n all that happens in the menu, on
 * that page, and with TERRA_UI_TOUR_ARRANGE=1 too where the items are put on the picture.
 * TERRA_UI_TOUR_WAIT=n: only n pictures later, when the game has been heard.
 * The window for the code of a seed gives code.bmp whenever it is open, then Enter. */
void Tour(int w, int h)
{
    static const char *const folder = std::getenv("TERRA_UI_TOUR");
    static int step = -1, frames;
    static const char *const map = std::getenv("TERRA_UI_TOUR_MAP");
    static const char *const click = std::getenv("TERRA_UI_TOUR_CLICK");
    static const char *const type = std::getenv("TERRA_UI_TOUR_TYPE");
    static int code_frames;
    code_frames = g_code ? code_frames + 1 : 0;
    if (folder && code_frames == 20)
        TourPicture(folder, "code", w, h);
    if (folder && (code_frames == 25 || code_frames == 30))
        TourEnter(code_frames == 25);
    if (!folder || step > IM_ARRAYSIZE(kPages) + (type ? 4 : 2))
        return;
    if (step == IM_ARRAYSIZE(kPages) + 3 && (frames == 0 || frames == 5 || frames == 8)) {
        if (frames == 0) {
            SDL_Event e = {};
            e.type = SDL_EVENT_TEXT_INPUT;
            e.text.windowID = SDL_GetWindowID(g_game_window);
            e.text.text = type;
            SDL_PushEvent(&e);
        } else {
            TourEnter(frames == 5);
        }
    }
    /* The last picture: the menu is closed and the mouse clicks there. */
    float x = 0.0f, y = 0.0f, to_x = 0.0f, to_y = 0.0f;
    char button = 'l';
    const bool drag = click && std::sscanf(click, "%f,%f,%c,%f,%f", &x, &y, &button, &to_x, &to_y) == 5;
    const int at = !drag ? frames : frames % 3 ? -1 : frames / 3 == 3 ? 2 : frames / 3 == 2 ? 3 : frames / 3;   /* 3: on the way */
    if ((step == IM_ARRAYSIZE(kPages) + 2 || step == IM_ARRAYSIZE(kPages) + 4) && click && at >= 0 && at < 4 && frames < (drag ? 10 : 3)) {
        SDL_Event e = {};
        e.type = at == 0 || at == 3 ? SDL_EVENT_MOUSE_MOTION : at == 1 ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        if (at >= 2 && drag) {
            x = to_x;
            y = to_y;
        }
        if (at == 0 || at == 3) {
            e.motion.windowID = SDL_GetWindowID(g_game_window);
            e.motion.x = x;
            e.motion.y = y;
        } else {
            e.button.windowID = SDL_GetWindowID(g_game_window);
            e.button.button = button == 'r' ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
            e.button.down = at == 1;
            e.button.x = x;
            e.button.y = y;
        }
        SDL_PushEvent(&e);
    }
    if (step < 0 && (map ? TerraMapsCurrent() != std::atoi(map) : !Playing() || !TerraSeedActive()))
        return;
    static const char *const wait = std::getenv("TERRA_UI_TOUR_WAIT");
    static int waited;
    if (step < 0 && wait && ++waited < std::atoi(wait))
        return;
    if (step >= 0 && ++frames == 20) {
        TourPicture(folder, "page" + std::to_string(step), w, h);
    }
    if (step >= 0 && frames < 21)
        return;
    frames = 0;
    step++;
    static const char *const page = std::getenv("TERRA_UI_TOUR_PAGE");
    const bool again = page && step > IM_ARRAYSIZE(kPages);
    SetOpen(again || step <= IM_ARRAYSIZE(kPages));
    g_arrange = again && std::getenv("TERRA_UI_TOUR_ARRANGE");
    s_search[0] = 0;
    if (again || step < IM_ARRAYSIZE(kPages)) {
        const int at = again ? std::clamp(std::atoi(page), 0, IM_ARRAYSIZE(kPages) - 1) : step;
        for (int t = 0; t < IM_ARRAYSIZE(kTabs); t++)
            if (std::strcmp(kTabs[t], kPages[at].tab) == 0)
                s_tab = t;
        s_page[s_tab] = at;
    } else {
        const char *const search = std::getenv("TERRA_UI_TOUR_SEARCH");
        std::snprintf(s_search, sizeof s_search, "%s", search ? search : "star");
    }
}

} // namespace ui
