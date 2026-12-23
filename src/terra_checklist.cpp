/* Excluding and renaming checks, see terra_checklist.h. */

#include "desktop/sdl_compat.h"     /* before SDL.h: the old names */
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "imgui.h"
#include "terra_checklist.h"

extern "C" {
#include "snes_osd.h"
}

namespace {

const char kNamesPath[] = "check_names.txt";

/* ---- the lists ----------------------------------------------------------- */

bool s_in[TERRA_PLACES_MAX];        /* can be a check with the settings of new games */

int Behind(int head)                /* the entry after this one */
{
    int i = head + 1;
    while (i < kPlaceNames && TerraPlaceHead(i) == head)
        i++;
    return i;
}

bool Any(const bool *of, int head)
{
    return std::any_of(of + head, of + Behind(head), [](bool b) { return b; });
}

std::string Title(int head)
{
    char title[128];
    TerraPlaceTitle(head, false, title, sizeof title);
    return title;
}

/* One of the two lists. moved: the entries whose arrow was clicked. */
void List(const TerraRandoSettings &r, bool excluded, const ImGuiTextFilter &filter, std::vector<int> *moved)
{
    const ImGuiDir way = excluded ? ImGuiDir_Left : ImGuiDir_Right;
    for (int i = 0; i < kPlaceNames;) {
        const char *area = kPlaceName[i].area;
        const int first = i;
        std::vector<int> rows;
        for (; i < kPlaceNames && !std::strcmp(kPlaceName[i].area, area); i = Behind(i))
            if (r.excluded[i] == excluded && (excluded || Any(s_in, i)) &&
                filter.PassFilter((std::string(area) + " - " + Title(i)).c_str()))
                rows.push_back(i);
        if (rows.empty())
            continue;
        ImGui::PushID(first);
        if (ImGui::ArrowButton("##all", way))
            moved->insert(moved->end(), rows.begin(), rows.end());
        ImGui::SetItemTooltip(excluded ? "Bring back all of this area that is listed here"
                                       : "Exclude all of this area that is listed here");
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        if (ImGui::TreeNodeEx("##area", ImGuiTreeNodeFlags_DefaultOpen, "%s (%d)", area, (int)rows.size())) {
            for (int row : rows) {
                const int wares = Behind(row) - row;
                const bool in = Any(s_in, row);
                ImGui::PushID(row);
                if (ImGui::ArrowButton("##move", way))
                    moved->push_back(row);
                ImGui::SameLine();
                ImGui::AlignTextToFramePadding();
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(in ? ImGuiCol_Text : ImGuiCol_TextDisabled));
                if (kPlaceName[row].kind == 's')
                    ImGui::Text("%s (%d wares)", Title(row).c_str(), wares);
                else
                    ImGui::TextUnformatted(Title(row).c_str());
                ImGui::PopStyleColor();
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s - %s\n%sRight click: rename", area, Title(row).c_str(),
                                      in ? "" : "No check with the settings of new games.\n");
                if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                    ChecklistRename(row);
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}

void Move(TerraRandoSettings *r, const std::vector<int> &entries, bool excluded)
{
    for (int head : entries)
        std::fill(r->excluded + head, r->excluded + Behind(head), excluded);
}

/* ---- the window for a name ----------------------------------------------- */

int s_place = -1;                   /* -1: closed */
bool s_new;
bool s_let_go;                      /* closed, but the key for it may still be down */
char s_text[TERRA_PLACE_TITLE];

void Done(bool rename)
{
    if (rename) {
        TerraPlaceRename(s_place, s_text);
        if (!TerraPlaceNamesSave(kNamesPath))
            snes_osd_push("Cannot write check_names.txt", 4000);
    }
    s_place = -1;
    s_let_go = true;
}

} // namespace

int ChecklistExcluded(const TerraRandoSettings *r)
{
    int n = 0;
    for (int i = 0; i < kPlaceNames; i = Behind(i))
        n += r->excluded[i];
    return n;
}

bool ChecklistPage(TerraRandoSettings *r)
{
    static ImGuiTextFilter filter;
    static int last = -2;
    if (ImGui::GetFrameCount() != last + 1)     /* the page was just opened */
        TerraRandoInGame(r, s_in);
    last = ImGui::GetFrameCount();

    const float fs = ImGui::GetFontSize();
    const int excluded = ChecklistExcluded(r);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("For the next new game; a running one keeps its own. An excluded check only holds a S.Bulb, a P. Cure "
                        "or up to 500 gems, and the location tracker does not show it.");
    ImGui::PopTextWrapPos();
    filter.Draw("Filter (inc,-exc)", std::min(fs * 16.0f, ImGui::GetContentRegionAvail().x * 0.5f));
    ImGui::SameLine();
    ImGui::BeginDisabled(!excluded);
    const bool none = ImGui::Button("Include all");
    ImGui::EndDisabled();

    std::vector<int> out, back;
    if (ImGui::BeginTable("##lists", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV)) {
        ImGui::TableSetupColumn("Included");
        ImGui::TableSetupColumn("Excluded");
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted("Included");
        ImGui::TableNextColumn();
        ImGui::Text("Excluded (%d)", excluded);
        ImGui::TableNextRow();
        const float height = std::max(ImGui::GetContentRegionAvail().y - ImGui::GetStyle().CellPadding.y * 2.0f, fs * 8.0f);
        for (int side = 0; side < 2; side++) {
            ImGui::TableNextColumn();
            if (ImGui::BeginChild(side ? "##excluded" : "##included", ImVec2(0.0f, height), ImGuiChildFlags_NavFlattened))
                List(*r, side != 0, filter, side ? &back : &out);
            ImGui::EndChild();
        }
        ImGui::EndTable();
    }
    Move(r, out, true);
    Move(r, back, false);
    if (none)
        std::fill(std::begin(r->excluded), std::end(r->excluded), false);
    return none || !out.empty() || !back.empty();
}

void ChecklistRename(int place)
{
    if (place < 0 || place >= kPlaceNames)
        return;
    s_place = TerraPlaceHead(place);
    TerraPlaceTitle(s_place, false, s_text, sizeof s_text);
    s_new = true;
    s_let_go = false;
}

bool ChecklistRenaming(void)
{
    if (s_place < 0 && s_let_go) {
        const bool *keys = SDL_GetKeyboardState(nullptr);
        s_let_go = keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER] || keys[SDL_SCANCODE_ESCAPE];
    }
    return s_place >= 0 || s_let_go;
}

