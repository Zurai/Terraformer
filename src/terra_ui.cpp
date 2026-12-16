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
 * which would swallow every click on the menu bar; see HitTest below.
 *
 * Developer switches: TERRA_UI_OPEN=1 opens the menu with the first frame,
 * TERRA_UI_OPEN=map once a game map (not 0 or 1, the intro) is loaded for a second,
 * e.g. after loading a save state (testing, automation); TERRA_UI_METRICS=1 adds ImGui's Metrics/Debugger
 * window (window list, popups, input and debug log). TERRA_NEW_GAME=normal or
 * =<seed name> answers the question at a new game at once.
 */

#include "terra_ui.h"

#include "desktop/sdl_compat.h" /* first: keybinds.h wants SDL by this way */
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"
#include "imgui_internal.h" /* ClosePopupsExceptModals, SetNavID */
#include "terra_editor.h"

extern "C" {
#include "common_rtl.h"
#include "keybinds.h"
#include "snes_osd.h"
#include "terra_cop_trace.h"
#include "terra_look.h"
#include "terra_speed.h"
#include "terra_maps.h"
#include "terra_newgame.h"
#include "terra_rando.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_run.h"
#include "terra_shop.h"
#include "terra_story.h"
#include "terra_revive.h"
#include "terra_star.h"
#include "terra_tower.h"
#include "terra_world.h"
}

