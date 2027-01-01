/*
 * Terranigma — in-game overlay, Dear ImGui, styled after Ship of Harkinian.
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
 * Developer switches: TERRA_UI_TOUR (see Tour); TERRA_UI_OPEN=1 opens the menu with the first frame,
 * TERRA_UI_OPEN=map once a game map (not 0 or 1, the intro) is loaded for a second,
 * e.g. after loading a save state (testing, automation); TERRA_UI_METRICS=1 adds ImGui's Metrics/Debugger
 * window (window list, popups, input and debug log). TERRA_NEW_GAME=normal or
 * =<seed name> answers the question at a new game at once.
 */

#include "terra_ui.h"

#include "desktop/sdl_compat.h" /* first: keybinds.h wants SDL by this way */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"
#include "imgui_internal.h" /* ClosePopupsExceptModals, SetNavID */
#include "terra_bug.h"
#include "terra_editor.h"
#include "terra_keys.h"

extern "C" {
#include "common_rtl.h"
#include "desktop/host_api.h"
#include "keybinds.h"
#include "snes_osd.h"
#include "terra_cop_trace.h"
#include "terra_discord.h"
#include "terra_look.h"
#include "terra_music.h"
#include "terra_skip.h"
#include "terra_sound.h"
#include "terra_speed.h"
#include "terra_wide.h"
#include "terra_maps.h"
#include "terra_newgame.h"
#include "terra_pause.h"
#include "terra_sign.h"
#include "terra_pad.h"
#include "terra_rando.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_run.h"
#include "terra_shop.h"
#include "terra_story.h"
#include "terra_revive.h"
#include "terra_enemy.h"
#include "terra_file.h"
#include "terra_gear.h"
#include "terra_msg.h"
#include "terra_quest.h"
#include "terra_star.h"
#include "terra_bridge.h"
#include "terra_pack.h"
#include "terra_flower.h"
#include "terra_grave.h"
#include "terra_king.h"
#include "terra_tower.h"
#include "terra_town.h"
#include "terra_world.h"
}
#include "terra_checklist.h"
#include "terra_maptracker.h"
#include "terra_testplan.h"
#include "terra_tracker.h"
#include "terra_window.h"

