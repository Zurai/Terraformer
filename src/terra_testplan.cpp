/* The open tests of a build, see terra_testplan.h. */

#include "terra_testplan.h"

#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "imgui.h"

extern "C" {
#include "snes_osd.h"
#include "snes_rewind.h"
#include "terra_enemy.h"
#include "terra_maps.h"
#include "terra_newgame.h"
#include "terra_run.h"
#include "terra_seed.h"
bool RtlLoadSnapshot(const char *filename);
bool RtlSaveSnapshot(const char *filename);
int RtlWriteSram(void);
void RtlReset(int mode);
extern uint8 *g_sram;
extern int g_sram_size;
void RtlSetSaveRoot(const char *root);
const char *RtlSaveRoot(void);
}

namespace {

const char kPlan[] = "testplan/plan.txt";
const char kResults[] = "testplan/results.txt";

const char kPlayDir[] = "testplan/play";
const char kOwn[] = "testplan/play/own.sav";
const char kWaits[] = "testplan/play/own.waits";    /* there: the player has not gone back to it */

enum { MAP_TITLE = 1, MAP_SAVE_SCREEN = 4 };

enum { OPEN, PASSED, FAILED };

struct Test {
    std::string id, state, enemies, group, title, todo, expect;
    int result = OPEN;
};

std::vector<Test> s_tests;
SDL_Time s_read;                /* the plan's time when it was read */
int s_chosen;
std::string s_load, s_current;
bool s_testing, s_back;
bool s_waits;                   /* kWaits is there */
bool s_been;                    /* in the test, since it was loaded: past the title */
std::string s_own_root;         /* the own game's save folder, while testing */

std::vector<std::string> Split(std::string line)
{
    std::vector<std::string> out;
    if (!line.empty() && line.back() == '\r')
        line.pop_back();
    size_t from = 0;
    for (size_t tab; (tab = line.find('\t', from)) != std::string::npos; from = tab + 1)
        out.push_back(line.substr(from, tab - from));
    out.push_back(line.substr(from));
    return out;
}

Test *Find(const std::string &id)
{
    for (Test &t : s_tests)
        if (t.id == id)
            return &t;
    return nullptr;
}

/* Again whenever the file is another. */
void Read()
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(kPlan, &info)) {
        s_tests.clear();
        s_read = 0;
        return;
    }
    if (info.modify_time == s_read)
        return;
    s_read = info.modify_time;
    s_tests.clear();
    std::ifstream plan(kPlan), results(kResults);
    for (std::string line; std::getline(plan, line);) {
        const std::vector<std::string> f = Split(line);
        if (f.size() != 7 || f[0].empty() || f[0][0] == '#')
            continue;
        Test t;
        t.id = f[0];
        t.state = f[1] == "-" ? "" : f[1];
        t.enemies = f[2] == "-" ? "" : f[2];
        t.group = f[3];
        t.title = f[4];
        t.todo = f[5];
        t.expect = f[6];
        s_tests.push_back(t);
    }
    for (std::string line; std::getline(results, line);) {
        const std::vector<std::string> f = Split(line);
        if (Test *t = f.size() >= 3 ? Find(f[1]) : nullptr)
            t->result = f[2] == "passed" ? PASSED : FAILED;
    }
    if (s_chosen >= (int)s_tests.size())
        s_chosen = 0;
}

void Result(Test *t, int result)
{
    SDL_Time now = 0;
    SDL_DateTime d = {};
    SDL_GetCurrentTime(&now);
    SDL_TimeToDateTime(now, &d, true);
    FILE *f = std::fopen(kResults, "a");
    if (!f) {
        snes_osd_push("Test plan: could not write the result", 4000);
        return;
    }
    std::fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d\t%s\t%s\n", d.year, d.month, d.day, d.hour, d.minute, d.second,
                 t->id.c_str(), result == PASSED ? "passed" : "failed");
    if (std::fclose(f) != 0) {
        snes_osd_push("Test plan: could not write the result", 4000);
        return;
    }
    t->result = result;
}

/* What is written goes to the tests' folder or to the player's own. */
void Redirect(bool testing)
{
    if (testing && !s_testing)
        s_own_root = RtlSaveRoot();
    RtlSetSaveRoot(testing ? kPlayDir : s_own_root.c_str());
    TerraSeedSetRunDir(testing ? kPlayDir : nullptr);
    s_testing = testing;
}

