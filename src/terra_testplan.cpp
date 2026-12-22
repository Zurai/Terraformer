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
#include "terra_enemy.h"
bool RtlLoadSnapshot(const char *filename);
}

namespace {

const char kPlan[] = "testplan/plan.txt";
const char kResults[] = "testplan/results.txt";

enum { OPEN, PASSED, FAILED };

struct Test {
    std::string id, state, enemies, group, title, todo, expect;
    int result = OPEN;
};

std::vector<Test> s_tests;
SDL_Time s_read;                /* the plan's time when it was read */
int s_chosen;
std::string s_load, s_current;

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

bool TestPlanPoll(void)
{
    static const char *start = std::getenv("TERRA_TEST_LOAD");
    static int frames;
    if (start && ++frames >= 30) {
        Read();
        s_load = start;
        start = nullptr;
    }
    if (s_load.empty())
        return false;
    /* Enter or A would reach the game. */
    const bool *keys = SDL_GetKeyboardState(nullptr);
    if (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER])
        return false;
    const std::string id = s_load;
    s_load.clear();
    const Test *t = Find(id);
    const bool ok = t && !t->state.empty() && RtlLoadSnapshot(("testplan/" + t->state).c_str());
    std::fprintf(stderr, "[terra] test %s: %s\n", id.c_str(), ok ? "loaded" : "FAILED to load");
    std::fflush(stderr);
    if (!ok) {
        snes_osd_push(("Test " + id + ": the save state does not load").c_str(), 5000);
        return false;
    }
    TerraEnemySet(t->enemies.c_str());
    s_current = id;
    snes_osd_push(("Test " + id + " loaded").c_str(), 3000);
    return true;
}
