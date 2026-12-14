/*
 * Terranigma — in-game overlay, Dear ImGui, styled after Ship of Harkinian.
 *
 * A menu bar over the running game: Randomizer, Enhancements, Settings and
 * Debug, used with the mouse (keyboard navigation works too). The key left of
 * 1 (^ on German, ` on US layouts) or Insert shows and hides it, Escape hides it.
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
 * game unless ImGui is using the keyboard. Controller buttons are consumed by
 * the host before handle_event, so the controller does not drive the menu yet.
 *
 * Settings (randomizer.ini in the working directory, beside seed.txt): the
 * randomizer switches, the pause policy and the UI scale. The debug switches
 * are per session on purpose (they start log files).
 *
 * Hit test: the host turns the window's outer 20 px into a resize border,
 * which would swallow every click on the menu bar; see HitTest below.
 *
 * Developer switches: TERRA_UI_OPEN=1 opens the menu with the first frame,
 * TERRA_UI_OPEN=map once a game map (not 0 or 1, the intro) is loaded for a second,
 * e.g. after loading a save state (testing, automation); TERRA_UI_METRICS=1 adds ImGui's Metrics/Debugger
 * window (window list, popups, input and debug log).
 */

#include "terra_ui.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"
#include "imgui_internal.h" /* ClosePopupsExceptModals: a closed bar drops its menus */
#include "terra_editor.h"

extern "C" {
#include "snes_osd.h"
#include "terra_chest.h"
#include "terra_cop_trace.h"
#include "terra_gift.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"
#include "terra_world.h"
}