namespace {

const char kIniPath[] = "randomizer.ini";
const char kFontPath[] = "assets/fonts/LatoLatin-Regular.ttf";
const float kBaseFontPx = 18.0f;

struct Settings {
    TerraRandoSettings rando = {}; /* for new games */
    bool pause = true;
    bool armor_colors = true; /* Ark in the colors of his armor */
    bool less_slowdown = true; /* fast ROM access (terra_speed.h) */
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
bool s_focus_bar;             /* the bar was just opened */
bool s_open_on_first_frame;    /* TERRA_UI_OPEN=1: open as soon as a frame is drawn */
bool s_open_on_map;           /* TERRA_UI_OPEN=map: open once a real map is loaded */
bool s_hit_test_installed;
bool s_editor_open;           /* Debug > Save Editor */
bool s_warp_open;             /* Debug > Warp window */
bool s_rando_open;            /* Randomizer > Settings for new games */
bool s_pad_ready;             /* the controller was let go since the overlay took over */
char s_seed_name[32];         /* typed in for the next new game, "" = random */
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
    std::fprintf(f, "# Terranigma Randomizer overlay settings, written by the game.\n"
                    "# Settings of new randomizer games\n"
                    "[Randomizer]\n");
    for (int i = 0; i < TerraRandoSettingCount(); i++) {
        char value[32];
        TerraRandoSettingGet(&s_settings.rando, i, value, sizeof value);
        std::fprintf(f, "%s = %s\n", TerraRandoSettingName(i), value);
    }
    std::fprintf(f,
        "\n"
        "[Enhancements]\n"
        "ArmorColors = %d\n"
        "LessSlowdown = %d\n"
        "\n"
        "[Menu]\n"
        "PauseWhileOpen = %d\n"
        "ShowMapNumber = %d\n"
        "# UI scale in percent, 0 = follow the window size\n"
        "Scale = %d\n",
        s_settings.armor_colors ? 1 : 0, s_settings.less_slowdown ? 1 : 0, s_settings.pause ? 1 : 0,
        s_settings.show_map ? 1 : 0, s_settings.scale_pct);
    std::fclose(f);
}

void LoadSettings()
{
    TerraRandoDefaults(&s_settings.rando);
    FILE *f = std::fopen(kIniPath, "r");
    if (!f)
        return;
    char line[256];
    while (std::fgets(line, sizeof line, f)) {
        char key[64], text[64];
        if (std::sscanf(line, " %63[A-Za-z_] = %63s", key, text) != 2)
            continue;
        const int value = std::atoi(text);
        if (!std::strcmp(key, "PauseWhileOpen"))      s_settings.pause = value != 0;
        else if (!std::strcmp(key, "ArmorColors"))    s_settings.armor_colors = value != 0;
        else if (!std::strcmp(key, "LessSlowdown"))   s_settings.less_slowdown = value != 0;
        else if (!std::strcmp(key, "ShowMapNumber"))  s_settings.show_map = value != 0;
        else if (!std::strcmp(key, "Scale"))          s_settings.scale_pct = std::clamp(value, 0, 400);
        else TerraRandoSettingSet(&s_settings.rando, key, text);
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

void SetOpen(bool open);

/* ── Randomizer: settings ──────────────────────────────────────────────── */

void Tip(const char *text)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", text);
}

bool Check(const char *label, bool *value, const char *tip)
{
    const bool changed = ImGui::Checkbox(label, value);
    Tip(tip);
    return changed;
}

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
    if (ImGui::BeginCombo("Start", now.c_str(), ImGuiComboFlags_HeightLarge)) {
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
    Tip("Where a new game begins. On the overworld Ark has the continent he stands\n"
        "on, and needs the ship, South America and the portal to reach Crysta.");
    return changed;
}

/* The settings for new games; shown in the menu and in the question. */
void RandoSettings()
{
    TerraRandoSettings *r = &s_settings.rando;
    bool changed = false;
    ImGui::PushItemWidth(ImGui::GetFontSize() * 18.0f);

    ImGui::SeparatorText("Shuffle");
    changed |= Check("Towers, continents, portal and box", &r->shuffle_world,
                     "The ends of the towers give anything; the continents, the portal and\n"
                     "the box are items to be found. Off: the story stays as it is and the\n"
                     "game begins in Ark's bed.");
    ImGui::BeginDisabled(!r->shuffle_world);
    changed |= Check("Plants, birds, wind, animals and humans", &r->shuffle_revivals,
                     "What Ark revives on the surface is an item as well, and the five deeds that\n"
                     "revive it (Ra Tree, Grecliff, Windvale, Zue, Eklemata) give anything.\n"
                     "Jungles stay shut without plants, towns without humans. Ship and airplane\n"
                     "are items, too. The airplane starts and lands at an airfield with A,\n"
                     "L goes down, R up.");
    ImGui::BeginDisabled(!r->shuffle_revivals);
    changed |= Check("Key items", &r->shuffle_key_items,
                     "Giant Leaves, Ra Dewdrop, Sharp Claws, Snowgrass Leaf, Holy Seal,\n"
                     "Protect Bell, Dog Whistle, Tower Key, Engagement Ring, Air Herb,\n"
                     "Magic Anchor and Sewer Key can be anywhere. The others stay\n"
                     "where they are.");
    changed |= ImGui::SliderInt("Starstones", &r->starstones, 0, 5, r->starstones ? "%d of 5" : "Off",
                                ImGuiSliderFlags_AlwaysClamp);
    Tip("The goal. The five Starstones can be anywhere, and whoever had one gives\n"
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
    changed |= ImGui::Combo("Time Bombs", &r->time_bombs, kBombs, 3);
    Tip("The seven bombs for the computers of the airship. As items they can be\n"
        "anywhere, the last switch in the Labtower then wants all seven, too, and\n"
        "small money chests give way to them.");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    changed |= Check("Magirock crystals", &r->shuffle_magirocks,
                     "The free-standing crystals give anything, Magirocks can be in any chest.");
    changed |= Check("NPC gifts", &r->shuffle_gifts, "Six pieces of equipment that people hand out.");
    static const char *const kShops[] = {"Off", "Gear only, healing items stay", "All wares"};
    changed |= ImGui::Combo("Shops", &r->shuffle_shops, kShops, 3);
    Tip("Wares change places among the shops and keep their price. S.Bulbs stay\n"
        "where they are, rings and pins stay in magic shops.");

    ImGui::SeparatorText("Enemies");
    static const char *const kScale[] = {"As in the vanilla game", "Never above Ark's level",
                                         "Always at Ark's level"};
    changed |= ImGui::Combo("Strength", &r->scale_enemies, kScale, 3);
    Tip("Never above: enemies of a late area come down to what Ark can handle with\n"
        "his level and gear, so a game can begin anywhere.\n"
        "Always at: those of early areas come up as well. EXP changes with them,\n"
        "gems do not.");

    ImGui::SeparatorText("Start");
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
                     "to get there. On: it stands next to the start and is open.");
    changed |= ImGui::SliderInt("Continents", &r->start_continents, 0, 5, "%d", ImGuiSliderFlags_AlwaysClamp);
    Tip("This many continents are there from the start, besides the one Ark stands on.");
    ImGui::EndDisabled();
    if (ImGui::InputInt("Gems", &r->start_gems, 100, 1000)) {
        r->start_gems = std::clamp(r->start_gems, 0, 7999);
        changed = true;
    }
    Tip("In the purse from the start, up to 7999.");

    ImGui::SeparatorText("Story");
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
    ImGui::Spacing();
    if (ImGui::Button("Defaults")) {
        TerraRandoDefaults(r);
        changed = true;
    }
    ImGui::PopItemWidth();
    if (changed)
        SaveSettings();
}

void RandoWindow()
{
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin("Randomizer settings for new games", &s_rando_open,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 15.0f);
        ImGui::InputTextWithHint("Seed", "random", s_seed_name, sizeof s_seed_name);
        Tip("For the next new game. The same seed and settings give the same game, e.g. for a race.\n"
            "Empty: a new one every time.");
        RandoSettings();
    }
    ImGui::End();
}

/* ── Randomizer: new game ──────────────────────────────────────────────── */

void SpoilerPath(uint32_t id, char *out, size_t size)
{
    std::snprintf(out, size, "%s/%08X-spoiler.txt", TERRA_SEED_DIR, (unsigned)id);
}

/* Makes the seed and lets the save screen go on with it. */
bool StartRandomizer(std::string name)
{
    while (!name.empty() && name.back() == ' ')
        name.pop_back();
    name.erase(0, std::min(name.find_first_not_of(' '), name.size()));
    if (name.empty())
        name = std::to_string(std::random_device{}() & 0x7FFFFFFF);
    const uint32_t id = TerraRandoSeedId(&s_settings.rando, name.c_str());
    char seed[64], spoiler[64];
    TerraSeedPathOf(id, seed, sizeof seed);
    SpoilerPath(id, spoiler, sizeof spoiler);
    SDL_CreateDirectory(TERRA_SEED_DIR);
    char error[128] = "";
    if (!TerraRandoGenerate(&s_settings.rando, name.c_str(), seed, spoiler, error, sizeof error)) {
        std::fprintf(stderr, "[terra] no seed: %s\n", error);
        std::fflush(stderr);
        char msg[160];
        std::snprintf(msg, sizeof msg, "No seed: %s", error);
        snes_osd_push(msg, 8000);
        return false;
    }
    s_seed_name[0] = 0;
    TerraNewGameStart(id);
    return true;
}

/* TERRA_NEW_GAME: answers by itself. */
void AutoAnswer()
{
    static const char *const answer = std::getenv("TERRA_NEW_GAME");
    if (!answer || !answer[0] || !TerraNewGameWaiting())
        return;
    if (std::strcmp(answer, "normal") == 0 || !StartRandomizer(answer))
        TerraNewGameStart(0);
}

/* ── Randomizer: menu ──────────────────────────────────────────────────── */

const char kForeignSeed[] = "seed.txt";

/* Gives the running game the seed in seed.txt, e.g. a save state from before
 * every save had its own. */
void AdoptSeedFile()
{
    std::string text;
    if (FILE *f = std::fopen(kForeignSeed, "rb")) {
        char buf[4096];
        for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;)
            text.append(buf, n);
        std::fclose(f);
    }
    uint32_t id = 0x811C9DC5u; /* FNV-1a of the file */
    for (unsigned char c : text)
        id = (id ^ c) * 0x01000193u;
    id += id == 0;
    char path[64];
    TerraSeedPathOf(id, path, sizeof path);
    SDL_CreateDirectory(TERRA_SEED_DIR);
    FILE *f = std::fopen(path, "wb");
    if (!f)
        return;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    TerraNewGameAdopt(id);
}