namespace {

const char kIniPath[] = "randomizer.ini";
const char kFontPath[] = "assets/fonts/LatoLatin-Regular.ttf";
const float kBaseFontPx = 18.0f;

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

Settings s_settings;
SDL_Window *s_window;
ImGuiContext *s_ctx;
SDL_GLContext s_gl;            /* context the renderer backend was made in */
bool s_platform_ready;
bool s_renderer_ready;
bool s_open;
bool s_we_paused;
bool s_focus_bar;             /* the menu was just opened: the keys start at its tabs */
bool s_open_on_first_frame;    /* TERRA_UI_OPEN=1: open as soon as a frame is drawn */
bool s_open_on_map;           /* TERRA_UI_OPEN=map: open once a real map is loaded */
bool s_hit_test_installed;
bool s_editor_open;           /* Dev Tools > Save editor */
bool s_warp_open;             /* Dev Tools > List of all maps */
bool s_arrange;               /* items are put on the picture, in place of the menu */
bool s_b_busy;                /* B of the controller had something to leave last frame */
bool s_pad_ready;             /* the controller was let go since the overlay took over */
char s_seed_name[TERRA_CODE_SIZE];         /* typed in for the next new game, "" = random */
bool s_bug;                   /* the bug report is being written */
bool s_bug_new;               /* its picture is still to be taken */
bool s_bug_submit;            /* OK: write it */
char s_bug_text[2000];
bool s_code;                  /* the code of a seed is being entered */
bool s_code_new;              /* the window has just opened */
bool s_code_submit;           /* Start: once the keys are let go */
char s_code_text[TERRA_CODE_SIZE];
char s_made[TERRA_CODE_SIZE]; /* what "Generate seed" gave */
char s_made_error[160];
unsigned long s_gl_frames;     /* swaps of the game window seen so far */
float s_font_scale;            /* scale the font atlas was built for, 0 = none */

/* Every ImGui call runs in the overlay's own context, never the launcher's. */
struct ContextScope {
    ImGuiContext *prev;
    ContextScope() : prev(ImGui::GetCurrentContext()) { ImGui::SetCurrentContext(s_ctx); }
    ~ContextScope() { ImGui::SetCurrentContext(prev); }
};

const char *const kMessageKeys[TERRA_MSG_MODES] = {"none", "items", "all"};
const char *const kLookKeys[TERRA_LOOKS] = {"original", "armor", "custom"};
const char *const kSpearKeys[TERRA_SPEARS] = {"weapon", "custom"};
const char *const kMusicKeys[TERRA_MUSIC_MODES] = {"original", "shuffled", "random"};

/* ── Settings file ─────────────────────────────────────────────────────── */

const char *PadKeyOrDash(int which)
{
    return TerraPadKey(which)[0] ? TerraPadKey(which) : "-";
}

/* randomizer.ini, all of it. Every setting has to be here and in LoadSettings. */
void SaveSettings()
{
    FILE *f = TerraFileBegin(kIniPath, "w");
    if (!f)
        return;
    std::fprintf(f, "# Terraformer overlay settings, written by the game.\n"
                    "# Settings of new randomizer games\n"
                    "[Randomizer]\n");
    for (int i = 0; i < TerraRandoSettingCount(); i++) {
        static char value[TERRA_RANDO_VALUE];
        TerraRandoSettingGet(&s_settings.rando, i, value, sizeof value);
        std::fprintf(f, "%s = %s\n", TerraRandoSettingName(i), value);
    }
    std::fprintf(f,
        "\n"
        "[Enhancements]\n"
        "# original, armor or custom: the three colors below\n"
        "ArkColors = %s\n"
        "ArkTrousers = %06X\n"
        "ArkShoulders = %06X\n"
        "ArkHair = %06X\n"
        "# weapon (each has its own color) or custom: the color below for all of them\n"
        "Spear = %s\n"
        "SpearColor = %06X\n"
        "# original, shuffled (by the seed and the number) or random\n"
        "Music = %s\n"
        "MusicNumber = %u\n"
        "AutoEquip = %d\n"
        "SkipLevelText = %d\n"
        "SaveAndQuit = %d\n"
        "QuitToStart = %d\n"
        "# The levels of the enemies below the name of an area Ark enters\n"
        "AreaLevels = %d\n"
        "LessSlowdown = %d\n"
        "# The picture shows more of a room at the sides, 16:9\n"
        "Widescreen = %d\n"
        "# Experimental: other enemies, drawn from the number of the seed\n"
        "RandomEnemies = %d\n"
        "\n"
        "[Menu]\n"
        "PauseWhileOpen = %d\n"
        "# Discord shows the area, the Starstones and the time of the run\n"
        "Discord = %d\n"
        "ShowMapNumber = %d\n"
        "# Of the randomizer at the top edge: none, items (only what no text box names), all\n"
        "Messages = %s\n"
        "# UI scale in percent, 0 = follow the window size\n"
        "Scale = %d\n"
        "# Buttons of the controller: this menu, save state menu, bug report; - = none\n"
        "PadButton = %s\n"
        "PadStates = %s\n"
        "PadBug = %s\n",
        kLookKeys[s_settings.ark_look], (unsigned)s_settings.ark_colors[TERRA_PART_TROUSERS],
        (unsigned)s_settings.ark_colors[TERRA_PART_SHOULDERS], (unsigned)s_settings.ark_colors[TERRA_PART_HAIR],
        kSpearKeys[s_settings.spear], (unsigned)s_settings.spear_color,
        kMusicKeys[s_settings.music], (unsigned)s_settings.music_number,
        s_settings.auto_equip ? 1 : 0, s_settings.skip_level_text ? 1 : 0,
        s_settings.save_and_quit ? 1 : 0, s_settings.quit_to_start ? 1 : 0, s_settings.area_levels ? 1 : 0,
        s_settings.less_slowdown ? 1 : 0, s_settings.widescreen ? 1 : 0, g_terra_enemies ? 1 : 0, s_settings.pause ? 1 : 0,
        s_settings.discord ? 1 : 0,
        s_settings.show_map ? 1 : 0, kMessageKeys[g_terra_messages], s_settings.scale_pct,
        PadKeyOrDash(TERRA_PADKEY_MENU), PadKeyOrDash(TERRA_PADKEY_STATES), PadKeyOrDash(TERRA_PADKEY_BUG));
    TerraKeySettingsWrite(f);
    TrackerSettingsWrite(f);
    static bool failed;
    const bool was = failed;
    failed = !TerraFileCommit(f, kIniPath);
    if (failed && !was)             /* once, not with every click */
        snes_osd_push("randomizer.ini cannot be written, the settings are not saved", 6000);
}

uint32_t ColorOf(const char *text)
{
    return (uint32_t)std::strtoul(text, nullptr, 16) & 0xFFFFFFu;
}

/* Reads what SaveSettings wrote. Keys it does not know are left out and gone with the next
 * SaveSettings. Called before the ROM is there, see TerraRandoSettingSet. */
void LoadSettings()
{
    TerraRandoDefaults(&s_settings.rando);
    FILE *f = std::fopen(kIniPath, "r");
    if (!f)
        return;
    static char line[TERRA_RANDO_VALUE + 64], text[TERRA_RANDO_VALUE];
    static_assert(TERRA_RANDO_VALUE == 2560);       /* the width below */
    while (std::fgets(line, sizeof line, f)) {
        char key[64];
        if (TerraKeySettingSet(line))
            continue;
        if (std::sscanf(line, " %63[A-Za-z_] = %2559s", key, text) != 2)
            continue;
        const int value = std::atoi(text);
        if (!std::strcmp(key, "PauseWhileOpen"))      s_settings.pause = value != 0;
        else if (!std::strcmp(key, "Discord"))        s_settings.discord = value != 0;
        else if (!std::strcmp(key, "ArmorColors"))    /* until Ark had colors of his own */
            s_settings.ark_look = value ? TERRA_LOOK_ARMOR : TERRA_LOOK_ORIGINAL;
        else if (!std::strcmp(key, "ArkColors")) {
            for (int i = 0; i < TERRA_LOOKS; i++)
                if (!std::strcmp(text, kLookKeys[i]))
                    s_settings.ark_look = i;
        }
        else if (!std::strcmp(key, "ArkTrousers"))    s_settings.ark_colors[TERRA_PART_TROUSERS] = ColorOf(text);
        else if (!std::strcmp(key, "ArkShoulders"))   s_settings.ark_colors[TERRA_PART_SHOULDERS] = ColorOf(text);
        else if (!std::strcmp(key, "ArkHair"))        s_settings.ark_colors[TERRA_PART_HAIR] = ColorOf(text);
        else if (!std::strcmp(key, "SpearColor"))     s_settings.spear_color = ColorOf(text);
        else if (!std::strcmp(key, "Spear")) {
            for (int i = 0; i < TERRA_SPEARS; i++)
                if (!std::strcmp(text, kSpearKeys[i]))
                    s_settings.spear = i;
        }
        else if (!std::strcmp(key, "Music")) {
            for (int i = 0; i < TERRA_MUSIC_MODES; i++)
                if (!std::strcmp(text, kMusicKeys[i]))
                    s_settings.music = i;
        }
        else if (!std::strcmp(key, "MusicNumber"))    s_settings.music_number = (uint32_t)std::strtoul(text, nullptr, 10);
        else if (!std::strcmp(key, "AutoEquip"))      s_settings.auto_equip = value != 0;
        else if (!std::strcmp(key, "SkipLevelText"))  s_settings.skip_level_text = value != 0;
        else if (!std::strcmp(key, "SaveAndQuit"))    s_settings.save_and_quit = value != 0;
        else if (!std::strcmp(key, "QuitToStart"))    s_settings.quit_to_start = value != 0;
        else if (!std::strcmp(key, "AreaLevels"))     s_settings.area_levels = value != 0;
        else if (!std::strcmp(key, "LessSlowdown"))   s_settings.less_slowdown = value != 0;
        else if (!std::strcmp(key, "Widescreen"))     s_settings.widescreen = value != 0;
        else if (!std::strcmp(key, "RandomEnemies"))  g_terra_enemies = value != 0;
        else if (!std::strcmp(key, "ShowMapNumber"))  s_settings.show_map = value != 0;
        else if (!std::strcmp(key, "Messages")) {
            for (int i = 0; i < TERRA_MSG_MODES; i++)
                if (!std::strcmp(text, kMessageKeys[i]))
                    g_terra_messages = i;
        }
        else if (!std::strcmp(key, "Scale"))          s_settings.scale_pct = std::clamp(value, 0, 400);
        else if (!std::strcmp(key, "PadButton"))      TerraPadSetKey(TERRA_PADKEY_MENU, text[0] == '-' ? "" : text);
        else if (!std::strcmp(key, "PadStates"))      TerraPadSetKey(TERRA_PADKEY_STATES, text[0] == '-' ? "" : text);
        else if (!std::strcmp(key, "PadBug"))         TerraPadSetKey(TERRA_PADKEY_BUG, text[0] == '-' ? "" : text);
        else if (!TrackerSettingSet(key, text))
            TerraRandoSettingSet(&s_settings.rando, key, text);
    }
    std::fclose(f);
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
    c[ImGuiCol_TitleBg]          = Rgb(0x16, 0x16, 0x1A);
    c[ImGuiCol_TitleBgActive]    = Rgb(0x7A, 0x45, 0x12);
    c[ImGuiCol_FrameBg]          = Rgb(0x34, 0x34, 0x3E);
}

float WantedScale(int pixel_height)
{
    if (s_settings.scale_pct > 0)
        return s_settings.scale_pct / 100.0f;
    /* Readable on a 1080p stream: 1.0 at 720 lines, in quarter steps. */
    float scale = std::clamp(pixel_height / 720.0f, 1.0f, 3.0f);
    return std::round(scale * 4.0f) / 4.0f;
}

/* Builds the font atlas and the style for a scale. */
void MakeLook(float scale)
{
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
    ImGuiStyle style;
    BuildStyle(style);
    style.ScaleAllSizes(scale);
    ImGui::GetStyle() = style;
}

/* Rebuilt only on change. */
void EnsureScale(float scale)
{
    if (s_font_scale > 0.0f && std::fabs(scale - s_font_scale) < 0.01f)
        return;
    MakeLook(scale);
    if (s_renderer_ready)
        ImGui_ImplOpenGL3_DestroyFontsTexture(); /* NewFrame uploads the new atlas */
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
    io.ConfigNavSwapGamepadButtons = true; /* A is the right button, as on the SNES */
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

/* ── Menu: the parts of a page ─────────────────────────────────────────── */

/* Every entry of every page goes through these, so the search can show just
 * those that match: it runs all the pages with s_query set. */
std::string s_query;            /* lower case, "" = no search */
const char *s_path;             /* the page that is being drawn */
bool s_path_shown;

bool Matches(const char *text)
{
    std::string low(text ? text : "");
    for (char &c : low)
        c = (char)std::tolower((unsigned char)c);
    return low.find(s_query) != std::string::npos;
}

bool Shown(const char *label, const char *tip = nullptr)
{
    if (s_query.empty())
        return true;
    if (!Matches(label) && !Matches(tip))
        return false;
    if (!s_path_shown) {
        ImGui::SeparatorText(s_path);
        s_path_shown = true;
    }
    return true;
}

void Group(const char *title)
{
    if (s_query.empty())
        ImGui::SeparatorText(title);
}

/* Columns of a page; one below the other where the window is narrow. */
bool BeginColumns(int count)
{
    if (!s_query.empty())
        return false;
    const int fit = (int)(ImGui::GetContentRegionAvail().x / (ImGui::GetFontSize() * 19.0f));
    return ImGui::BeginTable("##columns", std::clamp(fit, 1, count), ImGuiTableFlags_SizingStretchSame) &&
           (ImGui::TableNextColumn(), true);
}

void NextColumn(bool columns)
{
    if (columns)
        ImGui::TableNextColumn();
}

void EndColumns(bool columns)
{
    if (columns)
        ImGui::EndTable();
}

void Tip(const char *text)
{
    if (text && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", text);
}

bool Check(const char *label, bool *value, const char *tip)
{
    if (!Shown(label, tip))
        return false;
    const bool changed = ImGui::Checkbox(label, value);
    Tip(tip);
    return changed;
}

/* The label stands above, as the fields have the width of the column. */
void Above(const char *label, const char *tip)
{
    ImGui::TextUnformatted(label);
    Tip(tip);
    ImGui::SetNextItemWidth(std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 18.0f));
}

bool Pick(const char *label, int *value, const char *const *items, int count, const char *tip)
{
    if (!Shown(label, tip))
        return false;
    ImGui::PushID(label);
    Above(label, tip);
    const bool changed = ImGui::Combo("##pick", value, items, count);
    Tip(tip);
    ImGui::PopID();
    return changed;
}

bool Slide(const char *label, int *value, int low, int high, const char *format, const char *tip)
{
    if (!Shown(label, tip))
        return false;
    ImGui::PushID(label);
    Above(label, tip);
    const bool changed = ImGui::SliderInt("##slide", value, low, high, format, ImGuiSliderFlags_AlwaysClamp);
    Tip(tip);
    ImGui::PopID();
    return changed;
}

bool Action(const char *label, const char *tip, bool enabled = true)
{
    if (!Shown(label, tip))
        return false;
    ImGui::BeginDisabled(!enabled);
    const bool pressed = ImGui::Button(label, ImVec2(std::min(ImGui::GetContentRegionAvail().x,
                                                              ImGui::GetFontSize() * 18.0f), 0.0f));
    ImGui::EndDisabled();
    Tip(tip);
    return pressed;
}

/* Plain words, not in the search. */
void Note(const char *format, ...)
{
    if (!s_query.empty())
        return;
    va_list args;
    va_start(args, format);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextV(format, args);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    va_end(args);
}

void SetOpen(bool open);
bool PadDown();
void StartBugReport();

/* ── Randomizer: settings ──────────────────────────────────────────────── */

/* Where new games begin. True if it was changed. */
bool StartCombo(TerraRandoSettings *r)
{
    static const struct { const char *id, *label; } kRandom[] = {
        {"all", "Random: anywhere"},
        {"underworld", "Random: Underworld"},
        {"off", "Crysta, Ark's bed"},
    };
    std::string now = r->start;
    for (const auto &k : kRandom)
        if (now == k.id)
            now = k.label;
    for (int i = 0; i < TerraRandoStartCount(); i++)
        if (now == TerraRandoStartId(i))
            now = TerraRandoStartLabel(i);
    bool changed = false;
    static const char kTip[] =
        "Where a new game begins. On the overworld Ark has the continent he stands\n"
        "on, and needs the ship, South America and the portal to reach Crysta.";
    if (!Shown("Where it begins", kTip))
        return false;
    Above("Where it begins", kTip);
    if (ImGui::BeginCombo("##start", now.c_str(), ImGuiComboFlags_HeightLarge)) {
        auto entry = [&](const char *id, const char *label) {
            const bool on = std::strcmp(r->start, id) == 0;
            ImGui::PushID(id);
            if (ImGui::Selectable(label, on)) {
                std::snprintf(r->start, sizeof r->start, "%s", id);
                changed = true;
            }
            if (on)
                ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        };
        for (const auto &k : kRandom)
            entry(k.id, k.label);
        ImGui::Separator();
        for (int i = 0; i < TerraRandoStartCount(); i++)
            if (std::strcmp(TerraRandoStartId(i), "10") != 0) /* Crysta: that is the bed */
                entry(TerraRandoStartId(i), TerraRandoStartLabel(i));
        ImGui::EndCombo();
    }
    Tip(kTip);
    return changed;
}

std::string Trimmed(std::string name)
{
    while (!name.empty() && name.back() == ' ')
        name.pop_back();
    name.erase(0, std::min(name.find_first_not_of(' '), name.size()));
    return name;
}

bool IsCode(const char *text)
{
    TerraRandoSettings settings;
    char number[TERRA_NUMBER_SIZE];
    int version;
    return TerraRandoCodeRead(text, &settings, number, &version) != TERRA_CODE_BAD;
}

/* The number of the next new seed: of the name typed in, or a random one. */
std::string NewNumber(const std::string &typed)
{
    std::string name = Trimmed(typed);
    if (name.empty()) {
        std::random_device random;
        name = std::to_string(((uint64_t)random() << 32 | random()) & 0xFFFFFFFFFull);     /* 36 bits */
    }
    char number[TERRA_NUMBER_SIZE];
    TerraRandoNumber(name.c_str(), number);
    return number;
}

/* Goes through the whole making of a seed and keeps only its code: no file and
 * no spoiler log, whoever makes the seed for a race wants to play it, too. */
void GenerateCode()
{
    const std::string number = NewNumber(TerraUiSeedName());
    char error[128] = "";
    s_made[0] = s_made_error[0] = 0;
    if (!TerraRandoGenerate(&s_settings.rando, number.c_str(), nullptr, nullptr, error, sizeof error))
        std::snprintf(s_made_error, sizeof s_made_error, "No seed: %s", error);
    else if (!TerraRandoCode(&s_settings.rando, number.c_str(), s_made))
        std::snprintf(s_made_error, sizeof s_made_error, "This seed has no code");
}

/* A code and the button that puts it into the clipboard. */
void CodeLine(const char *code)
{
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(code);
    ImGui::PopTextWrapPos();
    static std::string copied;      /* the code the answer is about */
    static double until;
    static bool good;
    if (Action("Copy seed", "Puts the code into the clipboard. It holds the seed and all its settings;\n"
                            "it gives nothing away about where the items are.")) {
        good = SDL_SetClipboardText(code);
        copied = code;
        until = ImGui::GetTime() + 3.0;
    }
    if (copied == code && ImGui::GetTime() < until)
        ImGui::TextColored(good ? Rgb(0x70, 0xE0, 0x70) : Rgb(0xFF, 0x60, 0x50), "%s",
                           good ? "Seed copied" : "The clipboard is not free, try again");
}

/* The settings for new seeds. Each has to be looked for with Shown() first, so that the search
 * finds it, and the page saves once at its end. */
void NewGamePage()
{
    TerraRandoSettings *r = &s_settings.rando;
    bool changed = false;
    static const char kSeedTip[] =
        "For the next new seed: a number or any word. Empty: a new one every time.";
    Note("For new seeds; a running game keeps its own settings, and a seed that is entered as a code "
         "brings its own along.");
    const bool columns = BeginColumns(2);
    Group("Seed");
    if (Shown("Seed", kSeedTip)) {
        Above("Seed", kSeedTip);
        changed |= ImGui::InputTextWithHint("##seed", "random", s_seed_name, sizeof s_seed_name);
        Tip(kSeedTip);
        if (IsCode(s_seed_name))
            ImGui::TextColored(Rgb(0xFF, 0xC0, 0x50), "This is a seed code: start it with \"Enter Seed\"");
    }
    if (Action("Generate seed", "Makes a seed with these settings now and gives its code, e.g. for a race:\n"
                                "everybody takes \"New Game\", \"Enter Seed\". Nothing starts, and no spoiler\n"
                                "log is written."))
        GenerateCode();
    if (s_query.empty() && s_made[0])
        CodeLine(s_made);
    if (s_query.empty() && s_made_error[0])
        ImGui::TextColored(Rgb(0xFF, 0x60, 0x50), "%s", s_made_error);
    if (Action("Set all to the defaults", "The excluded checks stay as they are.")) {
        const TerraRandoSettings old = *r;
        TerraRandoDefaults(r);
        std::copy(std::begin(old.excluded), std::end(old.excluded), r->excluded);
        changed = true;
    }
    if (const int excluded = ChecklistExcluded(r))
        Note("%d %s excluded, see the page Exclude checks.", excluded, excluded == 1 ? "check is" : "checks are");
    Group("Shuffle");
    changed |= Check("Towers, continents, portal and box", &r->shuffle_world,
                     "The ends of the towers and the caves of Mu and Polynesia give anything;\n"
                     "the continents, both islands, the portal and the box are items to be\n"
                     "found. Off: the story stays as it is and the\n"
                     "game begins in Ark's bed.");
    ImGui::BeginDisabled(!r->shuffle_world);
    changed |= Check("Plants, birds, wind, animals and humans", &r->shuffle_revivals,
                     "What Ark revives on the surface is an item as well, and the five deeds that\n"
                     "revive it (Ra Tree, Grecliff, Windvale, Zue, Eklemata) give anything.\n"
                     "Jungles stay shut without plants, towns without humans. Ship and airplane\n"
                     "are items, too. The airplane starts and lands at an airfield with A,\n"
                     "L goes down, R up.");
    ImGui::BeginDisabled(!r->shuffle_revivals);
    changed |= Check("Jetty in Greenland", &r->greenland_jetty,
                     "The ship can land on the southwest coast of Greenland, it takes nothing else.\n"
                     "Off: no jetty, as in the vanilla game. The gull in South America flies there\n"
                     "once the birds and the wind are back.");
    changed |= Check("Key items", &r->shuffle_key_items,
                     "Giant Leaves, Ra Dewdrop, RocSpear, Sharp Claws, Snowgrass Leaf, Holy Seal,\n"
                     "Protect Bell, Dog Whistle, Tower Key, the four jewels of Sylvain Castle,\n"
                     "Engagement Ring, Air Herb, Magic Anchor, Sewer Key, Crystal Thread and\n"
                     "ElleCape can be anywhere, and so can Speed Shoes and Sleepless Seal.\n"
                     "Elle gives something for the thread, the top of tower 5 wants the cape on,\n"
                     "and Columbus has something for who lifts the curse with the jewels.\n"
                     "The others stay where they are.");
    ImGui::BeginDisabled(!r->shuffle_key_items);
    changed |= Check("Quest items", &r->shuffle_quest_items,
                     "Mushroom, Red Scarf and Portrait can be anywhere, and where they were is a\n"
                     "place of the seed. The seed may need the Portrait for the election in Loire,\n"
                     "never the other two. So can the logs for the bridge at Colorado, four and\n"
                     "five of them: the two creatures in Gumin Forest are places, and what lies\n"
                     "behind the bridge counts. And so can the Pretty Flower for the silent girl\n"
                     "at the nomads: the flower girl in Loire sells one thing of the seed, once,\n"
                     "and what lies in the apartment of the family in Yunkou counts.");
    ImGui::EndDisabled();
    changed |= Slide("Starstones", &r->starstones, 0, 5, r->starstones ? "%d of 5" : "Off",
        "The goal. The five Starstones can be anywhere, and whoever had one gives\n"
        "anything. Hold up this many of them in Dryvale (equip one, X in front of\n"
        "a skull), then the last switch in the Labtower opens the airship and the way\n"
        "to the end.\n"
        "Off: the airship stays shut, the seed has no end.");
    ImGui::BeginDisabled(!r->starstones);
    changed |= Check("Skip holding them up in Dryvale", &r->skip_dryvale,
                     "The switch in the Labtower works as soon as Ark has enough Starstones.\n"
                     "The way through Dryvale is not needed.");
    static const char *const kBombs[] = {"In the airship, as in the vanilla game", "Item: all seven in one place",
                                         "Items: each of the seven on its own"};
    changed |= Pick("Time Bombs", &r->time_bombs, kBombs, 3,
        "The seven bombs for the computers of the airship. As items they can be\n"
        "anywhere, the last switch in the Labtower then wants all seven, too, and\n"
        "small money chests give way to them.");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    changed |= Check("Magirock crystals", &r->shuffle_magirocks,
                     "The free-standing crystals give anything, Magirocks can be in any chest.");
    changed |= Check("NPC gifts", &r->shuffle_gifts, "Five pins that people hand out, and the grave of the rich man in Louran.");
    Group("Weapons and armor");
    changed |= Check("Progressive weapons", &r->progressive_weapons,
                     "Every weapon of the seed is the next better one than the best Ark has.\n"
                     "When his pack is full, the weakest one goes.\n"
                     "The RocSpear stays an item of its own.");
    changed |= Check("Progressive armor", &r->progressive_armor,
                     "The same for armor. The ElleCape stays an item of its own.");
    ImGui::BeginDisabled(r->progressive_weapons);
    bool strong = r->strong_weapons || r->progressive_weapons;
    if (Check("With the RocSpear every weapon breaks rocks", &strong,
              "Once Ark has the RocSpear, all his weapons break the rocks in Grecliff,\n"
              "weaker and stronger ones. Without it none does.\n"
              "Off: he has to wield the RocSpear itself.\n"
              "Always so with progressive weapons.")) {
        r->strong_weapons = strong;
        changed = true;
    }
    ImGui::EndDisabled();
    Group("Shopsanity");
    changed |= Check("Shopsanity", &r->shopsanity,
                     "Every weapon and armor for sale is a place of the seed: 77 of them, each\n"
                     "sold once. All wares change places among the shops, every shop has at\n"
                     "least one item of the seed. Of every weapon and armor one is in the\n"
                     "seed, the others make room for money and Bulbs.");
    ImGui::BeginDisabled(!r->shopsanity);
    changed |= Check("Shuffle pins and rings into the pool", &r->shop_rings,
                     "The 134 rings and pins of the magic shops are places of the seed, too, and\n"
                     "every one of them can be anywhere.");
    ImGui::BeginDisabled(!r->shop_rings);
    changed |= Check("Ring checks cost Magirocks", &r->ring_magirocks,
                     "One each, besides the gems. Only 65 of the 134 stay for sale then, so\n"
                     "that the 73 Magirocks of the game are enough for all of them.");
    ImGui::BeginDisabled(!r->ring_magirocks);
    changed |= Check("Magic shops take no gems", &r->rings_without_gems,
                     "Ring checks cost their Magirock and nothing else, and the\n"
                     "shop shows no gems.");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    static const char *const kPrices[] = {"Random, 10 to 5000", "Fair, 100 to 1000", "Original, as the ware that was there"};
    changed |= Pick("Prices", &r->shop_prices, kPrices, 3, "What the items of the seed cost in the shops.");
    ImGui::EndDisabled();
    Group("Towns");
    changed |= Check("Town growth relevant", &r->growth_checks,
                     "What can only be had once a town has grown is a place of the seed and may\n"
                     "hold something important: the crystals and shops of the grown towns. The\n"
                     "location tracker tells what a town still needs to grow.\n"
                     "Off: towns grow all the same, but what they have then is neither in the\n"
                     "seed nor in the tracker.");
    ImGui::BeginDisabled(!r->growth_checks || !r->shuffle_world || !r->shuffle_revivals);
    ImGui::Indent();
    changed |= Check("Shuffle town quest items", &r->town_quest_items,
                     "Tin Sheet, Tinned Sardines, Wine, Fancy Clothes, Matis's Painting, Camera,\n"
                     "Airfield Plans, Tasty Meat, Royal Letter, the Nirlake Letters (all nine at\n"
                     "once) and the Crystal that the caravan sells (with Shopsanity) can be\n"
                     "anywhere. Who has them in the vanilla game gives something of the seed\n"
                     "instead, and so do Rich and Stoma, who pay for what they get. All of this\n"
                     "works in any order, also when the town has grown already.");
    ImGui::BeginDisabled(!r->town_quest_items);
    changed |= Check("Airfields need the plans", &r->airfields_need_plans,
                     "The airfields appear once the Airfield Plans are found: the airplane alone\n"
                     "goes nowhere.\n"
                     "Off: they are there as soon as Ark has the airplane.");
    ImGui::EndDisabled();
    changed |= Check("Towns are fully grown", &r->towns_fully_grown,
                     "Loire, Freedom, Litz, Nirlake and Suncoast are at their largest, with all\n"
                     "their shops, as soon as the humans are back.");
    ImGui::BeginDisabled(r->towns_fully_grown);
    changed |= Check("Loire only needs a vote", &r->loire_needs_vote,
                     "Loire is at its largest right after the election.\n"
                     "Off: it also takes Eddy's light in Freedom, Pierre's Camera, the Wine, the\n"
                     "Fancy Clothes and Matis's Painting.\n"
                     "The election comes once Ark was in Storkolm and the King has the Portrait.");
    ImGui::EndDisabled();
    ImGui::Unindent();
    ImGui::EndDisabled();

    NextColumn(columns);
    Group("Start");
    ImGui::BeginDisabled(!r->shuffle_world);
    changed |= StartCombo(r);
    changed |= Check("Start with the CrySpear", &r->start_with_spear,
                     "Off: it lies in one of the first four chests in Crysta.");
    changed |= Check("Start with the box", &r->start_with_box,
                     "The box is the game's menu on SELECT.\n"
                     "Off: it lies in one of the first four chests in Crysta.");
    changed |= Check("Start with the portal", &r->start_with_portal,
                     "The way between Underworld and overworld is open.");
    changed |= Check("Portal near the start", &r->portal_near_start,
                     "For a start on the overworld. Off: the portal's cave stays in the north of\n"
                     "South America, and the ship, South America and the portal have to be found\n"
                     "to get there. A random start then has at least three places to look at right\n"
                     "away. On: the cave stands next to the start and is open.");
    changed |= Slide("Continents", &r->start_continents, 0, 5, "%d",
        "This many continents are there from the start, besides the one Ark stands on.");
    ImGui::EndDisabled();
    if (Shown("Gems")) {
        Above("Gems", nullptr);
        if (ImGui::InputInt("##gems", &r->start_gems, 100, 1000)) {
            r->start_gems = std::clamp(r->start_gems, 0, 7999);
            changed = true;
        }
        Tip("In the purse from the start, up to 7999.");
    }
    Group("Enemies");
    static const char *const kScale[] = {"As in the vanilla game", "Never above Ark's level",
                                         "Always at Ark's level", "By the order of the seed"};
    changed |= Pick("Strength", &r->scale_enemies, kScale, 4,
        "Never above: enemies of a late area come down to what Ark can handle with\n"
        "his level and gear, so a game can begin anywhere.\n"
        "Always at: those of early areas come up as well.\n"
        "By the order: every area has levels of its own, low where the seed leads first\n"
        "and high where it leads last. They do not change with Ark, so an area he enters\n"
        "too early is hard. The spoiler log lists them.\n"
        "EXP changes with the levels, gems do not.");
    ImGui::Indent();
    if (Check("Levels when entering an area", &s_settings.area_levels,
              "Below its name on the screen: the levels of the enemies there.\n"
              "Only in games with enemies \"By the order of the seed\". Counts at once,\n"
              "also in a game that has begun.")) {
        TerraSignSetLevels(s_settings.area_levels);
        SaveSettings();
    }
    ImGui::Unindent();

    Group("Story");
    changed |= Check("All towers open", &r->open_towers,
                     "Off: a tower opens after the one before it, as in the vanilla game.");
    ImGui::BeginDisabled(r->shuffle_world);
    bool skip = r->skip_scenes || r->shuffle_world;
    if (Check("Skip scenes", &skip,
              "No chapter card, no talk with Elle and no scenes in Crysta at the start.\n"
              "Always so while the box is shuffled.")) {
        r->skip_scenes = skip;
        changed = true;
    }
    ImGui::EndDisabled();
    EndColumns(columns);
    if (changed) {
        s_made[0] = s_made_error[0] = 0;    /* it was made with other settings */
        SaveSettings();
    }
}

void OpenPage(const char *path);

void ExcludePage()
{
    if (!s_query.empty()) {     /* the lists have a filter of their own */
        if (Action("Exclude checks", "Which checks of new games only hold a filler, and are not in the tracker."))
            OpenPage("Randomizer > Exclude checks");
        return;
    }
    if (ChecklistPage(&s_settings.rando)) {
        s_made[0] = s_made_error[0] = 0;
        SaveSettings();
    }
}

/* ── Randomizer: new game ──────────────────────────────────────────────── */

void SpoilerPath(uint32_t id, char *out, size_t size)
{
    std::snprintf(out, size, "%s/%08X-spoiler.txt", TERRA_SEED_DIR, (unsigned)id);
}

/* Makes the seed and lets the save screen go on with it. */
bool StartSeed(const TerraRandoSettings &settings, const std::string &number)
{
    const uint32_t id = TerraRandoSeedId(&settings, number.c_str());
    char seed[64], spoiler[64];
    TerraSeedPathOf(id, seed, sizeof seed);
    SpoilerPath(id, spoiler, sizeof spoiler);
    SDL_CreateDirectory(TERRA_SEED_DIR);
    char error[128] = "";
    if (!TerraRandoGenerate(&settings, number.c_str(), seed, spoiler, error, sizeof error)) {
        std::fprintf(stderr, "[terra] no seed: %s\n", error);
        std::fflush(stderr);
        char msg[160];
        std::snprintf(msg, sizeof msg, "No seed: %s", error);
        snes_osd_push(msg, 8000);
        return false;
    }
    TerraNewGameStart(id);
    return true;
}

bool StartRandomizer(const char *name)
{
    if (!StartSeed(s_settings.rando, NewNumber(name)))
        return false;
    s_seed_name[0] = 0;
    return true;
}

/* False if it is no code of this version. */
bool StartCode(const char *code)
{
    TerraRandoSettings settings;
    char number[TERRA_NUMBER_SIZE];
    int version;
    return TerraRandoCodeRead(code, &settings, number, &version) == TERRA_CODE_OK && StartSeed(settings, number);
}

/* TERRA_NEW_GAME: answers by itself. */
void AutoAnswer()
{
    static const char *const answer = std::getenv("TERRA_NEW_GAME");
    if (!answer || !answer[0] || !TerraNewGameWaiting())
        return;
    if (std::strcmp(answer, "normal") == 0 || (!StartCode(answer) && !StartRandomizer(answer)))
        TerraNewGameStart(0);
}

/* ── Pages ─────────────────────────────────────────────────── */

const char kForeignSeed[] = "seed.txt";

/* Gives the running game the seed in seed.txt, e.g. a save state from before
 * every save had its own. */
void AdoptSeedFile()
{
    std::string text;
    bool read = false;
    if (FILE *f = std::fopen(kForeignSeed, "rb")) {
        char buf[4096];
        for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;)
            text.append(buf, n);
        read = !std::ferror(f) && !text.empty();
        std::fclose(f);
    }
    if (!read) {        /* an empty seed would make the running game a vanilla one */
        snes_osd_push("seed.txt cannot be read", 5000);
        return;
    }
    uint32_t id = 0x811C9DC5u; /* FNV-1a of the file */
    for (unsigned char c : text)
        id = (id ^ c) * 0x01000193u;
    id += id == 0;
    char path[64];
    TerraSeedPathOf(id, path, sizeof path);
    SDL_CreateDirectory(TERRA_SEED_DIR);
    FILE *f = TerraFileBegin(path, "wb");
    if (f)
        std::fwrite(text.data(), 1, text.size(), f);
    if (!f || !TerraFileCommit(f, path)) {
        snes_osd_push("The seed cannot be copied into seeds/", 5000);
        return;
    }
    TerraNewGameAdopt(id);
}

bool Playing()
{
    const int map = TerraMapsCurrent();
    return map > 1 && map != 4 && !(map >= 34 && map <= 37);    /* the opening shows four of its own */
}

void ThisGamePage()
{
    const bool playing = Playing(), seed = playing && TerraSeedActive();
    const bool columns = BeginColumns(2);
    Group("Seed");
    if (s_query.empty()) {
        if (TerraSeedFixed())
            ImGui::Text("Every game uses %s", TerraSeedPath());
        else if (!playing)
            ImGui::TextDisabled("No game running");
        else if (seed && TerraSeedCode()[0])
            CodeLine(TerraSeedCode());
        else if (seed) {
            ImGui::Text("%s", TerraSeedName());
            Note("Made by an older version, it has no code.");
        }
        else if (TerraSeedId())
            ImGui::TextColored(Rgb(0xFF, 0x60, 0x50), "%s is missing", TerraSeedPath());
        else
            ImGui::TextDisabled("Normal game");
    }
    if (seed && !TerraSeedFixed() &&
        Action("Open spoiler log", "Opens a text file with everything. Not on stream!")) {
        char path[64];
        SpoilerPath(TerraSeedId(), path, sizeof path);
        const char *base = SDL_GetBasePath();
        SDL_OpenURL((std::string(base ? base : "") + path).c_str());
    }
    if (playing && !TerraSeedFixed() && !TerraSeedId() && SDL_GetPathInfo(kForeignSeed, nullptr) &&
        Action("Use seed.txt for this game", "For save states from before every save had its own seed."))
        AdoptSeedFile();

    NextColumn(columns);
    Group("So far");
    if (s_query.empty() && !seed)
        ImGui::TextDisabled("Only in a randomizer game");
    if (s_query.empty() && seed && ImGui::BeginTable("stats", 2, ImGuiTableFlags_SizingFixedFit)) {
        const TerraRunStats *run = TerraRunGet();
        char text[32];
        int done, all;
        auto row = [](const char *label, const char *value) {
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", label);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(value);
        };
        TerraRunTime(text, sizeof text);
        row("Time", text);
        TerraRunChecks(&done, &all);
        std::snprintf(text, sizeof text, "%d / %d", done, all);
        row("Checks", text);
        const struct { const char *label; unsigned n; } rows[] = {
            {"Deaths", run->deaths}, {"Hits taken", run->hits}, {"Enemies beaten", run->enemies},
            {"Jumps", run->jumps}, {"Rooms entered", run->rooms},
        };
        for (const auto &line : rows) {
            std::snprintf(text, sizeof text, "%u", line.n);
            row(line.label, text);
        }
        ImGui::EndTable();
    }
    EndColumns(columns);
}

const struct ArkPalette { const char *name; uint32_t color[TERRA_PARTS]; } kArkPalettes[] = {
    {"Forest", {0x2E8B3A, 0xC8A050, 0x9A6228}}, {"Ocean",  {0x1E64D0, 0x48C8D8, 0xF0D890}},
    {"Frost",  {0x90C8F8, 0xF0F8FF, 0x78A8E8}}, {"Ember",  {0xE03010, 0x584048, 0xF06020}},
    {"Royal",  {0x6A30C0, 0xF0C030, 0x6A4430}}, {"Rose",   {0xE85A90, 0xFFD0E0, 0xF8D890}},
    {"Gold",   {0xD89018, 0xF8E080, 0xF8F0D0}}, {"Night",  {0x304080, 0x6888D8, 0x585868}},
    {"Toxic",  {0x7ACC20, 0x7048A0, 0xB8F040}}, {"Shadow", {0x484858, 0x8A48C8, 0xC8C8D8}},
    {"Mint",   {0x30B890, 0xF0F0E0, 0xF08850}}, {"Mono",   {0x707078, 0xD8D8E0, 0xA0A0A8}},
};

/* Every pixel a square, 0 is left out. */
void DrawPixels(const uint32_t *pixels, int w, int h, float left, float top, float size)
{
    ImDrawList *draw = ImGui::GetWindowDrawList();
    for (int y = 0; y < h; y++, pixels += w)
        for (int x = 0, end; x < w; x = end) {
            for (end = x + 1; end < w && pixels[end] == pixels[x]; end++) {}
            if (pixels[x])
                draw->AddRectFilled(ImVec2(left + x * size, top + y * size),
                                    ImVec2(left + end * size, top + (y + 1) * size), pixels[x]);
        }
}

/* Ark from all sides. */
void ArkPicture()
{
    uint32_t pixels[TERRA_ARK_H][TERRA_ARK_W];
    if (!TerraLookPicture(0, pixels))
        return;
    const float gap = ImGui::GetFontSize() * 0.6f;
    const int units = TERRA_ARK_VIEWS * TERRA_ARK_W;
    const float room = std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 18.0f);
    const float size = std::max(1.0f, std::floor((room - gap * (TERRA_ARK_VIEWS + 1)) / units));
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 all(size * units + gap * (TERRA_ARK_VIEWS + 1), size * TERRA_ARK_H + gap * 2.0f);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, ImVec2(at.x + all.x, at.y + all.y), IM_COL32(0x4C, 0x68, 0x58, 0xFF), 4.0f);
    for (int view = 0; view < TERRA_ARK_VIEWS && TerraLookPicture(view, pixels); view++) {
        const float left = std::floor(at.x + gap + view * (size * TERRA_ARK_W + gap)), top = std::floor(at.y + gap);
        DrawPixels(pixels[0], TERRA_ARK_W, TERRA_ARK_H, left, top, size);
    }
    ImGui::Dummy(all);
}

