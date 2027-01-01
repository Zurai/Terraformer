/*
 * Terranigma — in-game overlay, Dear ImGui, styled after Ship of Harkinian. Its parts are listed
 * in terra_ui_internal.h.
 *
 * A menu over the running game: tabs at the top, the pages of a tab at the left,
 * and a search over all of them (kPages; what is on a page goes through Shown,
 * Check, Pick, Slide and Action). Mouse, keyboard and controller work. The key
 * left of 1 (^ on German, ` on US layouts), Insert or a button of the controller
 * shows and hides it, Escape and B hide it.
 * Labels are English on purpose: the overlay is seen on stream.
 *
 * Drawing: the framework's OpenGL presenter has no overlay hook, so the link
 * wraps SDL_GL_SwapWindow (src/terra_gl_swap.c) and TerraUiRenderGl draws the
 * ImGui frame into the finished back buffer right before the swap. The overlay
 * owns its own ImGui context (the launcher has its own), the SDL3 platform
 * backend and the OpenGL3 renderer backend that recomp-ui already compiles
 * into this executable. With OutputMethod = SDL there is no GL swap and the
 * menu says so instead of opening.
 *
 * Pause: while the menu is open the game is paused through poll_pause, unless
 * "Pause game while menu is open" is off. The host keeps presenting the paused
 * frame (~60 Hz), so the overlay stays live.
 *
 * Input: while the menu is open, mouse events belong to the overlay. Keys
 * belong to it too while the game is paused; with the pause off they reach the
 * game unless ImGui is using the keyboard. While the game is paused, the
 * controller works too (ImGui reads it itself), with A and B as on the SNES,
 * and so do the keys that the player has bound to the SNES buttons.
 *
 * New game: the save screen waits (src/terra_newgame.h) until the player has
 * chosen a normal game or a randomized one; only then the seed is made
 * (src/terra_rando.cpp) with the settings from the Randomizer menu. The
 * question shows the same settings and takes a seed name.
 *
 * Settings (randomizer.ini in the working directory): those of the randomizer
 * for new games, the enhancements, the pause policy and the UI scale. The debug switches are per
 * session on purpose (they start log files).
 *
 * Hit test: the host turns the window's outer 20 px into a resize border,
 * which would swallow every click near the edge; see HitTest below.
 *
 * Developer switches: TERRA_UI_TOUR (see Tour in terra_ui_menu.cpp); TERRA_UI_OPEN=1 opens the menu with the first frame,
 * TERRA_UI_OPEN=map once a game map (not 0 or 1, the intro) is loaded for a second,
 * e.g. after loading a save state (testing, automation); TERRA_UI_METRICS=1 adds ImGui's Metrics/Debugger
 * window (window list, popups, input and debug log). TERRA_NEW_GAME=normal or
 * =<seed name> answers the question at a new game at once.
 */

#include "terra_ui_internal.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"
#include "imgui_internal.h"
#include "terra_bug.h"
#include "terra_checklist.h"
#include "terra_editor.h"
#include "terra_keys.h"
#include "terra_maptracker.h"
#include "terra_testplan.h"
#include "terra_tracker.h"
#include "terra_window.h"

extern "C" {
#include "common_rtl.h"
#include "keybinds.h"
#include "snes_osd.h"
#include "terra_discord.h"
#include "terra_gear.h"
#include "terra_maps.h"
#include "terra_newgame.h"
#include "terra_pad.h"
#include "terra_pause.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_sign.h"
#include "terra_skip.h"
#include "terra_sound.h"
#include "terra_speed.h"
#include "terra_state.h"
#include "terra_wide.h"
#include "terra_world.h"
}