void RandomizerMenu()
{
    if (!ImGui::BeginMenu("Randomizer"))
        return;
    const bool playing = TerraMapsCurrent() > 1 && TerraMapsCurrent() != 4;
    if (TerraSeedFixed())
        ImGui::Text("Every game uses %s", TerraSeedPath());
    else if (!playing)
        ImGui::TextDisabled("No game running");
    else if (TerraSeedActive())
        ImGui::Text("Seed: %s", TerraSeedName());
    else if (TerraSeedId())
        ImGui::TextColored(Rgb(0xFF, 0x60, 0x50), "%s is missing", TerraSeedPath());
    else
        ImGui::TextDisabled("Normal game");
    if (playing && TerraSeedActive()) {
        const TerraRunStats *run = TerraRunGet();
        char time[16];
        int done, all;
        TerraRunTime(time, sizeof time);
        TerraRunChecks(&done, &all);
        ImGui::TextDisabled("Time %s, checks %d/%d, deaths %u, jumps %u", time, done, all,
                            (unsigned)run->deaths, (unsigned)run->jumps);
    }
    ImGui::Separator();
    ImGui::MenuItem("Settings for new games", nullptr, &s_rando_open);
    ImGui::SetItemTooltip("They count for the next new game; a running one keeps its own.\n"
                          "\"New Game\" on the save screen asks: normal or randomizer.");
    if (playing && TerraSeedActive() && !TerraSeedFixed()) {
        if (ImGui::MenuItem("Open spoiler log")) {
            char path[64];
            SpoilerPath(TerraSeedId(), path, sizeof path);
            const char *base = SDL_GetBasePath();
            SDL_OpenURL((std::string(base ? base : "") + path).c_str());
        }
        ImGui::SetItemTooltip("Opens a text file with everything. Not on stream!");
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Go to Crysta", nullptr, false, TerraStoryCanWarp())) {
        TerraStoryWarpToCrysta();
        SetOpen(false);
    }
    ImGui::SetItemTooltip("Back to the village, e.g. when Ark is stuck.");
    if (TerraSeedStart()) {
        if (ImGui::MenuItem("Go to the start", nullptr, false, TerraStoryCanWarp())) {
            TerraStoryWarpToStart();
            SetOpen(false);
        }
        ImGui::SetItemTooltip("Back to where this seed began.");
    }
    if (playing && !TerraSeedFixed() && !TerraSeedId() && SDL_GetPathInfo(kForeignSeed, nullptr)) {
        ImGui::Separator();
        if (ImGui::MenuItem("Use seed.txt for this game"))
            AdoptSeedFile();
        ImGui::SetItemTooltip("For save states from before every save had its own seed.");
    }
    ImGui::EndMenu();
}