/* Every attack over and over, in the colors that he and his spear have now. */
void SpearPicture()
{
    static const char *const kNames[TERRA_MOVES] = {"Thrust", "Many thrusts", "Dash", "Jump", "Dash and jump"};
    static uint32_t pixels[TERRA_MOVE_H][TERRA_MOVE_W];
    if (!TerraLookMove(0, 0, pixels))
        return;
    const float gap = ImGui::GetFontSize() * 0.4f, line = ImGui::GetTextLineHeight();
    /* As many in a row as are still large, else three. */
    const float room = ImGui::GetContentRegionAvail().x, best = std::max(2.0f, std::floor(ImGui::GetFontSize() / 9.0f));
    const auto fits = [&](int n) { return std::floor((room - gap * (n - 1)) / (n * TERRA_MOVE_W)); };
    int across = 3;
    for (int n : {2, 3, (int)TERRA_MOVES})
        if (fits(n) >= std::max(2.0f, best - 1.0f))
            across = n;
    const float size = std::clamp(fits(across), 1.0f, best);
    const ImVec2 at = ImGui::GetCursorScreenPos(), box(size * TERRA_MOVE_W, size * TERRA_MOVE_H + line);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const int now = (int)(SDL_GetTicks() / 20 % 1000000);
    for (int i = 0; i < TERRA_MOVES; i++) {
        const float x = at.x + i % across * (box.x + gap), y = at.y + i / across * (box.y + gap);
        draw->AddRectFilled(ImVec2(x, y), ImVec2(x + box.x, y + box.y), IM_COL32(0x4C, 0x68, 0x58, 0xFF), 4.0f);
        TerraLookMove(i, now % TerraLookMoveTicks(i), pixels);
        DrawPixels(pixels[0], TERRA_MOVE_W, TERRA_MOVE_H, x, y, size);
        const float name = ImGui::CalcTextSize(kNames[i]).x;
        draw->AddText(ImVec2(x + std::max(0.0f, (box.x - name) / 2.0f), y + size * TERRA_MOVE_H - line * 0.2f),
                      IM_COL32(0xFF, 0xFF, 0xFF, 0xFF), kNames[i]);
    }
    const int rows = (TERRA_MOVES + across - 1) / across;
    ImGui::Dummy(ImVec2(across * box.x + (across - 1) * gap, rows * box.y + (rows - 1) * gap));
}