namespace ui {

SDL_Window *g_game_window;
ImGuiContext *g_ctx;
static SDL_GLContext s_gl;            /* context the renderer backend was made in */
static bool s_platform_ready;
static bool s_renderer_ready;
bool g_open;
bool g_we_paused;
bool g_focus_bar, g_b_busy, g_pad_ready;
static bool s_open_on_first_frame;    /* TERRA_UI_OPEN=1: open as soon as a frame is drawn */
static bool s_open_on_map;           /* TERRA_UI_OPEN=map: open once a real map is loaded */
static bool s_hit_test_installed;
static unsigned long s_gl_frames;     /* swaps of the game window seen so far */
static float s_font_scale;            /* scale the font atlas was built for, 0 = none */

/* ── Backends ──────────────────────────────────────────────────────────── */

static void EnsureContext()
{
    if (g_ctx)
        return;
    ImGuiContext *prev = ImGui::GetCurrentContext();
    g_ctx = ImGui::CreateContext();
    ImGui::SetCurrentContext(g_ctx);
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr; /* nothing to remember: the bar has a fixed place */
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigNavSwapGamepadButtons = true; /* A is the right button, as on the SNES */
    ImGui::SetCurrentContext(prev);
}

/* The renderer backend's objects live in one GL context. When the host makes
 * a new one (renderer toggle), the old objects went away with the old
 * context: drop the backend's bookkeeping without deleting anything, because
 * those names could belong to the host in the new context. Leaks one small
 * struct per toggle. */
static void AbandonRenderer()
{
    ImGuiIO &io = ImGui::GetIO();
    io.BackendRendererUserData = nullptr;
    io.BackendRendererName = nullptr;
    io.BackendFlags &= ~ImGuiBackendFlags_RendererHasVtxOffset;
    s_renderer_ready = false;
    s_font_scale = 0.0f;
}

static bool EnsureBackends(SDL_Window *window)
{
    SDL_GLContext gl = SDL_GL_GetCurrentContext();
    if (!gl)
        return false;
    if (s_renderer_ready && gl != s_gl)
        AbandonRenderer();
    if (!s_platform_ready) {
        if (!ImGui_ImplSDL3_InitForOpenGL(window, gl))
            return false;
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
        s_platform_ready = true;
    }
    if (!s_renderer_ready) {
        if (!ImGui_ImplOpenGL3_Init("#version 150"))
            return false;
        s_renderer_ready = true;
        s_gl = gl;
    }
    return true;
}

/* Rebuilt only on change. */
static void EnsureScale(float scale)
{
    if (s_font_scale > 0.0f && std::fabs(scale - s_font_scale) < 0.01f)
        return;
    MakeLook(scale);
    if (s_renderer_ready)
        ImGui_ImplOpenGL3_DestroyFontsTexture(); /* NewFrame uploads the new atlas */
    s_font_scale = scale;
}

bool Playing()
{
    const int map = TerraMapsCurrent();
    return map > 1 && map != 4 && !(map >= 34 && map <= 37);    /* the opening shows four of its own */
}

/* ── Window hit test ───────────────────────────────────────────────────── */

/* The host makes the outer 20 px of the client area a resize border (and the
 * whole window draggable with Ctrl) through SDL_SetWindowHitTest. Windows
 * then handles clicks there itself and SDL never reports them, which swallows
 * every click there. This replaces the host's callback with the same
 * rules while the menu is closed; while it is open, the whole window is the
 * overlay's. The window's own frame still resizes it. Must stay in step with
 * HitTestCallback in snesrecomp/runner/src/desktop/host_main.c. */
static SDL_HitTestResult SDLCALL HitTest(SDL_Window *win, const SDL_Point *pt, void *)
{
    const int kBorder = TrackerShown() ? 6 : 20;    /* the lists begin there */
    if (g_open)
        return SDL_HITTEST_NORMAL;
    if (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN)
        return SDL_HITTEST_NORMAL;
    if (SDL_GetModState() & SDL_KMOD_CTRL)
        return SDL_HITTEST_DRAGGABLE;
    int w = 0, h = 0;
    SDL_GetWindowSize(win, &w, &h);
    const bool left = pt->x < kBorder, right = pt->x >= w - kBorder;
    if (pt->y < kBorder)
        return left ? SDL_HITTEST_RESIZE_TOPLEFT : right ? SDL_HITTEST_RESIZE_TOPRIGHT
                                                         : SDL_HITTEST_RESIZE_TOP;
    if (pt->y >= h - kBorder)
        return left ? SDL_HITTEST_RESIZE_BOTTOMLEFT : right ? SDL_HITTEST_RESIZE_BOTTOMRIGHT
                                                            : SDL_HITTEST_RESIZE_BOTTOM;
    if (left)
        return SDL_HITTEST_RESIZE_LEFT;
    if (right)
        return SDL_HITTEST_RESIZE_RIGHT;
    return SDL_HITTEST_NORMAL;
}

/* Map number (and name) in the top-left corner; below the bar while it is
 * open. Never takes input. */
static void DrawMapBadge()
{
    const int map = TerraMapsCurrent();
    if (map < 0)
        return;
    const ImVec4 picture = TrackerPicture();
    const float pad = ImGui::GetStyle().WindowPadding.x;
    ImGui::SetNextWindowPos(ImVec2(picture.x + pad, picture.y + pad));
    ImGui::SetNextWindowBgAlpha(0.70f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("##map_badge", nullptr, flags)) {
        ImGui::Text("Map %d", map);
        const char *name = TerraMapsName(map);
        if (name[0]) {
            ImGui::SameLine();
            ImGui::TextColored(Rgb(0xF2, 0x8C, 0x28), "%s", name);
        }
    }
    ImGui::End();
}

/* ── Open / close ──────────────────────────────────────────────────────── */

void SetOpen(bool open)
{
    if (open == g_open)
        return;
    if (open && s_gl_frames == 0) {
        snes_osd_push("The menu needs OutputMethod = OpenGL in config.ini", 4000);
        return;
    }
    g_open = g_focus_bar = open;
    if (!open) {
        g_bug = g_code = g_code_submit = g_arrange = false;
        TerraSoundPreviewStop();
    }
    StopWaiting();
    if (g_ctx) {
        ContextScope scope;
        ImGuiIO &io = ImGui::GetIO();
        io.ClearInputKeys();
        io.ClearInputMouse();
        if (!open)
            ImGui::ClosePopupsExceptModals();
    }
}

static bool IsKey(const SDL_Event &e)
{
    return e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP;
}

/* The keys of the first player's SNES buttons steer the overlay as well. */
static void FromSnesKeys(SDL_Event *e)
{
    static const struct { const char *button; SDL_Scancode code; SDL_Keycode key; } kAs[] = {
        {"up", SDL_SCANCODE_UP, SDLK_UP},          {"down", SDL_SCANCODE_DOWN, SDLK_DOWN},
        {"left", SDL_SCANCODE_LEFT, SDLK_LEFT},    {"right", SDL_SCANCODE_RIGHT, SDLK_RIGHT},
        {"a", SDL_SCANCODE_RETURN, SDLK_RETURN},   {"start", SDL_SCANCODE_RETURN, SDLK_RETURN},
        {"b", SDL_SCANCODE_ESCAPE, SDLK_ESCAPE},
    };
    for (int i = 0; i < keybinds_button_count(); i++) {
        if (e->key.scancode == SDL_SCANCODE_UNKNOWN || keybinds_get_button(1, i) != e->key.scancode)
            continue;
        for (const auto &k : kAs) {
            if (std::strcmp(k.button, keybinds_button_name(i)) == 0) {
                e->key.scancode = k.code;
                e->key.key = k.key;
                return;
            }
        }
    }
}

/* Any button down on the controller that plays. */
bool PadDown()
{
    int count = 0;
    bool down = false;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count; i++)
        if (SDL_Gamepad *pad = SDL_GetGamepadFromID(ids[i]))
            for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
                down |= SDL_GetGamepadButton(pad, (SDL_GamepadButton)b);
    SDL_free(ids);
    return down;
}