/* Loads a state of the tests or the own game, with everything that belongs to it. */
bool Enter(bool testing, const char *state)
{
    const bool was = s_testing;
    TerraRunFlush();
    if (testing != was)
        Redirect(testing);
    const bool ok = RtlLoadSnapshot(state);
    if (!ok && testing != was)
        Redirect(was);
    TerraRunInit();
    if (ok) {       /* rewinding must not carry one game into the other */
        snes_rewind_shutdown();
        snes_rewind_configure();
    }
    return ok;
}

void SetWaits(bool waits)
{
    s_waits = waits;
    if (!waits)
        SDL_RemovePath(kWaits);
    else if (FILE *f = std::fopen(kWaits, "w"))
        std::fclose(f);
}

/* The test was left by the title screen or by closing the game. Only on the title
 * screen, later it would undo what was played since. */
bool LeftBehind()
{
    return s_waits && !s_testing && TerraMapsCurrent() <= MAP_TITLE;
}

/* The player's own battery save, in place of the tests'. False if it cannot be read:
 * then the tests' must not get into its file. */
bool ReadOwnSram()
{
    const std::string path = s_own_root + "/save.srm";
    std::vector<char> own(g_sram_size, 0);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(path.c_str(), &info)) {
        std::ifstream f(path, std::ios::binary);
        if (!f.read(own.data(), g_sram_size))
            return false;
    }
    std::memcpy(g_sram, own.data(), own.size());
    return true;
}

/* On the title screen, before the list of saves is shown: whatever is started or loaded
 * from there is the player's own game, in the player's own three saves. */
void EndAtTitle()
{
    if (!ReadOwnSram()) {
        snes_osd_push("Still in the test: your own save.srm cannot be read", 8000);
        return;
    }
    TerraRunFlush();
    Redirect(false);
    TerraRunInit();
    snes_rewind_shutdown();     /* it would lead back into the test */
    snes_rewind_configure();
    TerraEnemyTest(nullptr);
    std::fprintf(stderr, "[terra] test %s: left by the title screen\n", s_current.c_str());
    std::fflush(stderr);
    snes_osd_push(("Test " + s_current + " is over, these are your own saves").c_str(), 6000);
    s_current.clear();
}

void Paragraph(const char *head, const std::string &text)
{
    ImGui::TextDisabled("%s", head);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
}

} // namespace

bool TestPlanAny(void)
{
    Read();
    return !s_tests.empty();
}

const char *TestPlanCurrent(void)
{
    return s_current.c_str();
}