void Split(uint32_t color, float rgb[3])
{
    for (int i = 0; i < 3; i++)
        rgb[i] = (color >> (16 - 8 * i) & 255) / 255.0f;
}

uint32_t Joined(const float rgb[3])
{
    uint32_t color = 0;
    for (int i = 0; i < 3; i++)
        color = color << 8 | (uint32_t)std::lround(std::clamp(rgb[i], 0.0f, 1.0f) * 255.0f);
    return color;
}

bool ArkColor(const char *label, uint32_t *color, const char *tip)
{
    if (!Shown(label, tip))
        return false;
    float rgb[3];
    Split(*color, rgb);
    ImGui::PushID(label);
    Above(label, tip);
    const bool changed = ImGui::ColorEdit3("##color", rgb, ImGuiColorEditFlags_PickerHueWheel);
    ImGui::PopID();
    if (changed)
        *color = Joined(rgb);
    return changed;
}

/* The wheel stays open on the page, so that it never lies over the attacks beside it. */
bool SpearWheel(uint32_t *color)
{
    static float rgb[3];        /* kept: a gray has no hue, and the wheel would jump */
    if (Joined(rgb) != *color)
        Split(*color, rgb);
    ImGui::BeginGroup();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 11.0f);
    const bool changed = ImGui::ColorPicker3("##spear", rgb, ImGuiColorEditFlags_PickerHueWheel |
        ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHex);
    ImGui::EndGroup();
    if (changed)
        *color = Joined(rgb);
    return changed;
}

/* A button with the three colors; true: pressed. */
bool ArkPaletteButton(const ArkPalette &p, float width)
{
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));
    const bool pressed = ImGui::Button(p.name, ImVec2(width, 0.0f));
    ImGui::PopStyleVar();
    const ImVec2 low = ImGui::GetItemRectMin(), high = ImGui::GetItemRectMax();
    const float edge = (high.y - low.y) * 0.22f, box = high.y - low.y - edge * 2.0f;
    for (int i = 0; i < TERRA_PARTS; i++) {
        const float x = high.x - edge - (TERRA_PARTS - i) * box;
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x, low.y + edge), ImVec2(x + box, high.y - edge),
            IM_COL32(p.color[i] >> 16 & 255, p.color[i] >> 8 & 255, p.color[i] & 255, 255));
    }
    return pressed;
}