static bool IsMouse(const SDL_Event &e)
{
    switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_WHEEL:
        return true;
    default:
        return false;
    }
}

static bool WantsText()
{
    ContextScope scope;
    return g_open && ImGui::GetIO().WantTextInput;
}

} // namespace ui

using namespace ui;

/* ── Host hooks ────────────────────────────────────────────────────────── */

extern "C" void TerraUiAttachWindow(SDL_Window *window)
{
    if (window == g_game_window)
        return;
    if (g_ctx && s_platform_ready) {
        ContextScope scope;
        ImGui_ImplSDL3_Shutdown();
        s_platform_ready = false;
    }
    g_game_window = window;
    s_gl_frames = 0;
    s_hit_test_installed = false; /* the host sets its own right after this hook */
}

/* The menu is closed: clicks and the wheel over the locations are theirs. */
static int ForTracker(const SDL_Event &e)
{
    if (!g_ctx || !s_platform_ready || !TrackerShown() || !IsMouse(e))
        return 0;
    ContextScope scope;
    const bool ours = e.type == SDL_EVENT_MOUSE_MOTION  ? TrackerWantsMouse(e.motion.x, e.motion.y)
                    : e.type == SDL_EVENT_MOUSE_WHEEL ? TrackerWantsMouse(e.wheel.mouse_x, e.wheel.mouse_y)
                                                      : TrackerWantsMouse(e.button.x, e.button.y);
    if (ours || e.type == SDL_EVENT_MOUSE_BUTTON_UP || e.type == SDL_EVENT_MOUSE_MOTION)
        ImGui_ImplSDL3_ProcessEvent(&e);
    return ours && e.type != SDL_EVENT_MOUSE_MOTION;
}