namespace {

const char kIniPath[] = "randomizer.ini";
const char kFontPath[] = "assets/fonts/LatoLatin-Regular.ttf";
const float kBaseFontPx = 18.0f;

struct Settings {
    bool chests = true;
    bool gifts = true;
    bool pause = true;
    bool show_map = false; /* map number badge in the corner, also with the menu closed */
    int scale_pct = 0; /* 0 = follow the window height */
};

Settings s_settings;
SDL_Window *s_window;
ImGuiContext *s_ctx;
SDL_GLContext s_gl;            /* context the renderer backend was made in */
bool s_platform_ready;
bool s_renderer_ready;
bool s_open;
bool s_we_paused;
bool s_open_on_first_frame;    /* TERRA_UI_OPEN=1: open as soon as a frame is drawn */
bool s_open_on_map;           /* TERRA_UI_OPEN=map: open once a real map is loaded */
bool s_hit_test_installed;
bool s_editor_open;           /* Debug > Save Editor */
bool s_warp_open;             /* Debug > Warp window */
unsigned long s_gl_frames;     /* swaps of the game window seen so far */
float s_font_scale;            /* scale the font atlas was built for, 0 = none */

/* Every ImGui call runs in the overlay's own context, never the launcher's. */
struct ContextScope {
    ImGuiContext *prev;
    ContextScope() : prev(ImGui::GetCurrentContext()) { ImGui::SetCurrentContext(s_ctx); }
    ~ContextScope() { ImGui::SetCurrentContext(prev); }
};

/* ── Settings file ─────────────────────────────────────────────────────── */

void SaveSettings()
{
    FILE *f = std::fopen(kIniPath, "w");
    if (!f)
        return;
    std::fprintf(f,
        "# Terranigma Randomizer overlay settings, written by the game.\n"
        "[Randomizer]\n"
        "ShuffleChests = %d\n"
        "ShuffleGifts = %d\n"
        "\n"
        "[Menu]\n"
        "PauseWhileOpen = %d\n"
        "ShowMapNumber = %d\n"
        "# UI scale in percent, 0 = follow the window size\n"
        "Scale = %d\n",
        s_settings.chests ? 1 : 0, s_settings.gifts ? 1 : 0,
        s_settings.pause ? 1 : 0, s_settings.show_map ? 1 : 0, s_settings.scale_pct);
    std::fclose(f);
}

void LoadSettings()
{
    s_settings.chests = TerraChestEnabled();
    s_settings.gifts = TerraGiftEnabled();
    FILE *f = std::fopen(kIniPath, "r");
    if (f) {
        char line[256];
        while (std::fgets(line, sizeof line, f)) {
            char key[64];
            int value;
            if (std::sscanf(line, " %63[A-Za-z] = %d", key, &value) != 2)
                continue;
            if (!std::strcmp(key, "ShuffleChests"))       s_settings.chests = value != 0;
            else if (!std::strcmp(key, "ShuffleGifts"))   s_settings.gifts = value != 0;
            else if (!std::strcmp(key, "PauseWhileOpen")) s_settings.pause = value != 0;
            else if (!std::strcmp(key, "ShowMapNumber"))  s_settings.show_map = value != 0;
            else if (!std::strcmp(key, "Scale"))          s_settings.scale_pct = std::clamp(value, 0, 400);
        }
        std::fclose(f);
    }
    TerraChestSetEnabled(s_settings.chests);
    TerraGiftSetEnabled(s_settings.gifts);
}

/* ── Look ──────────────────────────────────────────────────────────────── */

ImVec4 Rgb(int r, int g, int b, float a = 1.0f)
{
    return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

/* Dark like SoH, with the channel's orange as the accent. */
void BuildStyle(ImGuiStyle &style)
{
    ImGui::StyleColorsDark(&style);
    style.WindowRounding = 4.0f;
    style.PopupRounding = 4.0f;
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;
    style.WindowBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(10.0f, 6.0f);
    style.WindowPadding = ImVec2(10.0f, 8.0f);

    const ImVec4 orange = Rgb(0xF2, 0x8C, 0x28);
    ImVec4 *c = style.Colors;
    c[ImGuiCol_MenuBarBg]        = Rgb(0x16, 0x16, 0x1A, 0.94f);
    c[ImGuiCol_PopupBg]          = Rgb(0x1C, 0x1C, 0x22, 0.97f);
    c[ImGuiCol_WindowBg]         = Rgb(0x1C, 0x1C, 0x22, 0.95f);
    c[ImGuiCol_Border]           = Rgb(0x3A, 0x3A, 0x44);
    c[ImGuiCol_Header]           = Rgb(0xF2, 0x8C, 0x28, 0.35f);
    c[ImGuiCol_HeaderHovered]    = Rgb(0xF2, 0x8C, 0x28, 0.55f);
    c[ImGuiCol_HeaderActive]     = Rgb(0xF2, 0x8C, 0x28, 0.75f);
    c[ImGuiCol_CheckMark]        = orange;
    c[ImGuiCol_SliderGrab]       = orange;
    c[ImGuiCol_SliderGrabActive] = Rgb(0xFF, 0xA8, 0x50);
    c[ImGuiCol_Button]           = Rgb(0xF2, 0x8C, 0x28, 0.40f);
    c[ImGuiCol_ButtonHovered]    = Rgb(0xF2, 0x8C, 0x28, 0.65f);
    c[ImGuiCol_ButtonActive]     = Rgb(0xF2, 0x8C, 0x28, 0.85f);
    c[ImGuiCol_FrameBgHovered]   = Rgb(0xF2, 0x8C, 0x28, 0.25f);
    c[ImGuiCol_FrameBgActive]    = Rgb(0xF2, 0x8C, 0x28, 0.40f);
    c[ImGuiCol_NavCursor]        = orange;
    c[ImGuiCol_Separator]        = Rgb(0x3A, 0x3A, 0x44);
}

float WantedScale(int pixel_height)
{
    if (s_settings.scale_pct > 0)
        return s_settings.scale_pct / 100.0f;
    /* Readable on a 1080p stream: 1.0 at 720 lines, in quarter steps. */
    float scale = std::clamp(pixel_height / 720.0f, 1.0f, 3.0f);
    return std::round(scale * 4.0f) / 4.0f;
}

/* Builds the font atlas and the style for a scale; rebuilt only on change. */
void EnsureScale(float scale)
{
    if (s_font_scale > 0.0f && std::fabs(scale - s_font_scale) < 0.01f)
        return;
    ImGuiIO &io = ImGui::GetIO();
    io.Fonts->Clear();
    ImFont *font = nullptr;
    const char *base = SDL_GetBasePath();
    std::string path = std::string(base ? base : "") + kFontPath;
    if (FILE *f = std::fopen(path.c_str(), "rb")) {
        std::fclose(f);
        font = io.Fonts->AddFontFromFileTTF(path.c_str(), std::round(kBaseFontPx * scale));
    }
    if (!font) {
        ImFontConfig cfg;
        cfg.SizePixels = std::round(13.0f * scale);
        io.Fonts->AddFontDefault(&cfg);
    }
    if (s_renderer_ready)
        ImGui_ImplOpenGL3_DestroyFontsTexture(); /* NewFrame uploads the new atlas */
    ImGuiStyle style;
    BuildStyle(style);
    style.ScaleAllSizes(scale);
    ImGui::GetStyle() = style;
    s_font_scale = scale;
}

/* ── Backends ──────────────────────────────────────────────────────────── */

void EnsureContext()
{
    if (s_ctx)
        return;
    ImGuiContext *prev = ImGui::GetCurrentContext();
    s_ctx = ImGui::CreateContext();
    ImGui::SetCurrentContext(s_ctx);
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr; /* nothing to remember: the bar has a fixed place */
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::SetCurrentContext(prev);
}

/* The renderer backend's objects live in one GL context. When the host makes
 * a new one (renderer toggle), the old objects went away with the old
 * context: drop the backend's bookkeeping without deleting anything, because
 * those names could belong to the host in the new context. Leaks one small
 * struct per toggle. */
void AbandonRenderer()
{
    ImGuiIO &io = ImGui::GetIO();
    io.BackendRendererUserData = nullptr;
    io.BackendRendererName = nullptr;
    io.BackendFlags &= ~ImGuiBackendFlags_RendererHasVtxOffset;
    s_renderer_ready = false;
    s_font_scale = 0.0f;
}

bool EnsureBackends(SDL_Window *window)
{
    SDL_GLContext gl = SDL_GL_GetCurrentContext();
    if (!gl)
        return false;
    if (s_renderer_ready && gl != s_gl)
        AbandonRenderer();
    if (!s_platform_ready) {
        if (!ImGui_ImplSDL3_InitForOpenGL(window, gl))
            return false;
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

/* ── Menu ──────────────────────────────────────────────────────────────── */

/* A switch in a menu: the menu stays open so several can be set in a row. */
bool Toggle(const char *label, bool *value, const char *tooltip)
{
    ImGui::PushItemFlag(ImGuiItemFlags_AutoClosePopups, false);
    bool changed = ImGui::MenuItem(label, nullptr, value);
    ImGui::PopItemFlag();
    if (tooltip)
        ImGui::SetItemTooltip("%s", tooltip);
    return changed;
}

void SeedReloaded()
{
    TerraTowerInit();
    char msg[96];
    if (TerraSeedFileExists())
        std::snprintf(msg, sizeof msg, "Seed loaded: %d chests, %d gifts, %d towers",
                      TerraSeedChestCount(), TerraSeedGiftCount(), TerraSeedTowerCount());
    else
        std::snprintf(msg, sizeof msg, "No seed: %s not found", TerraSeedPath());
    snes_osd_push(msg, 3000);
}

void RandomizerMenu()
{
    if (!ImGui::BeginMenu("Randomizer"))
        return;
    if (!TerraSeedFileExists()) {
        ImGui::TextDisabled("No seed loaded (%s not found)", TerraSeedPath());
    } else {
        const char *name = TerraSeedName();
        ImGui::Text("Seed: %s", name[0] ? name : TerraSeedPath());
        ImGui::TextDisabled("%d chests, %d gifts in the seed",
                            TerraSeedChestCount(), TerraSeedGiftCount());
    }
    ImGui::Separator();
    if (Toggle("Shuffle chests", &s_settings.chests,
               "Chests give the item from the seed. Off: vanilla items.")) {
        TerraChestSetEnabled(s_settings.chests);
        SaveSettings();
    }
    if (Toggle("Shuffle NPC gifts", &s_settings.gifts,
               "Script gifts give the item from the seed. Off: vanilla items.")) {
        TerraGiftSetEnabled(s_settings.gifts);
        SaveSettings();
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Reload seed file")) {
        TerraSeedReload();
        SeedReloaded();
    }
    ImGui::SetItemTooltip("Read %s again, e.g. after generating a new seed.", TerraSeedPath());
    ImGui::EndMenu();
}

void EnhancementsMenu()
{
    if (!ImGui::BeginMenu("Enhancements"))
        return;
    ImGui::MenuItem("Coming soon", nullptr, false, false);
    ImGui::EndMenu();
}

void SettingsMenu()
{
    if (!ImGui::BeginMenu("Settings"))
        return;
    if (Toggle("Pause game while menu is open", &s_settings.pause,
               "Off: the game keeps running behind the menu bar."))
        SaveSettings();
    if (ImGui::BeginMenu("UI scale")) {
        static const int kScales[] = { 0, 100, 125, 150, 200, 250 };
        for (int pct : kScales) {
            char label[32];
            if (pct == 0)
                std::snprintf(label, sizeof label, "Auto (%d%%)",
                              (int)std::lround(s_font_scale * 100.0f));
            else
                std::snprintf(label, sizeof label, "%d%%", pct);
            if (ImGui::MenuItem(label, nullptr, s_settings.scale_pct == pct)) {
                s_settings.scale_pct = pct;
                SaveSettings();
            }
        }
        ImGui::EndMenu();
    }
    ImGui::Separator();
    ImGui::TextDisabled("Saved to %s", kIniPath);
    ImGui::EndMenu();
}

/* The current map and a field to name it (maps.txt). The engine has no place
 * names, so the map -> place list is built by playing and typing them in. */
void MapSection()
{
    ImGui::SeparatorText("Map");
    const int map = TerraMapsCurrent();
    if (map < 0) {
        ImGui::TextDisabled("No map loaded yet");
        return;
    }
    const char *name = TerraMapsName(map);
    ImGui::Text("Current map: %d", map);
    if (name[0]) {
        ImGui::SameLine();
        ImGui::TextColored(Rgb(0xF2, 0x8C, 0x28), "%s", name);
    }
    const int prev = TerraMapsPrevious();
    const char *prev_name = TerraMapsName(prev);
    ImGui::TextDisabled("Came from %d%s%s", prev, prev_name[0] ? "  " : "", prev_name);

    /* The field follows the map: it refills when the player has moved on. */
    static char buf[64];
    static int buf_map = -1;
    if (buf_map != map) {
        std::snprintf(buf, sizeof buf, "%s", name);
        buf_map = map;
    }
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
    const bool enter = ImGui::InputTextWithHint("##map_name", "Name, e.g. Crysta - Elder's house",
                                                buf, sizeof buf,
                                                ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Save") || enter) {
        TerraMapsSetName(map, buf);
        char msg[96];
        std::snprintf(msg, sizeof msg, "Map %d: %s", map, buf[0] ? buf : "name cleared");
        snes_osd_push(msg, 2500);
    }
    ImGui::TextDisabled("%d maps named, %d visited this session",
                        TerraMapsNamedCount(), TerraMapsVisitedCount());
    if (Toggle("Show map number", &s_settings.show_map,
               "Small badge with the map number in the corner, also with the menu closed."))
        SaveSettings();
}

void SetOpen(bool open);

/*
 * Debug warp: jump to any map without playing there. Map 5 and map 2 are
 * entered like the script commands COP 17 / COP 18 do (terra_maps.h); the
 * presets are argument sets those commands use in the ROM ($D8:9BA2 and
 * $C1:8F1F). Closing the menu lets the game run, which applies the warp.
 */
void WarpSection()
{
    ImGui::SeparatorText("Warp");
    static int map = 5, x = 3088, y = 1600, entry = 1;
    const float w = ImGui::GetFontSize() * 4.0f;
    ImGui::SetNextItemWidth(w);
    ImGui::InputInt("Map", &map, 0);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(w);
    ImGui::InputInt("Entry", &entry, 0);
    ImGui::SetItemTooltip("Only used for map 5 ($048C) and map 2 ($048E).");
    ImGui::SetNextItemWidth(w);
    ImGui::InputInt("X", &x, 0);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(w);
    ImGui::InputInt("Y", &y, 0);
    const char *name = TerraMapsName(map);
    if (name[0])
        ImGui::TextColored(Rgb(0xF2, 0x8C, 0x28), "%s", name);

    if (ImGui::Button("Map 5 preset")) {
        map = 5; entry = 1; x = 3088; y = 1600;
    }
    ImGui::SetItemTooltip("Arguments of a COP 17 call at $D8:9BA2.");
    ImGui::SameLine();
    if (ImGui::Button("Map 2 preset")) {
        map = 2; entry = 0; x = 2048; y = 544;
    }
    ImGui::SetItemTooltip("Arguments of a COP 18 call at $C1:8F1F.");
    ImGui::SameLine();
    if (ImGui::Button("Here")) {
        map = TerraMapsCurrent();
        TerraMapsEntryPoint(&x, &y);
    }
    ImGui::SetItemTooltip("Current map and the point where it was entered.");

    if (ImGui::Button("Warp") && map > 0) {
        TerraMapsWarp(map, x, y, entry);
        char msg[96];
        std::snprintf(msg, sizeof msg, "Warp to map %d (%d, %d)", map, x, y);
        snes_osd_push(msg, 2000);
        SetOpen(false);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("closes the menu");
}

void DebugMenu()
{
    if (!ImGui::BeginMenu("Debug"))
        return;
    bool log = TerraItemLog() != nullptr;
    if (Toggle("Item log", &log, "Append every chest and gift to chest_log.txt."))
        TerraItemLogSetEnabled(log);
    bool trace = TerraCopTraceEnabled();
    if (Toggle("COP script tracer", &trace, "Log each new script command to cop_trace.log."))
        TerraCopTraceSetEnabled(trace);
    bool map_log = TerraMapsLogEnabled();
    if (Toggle("Map log", &map_log, "Append every map change to map_log.txt."))
        TerraMapsLogSetEnabled(map_log);
    ImGui::TextDisabled("Debug switches reset on restart");

    ImGui::Separator();
    ImGui::MenuItem("Save Editor", nullptr, &s_editor_open);
    ImGui::SetItemTooltip("Items, gems and story flags, with a log of flag changes.");
    ImGui::MenuItem("Warp window", nullptr, &s_warp_open);
    ImGui::SetItemTooltip("Every map with an entry point, by area. Go jumps there.");

    MapSection();
    WarpSection();
    ImGui::EndMenu();
}

void DrawMenuBar()
{
    if (!ImGui::BeginMainMenuBar())
        return;
    ImGui::TextColored(Rgb(0xF2, 0x8C, 0x28), "Terranigma Randomizer");
    ImGui::Separator();
    RandomizerMenu();
    EnhancementsMenu();
    SettingsMenu();
    DebugMenu();

    const char *hint = s_settings.pause ? "Paused  |  ^, Ins or Esc closes" : "^, Ins or Esc closes";
    const float hint_w = ImGui::CalcTextSize(hint).x;
    const float x = ImGui::GetWindowContentRegionMax().x - hint_w;
    if (x > ImGui::GetCursorPosX()) { /* only when it fits beside the menus */
        ImGui::SetCursorPosX(x);
        ImGui::TextDisabled("%s", hint);
    }
    ImGui::EndMainMenuBar();
}

/* ── Window hit test ───────────────────────────────────────────────────── */

/* The host makes the outer 20 px of the client area a resize border (and the
 * whole window draggable with Ctrl) through SDL_SetWindowHitTest. Windows
 * then handles clicks there itself and SDL never reports them, which swallows
 * every click in the menu bar. This replaces the host's callback with the same
 * rules while the menu is closed; while it is open, the whole window is the
 * overlay's. The window's own frame still resizes it. Must stay in step with
 * HitTestCallback in snesrecomp/runner/src/desktop/host_main.c. */
SDL_HitTestResult SDLCALL HitTest(SDL_Window *win, const SDL_Point *pt, void *)
{
    const int kBorder = 20;
    if (s_open)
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
void DrawMapBadge()
{
    const int map = TerraMapsCurrent();
    if (map < 0)
        return;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    const float pad = ImGui::GetStyle().WindowPadding.x;
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + pad, vp->WorkPos.y + pad));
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
    if (open == s_open)
        return;
    if (open && s_gl_frames == 0) {
        snes_osd_push("The menu needs OutputMethod = OpenGL in config.ini", 4000);
        return;
    }
    s_open = open;
    if (s_ctx) {
        ContextScope scope;
        ImGuiIO &io = ImGui::GetIO();
        io.ClearInputKeys();
        io.ClearInputMouse();
        if (!open)
            ImGui::ClosePopupsExceptModals();
    }
}

bool IsKey(const SDL_Event &e)
{
    return e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP;
}

bool IsMouse(const SDL_Event &e)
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

} // namespace

/* ── Host hooks ────────────────────────────────────────────────────────── */

extern "C" void TerraUiAttachWindow(SDL_Window *window)
{
    if (window == s_window)
        return;
    if (s_ctx && s_platform_ready) {
        ContextScope scope;
        ImGui_ImplSDL3_Shutdown();
        s_platform_ready = false;
    }
    s_window = window;
    s_gl_frames = 0;
    s_hit_test_installed = false; /* the host sets its own right after this hook */
}

extern "C" int TerraUiHandleEvent(const SDL_Event *event)
{
    const SDL_Event &e = *event;

    /* ^ or Insert toggles; the key never reaches the game. */
    if (IsKey(e) && (e.key.scancode == SDL_SCANCODE_GRAVE || e.key.scancode == SDL_SCANCODE_INSERT)) {
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat)
            SetOpen(!s_open);
        return 1;
    }
    if (!s_open)
        return 0;

    bool popup_open = false;
    bool wants_keyboard = false;
    if (s_ctx) {
        ContextScope scope;
        popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
        wants_keyboard = ImGui::GetIO().WantCaptureKeyboard;
    }

    /* Escape closes the bar; with a menu dropped down it closes that first. */
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE && !popup_open) {
        if (!e.key.repeat)
            SetOpen(false);
        return 1;
    }

    if (s_ctx && s_platform_ready) {
        ContextScope scope;
        ImGui_ImplSDL3_ProcessEvent(&e);
    }

    if (IsMouse(e))
        return 1; /* the host's double-click and Ctrl+wheel stay out of the menu */
    if (IsKey(e) || e.type == SDL_EVENT_TEXT_INPUT)
        return s_settings.pause || wants_keyboard;
    return 0; /* window, device and quit events are the host's */
}

extern "C" int TerraUiPollPause(int paused)
{
    const bool want = s_open && s_settings.pause;
    if (want && !paused) {
        s_we_paused = true;
        return 1;
    }
    if (!want && paused && s_we_paused) {
        s_we_paused = false;
        return 1;
    }
    if (!paused)
        s_we_paused = false;
    return 0;
}

extern "C" void TerraUiMachineReady(void)
{
    TerraSeedLoad();
    TerraMapsLoad();
    TerraStateLoad();
    TerraWorldInit();
    TerraTowerInit();
    /* Dev switch TERRA_DEV_LOGS=1: map and flag logs on from the start, for
     * runs without the overlay (the COP tracer has TERRA_COP_TRACE). */
    const char *logs = std::getenv("TERRA_DEV_LOGS");
    if (logs && logs[0] == '1') {
        TerraMapsLogSetEnabled(true);
        TerraFlagLogSetEnabled(true);
    }
    LoadSettings();
    EnsureContext();
    const char *open = std::getenv("TERRA_UI_OPEN");
    s_open_on_first_frame = open && open[0] == '1';
    s_open_on_map = open && std::strcmp(open, "map") == 0;
    char msg[96];
    if (TerraSeedFileExists())
        std::snprintf(msg, sizeof msg, "Randomizer: %d chests, %d gifts, %d towers - ^ for menu",
                      TerraSeedChestCount(), TerraSeedGiftCount(), TerraSeedTowerCount());
    else
        std::snprintf(msg, sizeof msg, "No seed loaded - ^ for menu");
    snes_osd_push(msg, 5000);
}

extern "C" void TerraUiShutdown(void)
{
    /* GL objects go with the host's context; settings are saved on change. */
    s_open = false;
}

extern "C" void TerraUiRenderGl(SDL_Window *window)
{
    if (!window || window != s_window)
        return;
    ++s_gl_frames;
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
    if (!s_open && !s_settings.show_map)
        return;
    EnsureContext();
    ContextScope scope;
    if (!EnsureBackends(window)) {
        s_open = false;
        snes_osd_push("Menu: could not start the ImGui renderer", 4000);
        return;
    }
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    if (w <= 0 || h <= 0)
        return;
    EnsureScale(WantedScale(h));

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (s_open) {
        DrawMenuBar();
        if (s_editor_open)
            TerraEditorDraw(&s_editor_open);
        if (s_warp_open) {
            const int map = TerraWarpWindowDraw(&s_warp_open);
            if (map >= 0) {
                char msg[96];
                const char *name = TerraMapsName(map);
                std::snprintf(msg, sizeof msg, "Warp to map %d %s", map, name);
                snes_osd_push(msg, 2500);
                SetOpen(false);
            }
        }
    }
    if (s_settings.show_map)
        DrawMapBadge();
    static const bool metrics = std::getenv("TERRA_UI_METRICS") != nullptr;
    if (metrics)
        ImGui::ShowMetricsWindow();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