void CosmeticsPage()
{
    static const char *const kLooks[TERRA_LOOKS] = {"His own", "Those of his armor", "Custom"};
    static bool unsaved;
    bool changed = false;
    uint32_t *color = s_settings.ark_colors;

    Group("Ark");
    const bool columns = BeginColumns(2);
    changed |= Pick("Colors of Ark's clothes", &s_settings.ark_look, kLooks, TERRA_LOOKS,
                    "Armor: every armor has its own colors for trousers, shoulders and boots.\n"
                    "Custom: the colors that you pick, whatever he wears.");
    const bool custom = s_settings.ark_look == TERRA_LOOK_CUSTOM;
    if (s_query.empty())
        ArkPicture();   /* on the left, where the color wheels do not cover it */
    if (custom || !s_query.empty()) {
        ImGui::BeginDisabled(!custom);
        changed |= ArkColor("Trousers and headband", &color[TERRA_PART_TROUSERS],
                            "A click on the field shows all colors. The darker shades follow from it.");
        changed |= ArkColor("Shoulders, gloves and boots", &color[TERRA_PART_SHOULDERS], "The sash, too.");
        changed |= ArkColor("Hair and vest", &color[TERRA_PART_HAIR],
                            "They share their colors in the game's pictures, so both change.");
        if (Action("Random colors", "Three colors by chance.")) {
            static const bool seeded = (std::srand((unsigned)SDL_GetPerformanceCounter()), true);
            (void)seeded;
            for (int i = 0; i < TERRA_PARTS; i++) {
                float rgb[3];
                ImGui::ColorConvertHSVtoRGB(std::rand() % 360 / 360.0f, 0.25f + std::rand() % 70 / 100.0f,
                                            0.55f + std::rand() % 45 / 100.0f, rgb[0], rgb[1], rgb[2]);
                color[i] = (uint32_t)(rgb[0] * 255) << 16 | (uint32_t)(rgb[1] * 255) << 8 | (uint32_t)(rgb[2] * 255);
            }
            changed = true;
        }
        if (Action("Ark's own colors", "Back to those of the game, to start from them.")) {
            std::copy(kTerraArkColors, kTerraArkColors + TERRA_PARTS, color);
            changed = true;
        }
        ImGui::EndDisabled();
    }
    NextColumn(columns);
    if (s_query.empty() && custom) {
        ImGui::TextUnformatted("Ready-made");
        const float gap = ImGui::GetStyle().ItemSpacing.x;
        const float room = std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 18.0f);
        for (int i = 0; i < IM_ARRAYSIZE(kArkPalettes); i++) {
            if (i % 2)
                ImGui::SameLine();
            if (ArkPaletteButton(kArkPalettes[i], (room - gap) / 2.0f)) {
                std::copy(kArkPalettes[i].color, kArkPalettes[i].color + TERRA_PARTS, color);
                changed = true;
            }
        }
    }
    EndColumns(columns);

    static const char *const kSpears[TERRA_SPEARS] = {"As weapon", "Custom"};
    Group("Spear");
    bool spear = Pick("Color of the spear", &s_settings.spear, kSpears, TERRA_SPEARS,
                      "As weapon: every weapon has its own color, as in the game.\n"
                      "Custom: the color that you pick, whatever weapon he holds.");
    if (!s_query.empty()) {
        ImGui::BeginDisabled(s_settings.spear != TERRA_SPEAR_CUSTOM);
        spear |= ArkColor("Spear", &s_settings.spear_color,
                          "A click on the field shows all colors. The darker and lighter shades follow from it.");
        ImGui::EndDisabled();
    } else {
        if (s_settings.spear == TERRA_SPEAR_CUSTOM) {
            spear |= SpearWheel(&s_settings.spear_color);
            ImGui::SameLine(0.0f, ImGui::GetFontSize());
        }
        SpearPicture();
    }

    if (changed || spear) {
        TerraLookSet(s_settings.ark_look, color);
        TerraLookSpearSet(s_settings.spear, s_settings.spear_color);
        unsaved = true;
    }
    if (unsaved && !ImGui::IsAnyItemActive()) { /* not for every step of a drag */
        SaveSettings();
        unsaved = false;
    }

    static const char *const kMusic[TERRA_MUSIC_MODES] = {"As in the game", "Shuffled", "Random"};
    Group("Music");
    bool other = Pick("Music", &s_settings.music, kMusic, TERRA_MUSIC_MODES,
                      "Other tracks of the game instead of the right ones, for bosses and scenes, too.\n"
                      "Shuffled: each track has one that always stands for it in this game.\n"
                      "Random: a new one whenever the music changes.\n"
                      "Short tunes and silence stay. The track that plays goes on until the next door.");
    if (Action("Shuffle the music again", "Other tracks than now. Players with the same seed no longer hear the same.",
               s_settings.music == TERRA_MUSIC_SHUFFLED)) {
        s_settings.music_number = (uint32_t)SDL_GetPerformanceCounter() % 1000000u;
        other = true;
    }
    if (other) {
        TerraMusicSet(s_settings.music, s_settings.music_number);
        SaveSettings();
    }
}

void GameplayPage()
{
    if (Check("Put on better weapons and armor", &s_settings.auto_equip,
              "Ark puts on what he finds or buys if it is better than what he wears.\n"
              "You can still change it; the ElleCape stays on.")) {
        TerraGearSetAutoEquip(s_settings.auto_equip);
        SaveSettings();
    }
    if (Check("No text box at level up", &s_settings.skip_level_text,
              "The game goes on at once. The values rise as always.")) {
        TerraSkipSetLevelText(s_settings.skip_level_text);
        SaveSettings();
    }
    if (Check("Save and quit in the pause", &s_settings.save_and_quit,
              "Start, then \"Save and quit\" or just Select: saves and goes to the title screen.\n"
              "The save continues where the seed began. Not in fights and scenes.\n"
              "Randomizer games only.")) {
        TerraPauseSetEnabled(s_settings.save_and_quit);
        SaveSettings();
    }
    ImGui::BeginDisabled(!s_settings.save_and_quit);
    ImGui::Indent();
    if (Check("Straight back to the start", &s_settings.quit_to_start,
              "No title screen: the game is saved and Ark is at once where the seed began.")) {
        TerraPauseSetStay(s_settings.quit_to_start);
        SaveSettings();
    }
    ImGui::Unindent();
    ImGui::EndDisabled();
}

void PerformancePage()
{
    if (Check("Less slowdown", &s_settings.less_slowdown,
              "The game gets a faster CPU than the console's and so drops no frames,\n"
              "above all in the last fight.")) {
        TerraSpeedSetEnabled(s_settings.less_slowdown);
        SaveSettings();
    }
}

void GeneralPage()
{
    static const int kScales[] = {0, 100, 125, 150, 200, 250};
    static const char *const kNames[] = {"Follows the window", "100 %", "125 %", "150 %", "200 %", "250 %"};
    if (Check("Pause the game while the menu is open", &s_settings.pause,
              "Off: the game goes on behind the menu. The controller is the game's then."))
        SaveSettings();
    if (Check("Show the game in Discord", &s_settings.discord,
              "Your profile there shows Terraformer with the area, the Starstones and the time of the run.\n"
              "Only if Discord runs on this computer and shares your activity.")) {
        TerraDiscordSetEnabled(s_settings.discord);
        SaveSettings();
    }
    int now = 0;
    for (int i = 0; i < IM_ARRAYSIZE(kScales); i++)
        if (kScales[i] == s_settings.scale_pct)
            now = i;
    if (Pick("Size of the menu", &now, kNames, IM_ARRAYSIZE(kNames), nullptr)) {
        s_settings.scale_pct = kScales[now];
        SaveSettings();
    }
    static const char *const kMessages[] = {"None", "Only items without a text box", "All, hints too"};
    if (Pick("Messages at the top edge", &g_terra_messages, kMessages, TERRA_MSG_MODES,
             "Of the randomizer. The ends of the towers, the five deeds and crystals have no\n"
             "text box of their own for what they give.\n"
             "Hints: why a place is shut, how many Starstones there are, and the like."))
        SaveSettings();
    Note("These settings are kept in %s.", kIniPath);
}

void GraphicsPage()
{
    bool full = snesrecomp_get_fullscreen() != 0;
    if (Check("Fullscreen", &full, "Alt+Return does the same."))
        snesrecomp_set_fullscreen(full);
    if (Check("Widescreen (16:9)", &s_settings.widescreen,
              "Rooms and world maps show more at the left and right, with everything that is there. "
              "In a window wider than 16:9 they fill it, up to 21:9. "
              "Small rooms, menus and the scenes of the story keep black sides. Seen as soon as the menu is closed. The window grows along.")) {
        TerraWideSetEnabled(s_settings.widescreen);
        SaveSettings();
    }
    int scale = snesrecomp_get_window_scale();
    if (!full && Slide("Window size", &scale, 1, 10, "%dx", "In steps of the console's picture."))
        snesrecomp_set_window_scale(scale);
    static const char *const kSync[] = {"Off", "On", "Adaptive"};
    int sync = snesrecomp_get_vsync();
    if (Pick("VSync", &sync, kSync, 3, "Off: the least delay, but the picture may tear."))
        snesrecomp_set_vsync(sync);
    bool blend = snesrecomp_get_frame_blend() != 0;
    if (Check("Blend frames", &blend, "Things that flicker on the console look translucent, as on an old TV."))
        snesrecomp_set_frame_blend(blend);
}

void SoundPage()
{
    int volume = TerraSoundVolume();
    if (Slide("Volume", &volume, 0, 100, "%d %%",
              "Of the whole game, music and effects. The keys for it are under Shortcuts,\n"
              "and the launcher has the same setting.")) {
        TerraSoundSetVolume(volume);
        if (s_we_paused)
            TerraSoundPreview();
    }
    if (s_we_paused)
        Note("The game is paused. While you change the volume, its last second plays again.");
}

void LocationTrackerPage()
{
    bool changed = Check("Show the location tracker", &g_tracker.checks,
                         "Every place of the seed that Ark can get to now. "
                         "A click on a place skips it, a right click renames it, a click on an area folds it.");
    static const char *const kWhere[] = {"Beside the picture", "A window of its own"};
    const bool columns = BeginColumns(2);
    changed |= Pick("Where the locations are", &g_tracker.checks_place, kWhere, 2,
                    "Beside the picture the window gets wider. A window of its own can be put anywhere, "
                    "also on another screen, and comes back there.");
    if (g_tracker.checks_place == TRACK_BESIDE || !s_query.empty())
        changed |= Slide("Width of the list", &g_tracker.checks_width, 70, 200, "%d", "Beside the picture.");
    changed |= Check("Places with something to do first", &g_tracker.checks_quest,
                     "Marked with !: minigames and errands. The mouse shows what it takes.");
    changed |= Check("Places that are not sure", &g_tracker.checks_unsure,
                     "Marked with ?: they should be in reach, but nobody has proven it yet.");
    changed |= Check("Open only the area where Ark is", &g_tracker.only_here,
                     "The others are folded, with the number of places in reach. "
                     "A click opens one until Ark gets to another area.");
    NextColumn(columns);
    if (s_query.empty())
        ImGui::NewLine();
    changed |= Check("Trackers change sides", &g_tracker.swap, "Beside the picture: locations on the right, items on the left.");
    changed |= Check("Places out of reach", &g_tracker.checks_shut, "Dark red. Gives away nothing but the names.");
    changed |= Check("Skipped places", &g_tracker.checks_skipped, "In gray. Click on a place in the list to skip it.");
    changed |= Check("Places that are done", &g_tracker.checks_done,
                     "In dark gray, where they were. Off: they leave the list.");
    changed |= Check("Levels of the enemies", &g_tracker.checks_levels,
                     "Beside the name of an area. Only in games with enemies \"By the order of the seed\". "
                     "Gives away which areas the seed means for later.");
    changed |= Check("Strike out the last one done", &g_tracker.checks_last,
                     "With an orange line, until the next one is done: to rename the chest you just opened. "
                     "It stays in the list even if done places are not shown.");
    EndColumns(columns);
    if (s_query.empty()) {
        Note("Areas to show");
        changed |= TrackerPickAreas();
    }
    if (changed)
        SaveSettings();
}

void MapTrackerPage()
{
    bool changed = Check("Show the map tracker", &g_tracker.map,
                         "A window of its own with the maps of both worlds and a box for every place with checks. "
                         "Green: all that is left there is in reach. Yellow: some of it, or something has to be done first. "
                         "Red: nothing. Gray: nothing is left.");
    const bool columns = BeginColumns(2);
    changed |= Check("Follow Ark", &g_tracker.map_follow, "Changes to the Underworld or the overworld when he gets there.");
    ImGui::BeginDisabled(!g_tracker.map_follow);
    changed |= Check("Follow Ark into areas", &g_tracker.map_inside,
                     "The map of a town or dungeon opens when Ark gets there and closes when he leaves.");
    ImGui::EndDisabled();
    changed |= Check("Names on the map", &g_tracker.map_names, "Where there is room; closer up there are more.");
    NextColumn(columns);
    changed |= Check("Boxes with nothing in reach", &g_tracker.map_red, "In red. Off: they appear as soon as something there is in reach.");
    changed |= Check("Boxes with nothing left", &g_tracker.map_done, "In gray.");
    EndColumns(columns);
    Note("The mouse over a box shows its checks, a click keeps the list open: there a click on a check skips it. "
         "The wheel zooms, drag to move the map, a double click shows all of it again.");
    if (changed)
        SaveSettings();
}