/* The order counts: first whoever waits for a key (a name, a hotkey), then the keys that open
 * something, then the open menu. */
extern "C" int TerraUiHandleEvent(const SDL_Event *event)
{
    SDL_Event e = *event;

    if (TerraKeyIsInjected(&e))
        return 0; /* the save state button of the controller, for the host */
    if (TerraWindowEvent(&e, g_game_window))
        return 1;

    /* A check gets another name: everything goes there, the menu may be closed. */
    if (ChecklistRenaming()) {
        const bool ours = IsMouse(e) || IsKey(e) || e.type == SDL_EVENT_TEXT_INPUT;
        if (ours && g_ctx && s_platform_ready && !(e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)) {
            ContextScope scope;
            ImGui_ImplSDL3_ProcessEvent(&e);
        }
        return ours;
    }

    /* The next key is the new hotkey. */
    if (g_open && g_wait == WAIT_HOTKEY && e.type == SDL_EVENT_KEY_DOWN) {
        if (e.key.repeat || e.key.scancode == SDL_SCANCODE_GRAVE)
            return 1;
        if (e.key.key != SDLK_ESCAPE) {
            if (!TerraKeySet(g_wait_button, &e))
                return 1; /* a modifier: the key comes next */
            SaveSettings();
        }
        StopWaiting();
        return 1;
    }

    /* While a bug is written down, every key belongs to the text. */
    if (!g_bug) {
        /* The bug report's key: it never reaches the game. */
        if (TerraKeyIs(TERRA_KEY_BUG, &e) && !(g_ctx && WantsText())) {
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat)
                StartBugReport();
            return 1;
        }
        /* ^ or the menu's key toggles. */
        if (IsKey(e) && (e.key.scancode == SDL_SCANCODE_GRAVE || TerraKeyIs(TERRA_KEY_MENU, &e))) {
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat)
                SetOpen(!g_open);
            return 1;
        }
    }
    if (!g_open) {
        /* Else the Enter that closed a window would count as held in the next one. */
        if (e.type == SDL_EVENT_KEY_UP && g_ctx && s_platform_ready) {
            ContextScope scope;
            ImGui_ImplSDL3_ProcessEvent(&e);
        }
        return ForTracker(e);
    }

    bool popup_open = false;
    bool wants_keyboard = false;
    if (g_ctx) {
        ContextScope scope;
        popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
        wants_keyboard = ImGui::GetIO().WantCaptureKeyboard;
        if (IsKey(e) && g_settings.pause && !g_wait && !g_bug && !ImGui::GetIO().WantTextInput)
            FromSnesKeys(&e);
    }

    /* The next key is the new one for a button. */
    if (g_wait && e.type == SDL_EVENT_KEY_DOWN) {
        if (g_wait == WAIT_KEY && e.key.scancode != SDL_SCANCODE_ESCAPE)
            SetKey(g_wait_button, e.key.scancode);
        StopWaiting();
        return 1;
    }

    /* Escape closes the menu; with a list dropped down it closes that first. */
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE && !popup_open) {
        if (!e.key.repeat)
            SetOpen(false);
        return 1;
    }

    /* ImGui repeats held keys itself; a repeat would look like a new press if
     * the key was already down when the overlay opened. */
    if (g_ctx && s_platform_ready && !(e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)) {
        ContextScope scope;
        ImGui_ImplSDL3_ProcessEvent(&e);
    }

    if (IsMouse(e))
        return 1; /* the host's double-click and Ctrl+wheel stay out of the menu */
    if (IsKey(e) || e.type == SDL_EVENT_TEXT_INPUT)
        return g_settings.pause || wants_keyboard || g_bug || g_code;
    return 0; /* window, device and quit events are the host's */
}