void EnhancementsMenu()
{
    if (!ImGui::BeginMenu("Enhancements"))
        return;
    if (Toggle("Armor changes Ark's colors", &s_settings.armor_colors,
               "Every armor has its own colors for trousers, shoulders and boots.")) {
        TerraLookSetEnabled(s_settings.armor_colors);
        SaveSettings();
    }
    if (Toggle("Less slowdown", &s_settings.less_slowdown,
               "The game gets a faster CPU than the console's and so drops no frames,\n"
               "above all in the last fight.")) {
        TerraSpeedSetEnabled(s_settings.less_slowdown);
        SaveSettings();
    }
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
    if (ImGui::MenuItem("Reload seed file", nullptr, false, TerraSeedActive())) {
        TerraSeedReload();
        TerraStoryInit();
        TerraTowerInit();
        TerraReviveInit();
        TerraStarInit();
        TerraShopInit();
        snes_osd_push("Seed file read again", 2500);
    }
    ImGui::SetItemTooltip("After %s was edited.", TerraSeedPath());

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
    if (s_focus_bar) { /* keys and controller start at the first menu */
        ImGuiWindow *bar = ImGui::GetCurrentWindow();
        ImGui::FocusWindow(bar);
        ImGui::SetNavID(bar->GetID("Randomizer"), ImGuiNavLayer_Menu, 0, ImRect());
        ImGui::SetNavCursorVisible(true);
        s_focus_bar = false;
    }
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
    s_open = s_focus_bar = open;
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

/* Any button down on any controller the host has open. */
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

extern "C" int TerraUiHandleEvent(const SDL_Event *event)
{
    SDL_Event e = *event;

    /* ^ or Insert toggles; the key never reaches the game. */
    if (IsKey(e) && (e.key.scancode == SDL_SCANCODE_GRAVE || e.key.scancode == SDL_SCANCODE_INSERT)) {
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat)
            SetOpen(!s_open);
        return 1;
    }
    if (!s_open) {
        if (s_platform_ready && (e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_GAMEPAD_REMOVED)) {
            ContextScope scope;
            ImGui_ImplSDL3_ProcessEvent(&e); /* it keeps a list */
        }
        return 0;
    }

    bool popup_open = false;
    bool wants_keyboard = false;
    if (s_ctx) {
        ContextScope scope;
        popup_open = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
        wants_keyboard = ImGui::GetIO().WantCaptureKeyboard;
        if (IsKey(e) && s_settings.pause && !ImGui::GetIO().WantTextInput)
            FromSnesKeys(&e);
    }

    /* Escape closes the bar; with a menu dropped down it closes that first. */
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
        return s_settings.pause || wants_keyboard;
    return 0; /* window, device and quit events are the host's */
}