bool TestPlanPage(void)
{
    if (!TestPlanAny())
        return false;
    bool report = false;
    if (LeftBehind() && ImGui::Button("Back to my game, as it was before the last test"))
        s_back = true;
    const ImVec4 green(0.45f, 0.85f, 0.45f, 1.0f), red(0.95f, 0.45f, 0.40f, 1.0f);
    ImGui::BeginChild("##tests", ImVec2(ImGui::GetContentRegionAvail().x * 0.42f, 0.0f), ImGuiChildFlags_NavFlattened);
    const std::string *group = nullptr;
    for (int i = 0; i < (int)s_tests.size(); i++) {
        const Test &t = s_tests[i];
        if (!group || *group != t.group)
            ImGui::SeparatorText(t.group.c_str());
        group = &t.group;
        if (t.result != OPEN)
            ImGui::PushStyleColor(ImGuiCol_Text, t.result == PASSED ? green : red);
        if (ImGui::Selectable((t.id + "  " + t.title).c_str(), i == s_chosen))
            s_chosen = i;
        if (t.result != OPEN)
            ImGui::PopStyleColor();
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("##test", ImVec2(0.0f, 0.0f), ImGuiChildFlags_NavFlattened);
    Test &t = s_tests[s_chosen];
    ImGui::SeparatorText((t.id + "  " + t.title).c_str());
    const ImVec2 wide(-FLT_MIN, 0.0f);
    if (t.state.empty())
        ImGui::TextDisabled("Without a save state");
    else if (ImGui::Button("Load this test", wide))
        s_load = t.id;
    ImGui::Spacing();
    Paragraph("Do", t.todo);
    Paragraph("Expected", t.expect);
    if (t.result != OPEN)
        ImGui::TextColored(t.result == PASSED ? green : red, t.result == PASSED ? "Passed" : "Failed");
    if (ImGui::Button("Passed"))
        Result(&t, PASSED);
    ImGui::SameLine();
    if (ImGui::Button("Failed, write a bug report")) {
        Result(&t, FAILED);
        s_current = t.id;       /* the report names it */
        report = true;
    }
    ImGui::EndChild();
    return report;
}

void TestPlanBar(void)
{
    if (!s_testing)
        return;
    ImGui::AlignTextToFramePadding();
    ImGui::Text("Test %s. Your own game waits, nothing here is saved to it.", s_current.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Back to my game"))
        s_back = true;
}

bool TestPlanPoll(void)
{
    static bool looked;
    if (!looked) {
        SDL_PathInfo info;
        looked = true;
        s_waits = SDL_GetPathInfo(kWaits, &info) && SDL_GetPathInfo(kOwn, &info);
    }
    const int map = TerraMapsCurrent();
    /* in a game: not the title, the save screen or the rooms of the opening */
    const bool past = map > MAP_TITLE && map != MAP_SAVE_SCREEN && !(map >= 34 && map <= 37);
    if (s_testing) {
        s_been |= past;
        if (TerraNewGameWaiting()) {
            s_been = true;      /* a new game from the tests' saves: by the title instead */
            RtlReset(1);
        } else if (s_been && map == MAP_TITLE) {
            s_been = false;     /* once, also if it fails */
            EndAtTitle();
        }
    } else if (s_waits && past) {
        SetWaits(false);        /* the player went on without it */
    }
    static const char *back = std::getenv("TERRA_TEST_BACK");
    static int tested;
    if (back && s_testing && ++tested >= std::atoi(back)) {
        s_back = true;
        back = nullptr;
    }
    static const char *start = std::getenv("TERRA_TEST_LOAD");
    static const char *wait = std::getenv("TERRA_TEST_WAIT");
    static int frames;
    if (start && ++frames >= (wait ? std::atoi(wait) : 30)) {
        Read();
        s_load = start;
        start = nullptr;
    }
    if (s_load.empty() && !s_back)
        return false;
    /* Enter or A would reach the game. */
    const bool *keys = SDL_GetKeyboardState(nullptr);
    if (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER])
        return false;
    if (s_back) {
        s_back = false;
        s_load.clear();
        const bool ok = Enter(false, kOwn);
        std::fprintf(stderr, "[terra] own game: %s\n", ok ? "back" : "FAILED to load");
        std::fflush(stderr);
        if (!ok) {
            snes_osd_push("Your own game does not load. It is still in testplan/play/own.sav", 8000);
            return false;
        }
        SetWaits(false);
        TerraEnemyTest(nullptr);
        s_current.clear();
        snes_osd_push("Back in your own game", 3000);
        return true;
    }
    const std::string id = s_load;
    s_load.clear();
    const Test *t = Find(id);
    /* From the title screen after another test own.sav is still the player's game. */
    const bool keep = !s_testing && !s_waits;
    if (keep && (!SDL_CreateDirectory(kPlayDir) || !RtlSaveSnapshot(kOwn))) {
        std::fprintf(stderr, "[terra] test %s: could not keep the own game\n", id.c_str());
        snes_osd_push("Could not put your own game aside, so the test was not loaded", 6000);
        return false;
    }
    if (keep)
        SetWaits(true);
    const bool ok = t && !t->state.empty() && Enter(true, ("testplan/" + t->state).c_str());
    std::fprintf(stderr, "[terra] test %s: %s\n", id.c_str(), ok ? "loaded" : "FAILED to load");
    std::fflush(stderr);
    if (!ok) {
        if (keep)
            SetWaits(false);
        snes_osd_push(("Test " + id + ": the save state does not load").c_str(), 5000);
        return false;
    }
    TerraEnemyTest(t->enemies.c_str());
    s_current = id;
    s_been = false;
    RtlWriteSram();             /* the tests' battery save is this one's */
    snes_osd_push(("Test " + id + " loaded").c_str(), 3000);
    return true;
}