void ItemTrackerPage()
{
    static const char *const kWhere[] = {"Beside the picture", "A window of its own", "Over the picture"};
    static const char *const kOrder[] = {"In one block", "Each where I want it"};
    const bool all = !s_query.empty();      /* the search finds what does not count now too */
    const int place = g_tracker.items_place;
    TrackerLayout &layout = TrackerLayoutNow();
    const bool wide = TerraWideEnabled();
    bool changed = Check("Show the item tracker", &g_tracker.items, "What Ark has, with the game's own icons.");
    const bool columns = BeginColumns(2);
    changed |= Pick("Where the items are", &g_tracker.items_place, kWhere, TRACK_PLACES,
                    "Beside the picture the window gets wider, in fullscreen the black bar is used. "
                    "Over the picture nothing is behind them: good for a stream.");
    if (place == TRACK_BESIDE || all)
        changed |= Slide("Width of the tracker", &g_tracker.width, 60, 160, "%d", "Beside the picture. The icons are as large as they fit.");
    /* What changes the look over the picture is shown above the menu. */
    const auto over = [&](bool slid) {
        if (ImGui::IsItemActive())
            TrackerPreview();
        changed |= slid;
    };
    if (place == TRACK_OVER || all) {
        over(Slide("Size of the icons", &layout.size, 5, 30, "%d", "Over the picture. The wheel of the mouse does the same there."));
        over(Slide("Dark behind them", &layout.back, 0, 100, "%d%%", "Over the picture. 0: nothing is behind them."));
    }
    NextColumn(columns);
    int own = layout.own;
    const bool spots = place == TRACK_OVER && layout.own;
    if ((place == TRACK_OVER || all) &&
        Pick("Order of the items", &own, kOrder, 2, "Over the picture. Each where I want it: beside the life, the gems, anywhere.")) {
        layout.own = own != 0;
        changed = true;
    }
    if (spots && Action("Put the items on the picture", "The menu makes room, and you drag every item to its place.")) {
        s_arrange = true;
        changed |= !g_tracker.items;
        g_tracker.items = true;
    }
    if ((!spots && place != TRACK_BESIDE) || all)
        over(Slide("Icons in a row", place == TRACK_OVER ? &layout.columns : &g_tracker.columns, 0, 24,
                   (place == TRACK_OVER ? layout.columns : g_tracker.columns) ? "%d" : "As they fit",
                   "In a window of its own and over the picture. As they fit: a square, or as the window is."));
    changed |= Check("Only what is found", &g_tracker.found_only, "Leaves out what Ark never had.");
    if (!spots || all)
        changed |= Check("Only the best weapon and armor", &g_tracker.best_gear, "Of those in the pack, side by side.");
    EndColumns(columns);
    if (place == TRACK_OVER || all) {
        if (Action(wide ? "Take the places of the normal picture" : "Take the places of 16:9",
                   "16:9 and the normal picture each keep their own places, sizes and order of the items over the picture. "
                   "This makes the present one like the other.", g_tracker.over[!wide].used)) {
            TrackerLayoutCopy();
            changed = true;
        }
    }
    if (place == TRACK_OVER)
        Note(wide ? "These are the places for 16:9. The normal picture has its own, they change with it."
                  : "These are the places for the normal picture. 16:9 has its own, they change with it.");
    if (place == TRACK_OVER && !spots)
        Note("With the menu closed, drag the items to where they shall be. The wheel changes their size.");
    if (!spots) {
        Note("Items that open the way through a seed are always there. Click on others to hide them.");
        if (!all)
            changed |= TrackerPickItems();
    }
    if (changed)
        SaveSettings();
}

void EnemizerPage()
{
    if (Check("Random enemies", &g_terra_enemies,
              "The enemizer: every enemy becomes another one, each by itself. The same seed always has the same enemies."))
        SaveSettings();
    Note("Experimental. Counts from the next room on, also in a game that has begun, and can be switched off at any time.\n"
         "Bosses stay as they are. A room can have up to four kinds of enemies.");
}

/* ── Controls ──────────────────────────────────────────────────────────── */

enum { WAIT_NONE, WAIT_KEY, WAIT_PAD, WAIT_PADKEY, WAIT_HOTKEY };
int s_wait;                     /* what the next press is for */
int s_wait_button;              /* 0-11 in the order of kTerraPadButton */

/* The same button in keybinds.ini. */
int KeyIndex(const char *button)
{
    for (int i = 0; i < keybinds_button_count(); i++)
        if (SDL_strcasecmp(keybinds_button_name(i), button) == 0)
            return i;
    return -1;
}

void StopWaiting()
{
    s_wait = WAIT_NONE;
    TerraPadCapture(false);
}

void StartWaiting(int what, int button)
{
    StopWaiting();
    s_wait = what;
    s_wait_button = button;
    TerraPadCapture(what == WAIT_PAD || what == WAIT_PADKEY);
}

void SetKey(int button, SDL_Scancode code)
{
    const int index = KeyIndex(kTerraPadButton[button]);
    if (index < 0)
        return;
    for (int i = 0; code && i < keybinds_button_count(); i++)
        if (i != index && keybinds_get_button(1, i) == code) /* the two change places */
            keybinds_set_button(1, i, keybinds_get_button(1, index));
    keybinds_set_button(1, index, code);
    keybinds_save();
}

/* One binding: click to set it, x to take it away. 1: set, -1: take away. */
int Chip(const char *text, bool waiting, bool down, const ImVec4 &color)
{
    int what = 0;
    const float w = ImGui::GetFontSize() * 5.8f;
    ImGui::PushStyleColor(ImGuiCol_Button, down ? Rgb(0xF2, 0x8C, 0x28, 0.9f) : color);
    if (ImGui::Button(waiting ? "press ..." : text[0] ? text : "-", ImVec2(w, 0.0f)))
        what = 1;
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemSpacing.x * 0.3f);
    ImGui::PushID("x");
    ImGui::BeginDisabled(!text[0]);
    if (ImGui::Button("x"))
        what = -1;
    ImGui::EndDisabled();
    ImGui::PopID();
    ImGui::PopStyleColor();
    return what;
}

