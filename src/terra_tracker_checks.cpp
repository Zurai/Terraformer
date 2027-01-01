/* The list of locations beside the picture or in its window, see terra_tracker_internal.h. */

#include "terra_tracker_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <utility>

#include "terra_checklist.h"

extern "C" {
#include "common_cpu_infra.h"
#include "desktop/display_aspect.h"
#include "terra_checks.h"
}

namespace tracker {

/* The areas as they follow each other in kPlaceName; -> how many. */
static const std::vector<std::string> &Areas()
{
    static std::vector<std::string> areas;
    if (areas.empty())
        for (int i = 0; i < kPlaceNames; i++)
            if (areas.empty() || areas.back() != kPlaceName[i].area)
                areas.push_back(kPlaceName[i].area);
    return areas;
}

/* The place that gave its item last, as {place, ware}; place -1: none yet. */
static std::pair<int, int> s_last = {-1, 0};

static bool IsLast(const TerraCheck &c)
{
    return g_tracker.checks_last && c.done && c.place == s_last.first && c.ware == s_last.second;
}

/* After each update: a place that has just given its item. Many at once, or
 * fewer than before, come from a save that was loaded or another seed: then
 * none is "the last". Shops may list more wares or fewer; that changes nothing. */
void FindLast(int count)
{
    static std::set<std::pair<int, int>> done;
    static bool started;
    std::vector<std::pair<int, int>> now;
    for (int i = 0; i < count; i++)
        if (TerraCheckAt(i)->done && !TerraCheckAt(i)->copy)
            now.emplace_back(TerraCheckAt(i)->place, TerraCheckAt(i)->ware);
    std::vector<std::pair<int, int>> fresh;
    for (const auto &k : now)
        if (!done.count(k))
            fresh.push_back(k);
    if (!started || fresh.size() > 1 || now.size() < done.size())
        s_last = {-1, 0};
    else if (fresh.size() == 1)
        s_last = fresh[0];
    started = true;
    done.clear();
    done.insert(now.begin(), now.end());
}

static bool ShownHere(const TerraCheck &c)
{
    if (c.done)
        return g_tracker.checks_done || IsLast(c);
    if (c.skipped && !g_tracker.checks_skipped)
        return false;
    switch (c.state) {
    case TERRA_CHECK_OPEN: case TERRA_CHECK_RISKY: return true;
    case TERRA_CHECK_QUEST: return g_tracker.checks_quest;
    case TERRA_CHECK_UNSURE: return g_tracker.checks_unsure;
    default: return g_tracker.checks_shut;
    }
}

/* One location, over as many lines as it needs. What a shop sells stands below it. */
static void CheckRow(int i, const TerraCheck &c)
{
    const float in = c.group[0] ? std::floor(ImGui::GetFontSize() * 0.9f) : 0.0f;
    if (in > 0.0f)
        ImGui::Indent(in);
    const float fs = ImGui::GetFontSize(), width = ImGui::GetContentRegionAvail().x, dent = std::floor(fs * 0.9f);
    const ImVec2 text = ImGui::CalcTextSize(c.label, nullptr, false, width - dent);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##check", ImVec2(std::max(width, 1.0f), text.y)) && !c.done)
        TerraCheckSkip(i, !c.skipped);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
        ChecklistRename(c.place);
    ImGui::PopID();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    if (ImGui::IsItemHovered()) {
        draw->AddRectFilled(at, ImVec2(at.x + width, at.y + text.y), IM_COL32(0xF2, 0x8C, 0x28, 60), 3.0f);
        const char *state = IsLast(c) ? "Done, the last one" : c.done ? "Done" :
                            c.state == TERRA_CHECK_SHUT ? "Out of reach" :
                            c.state == TERRA_CHECK_UNSURE ? "Not sure that this can be reached now" : "";
        if (ImGui::BeginTooltip()) {
            ImGui::PushTextWrapPos(fs * 20.0f);
            if (state[0])
                ImGui::TextUnformatted(state);
            if (c.hint[0] && !c.done)
                ImGui::TextUnformatted(c.hint);
            if (!c.done)
                ImGui::TextDisabled("%s", c.skipped ? "Click: no longer skipped" : "Click: skip");
            ImGui::TextDisabled("%s", c.group[0] ? "Right click: rename the shop" : "Right click: rename");
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }
    const ImU32 color = c.done ? IM_COL32(85, 85, 92, 255)
                      : c.skipped ? IM_COL32(105, 105, 112, 255)
                      : c.state == TERRA_CHECK_OPEN ? IM_COL32(235, 235, 240, 255)
                      : c.state == TERRA_CHECK_QUEST ? IM_COL32(120, 190, 240, 255)
                      : c.state == TERRA_CHECK_UNSURE ? IM_COL32(235, 200, 90, 255)
                      : c.state == TERRA_CHECK_RISKY ? IM_COL32(195, 125, 250, 255) : IM_COL32(130, 90, 90, 255);
    const char *mark = c.state == TERRA_CHECK_QUEST ? "!" : c.state == TERRA_CHECK_UNSURE || c.state == TERRA_CHECK_RISKY ? "?" : nullptr;
    if (mark)
        draw->AddText(ImVec2(at.x + fs * 0.25f, at.y), color, mark);
    else
        draw->AddCircleFilled(ImVec2(at.x + fs * 0.4f, at.y + fs * 0.55f), fs * 0.13f, color);
    draw->AddText(ImGui::GetFont(), fs, ImVec2(at.x + dent, at.y), color, c.label, nullptr, width - dent);
    if (c.skipped || IsLast(c)) {
        const float y = std::floor(at.y + fs * 0.55f);
        const bool last = IsLast(c);
        draw->AddLine(ImVec2(at.x + dent, y), ImVec2(at.x + dent + std::min(text.x, width - dent), y),
                      last ? IM_COL32(0xF2, 0x8C, 0x28, 255) : color, last ? std::max(2.0f, std::floor(fs * 0.12f)) : 1.0f);
    }
    if (in > 0.0f)
        ImGui::Unindent(in);
}

static std::string s_peek;          /* the area that a click opened, with only_here */

/* Name of an area and how much is open there; a click folds it. */
static bool AreaRow(size_t area, const char *name, int open, bool folded)
{
    const float fs = ImGui::GetFontSize(), width = ImGui::GetContentRegionAvail().x, dent = std::floor(fs * 0.9f);
    char text[96], levels[24] = "";
    int from, to;
    if (g_tracker.checks_levels && TerraSeedLevels(name, &from, &to))
        std::snprintf(levels, sizeof levels, ", Lv %d-%d", from, to);
    std::snprintf(text, sizeof text, open ? "%s%s (%d)" : "%s%s", name, levels, open);
    ImGui::Dummy(ImVec2(1.0f, fs * 0.2f));
    const ImVec2 at = ImGui::GetCursorScreenPos(), size = ImGui::CalcTextSize(text, nullptr, false, width - dent);
    ImGui::PushID(name);
    const bool click = ImGui::InvisibleButton("##area", ImVec2(std::max(width, 1.0f), size.y));
    ImGui::PopID();
    const ImU32 color = ImGui::IsItemHovered() ? IM_COL32(255, 190, 110, 255) : IM_COL32(0xF2, 0x8C, 0x28, 255);
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const float x = at.x + fs * 0.12f, y = at.y + fs * 0.3f, s = fs * 0.5f;
    if (folded)
        draw->AddTriangleFilled(ImVec2(x, y), ImVec2(x + s * 0.8f, y + s * 0.5f), ImVec2(x, y + s), color);
    else
        draw->AddTriangleFilled(ImVec2(x, y), ImVec2(x + s, y), ImVec2(x + s * 0.5f, y + s * 0.8f), color);
    draw->AddText(ImGui::GetFont(), fs, ImVec2(at.x + dent, at.y), color, text, nullptr, width - dent);
    if (click && g_tracker.only_here) {
        s_peek = folded ? name : "";        /* not for good */
        return false;
    }
    if (click)
        g_tracker.area_folded[area] = !folded;
    return click;
}

/* One area with what is shown of it. here: Ark is in it, then it always is. Another one goes
 * once nothing is left to do there, whatever of it is done, and comes back with the next
 * thing that opens; with "Not in reach" on it stays. */
static bool DrawArea(const std::string &area, int count, bool here)
{
    const size_t n = (size_t)(std::find(Areas().begin(), Areas().end(), area) - Areas().begin());
    const bool known = n < Areas().size() && n < TRACK_AREAS;
    std::vector<int> rows;
    int reach = 0;
    bool left = here || g_tracker.checks_shut;
    for (int i = 0; i < count; i++)
        if (area == TerraCheckAt(i)->area && ShownHere(*TerraCheckAt(i))) {
            rows.push_back(i);
            left |= !TerraCheckAt(i)->done && !TerraCheckAt(i)->skipped;
            reach += TerraCheckAt(i)->state == TERRA_CHECK_OPEN && !TerraCheckAt(i)->skipped && !TerraCheckAt(i)->done;
        }
    if (!here && (rows.empty() || !left || !known || g_tracker.area_hidden[n]))
        return false;
    const bool folded = known && (g_tracker.only_here ? !here && s_peek != area : g_tracker.area_folded[n]);
    bool changed = false;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x, fs = ImGui::GetFontSize();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    if (here) {                     /* the frame behind it, once its height is known */
        draw->ChannelsSplit(2);
        draw->ChannelsSetCurrent(1);
    }
    if (known)
        changed = AreaRow(n, area.c_str(), reach, folded);
    else
        ImGui::TextColored(ImVec4(0.95f, 0.55f, 0.16f, 1.0f), "%s", area.c_str());
    if (here && rows.empty())
        ImGui::TextDisabled("Nothing to find here now");
    if (!folded)
        for (size_t r = 0; r < rows.size(); r++) {
            const TerraCheck &c = *TerraCheckAt(rows[r]);
            if (c.group[0] && (!r || std::strcmp(c.group, TerraCheckAt(rows[r - 1])->group) != 0)) {
                const float dent = std::floor(fs * 0.9f);
                ImGui::Indent(dent);
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const float width = ImGui::GetContentRegionAvail().x;
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(ImVec4(0.72f, 0.72f, 0.80f, 1.0f), "%s", c.group);
                ImGui::PopTextWrapPos();
                /* The whole row, as with the checks. */
                if (ImGui::IsWindowHovered() &&
                    ImGui::IsMouseHoveringRect(at, ImVec2(at.x + width, ImGui::GetItemRectMax().y))) {
                    ImGui::SetTooltip("Right click: rename the shop");
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                        ChecklistRename(c.place);
                }
                ImGui::Unindent(dent);
            }
            CheckRow(rows[r], c);
        }
    if (here) {
        const float pad = std::floor(fs * 0.25f), low = ImGui::GetCursorScreenPos().y;
        draw->ChannelsSetCurrent(0);
        draw->AddRectFilled(ImVec2(at.x - pad, at.y), ImVec2(at.x + width + pad, low + pad), IM_COL32(0x26, 0x2A, 0x3C, 255), 4.0f);
        draw->AddRectFilled(ImVec2(at.x - pad, at.y), ImVec2(at.x - pad + std::max(2.0f, fs * 0.12f), low + pad),
                            IM_COL32(0xF2, 0x8C, 0x28, 255));
        draw->ChannelsMerge();
        ImGui::Dummy(ImVec2(1.0f, fs * 0.35f));
    }
    return changed;
}

/* The locations: how many are in reach, then area by area. */
bool DrawChecks(bool playing, const ImVec4 &panel)
{
    bool changed = false;
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, std::floor(ImGui::GetFontSize() * 0.5f));
    if (BeginPanel("##checks", panel, 0)) {
        const int count = playing ? TerraChecksCount() : 0;
        int done = 0, open = 0, all = 0;
        for (int i = 0; i < count; i++) {
            const TerraCheck *c = TerraCheckAt(i);
            if (c->copy)
                continue;
            all++;
            done += c->done;
            open += !c->done && !c->skipped && c->state == TERRA_CHECK_OPEN;
        }
        if (!count)
            ImGui::TextDisabled("%s", playing ? "This game has no seed" : "Locations");
        else {
            ImGui::Text("%d in reach", open);
            char text[32];
            std::snprintf(text, sizeof text, "%d/%d", done, all);
            const float x = ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(text).x;
            ImGui::SameLine(std::max(x, 0.0f));
            ImGui::TextDisabled("%s", text);
        }
        if (count && TerraChecksGoal())
            ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "The airship waits!");
        const ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(spacing.x, std::floor(ImGui::GetFontSize() * 0.15f)));
        const std::string here = count ? TerraChecksHere() : "";
        static std::string was;
        if (here != was) {          /* Ark went on */
            was = here;
            s_peek.clear();
        }
        if (!here.empty())
            changed |= DrawArea(here, count, true);
        for (const std::string &area : Areas())
            if (area != here)
                changed |= DrawArea(area, count, false);
        ImGui::PopStyleVar();
    }
    ImGui::End();
    ImGui::PopStyleVar();
    return changed;
}

} // namespace tracker

using namespace tracker;

bool TrackerPickAreas(void)
{
    bool changed = false;
    const std::vector<std::string> &areas = Areas();
    const int columns = std::max(1, (int)(ImGui::GetContentRegionAvail().x / (ImGui::GetFontSize() * 13.0f)));
    auto all = [&](const char *label, bool hidden) {
        if (ImGui::SmallButton(label)) {
            std::fill(std::begin(g_tracker.area_hidden), std::end(g_tracker.area_hidden), hidden);
            changed = true;
        }
    };
    all("All areas", false);
    ImGui::SameLine();
    all("None", true);
    if (ImGui::BeginTable("##areas", columns)) {
        for (size_t i = 0; i < areas.size() && i < TRACK_AREAS; i++) {
            bool on = !g_tracker.area_hidden[i];
            ImGui::TableNextColumn();
            if (ImGui::Checkbox(areas[i].c_str(), &on)) {
                g_tracker.area_hidden[i] = !on;
                changed = true;
            }
        }
        ImGui::EndTable();
    }
    return changed;
}