void ChecklistRenameDraw(float middle_x, float middle_y, float width)
{
    if (s_place < 0)
        return;
    const float fs = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(middle_x, middle_y), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(fs * 28.0f, width * 0.95f), 0.0f));
    if (s_new) {
        ImGui::GetIO().ClearInputKeys();    /* of a window that is gone */
        ImGui::SetNextWindowFocus();
    }
    if (ImGui::Begin("Rename check", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        char was[128];
        TerraPlaceTitle(s_place, true, was, sizeof was);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(0.95f, 0.55f, 0.16f, 1.0f), "%s", kPlaceName[s_place].area);
        ImGui::TextDisabled("Built in: %s", was);
        ImGui::PopTextWrapPos();
        if (s_new)
            ImGui::SetKeyboardFocusHere();
        s_new = false;
        ImGui::SetNextItemWidth(-FLT_MIN);
        const bool enter = ImGui::InputText("##name", s_text, sizeof s_text, ImGuiInputTextFlags_EnterReturnsTrue);
        const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
        const bool ok = ImGui::Button("OK");
        ImGui::SameLine();
        ImGui::BeginDisabled(!TerraPlaceRenamed(s_place));
        const bool built_in = ImGui::Button("Built-in name");
        ImGui::EndDisabled();
        ImGui::SameLine();
        const bool cancel = ImGui::Button("Cancel");
        if (built_in)
            s_text[0] = 0;
        if (cancel || escape)
            Done(false);
        else if (enter || ok || built_in)
            Done(true);
    }
    ImGui::End();
}