void ControlsPage()
{
    static const ImVec4 kKey = Rgb(0x6A, 0x50, 0x3C), kPad = Rgb(0x2E, 0x48, 0x80);
    if (const char *token = s_wait == WAIT_PAD ? TerraPadCaptured() : nullptr) {
        if (s_wait == WAIT_PAD)
            TerraPadBind(s_wait_button, token);
        StopWaiting();
    }
    const bool columns = BeginColumns(2);
    Group("Controller");
    if (s_query.empty()) {
        if (TerraPadName()[0])
            ImGui::Text("%s", TerraPadName());
        else
            ImGui::TextDisabled("None connected");
        Note("Plug in or switch on whenever you like. The one you press a button on plays, "
             "the keyboard works beside it.");
    }
    int zone = TerraPadDeadzone();
    if (Slide("Dead zone of the stick", &zone, 0, 60, "%d %%",
              "How far the stick moves before Ark does. Higher if he walks by himself."))
        TerraPadSetDeadzone(zone);
    if (Action("Keyboard to the defaults", nullptr)) {
        keybinds_reset_player(1);
        keybinds_save();
    }
    if (Action("Controller to the defaults", nullptr))
        TerraPadDefaults();

    NextColumn(columns);
    Group("Buttons of the Super Nintendo");
    if (s_query.empty() && ImGui::BeginTable("buttons", 3, ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("");
        ImGui::TableSetupColumn("Keyboard");
        ImGui::TableSetupColumn("Controller");
        ImGui::TableHeadersRow();
        const bool *keys = SDL_GetKeyboardState(nullptr);
        for (int i = 0; i < TERRA_PAD_BUTTONS; i++) {
            const int key = KeyIndex(kTerraPadButton[i]);
            const SDL_Scancode code = key < 0 ? SDL_SCANCODE_UNKNOWN : keybinds_get_button(1, key);
            ImGui::PushID(i);
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::Text("%s  ", kTerraPadButton[i]);
            ImGui::TableNextColumn();
            ImGui::PushID("key");
            int what = Chip(code ? SDL_GetScancodeName(code) : "", s_wait == WAIT_KEY && s_wait_button == i,
                            code && keys[code], kKey);
            if (what > 0)
                StartWaiting(WAIT_KEY, i);
            else if (what < 0)
                SetKey(i, SDL_SCANCODE_UNKNOWN);
            ImGui::PopID();
            ImGui::TableNextColumn();
            ImGui::PushID("pad");
            const char *token = TerraPadBinding(i);
            what = Chip(TerraPadLabel(token), s_wait == WAIT_PAD && s_wait_button == i,
                        token[0] && TerraPadIsDown(token), kPad);
            if (what > 0)
                StartWaiting(WAIT_PAD, i);
            else if (what < 0)
                TerraPadBind(i, "");
            ImGui::PopID();
            ImGui::PopID();
        }
        ImGui::EndTable();
        Note("Click one and press what it should be; Escape leaves it as it is. "
             "The stick always walks, too.");
    }
    EndColumns(columns);
}

/* The hotkeys of the program (terra_keys.h) and the buttons of the controller
 * that do the same. */
void ShortcutsPage()
{
    static const ImVec4 kKey = Rgb(0x6A, 0x50, 0x3C), kPad = Rgb(0x2E, 0x48, 0x80);
    static const int kPadOf[] = {TERRA_PADKEY_MENU, TERRA_PADKEY_STATES, TERRA_PADKEY_BUG}; /* as TERRA_KEY_... */
    const bool all = s_query.empty();
    if (const char *token = s_wait == WAIT_PADKEY ? TerraPadCaptured() : nullptr) {
        TerraPadSetKey(s_wait_button, token);
        SaveSettings();
        StopWaiting();
    }
    if (all)
        Note("Click one and press the new key or button; Escape leaves it as it is. "
             "A key that another one had changes places with it.");
    if (!ImGui::BeginTable("hotkeys", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg))
        return;
    ImGui::TableSetupColumn("");
    ImGui::TableSetupColumn("Keyboard");
    ImGui::TableSetupColumn("Controller");
    ImGui::TableHeadersRow();
    for (int i = 0; i < TerraKeyCount(); i++) {
        if (!all && !Matches(TerraKeyLabel(i)))
            continue;
        ImGui::PushID(i);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s  ", TerraKeyLabel(i));
        ImGui::TableNextColumn();
        ImGui::PushID("key");
        const char *text = TerraKeyText(i);
        int what = Chip(text, s_wait == WAIT_HOTKEY && s_wait_button == i, false, kKey);
        if (what > 0)
            StartWaiting(WAIT_HOTKEY, i);
        else if (what < 0) {
            TerraKeyClear(i);
            SaveSettings();
        }
        ImGui::PopID();
        ImGui::TableNextColumn();
        if (i < IM_ARRAYSIZE(kPadOf)) {
            const int which = kPadOf[i];
            const char *token = TerraPadKey(which);
            ImGui::PushID("pad");
            what = Chip(TerraPadLabel(token), s_wait == WAIT_PADKEY && s_wait_button == which,
                        token[0] && TerraPadIsDown(token), kPad);
            if (what > 0)
                StartWaiting(WAIT_PADKEY, which);
            else if (what < 0) {
                TerraPadSetKey(which, "");
                SaveSettings();
            }
            ImGui::PopID();
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
    if (all && ImGui::Button("Hotkeys to the defaults")) {
        TerraKeyDefaults();
        TerraPadSetKey(TERRA_PADKEY_MENU, "R3");
        TerraPadSetKey(TERRA_PADKEY_STATES, "L3");
        TerraPadSetKey(TERRA_PADKEY_BUG, "");
        SaveSettings();
    }
    if (all)
        Note("Select + R on the controller opens the save state menu, too; Select + right stick rewinds.");
}

/* ── Developer tools ───────────────────────────────────────────────────── */
/* The current map and a field to name it (maps.txt). The engine has no place
 * names, so the map -> place list is built by playing and typing them in. */
void MapSection()
{
    const int map = TerraMapsCurrent();
    if (!Shown("Name of the current map"))
        return;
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
}

/*
 * Debug warp: jump to any map without playing there. Map 5 and map 2 are
 * entered like the script commands COP 17 / COP 18 do (terra_maps.h); the
 * presets are argument sets those commands use in the ROM ($D8:9BA2 and
 * $C1:8F1F). Closing the menu lets the game run, which applies the warp.
 */
void WarpSection()
{
    static int map = 5, x = 3088, y = 1600, entry = 1;
    if (!Shown("Warp to a map"))
        return;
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

    if (ImGui::Button("Map 5")) {
        map = 5; entry = 1; x = 3088; y = 1600;
    }
    ImGui::SetItemTooltip("Arguments of a COP 17 call at $D8:9BA2.");
    ImGui::SameLine();
    if (ImGui::Button("Map 2")) {
        map = 2; entry = 0; x = 2048; y = 544;
    }
    ImGui::SetItemTooltip("Arguments of a COP 18 call at $C1:8F1F.");
    ImGui::SameLine();
    if (ImGui::Button("Here")) {
        map = TerraMapsCurrent();
        TerraMapsEntryPoint(&x, &y);
    }
    ImGui::SetItemTooltip("Current map and the point where it was entered.");
    ImGui::SameLine();
    if (ImGui::Button("Warp") && map > 0) {
        TerraMapsWarp(map, x, y, entry);
        char msg[96];
        std::snprintf(msg, sizeof msg, "Warp to map %d (%d, %d)", map, x, y);
        snes_osd_push(msg, 2000);
        SetOpen(false);
    }
}

void MapPage()
{
    const bool columns = BeginColumns(2);
    Group("Map");
    MapSection();
    if (Check("Show map number", &s_settings.show_map,
              "Small badge with the map number in the corner, also with the menu closed."))
        SaveSettings();
    NextColumn(columns);
    Group("Warp");
    if (Action("List of all maps", "Every map with an entry point, by area. Go jumps there."))
        s_warp_open = true;
    WarpSection();
    EndColumns(columns);
}

void LogsPage()
{
    if (Action("Report a bug", "A text, a picture, the place and a save state go to the folder bugs."))
        StartBugReport();
    bool log = TerraItemLog() != nullptr;
    if (Check("Item log", &log, "Append every chest and gift to chest_log.txt."))
        TerraItemLogSetEnabled(log);
    bool trace = TerraCopTraceEnabled();
    if (Check("COP script tracer", &trace, "Log each new script command to cop_trace.log."))
        TerraCopTraceSetEnabled(trace);
    bool map_log = TerraMapsLogEnabled();
    if (Check("Map log", &map_log, "Append every map change to map_log.txt."))
        TerraMapsLogSetEnabled(map_log);
    Note("These are off again after a restart.");
}

void SavePage()
{
    if (Action("Save editor", "Items, gems and story flags, with a log of flag changes."))
        s_editor_open = true;
    if (Action("Read the seed file again", "After it was edited.", TerraSeedActive())) {
        TerraRunFlush();
        TerraSeedReload();
        TerraNewGameApplySeed();
        if (TerraSeedBadLines())
            snes_osd_push("The seed file has lines that cannot be read, see logs/", 6000);
        else
            snes_osd_push("Seed file read again", 2500);
    }
}

/* Not in the search. The menu shows it only where there is a plan. */
void TestsPage()
{
    if (s_query.empty() && TestPlanPage())
        StartBugReport();
}

/* ── The menu ──────────────────────────────────────────────────────────── */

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
int s_tab = 2;
int s_page[IM_ARRAYSIZE(kTabs)] = {0, 5, 8, 15};     /* the one last seen of each */
char s_search[48];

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

void Draw(const Page &page)
{
    s_path = page.path;
    s_path_shown = false;
    ImGui::PushID(page.path);
    page.draw();
    ImGui::PopID();
}

/* A button that asks first. */
bool Ask(const char *label, const char *question)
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

void DrawTabs()
{
    const ImGuiStyle &style = ImGui::GetStyle();
    const ImVec4 none(0, 0, 0, 0);
    for (int i = 0; i < IM_ARRAYSIZE(kTabs); i++) {
        const bool on = i == s_tab && !s_search[0];
        ImGui::PushStyleColor(ImGuiCol_Button, on ? style.Colors[ImGuiCol_ButtonActive] : none);
        if (i == s_tab && s_focus_bar) { /* keys and controller start here */
            ImGui::SetKeyboardFocusHere();
            s_focus_bar = false;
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
        if (s_pad_ready && !s_wait) {
            const int n = IM_ARRAYSIZE(kTabs);
            const int step = ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) -
                             ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false);
            if (step) {
                s_tab = (s_tab + step + n) % n;
                s_search[0] = 0;
                s_focus_bar = true;
            }
        }
        DrawTabs();
        ImGui::Separator();
        TestPlanBar();
        s_query = s_search;
        for (char &c : s_query)
            c = (char)std::tolower((unsigned char)c);
        if (s_query.empty()) {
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
        if (s_query.empty())
            Draw(kPages[s_page[s_tab]]);
        else
            for (const Page &page : kPages)
                Draw(page);
        s_query.clear();
        ImGui::EndChild();
        /* B closes, when it has nothing else to leave. */
        if (s_pad_ready && !s_wait && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) &&
            !ImGui::IsAnyItemActive() && ImGui::IsKeyReleased(ImGuiKey_GamepadFaceDown) && !s_b_busy)
            SetOpen(false);
        s_b_busy = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) || ImGui::IsAnyItemActive() || s_wait;
    }
    ImGui::End();
}

void TourEnter(bool down)
{
    SDL_Event e = {};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.windowID = SDL_GetWindowID(s_window);
    e.key.scancode = SDL_SCANCODE_RETURN;
    e.key.key = SDLK_RETURN;
    e.key.down = down;
    SDL_PushEvent(&e);
}

void TourPicture(const char *folder, const std::string &name, int w, int h)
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
    code_frames = s_code ? code_frames + 1 : 0;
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
            e.text.windowID = SDL_GetWindowID(s_window);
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
            e.motion.windowID = SDL_GetWindowID(s_window);
            e.motion.x = x;
            e.motion.y = y;
        } else {
            e.button.windowID = SDL_GetWindowID(s_window);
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
    s_arrange = again && std::getenv("TERRA_UI_TOUR_ARRANGE");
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

/* ── Window hit test ───────────────────────────────────────────────────── */

/* The host makes the outer 20 px of the client area a resize border (and the
 * whole window draggable with Ctrl) through SDL_SetWindowHitTest. Windows
 * then handles clicks there itself and SDL never reports them, which swallows
 * every click there. This replaces the host's callback with the same
 * rules while the menu is closed; while it is open, the whole window is the
 * overlay's. The window's own frame still resizes it. Must stay in step with
 * HitTestCallback in snesrecomp/runner/src/desktop/host_main.c. */
SDL_HitTestResult SDLCALL HitTest(SDL_Window *win, const SDL_Point *pt, void *)
{
    const int kBorder = TrackerShown() ? 6 : 20;    /* the lists begin there */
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

/* ── Bug report ────────────────────────────────────────────────────────── */

bool WantsText()
{
    ContextScope scope;
    return s_open && ImGui::GetIO().WantTextInput;
}

/* The game stops, a text field opens; the picture is taken with the next frame,
 * before the overlay draws into it. */
void StartBugReport()
{
    SetOpen(true);
    if (!s_open)
        return;
    s_bug = s_bug_new = true;
    s_bug_submit = false;
    s_bug_text[0] = 0;
}

/* Between two frames of the game: writes what OK sent off, once Enter is let
 * go (else the game would read it as START). */
void BugPoll()
{
    if (!s_bug || !s_bug_submit)
        return;
    const bool *keys = SDL_GetKeyboardState(nullptr);
    if (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER])
        return;
    char msg[160];
    TerraBugWrite(s_bug_text, msg, sizeof msg);
    snes_osd_push(msg, 4000);
    SetOpen(false);
}

/* ImGui breaks no lines: a line that gets too long ends at its last space. */
int BugWrap(ImGuiInputTextCallbackData *data)
{
    const float width = *(const float *)data->UserData;
    for (int from = 0; from < data->BufTextLen;) {
        const char *line = data->Buf + from;
        const char *end = (const char *)std::memchr(line, '\n', (size_t)(data->BufTextLen - from));
        if (!end)
            end = data->Buf + data->BufTextLen;
        if (ImGui::CalcTextSize(line, end).x > width) {
            int space = -1;
            for (const char *c = line; c < end; c++)
                if (*c == ' ') {
                    if (space >= 0 && ImGui::CalcTextSize(line, c).x > width)
                        break;
                    space = (int)(c - data->Buf);
                }
            if (space >= 0 && space + 1 < (int)(end - data->Buf)) {
                data->Buf[space] = '\n';
                data->BufDirty = true;
                from = space + 1;
                continue;
            }
        }
        from = (int)(end - data->Buf) + 1;
    }
    return 0;
}

void DrawBugWindow()
{
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    const float fs = ImGui::GetFontSize();
    const ImVec4 place = TrackerPicture();
    const float w = std::min(fs * 30.0f, place.z * 0.95f);
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + place.x + place.z * 0.5f, vp->Pos.y + place.y + place.w * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
    if (ImGui::Begin("Bug report", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextUnformatted("What went wrong?");
        if (s_bug_new || ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        s_bug_new = false;
        float width = ImGui::GetContentRegionAvail().x - 2 * ImGui::GetStyle().FramePadding.x -
                      ImGui::GetStyle().ScrollbarSize;
        const bool enter = ImGui::InputTextMultiline("##bug", s_bug_text, sizeof s_bug_text,
            ImVec2(-FLT_MIN, fs * 8.0f),
            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackEdit, BugWrap, &width);
        const bool empty = !s_bug_text[std::strspn(s_bug_text, " \r\n\t")];
        ImGui::BeginDisabled(empty || s_bug_submit);
        if (ImGui::Button("OK") || (enter && !empty))
            s_bug_submit = true;
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            SetOpen(false);
        ImGui::TextDisabled("Enter: new line, Ctrl+Enter: OK, Escape: cancel.");
        ImGui::TextDisabled("Saved with a picture, the place and a save state in bugs/.");
    }
    ImGui::End();
}

/* ── The code of a seed ────────────────────────────────────────────────── */

/* The names of the settings in this window, in their order there. */
const struct { const char *name, *label; } kCodeLabel[] = {
    {"random_start", "Where it begins"}, {"start_with_spear", "Start with the CrySpear"},
    {"start_with_box", "Start with the box"}, {"start_with_portal", "Start with the portal"},
    {"portal_near_start", "Portal near the start"}, {"start_continents", "Continents"}, {"start_gems", "Gems"},
    {"open_towers", "All towers open"}, {"skip_scenes", "Skip scenes"}, {"scale_enemies", "Strength of enemies"},
    {"starstones", "Starstones"}, {"time_bombs", "Time Bombs"}, {"skip_dryvale", "Skip holding them up in Dryvale"},
    {"shuffle_world", "Towers, continents, portal and box"}, {"greenland_jetty", "Jetty in Greenland"},
    {"shuffle_revivals", "Plants, birds, wind, animals and humans"}, {"shuffle_key_items", "Key items"},
    {"shuffle_quest_items", "Quest items"}, {"shuffle_gifts", "Gifts"}, {"shuffle_magirocks", "Magirocks"},
    {"progressive_weapons", "Progressive weapons"}, {"progressive_armor", "Progressive armor"},
    {"strong_weapons", "RocSpear: every weapon breaks rocks"}, {"growth_checks", "Checks of grown towns"},
    {"town_quest_items", "Quest items of towns"}, {"airfields_need_plans", "Airfields need the plans"},
    {"towns_fully_grown", "Towns are fully grown"},
    {"loire_needs_vote", "Loire only needs a vote"}, {"shopsanity", "Weapons and armor in shops"},
    {"shop_rings", "Rings in shops"}, {"ring_magirocks", "Rings cost Magirocks"},
    {"rings_without_gems", "Magic shops take no gems"}, {"shop_prices", "Prices"},
    {"excluded_checks", "Excluded checks"},
};

void CodeSettings(const TerraRandoSettings &settings)
{
    if (!ImGui::BeginTable("settings", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg))
        return;
    for (const auto &line : kCodeLabel) {
        static char value[TERRA_RANDO_VALUE];
        value[0] = 0;
        for (int i = 0; i < TerraRandoSettingCount(); i++)
            if (std::strcmp(TerraRandoSettingName(i), line.name) == 0)
                TerraRandoSettingGet(&settings, i, value, sizeof value);
        std::string shown = value;
        if (std::strcmp(line.name, "random_start") == 0) {
            shown = shown == "all" ? "Random: anywhere" : shown == "underworld" ? "Random: Underworld" : shown;
            for (int i = 0; i < TerraRandoStartCount(); i++)
                if (shown == TerraRandoStartId(i))
                    shown = TerraRandoStartLabel(i);
        } else if (std::strcmp(line.name, "excluded_checks") == 0 && shown != "none") {
            shown = std::to_string(1 + std::count(shown.begin(), shown.end(), ','));
        }
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", line.label);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(shown.c_str());
    }
    ImGui::EndTable();
}

int ReadCode(const char *text, TerraRandoSettings *settings, int *version)
{
    char number[TERRA_NUMBER_SIZE];
    return TerraRandoCodeRead(text, settings, number, version);
}

/* What is in the clipboard, if it is a code; also one of another version. */
bool PasteCode(bool any)
{
    char *text = SDL_GetClipboardText();
    TerraRandoSettings settings;
    int version;
    const std::string code = Trimmed(text ? text : "");
    SDL_free(text);
    const bool take = !code.empty() && code.size() < sizeof s_code_text &&
                      (any || ReadCode(code.c_str(), &settings, &version) != TERRA_CODE_BAD);
    if (take)
        std::snprintf(s_code_text, sizeof s_code_text, "%s", code.c_str());
    return take;
}

/* Between two frames of the game, once the keys are let go: it would take
 * them for START or A. */
void CodePoll()
{
    if (!s_code)
        return;
    if (!TerraNewGameWaiting()) {
        SetOpen(false);
        return;
    }
    const bool *keys = SDL_GetKeyboardState(nullptr);
    if (!s_code_submit || keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER] || PadDown())
        return;
    s_code_submit = false;
    if (!StartCode(s_code_text))    /* it has said why */
        return;
    if (IsCode(s_seed_name))
        s_seed_name[0] = 0;
    SetOpen(false);
}

/* "Enter Seed": a code is typed or pasted, and its settings are shown before it starts. */
void DrawCodeWindow()
{
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    const float fs = ImGui::GetFontSize();
    const ImVec4 place = TrackerPicture();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + place.x + place.z * 0.5f, vp->Pos.y + place.y + place.w * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(fs * 32.0f, place.z * 0.95f), 0.0f));
    if (ImGui::Begin("Enter seed", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings)) {
        TerraRandoSettings settings;
        int version = 0;
        const bool empty = Trimmed(s_code_text).empty();
        int got = ReadCode(s_code_text, &settings, &version);
        if (s_code_new && got != TERRA_CODE_OK)
            ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-FLT_MIN);
        const bool enter = ImGui::InputTextWithHint("##code", "TF-XXXXX-XXXXX-XXXXX-XXXXX", s_code_text, sizeof s_code_text,
                                                    ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::Button("Paste"))
            PasteCode(true);
        ImGui::SameLine();
        got = ReadCode(s_code_text, &settings, &version);
        if (s_code_new && got == TERRA_CODE_OK) {   /* it was in the clipboard: A starts it */
            ImGui::SetKeyboardFocusHere();
            ImGui::SetNavCursorVisible(true);       /* A does nothing before */
        }
        s_code_new = false;
        ImGui::BeginDisabled(got != TERRA_CODE_OK || s_code_submit);
        if (ImGui::Button("Start") || (enter && got == TERRA_CODE_OK))
            s_code_submit = true;
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            SetOpen(false);
        ImGui::PushTextWrapPos(0.0f);
        if (got == TERRA_CODE_VERSION)
            ImGui::TextColored(Rgb(0xFF, 0x60, 0x50), "This seed was made by version 0.%d, this is 0.%d. "
                               "Another version would put the items elsewhere.", version, TERRA_RANDO_VERSION);
        else if (got == TERRA_CODE_BAD && !empty)
            ImGui::TextColored(Rgb(0xFF, 0x60, 0x50), "This is no complete seed code.");
        else if (empty)
            ImGui::TextDisabled("The code holds the seed and its settings. Your own settings stay as they are.");
        if (got == TERRA_CODE_OK && g_terra_enemies)
            ImGui::TextColored(Rgb(0xFF, 0xC0, 0x50), "\"Random enemies\" is on here. That is not part of the code: "
                               "in a race everybody needs the same.");
        ImGui::PopTextWrapPos();
        if (got == TERRA_CODE_OK) {
            ImGui::SeparatorText("Settings of this seed");
            ImGui::BeginChild("##settings", ImVec2(0.0f, place.w * 0.45f), ImGuiChildFlags_NavFlattened);
            CodeSettings(settings);
            ImGui::EndChild();
        }
        /* B closes, when it has nothing else to leave. */
        if (s_pad_ready && !ImGui::IsAnyItemActive() && ImGui::IsKeyReleased(ImGuiKey_GamepadFaceDown) && !s_b_busy)
            SetOpen(false);
        s_b_busy = ImGui::IsAnyItemActive();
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
    s_open = s_focus_bar = open;
    if (!open) {
        s_bug = s_code = s_code_submit = s_arrange = false;
        TerraSoundPreviewStop();
    }
    StopWaiting();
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

/* The keys of the first player's SNES buttons steer the overlay as well. */
void FromSnesKeys(SDL_Event *e)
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

/* The menu is closed: clicks and the wheel over the locations are theirs. */
static int ForTracker(const SDL_Event &e)
{
    if (!s_ctx || !s_platform_ready || !TrackerShown() || !IsMouse(e))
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
    if (TerraWindowEvent(&e, s_window))
        return 1;

    /* A check gets another name: everything goes there, the menu may be closed. */
    if (ChecklistRenaming()) {
        const bool ours = IsMouse(e) || IsKey(e) || e.type == SDL_EVENT_TEXT_INPUT;
        if (ours && s_ctx && s_platform_ready && !(e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)) {
            ContextScope scope;
            ImGui_ImplSDL3_ProcessEvent(&e);
        }
        return ours;
    }

    /* The next key is the new hotkey. */
    if (s_open && s_wait == WAIT_HOTKEY && e.type == SDL_EVENT_KEY_DOWN) {
        if (e.key.repeat || e.key.scancode == SDL_SCANCODE_GRAVE)
            return 1;
        if (e.key.key != SDLK_ESCAPE) {
            if (!TerraKeySet(s_wait_button, &e))
                return 1; /* a modifier: the key comes next */
            SaveSettings();
        }
        StopWaiting();
        return 1;
    }

    /* While a bug is written down, every key belongs to the text. */
    if (!s_bug) {
        /* The bug report's key: it never reaches the game. */
        if (TerraKeyIs(TERRA_KEY_BUG, &e) && !(s_ctx && WantsText())) {
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat)
                StartBugReport();
            return 1;
        }
        /* ^ or the menu's key toggles. */
        if (IsKey(e) && (e.key.scancode == SDL_SCANCODE_GRAVE || TerraKeyIs(TERRA_KEY_MENU, &e))) {
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat)
                SetOpen(!s_open);
            return 1;
        }
    }
    if (!s_open) {
        /* Else the Enter that closed a window would count as held in the next one. */
        if (e.type == SDL_EVENT_KEY_UP && s_ctx && s_platform_ready) {
            ContextScope scope;
            ImGui_ImplSDL3_ProcessEvent(&e);
        }
        return ForTracker(e);
    }

    bool popup_open = false;
    bool wants_keyboard = false;
    if (s_ctx) {
        ContextScope scope;
        popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
        wants_keyboard = ImGui::GetIO().WantCaptureKeyboard;
        if (IsKey(e) && s_settings.pause && !s_wait && !s_bug && !ImGui::GetIO().WantTextInput)
            FromSnesKeys(&e);
    }

    /* The next key is the new one for a button. */
    if (s_wait && e.type == SDL_EVENT_KEY_DOWN) {
        if (s_wait == WAIT_KEY && e.key.scancode != SDL_SCANCODE_ESCAPE)
            SetKey(s_wait_button, e.key.scancode);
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
    if (s_ctx && s_platform_ready && !(e.type == SDL_EVENT_KEY_DOWN && e.key.repeat)) {
        ContextScope scope;
        ImGui_ImplSDL3_ProcessEvent(&e);
    }

    if (IsMouse(e))
        return 1; /* the host's double-click and Ctrl+wheel stay out of the menu */
    if (IsKey(e) || e.type == SDL_EVENT_TEXT_INPUT)
        return s_settings.pause || wants_keyboard || s_bug || s_code;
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
    if (menu && !s_bug && !renaming)
        SetOpen(!s_open);
    if (bug && !s_bug && !renaming)
        StartBugReport();
    if (states && !s_open && !renaming && s_window)
        TerraKeyOpenStates(SDL_GetWindowID(s_window));
    const bool want = (s_open && (s_settings.pause || s_bug || s_code)) || renaming;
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

extern "C" void TerraUiLoadSettings(void)
{
    static bool loaded;
    if (!loaded) {
        LoadSettings();
        TerraWideSetEnabled(s_settings.widescreen);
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
            TerraRandoCheckStart(&s_settings.rando);
    }
    TerraSeedLoad();
    TerraStateLoad();
    TerraWorldInit();
    TerraNewGameApplySeed();
    TerraSignSetLevels(s_settings.area_levels);
    /* Dev switch TERRA_DEV_LOGS=1: map and flag logs on from the start, for
     * runs without the overlay (the COP tracer has TERRA_COP_TRACE). */
    const char *logs = std::getenv("TERRA_DEV_LOGS");
    if (logs && logs[0] == '1') {
        TerraMapsLogSetEnabled(true);
        TerraFlagLogSetEnabled(true);
    }
    TerraPadStart();
    TerraLookSet(s_settings.ark_look, s_settings.ark_colors);
    TerraLookSpearSet(s_settings.spear, s_settings.spear_color);
    TerraMusicSet(s_settings.music, s_settings.music_number);
    TerraGearSetAutoEquip(s_settings.auto_equip);
    TerraSkipSetLevelText(s_settings.skip_level_text);
    TerraPauseSetEnabled(s_settings.save_and_quit);
    TerraPauseSetStay(s_settings.quit_to_start);
    TerraSpeedSetEnabled(s_settings.less_slowdown);
    TerraDiscordSetEnabled(s_settings.discord);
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

extern "C" bool TerraUiStartRandomizer(void)
{
    return StartRandomizer(TerraUiSeedName());
}

extern "C" void TerraUiEnterSeed(void)
{
    SetOpen(true);
    if (!s_open)
        return;
    s_code = s_code_new = true;
    s_code_submit = false;
    s_code_text[0] = 0;
    /* Developer switch TERRA_ENTER_SEED=<text>: stands in for the clipboard. */
    if (const char *text = std::getenv("TERRA_ENTER_SEED"))
        std::snprintf(s_code_text, sizeof s_code_text, "%s", text);
    else
        if (!PasteCode(false) && IsCode(s_seed_name))       /* typed in at the wrong place */
            std::snprintf(s_code_text, sizeof s_code_text, "%s", s_seed_name);
}

extern "C" const char *TerraUiSeedName(void)
{
    return IsCode(s_seed_name) ? "" : s_seed_name;     /* a code is for "Enter Seed" */
}

extern "C" void TerraUiShutdown(void)
{
    /* GL objects go with the host's context; settings are saved on change. */
    s_open = false;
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
    if (!window || window != s_window)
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
    if (!s_open)
        s_pad_ready = false;
    static const bool tour = std::getenv("TERRA_UI_TOUR") != nullptr;
    TrackerFitWindow(window);
    if (TrackerKeepWindow(window))
        SaveSettings();
    if (!s_open && !s_settings.show_map && !tour && !TrackerShown() && !ChecklistRenaming())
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

    /* The controller counts while the game does not read it, and only after
     * the button that brought the player here was let go. */
    ImGuiIO &io = ImGui::GetIO();
    s_pad_ready = s_open && (s_settings.pause || s_code) && !s_wait && (s_pad_ready || !PadDown());
    /* The host keeps the device events to itself. */
    static unsigned changes;
    if (changes != TerraPadChanges()) {
        changes = TerraPadChanges();
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
    }
    if (s_pad_ready)
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    else
        io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (s_bug) {
        if (s_bug_new) { /* nothing of the overlay is in the back buffer yet */
            const ImVec4 place = TrackerPicture();
            const float scale = io.DisplaySize.x > 0 ? (float)w / io.DisplaySize.x : 1.0f;
            TerraBugPicture((int)(place.x * scale), (int)(place.y * scale), (int)(place.z * scale),
                            (int)(place.w * scale), w, h);
        }
        DrawBugWindow();
    } else if (s_open && s_code) {
        DrawCodeWindow();
    } else if (s_open && s_arrange && Playing()) {
        if (TrackerArrange(&s_arrange))
            SaveSettings();
    } else if (s_open) {
        DrawMenu();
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
    if (TrackerDraw(Playing(), s_open || ChecklistRenaming()))
        SaveSettings();
    if (ChecklistRenaming()) {
        const ImVec4 place = TrackerPicture();
        ChecklistRenameDraw(place.x + place.z * 0.5f, place.y + place.w * 0.5f, place.z);
    }
    if (s_settings.show_map)
        DrawMapBadge();
    static const bool metrics = std::getenv("TERRA_UI_METRICS") != nullptr;
    if (metrics)
        ImGui::ShowMetricsWindow();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    Tour(w, h);
}