extern "C" int TerraUiPollPause(int paused)
{
    AutoAnswer();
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
    TerraMapsLoad();
    static bool rando_ready;
    if (!rando_ready) { /* before anything below patches the ROM */
        std::vector<uint8_t> rom(0x400000);
        for (uint32_t bank = 0; bank < 0x40; bank++)
            std::memcpy(&rom[bank << 16], RomPtr(0xC00000u | bank << 16), 0x10000);
        rando_ready = TerraRandoInit(rom.data(), rom.size(), TerraMapsName);
    }
    TerraSeedLoad();
    TerraStateLoad();
    TerraWorldInit();
    TerraStoryInit();
    TerraTowerInit();
    TerraReviveInit();
    TerraStarInit();
    TerraShopInit();
    TerraRunInit();
    /* Dev switch TERRA_DEV_LOGS=1: map and flag logs on from the start, for
     * runs without the overlay (the COP tracer has TERRA_COP_TRACE). */
    const char *logs = std::getenv("TERRA_DEV_LOGS");
    if (logs && logs[0] == '1') {
        TerraMapsLogSetEnabled(true);
        TerraFlagLogSetEnabled(true);
    }
    LoadSettings();
    TerraLookSetEnabled(s_settings.armor_colors);
    TerraSpeedSetEnabled(s_settings.less_slowdown);
    EnsureContext();
    const char *open = std::getenv("TERRA_UI_OPEN");
    s_open_on_first_frame = open && open[0] == '1';
    s_open_on_map = open && std::strcmp(open, "map") == 0;
    char msg[160];
    if (TerraSeedActive())
        std::snprintf(msg, sizeof msg, "Every game uses %s - ^ for menu", TerraSeedPath());
    else
        std::snprintf(msg, sizeof msg, "Terranigma Randomizer - ^ for menu");
    snes_osd_push(msg, 5000);
}

extern "C" bool TerraUiStartRandomizer(void)
{
    return StartRandomizer(s_seed_name);
}

extern "C" const char *TerraUiSeedName(void)
{
    return s_seed_name;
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
    if (!s_open)
        s_pad_ready = false;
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

    /* The controller counts while the game does not read it, and only after
     * the button that brought the player here was let go. */
    ImGuiIO &io = ImGui::GetIO();
    s_pad_ready = s_open && s_settings.pause && (s_pad_ready || !PadDown());
    if (s_pad_ready)
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    else
        io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (s_open) {
        DrawMenuBar();
        if (s_rando_open)
            RandoWindow();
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