extern "C" int TerraUiPollPause(int paused)
{
    AutoAnswer();
    TerraPadPoll();
    BugPoll();
    CodePoll();
    if (TestPlanPoll())
        SetOpen(false);
    const bool menu = TerraPadKeyPressed(TERRA_PADKEY_MENU), states = TerraPadKeyPressed(TERRA_PADKEY_STATES),
               bug = TerraPadKeyPressed(TERRA_PADKEY_BUG);
    const bool renaming = ChecklistRenaming();
    if (menu && !g_bug && !renaming)
        SetOpen(!g_open);
    if (bug && !g_bug && !renaming)
        StartBugReport();
    if (states && !g_open && !renaming && g_game_window)
        TerraKeyOpenStates(SDL_GetWindowID(g_game_window));
    const bool want = (g_open && (g_settings.pause || g_bug || g_code)) || renaming;
    if (want && !paused) {
        g_we_paused = true;
        return 1;
    }
    if (!want && paused && g_we_paused) {
        g_we_paused = false;
        return 1;
    }
    if (!paused)
        g_we_paused = false;
    return 0;
}

extern "C" void TerraUiLoadSettings(void)
{
    static bool loaded;
    if (!loaded) {
        LoadSettings();
        TerraWideSetEnabled(g_settings.widescreen);
    }
    loaded = true;
}

extern "C" void TerraUiMachineReady(void)
{
    TerraMapsLoad();
    TerraPlaceNamesLoad("check_names.txt");
    static bool rando_ready;
    if (!rando_ready) { /* before anything below patches the ROM */
        std::vector<uint8_t> rom(0x400000);
        for (uint32_t bank = 0; bank < 0x40; bank++)
            std::memcpy(&rom[bank << 16], RomPtr(0xC00000u | bank << 16), 0x10000);
        rando_ready = TerraRandoInit(rom.data(), rom.size(), TerraMapsName);
        TerraUiLoadSettings();      /* if the window has not had them read already */
        if (rando_ready)
            TerraRandoCheckStart(&g_settings.rando);
    }
    TerraSeedLoad();
    TerraStateLoad();
    TerraWorldInit();
    TerraNewGameApplySeed();
    TerraSignSetLevels(g_settings.area_levels);
    /* Dev switch TERRA_DEV_LOGS=1: map and flag logs on from the start, for
     * runs without the overlay (the COP tracer has TERRA_COP_TRACE). */
    const char *logs = std::getenv("TERRA_DEV_LOGS");
    if (logs && logs[0] == '1') {
        TerraMapsLogSetEnabled(true);
        TerraFlagLogSetEnabled(true);
    }
    TerraPadStart();
    TerraLookSet(g_settings.ark_look, g_settings.ark_colors);
    TerraLookSpearSet(g_settings.spear, g_settings.spear_color);
    TerraMusicSet(g_settings.music, g_settings.music_number);
    TerraGearSetAutoEquip(g_settings.auto_equip);
    TerraSkipSetLevelText(g_settings.skip_level_text);
    TerraPauseSetEnabled(g_settings.save_and_quit);
    TerraPauseSetStay(g_settings.quit_to_start);
    TerraSpeedSetEnabled(g_settings.less_slowdown);
    TerraDiscordSetEnabled(g_settings.discord);
    EnsureContext();
    const char *open = std::getenv("TERRA_UI_OPEN");
    s_open_on_first_frame = open && open[0] == '1';
    s_open_on_map = open && std::strcmp(open, "map") == 0;
    char msg[160];
    if (TerraSeedActive())
        std::snprintf(msg, sizeof msg, "Every game uses %s - ^ for menu", TerraSeedPath());
    else
        std::snprintf(msg, sizeof msg, "Terraformer - ^ for menu");
    snes_osd_push(msg, 5000);
}

