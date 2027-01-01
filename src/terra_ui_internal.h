#ifndef TERRA_UI_INTERNAL_H
#define TERRA_UI_INTERNAL_H

/*
 * What the parts of the overlay share. Nothing else includes this, the way in is terra_ui.h.
 * What a function does stands where it is defined.
 *
 *   terra_ui.cpp             the way in: events, pause, drawing, the ImGui backends
 *   terra_ui_settings.cpp    randomizer.ini
 *   terra_ui_parts.cpp       font, colors and what the pages are made of (Check, Pick, Slide ...)
 *   terra_ui_menu.cpp        the table of all pages, tabs and search; the tour for tests
 *   terra_ui_newgame.cpp     Randomizer > New games, Exclude checks
 *   terra_ui_seed.cpp        starts a game with a seed; This game, and the window "Enter seed"
 *   terra_ui_cosmetics.cpp   Enhancements > Cosmetics
 *   terra_ui_pages.cpp       the smaller pages: Settings, Enhancements, trackers, enemizer
 *   terra_ui_controls.cpp    Settings > Controls, Shortcuts
 *   terra_ui_dev.cpp         Dev Tools
 *   terra_ui_bug.cpp         the window of a bug report
 */

#include "terra_ui.h"

#include "desktop/sdl_compat.h" /* first: keybinds.h wants SDL by this way */
#include <SDL3/SDL.h>

#include <cstdint>
#include <string>

#include "imgui.h"

extern "C" {
#include "terra_look.h"
#include "terra_music.h"
#include "terra_rando.h"
}

namespace ui {

const char kIniPath[] = "randomizer.ini";

struct Settings {
    TerraRandoSettings rando = {}; /* for new games */
    bool pause = true;
    int ark_look = TERRA_LOOK_ARMOR; /* the colors of his clothes */
    uint32_t ark_colors[TERRA_PARTS] = {kTerraArkColors[0], kTerraArkColors[1], kTerraArkColors[2]};
    int spear = TERRA_SPEAR_WEAPON;
    uint32_t spear_color = TERRA_SPEAR_COLOR;
    int music = TERRA_MUSIC_ORIGINAL; /* terra_music.h */
    uint32_t music_number = 0; /* another one, another shuffle */
    bool auto_equip = true; /* terra_gear.h */
    bool skip_level_text = true; /* terra_skip.h */
    bool save_and_quit = true; /* terra_pause.h */
    bool area_levels = true; /* terra_sign.h */
    bool quit_to_start = false; /* no title screen then */
    bool less_slowdown = true; /* fast ROM access (terra_speed.h) */
    bool widescreen = false; /* 16:9, terra_wide.h */
    bool discord = true; /* terra_discord.h */
    bool show_map = false; /* map number badge in the corner, also with the menu closed */
    int scale_pct = 0; /* 0 = follow the window height */
};

/* ---- terra_ui.cpp -------------------------------------------------------- */

extern SDL_Window *g_game_window;
extern ImGuiContext *g_ctx;
extern bool g_open;                     /* the menu or one of its windows */
extern bool g_we_paused;                /* the game stands still because of us */

extern bool g_focus_bar;                /* the menu was just opened: the keys start at its tabs */
extern bool g_b_busy;                   /* B of the controller had something to leave last frame */
extern bool g_pad_ready;                /* the controller was let go since the overlay took over */
bool Playing();
bool PadDown();
void SetOpen(bool open);

/* Every ImGui call runs in the overlay's own context, never the launcher's. */
struct ContextScope {
    ImGuiContext *prev;
    ContextScope() : prev(ImGui::GetCurrentContext()) { ImGui::SetCurrentContext(g_ctx); }
    ~ContextScope() { ImGui::SetCurrentContext(prev); }
};

/* ---- terra_ui_settings.cpp ----------------------------------------------- */

extern Settings g_settings;
void SaveSettings();
void LoadSettings();

/* ---- terra_ui_parts.cpp -------------------------------------------------- */

ImVec4 Rgb(int r, int g, int b, float a = 1.0f);
float WantedScale(int pixel_height);
void MakeLook(float scale);

/* Every entry of every page goes through these, so the search can show just
 * those that match: it runs all the pages with g_query set. */
extern std::string g_query;             /* lower case, "" = no search */
extern const char *g_path;              /* the page that is being drawn */
extern bool g_path_shown;
bool Matches(const char *text);
bool Shown(const char *label, const char *tip = nullptr);
void Group(const char *title);
bool BeginColumns(int count);
void NextColumn(bool columns);
void EndColumns(bool columns);
void Tip(const char *text);
bool Check(const char *label, bool *value, const char *tip);
void Above(const char *label, const char *tip);
bool Pick(const char *label, int *value, const char *const *items, int count, const char *tip);
bool Slide(const char *label, int *value, int low, int high, const char *format, const char *tip);
bool Action(const char *label, const char *tip, bool enabled = true);
void Note(const char *format, ...);

/* ---- terra_ui_menu.cpp --------------------------------------------------- */

void OpenPage(const char *path);
void DrawMenu();
void Tour(int w, int h);

/* ---- terra_ui_newgame.cpp ------------------------------------------------ */

void NewGamePage();
void ExcludePage();

/* ---- terra_ui_seed.cpp --------------------------------------------------- */

extern char g_seed_name[TERRA_CODE_SIZE];/* typed in for the next new game, "" = random */
extern bool g_code;                     /* the code of a seed is being entered */
extern bool g_code_submit;              /* Start: once the keys are let go */
bool IsCode(const char *text);
std::string NewNumber(const std::string &typed);
void CodeLine(const char *code);
void AutoAnswer();
void CodePoll();
void DrawCodeWindow();
void ThisGamePage();

/* ---- terra_ui_cosmetics.cpp, terra_ui_pages.cpp -------------------------- */

extern bool g_arrange;                  /* items are put on the picture, in place of the menu */
void CosmeticsPage();
void GameplayPage();
void PerformancePage();
void GeneralPage();
void GraphicsPage();
void SoundPage();
void LocationTrackerPage();
void MapTrackerPage();
void ItemTrackerPage();
void EnemizerPage();

/* ---- terra_ui_controls.cpp ----------------------------------------------- */

enum { WAIT_NONE, WAIT_KEY, WAIT_PAD, WAIT_PADKEY, WAIT_HOTKEY };
extern int g_wait;                      /* what the next press is for */
extern int g_wait_button;               /* 0-11 in the order of kTerraPadButton */
void StopWaiting();
void SetKey(int button, SDL_Scancode code);
void ControlsPage();
void ShortcutsPage();

/* ---- terra_ui_dev.cpp ---------------------------------------------------- */

extern bool g_editor_open;              /* Dev Tools > Save editor */
extern bool g_warp_open;                /* Dev Tools > List of all maps */
void MapPage();
void LogsPage();
void SavePage();
void TestsPage();

/* ---- terra_ui_bug.cpp ---------------------------------------------------- */

extern bool g_bug;                      /* the bug report is being written */
extern bool g_bug_new;                  /* its picture is still to be taken */
void StartBugReport();
void BugPoll();
void DrawBugWindow();

} // namespace ui

#endif
