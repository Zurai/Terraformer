/* The overlay: starts games with a seed, and the window for its code, see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

#include "terra_checklist.h"
#include "terra_tracker.h"

extern "C" {
#include "common_rtl.h"
#include "snes_osd.h"
#include "terra_enemy.h"
#include "terra_file.h"
#include "terra_newgame.h"
#include "terra_run.h"
#include "terra_seed.h"
}

namespace ui {

char g_seed_name[TERRA_CODE_SIZE];
bool g_code, g_code_submit;
static bool s_code_new;              /* the window has just opened */
static char s_code_text[TERRA_CODE_SIZE];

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

/* ── Randomizer: new game ──────────────────────────────────────────────── */

static void SpoilerPath(uint32_t id, char *out, size_t size)
{
    std::snprintf(out, size, "%s/%08X-spoiler.txt", TERRA_SEED_DIR, (unsigned)id);
}

/* Makes the seed and lets the save screen go on with it. */
static bool StartSeed(const TerraRandoSettings &settings, const std::string &number)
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
    if (!StartSeed(g_settings.rando, NewNumber(name)))
        return false;
    g_seed_name[0] = 0;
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

/* ── This game ─────────────────────────────────────────────────────────── */

const char kForeignSeed[] = "seed.txt";

/* Gives the running game the seed in seed.txt, e.g. a save state from before
 * every save had its own. */
static void AdoptSeedFile()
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

void ThisGamePage()
{
    const bool playing = Playing(), seed = playing && TerraSeedActive();
    const bool columns = BeginColumns(2);
    Group("Seed");
    if (g_query.empty()) {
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
    if (g_query.empty() && !seed)
        ImGui::TextDisabled("Only in a randomizer game");
    if (g_query.empty() && seed && ImGui::BeginTable("stats", 2, ImGuiTableFlags_SizingFixedFit)) {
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

static void CodeSettings(const TerraRandoSettings &settings)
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

static int ReadCode(const char *text, TerraRandoSettings *settings, int *version)
{
    char number[TERRA_NUMBER_SIZE];
    return TerraRandoCodeRead(text, settings, number, version);
}

/* What is in the clipboard, if it is a code; also one of another version. */
static bool PasteCode(bool any)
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
    if (!g_code)
        return;
    if (!TerraNewGameWaiting()) {
        SetOpen(false);
        return;
    }
    const bool *keys = SDL_GetKeyboardState(nullptr);
    if (!g_code_submit || keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER] || PadDown())
        return;
    g_code_submit = false;
    if (!StartCode(s_code_text))    /* it has said why */
        return;
    if (IsCode(g_seed_name))
        g_seed_name[0] = 0;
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
        ImGui::BeginDisabled(got != TERRA_CODE_OK || g_code_submit);
        if (ImGui::Button("Start") || (enter && got == TERRA_CODE_OK))
            g_code_submit = true;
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
        if (g_pad_ready && !ImGui::IsAnyItemActive() && ImGui::IsKeyReleased(ImGuiKey_GamepadFaceDown) && !g_b_busy)
            SetOpen(false);
        g_b_busy = ImGui::IsAnyItemActive();
    }
    ImGui::End();
}

} // namespace ui

using namespace ui;

extern "C" bool TerraUiStartRandomizer(void)
{
    return StartRandomizer(TerraUiSeedName());
}

extern "C" void TerraUiEnterSeed(void)
{
    SetOpen(true);
    if (!g_open)
        return;
    g_code = s_code_new = true;
    g_code_submit = false;
    s_code_text[0] = 0;
    /* Developer switch TERRA_ENTER_SEED=<text>: stands in for the clipboard. */
    if (const char *text = std::getenv("TERRA_ENTER_SEED"))
        std::snprintf(s_code_text, sizeof s_code_text, "%s", text);
    else
        if (!PasteCode(false) && IsCode(g_seed_name))       /* typed in at the wrong place */
            std::snprintf(s_code_text, sizeof s_code_text, "%s", g_seed_name);
}

extern "C" const char *TerraUiSeedName(void)
{
    return IsCode(g_seed_name) ? "" : g_seed_name;     /* a code is for "Enter Seed" */
}