extern "C" void TerraUiShutdown(void)
{
    /* GL objects go with the host's context; settings are saved on change. */
    g_open = false;
    TerraRunFlush();
    TerraDiscordStop();
    MapTrackerClose();
    TrackerWindowsClose();
}

extern "C" void TerraUiLook(float scale)
{
    MakeLook(scale);
}

extern "C" void TerraUiRenderGl(SDL_Window *window)
{
    if (!window || window != g_game_window)
        return;
    ++s_gl_frames;
    TrackerLook(Playing());
    const bool map_changed = MapTrackerFrame(window, Playing());
    if (TrackerWindows(window, Playing()) || map_changed)
        SaveSettings();

    if (!s_hit_test_installed) {
        SDL_SetWindowHitTest(window, HitTest, nullptr);
        s_hit_test_installed = true;
    }
    if (s_open_on_map) {
        static int last_map = -1, stable;
        const int map = TerraMapsCurrent();
        stable = map == last_map ? stable + 1 : 0;
        last_map = map;
        if (map > 1 && stable >= 60) {  /* map 1 is the intro and title screen */
            s_open_on_map = false;
            SetOpen(true);
        }
    }
    if (s_open_on_first_frame) {
        s_open_on_first_frame = false;
        SetOpen(true);
    }
    if (!g_open)
        g_pad_ready = false;
    static const bool tour = std::getenv("TERRA_UI_TOUR") != nullptr;
    TrackerFitWindow(window);
    if (TrackerKeepWindow(window))
        SaveSettings();
    if (!g_open && !g_settings.show_map && !tour && !TrackerShown() && !ChecklistRenaming())
        return;
    EnsureContext();
    ContextScope scope;
    if (!EnsureBackends(window)) {
        g_open = false;
        snes_osd_push("Menu: could not start the ImGui renderer", 4000);
        return;
    }
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    if (w <= 0 || h <= 0)
        return;
    EnsureScale(WantedScale(h));

    /* The controller counts while the game does not read it, and only after
     * the button that brought the player here was let go. */
    ImGuiIO &io = ImGui::GetIO();
    g_pad_ready = g_open && (g_settings.pause || g_code) && !g_wait && (g_pad_ready || !PadDown());
    /* The host keeps the device events to itself. */
    static unsigned changes;
    if (changes != TerraPadChanges()) {
        changes = TerraPadChanges();
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
    }
    if (g_pad_ready)
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    else
        io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (g_bug) {
        if (g_bug_new) { /* nothing of the overlay is in the back buffer yet */
            const ImVec4 place = TrackerPicture();
            const float scale = io.DisplaySize.x > 0 ? (float)w / io.DisplaySize.x : 1.0f;
            TerraBugPicture((int)(place.x * scale), (int)(place.y * scale), (int)(place.z * scale),
                            (int)(place.w * scale), w, h);
        }
        DrawBugWindow();
    } else if (g_open && g_code) {
        DrawCodeWindow();
    } else if (g_open && g_arrange && Playing()) {
        if (TrackerArrange(&g_arrange))
            SaveSettings();
    } else if (g_open) {
        DrawMenu();
        if (g_editor_open)
            TerraEditorDraw(&g_editor_open);
        if (g_warp_open) {
            const int map = TerraWarpWindowDraw(&g_warp_open);
            if (map >= 0) {
                char msg[96];
                const char *name = TerraMapsName(map);
                std::snprintf(msg, sizeof msg, "Warp to map %d %s", map, name);
                snes_osd_push(msg, 2500);
                SetOpen(false);
            }
        }
    }
    if (TrackerDraw(Playing(), g_open || ChecklistRenaming()))
        SaveSettings();
    if (ChecklistRenaming()) {
        const ImVec4 place = TrackerPicture();
        ChecklistRenameDraw(place.x + place.z * 0.5f, place.y + place.w * 0.5f, place.z);
    }
    if (g_settings.show_map)
        DrawMapBadge();
    static const bool metrics = std::getenv("TERRA_UI_METRICS") != nullptr;
    if (metrics)
        ImGui::ShowMetricsWindow();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    Tour(w, h);
}
