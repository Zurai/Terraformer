/*
 * Terranigma — Save Editor window of the overlay (Dev Tools > Save and seed).
 *
 * Items: every real item of the ROM by category, a checkbox to have it and a
 * count for stackable ones, plus the gems. Flags: recent flag changes (the
 * way to find out which flag an event sets), named flags from flags.txt by
 * group, chest opened flags by map, and every flag $000-$7FF as a grid.
 * Any flag can be named from the recent list or by right-clicking it.
 *
 * It edits WRAM directly (terra_state.c), while the game is paused behind
 * the menu, so a change takes effect when the menu closes.
 */

#include "terra_editor.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "imgui.h"

extern "C" {
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"
}

namespace {

ImVec4 Accent() { return ImVec4(0xF2 / 255.0f, 0x8C / 255.0f, 0x28 / 255.0f, 1.0f); }

char s_filter[64];

/* filter is somewhere in text, in whatever case; an empty one fits everything. */
bool Contains(const char *text, const char *filter)
{
    if (!filter[0])
        return true;
    for (const char *t = text; *t; t++) {
        const char *a = t, *b = filter;
        while (*a && *b && std::tolower((unsigned char)*a) == std::tolower((unsigned char)*b))
            a++, b++;
        if (!*b)
            return true;
    }
    return false;
}

bool Matches(const char *text)
{
    return Contains(text, s_filter);
}

/* ---- name popup -------------------------------------------------------- */

int s_naming = -1;
char s_name_group[32], s_name_text[64];
bool s_name_popup_request;

void StartNaming(int flag)
{
    s_naming = flag;
    std::snprintf(s_name_group, sizeof s_name_group, "%s", TerraFlagGroup(flag));
    std::snprintf(s_name_text, sizeof s_name_text, "%s", TerraFlagName(flag));
    if (!s_name_group[0]) {
        const char *map = TerraMapsName(TerraMapsCurrent());
        std::snprintf(s_name_group, sizeof s_name_group, "%s", map[0] ? map : "Misc");
    }
    s_name_popup_request = true;
}

void NamePopup()
{
    if (s_name_popup_request) {
        ImGui::OpenPopup("Name flag");
        s_name_popup_request = false;
    }
    if (!ImGui::BeginPopup("Name flag"))
        return;
    ImGui::Text("Flag %03X", s_naming);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
    ImGui::InputTextWithHint("Group", "e.g. Chapter 1", s_name_group, sizeof s_name_group);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 14.0f);
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    const bool enter = ImGui::InputTextWithHint("Name", "e.g. Tower 1 cleared", s_name_text,
                                                sizeof s_name_text, ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::Button("Save") || enter) {
        TerraSetFlagName(s_naming, s_name_group, s_name_text);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        ImGui::CloseCurrentPopup();
    ImGui::TextDisabled("An empty name removes it. Saved to flags.txt.");
    ImGui::EndPopup();
}

/* A flag checkbox; right-click names the flag. */
void FlagCheckbox(int flag, const char *label)
{
    bool on = TerraFlag(flag);
    ImGui::PushID(flag);
    if (ImGui::Checkbox(label, &on))
        TerraSetFlag(flag, on);
    if (ImGui::BeginItemTooltip()) {
        ImGui::Text("Flag %03X  ($7E:%04X bit %d)", flag, 0x06C0 + flag / 8, flag & 7);
        const char *name = TerraFlagName(flag);
        if (name[0])
            ImGui::Text("%s / %s", TerraFlagGroup(flag), name);
        ImGui::TextDisabled("Right-click to name it");
        ImGui::EndTooltip();
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
        StartNaming(flag);
    ImGui::PopID();
}

/* ---- items tab --------------------------------------------------------- */

struct Category {
    const char *title;
    int first, last;
};

const Category kCategories[] = {
    {"Rings", 0x01, 0x0A},      {"Pins", 0x0B, 0x0F},     {"Consumables", 0x10, 0x2F},
    {"Key and quest items", 0x30, 0x79}, {"Special", 0x7A, 0x7F},
    {"Weapons", 0x80, 0x9F},    {"Armor", 0xA0, 0xBF},
};

char s_inv_message[96];

void ItemRow(int item)
{
    const char *name = TerraItemName(item);
    const int count = TerraInvCount(item);
    const int max = TerraInvMaxCount(item);
    ImGui::PushID(item);
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    bool have = count > 0;
    if (ImGui::Checkbox(name, &have)) {
        if (!TerraInvSet(item, have ? 1 : 0))
            std::snprintf(s_inv_message, sizeof s_inv_message, "No free slot for %s", name);
        else
            s_inv_message[0] = 0;
    }
    ImGui::TableNextColumn();
    if (max > 1 && count > 0) {
        int n = count;
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
        if (ImGui::SliderInt("##count", &n, 1, max))
            TerraInvSet(item, n);
    }
    ImGui::TableNextColumn();
    ImGui::TextDisabled("%02X", item);
    ImGui::PopID();
}

/* The randomizer's own items; none of them lies in the game's inventory. */
void RandoItems()
{
    static const uint16_t kOurs[] = {0x4001, 0x4002, 0x4003, 0x4004, 0x4005, 0x4006, 0x4007, TERRA_ITEM_PORTAL,
        TERRA_ITEM_BOX, TERRA_ITEM_SHIP, TERRA_ITEM_PLANE, TERRA_ITEM_BOMBS, TERRA_ITEM_LOGS4, TERRA_ITEM_LOGS5,
        0x4031, 0x4032, 0x4033, 0x4034, 0x4035};
    std::vector<uint16_t> items;
    for (uint16_t item : kOurs)
        if (Matches(TerraOurItemName(item)))
            items.push_back(item);
    const bool others = Matches("Magirock") || Matches("Progressive Weapon") || Matches("Progressive Armor");
    if ((items.empty() && !others) ||
        !ImGui::CollapsingHeader("Randomizer items", ImGuiTreeNodeFlags_DefaultOpen))
        return;
    if (ImGui::BeginTable("ours", 3, ImGuiTableFlags_SizingStretchSame)) {
        for (uint16_t item : items) {
            const TerraDevState state = TerraDevItemState(item);
            ImGui::TableNextColumn();
            ImGui::PushID(item);
            bool have = state == TERRA_DEV_GIVEN || state == TERRA_DEV_FOUND;
            ImGui::BeginDisabled(state == TERRA_DEV_FOUND || state == TERRA_DEV_NONE);
            if (ImGui::Checkbox(TerraOurItemName(item), &have))
                TerraDevItemSet(item, have);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s", state == TERRA_DEV_FOUND ? "Ark has it from the seed or the story."
                                      : state == TERRA_DEV_NONE  ? "The seed of this game does not have it."
                                                                 : "Tick to give it, untick to take it back.");
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    const struct { const char *label; uint16_t item; } kNext[] = {
        {"+1 Magirock", TERRA_ITEM_MAGIROCK},
        {"Next weapon", TERRA_ITEM_WEAPON},
        {"Next armor", TERRA_ITEM_ARMOR},
    };
    for (const auto &next : kNext) {
        if (ImGui::Button(next.label))
            TerraGiveItem("Save editor", next.item);
        ImGui::SameLine();
    }
    ImGui::NewLine();
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyle().Colors[ImGuiCol_TextDisabled]);
    ImGui::TextWrapped("Takes effect when the menu closes. A continent rises once Ark is off the world map.");
    ImGui::PopStyleColor();
}

void ItemsTab()
{
    static int gems_edit = -1;
    int gems = gems_edit >= 0 ? gems_edit : TerraGems();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
    if (ImGui::InputInt("Gems", &gems, 100, 1000)) {
        gems_edit = gems;
    }
    if (gems_edit >= 0 && !ImGui::IsItemActive()) {
        TerraSetGems(gems_edit);
        gems_edit = -1;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("$7E:0694, BCD");
    if (s_inv_message[0])
        ImGui::TextColored(Accent(), "%s", s_inv_message);
    RandoItems();

    for (const Category &cat : kCategories) {
        std::vector<int> items;
        for (int i = cat.first; i <= cat.last; i++)
            if (TerraItemName(i)[0] && Matches(TerraItemName(i)))
                items.push_back(i);
        if (items.empty())
            continue;
        int owned = 0;
        for (int i : items)
            owned += TerraInvCount(i) > 0;
        int used, total;
        TerraInvSlots(cat.first == 0x30 ? 0x30 : items[0], &used, &total);
        char header[96];
        if (total > 1)
            std::snprintf(header, sizeof header, "%s  (%d owned, list %d/%d)###%s", cat.title,
                          owned, used, total, cat.title);
        else
            std::snprintf(header, sizeof header, "%s  (%d owned)###%s", cat.title, owned, cat.title);
        if (!ImGui::CollapsingHeader(header, s_filter[0] ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            continue;
        if (ImGui::BeginTable(cat.title, 3, ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("count", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 6.5f);
            ImGui::TableSetupColumn("id", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 1.6f);
            for (int i : items)
                ItemRow(i);
            ImGui::EndTable();
        }
    }
    ImGui::TextDisabled("Consumables and key items share one list of 27 slots.");
}

/* ---- flags tab --------------------------------------------------------- */

void RecentChanges()
{
    const int n = TerraFlagChangeCount();
    char header[64];
    std::snprintf(header, sizeof header, "Recent changes (%d)###recent", n);
    if (!ImGui::CollapsingHeader(header, ImGuiTreeNodeFlags_DefaultOpen))
        return;
    bool log = TerraFlagLogEnabled();
    if (ImGui::Checkbox("Log to flag_log.txt", &log))
        TerraFlagLogSetEnabled(log);
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear"))
        TerraFlagChangesClear();
    if (n == 0) {
        ImGui::TextDisabled("Play a bit: every flag the game sets or clears shows up here.");
        return;
    }
    if (!ImGui::BeginTable("recent", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit))
        return;
    ImGui::TableSetupColumn("Time");
    ImGui::TableSetupColumn("Map");
    ImGui::TableSetupColumn("Flag");
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();
    for (int i = 0; i < n; i++) {
        const TerraFlagChange *c = TerraFlagChangeAt(i);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", c->time);
        ImGui::TableNextColumn();
        ImGui::Text("%d", c->map);
        if (ImGui::IsItemHovered() && TerraMapsName(c->map)[0])
            ImGui::SetTooltip("%s", TerraMapsName(c->map));
        ImGui::TableNextColumn();
        if (c->flag < 0) {
            ImGui::TextDisabled("%d flags", c->count);
            ImGui::TableNextColumn();
            ImGui::TextDisabled("at once (save state or new game)");
            continue;
        }
        char label[16];
        std::snprintf(label, sizeof label, "%03X %s", c->flag, c->on ? "on" : "off");
        ImGui::PushID(i);
        FlagCheckbox(c->flag, label);
        ImGui::TableNextColumn();
        const char *name = TerraFlagName(c->flag);
        if (name[0])
            ImGui::TextColored(Accent(), "%s", name);
        else if (ImGui::SmallButton("Name"))
            StartNaming(c->flag);
        ImGui::PopID();
    }
    ImGui::EndTable();
}

void NamedFlags()
{
    std::map<std::string, std::vector<int>> groups;
    for (int f = 0; f < TERRA_FLAG_COUNT; f++) {
        const char *name = TerraFlagName(f);
        if (name[0] && (Matches(name) || Matches(TerraFlagGroup(f))))
            groups[TerraFlagGroup(f)].push_back(f);
    }
    char header[64];
    int total = 0;
    for (auto &g : groups)
        total += (int)g.second.size();
    std::snprintf(header, sizeof header, "Named flags (%d)###named", total);
    if (!ImGui::CollapsingHeader(header, ImGuiTreeNodeFlags_DefaultOpen))
        return;
    if (groups.empty()) {
        ImGui::TextDisabled("None yet. Name one from the recent changes or right-click a flag.");
        return;
    }
    for (auto &g : groups) {
        if (!ImGui::TreeNodeEx(g.first.c_str(), s_filter[0] ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            continue;
        for (int f : g.second) {
            char label[96];
            std::snprintf(label, sizeof label, "%s  ##%03X", TerraFlagName(f), f);
            FlagCheckbox(f, label);
            ImGui::SameLine();
            ImGui::TextDisabled("%03X", f);
        }
        ImGui::TreePop();
    }
}

void ChestFlags()
{
    const int n = TerraChestCount();
    std::map<int, std::vector<int>> by_map;
    for (int i = 0; i < n; i++) {
        int flag, map, item;
        TerraChestInfo(i, &flag, &map, &item);
        char text[128];
        std::snprintf(text, sizeof text, "%d %s %s", map, TerraMapsName(map),
                      (item & 0x8000) ? "Gems" : TerraItemName(item));
        if (Matches(text))
            by_map[map].push_back(i);
    }
    char header[64];
    std::snprintf(header, sizeof header, "Chests opened (%d chests)###chests", n);
    if (!ImGui::CollapsingHeader(header))
        return;
    ImGui::TextDisabled("Vanilla contents; with a seed the chest gives something else.");
    for (auto &m : by_map) {
        int opened = 0;
        for (int i : m.second) {
            int flag, map, item;
            TerraChestInfo(i, &flag, &map, &item);
            opened += TerraFlag(flag);
        }
        char node[128];
        std::snprintf(node, sizeof node, "Map %d  %s  (%d/%d)###map%d", m.first,
                      TerraMapsName(m.first), opened, (int)m.second.size(), m.first);
        if (!ImGui::TreeNodeEx(node, s_filter[0] ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            continue;
        for (int i : m.second) {
            int flag, map, item;
            TerraChestInfo(i, &flag, &map, &item);
            char label[64];
            if (item & 0x8000)
                std::snprintf(label, sizeof label, "%X Gems##c%d", item & 0x7FFF, i);
            else
                std::snprintf(label, sizeof label, "%s##c%d", TerraItemName(item), i);
            FlagCheckbox(flag, label);
            ImGui::SameLine();
            ImGui::TextDisabled("%03X", flag);
        }
        ImGui::TreePop();
    }
}

void AllFlags()
{
    char header[32];
    std::snprintf(header, sizeof header, "All flags $000-$%03X", TERRA_FLAG_COUNT - 1);
    if (!ImGui::CollapsingHeader(header))
        return;
    ImGui::TextDisabled("Most story flags are below $340, chests at $500-$5FF.");
    for (int block = 0; block < TERRA_FLAG_COUNT; block += 0x40) {
        int set = 0;
        for (int f = block; f < block + 0x40; f++)
            set += TerraFlag(f);
        char node[48];
        std::snprintf(node, sizeof node, "%03X-%03X  (%d set)###blk%03X", block, block + 0x3F, set, block);
        if (!ImGui::TreeNode(node))
            continue;
        for (int f = block; f < block + 0x40; f++) {
            if ((f & 7) != 0)
                ImGui::SameLine();
            char label[8];
            std::snprintf(label, sizeof label, "%03X", f);
            const bool named = TerraFlagName(f)[0] != 0;
            if (named)
                ImGui::PushStyleColor(ImGuiCol_Text, Accent());
            FlagCheckbox(f, label);
            if (named)
                ImGui::PopStyleColor();
        }
        ImGui::TreePop();
    }
}

void FlagsTab()
{
    RecentChanges();
    NamedFlags();
    ChestFlags();
    AllFlags();
}

} // namespace

void TerraEditorDraw(bool *open)
{
    const float fs = ImGui::GetFontSize();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + fs, vp->WorkPos.y + fs), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(fs * 26.0f, vp->WorkSize.y - 2.0f * fs), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Save Editor", open)) {
        ImGui::End();
        return;
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##filter", "Filter items, flags, chests ...", s_filter, sizeof s_filter);
    if (ImGui::BeginTabBar("tabs")) {
        if (ImGui::BeginTabItem("Items")) {
            ImGui::BeginChild("items");
            ItemsTab();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Flags")) {
            ImGui::BeginChild("flags");
            FlagsTab();
            NamePopup();
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

/* ---- warp window ------------------------------------------------------- */

namespace {

char s_warp_filter[64];
bool s_warp_unnamed;
int s_renaming = -1;
char s_rename_buf[64];
bool s_rename_request;

bool WarpMatches(const char *text)
{
    return Contains(text, s_warp_filter);
}

/* "Tower 1 - 3F (?)" -> "Tower 1": the part before " - ", tags removed. */
std::string AreaOf(const char *name)
{
    std::string s = name;
    for (const char *tag : {" (?)", " (?\?)", " (auto)"}) {
        size_t p;
        while ((p = s.find(tag)) != std::string::npos)
            s.erase(p, std::strlen(tag));
    }
    const size_t dash = s.find(" - ");
    if (dash != std::string::npos)
        s.erase(dash);
    return s;
}

void RenamePopup()
{
    if (s_rename_request) {
        ImGui::OpenPopup("Rename map");
        s_rename_request = false;
    }
    if (!ImGui::BeginPopup("Rename map"))
        return;
    ImGui::Text("Map %d", s_renaming);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    const bool enter = ImGui::InputTextWithHint("##rename", "Area - room", s_rename_buf, sizeof s_rename_buf,
                                                ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::Button("Save") || enter) {
        TerraMapsSetName(s_renaming, s_rename_buf);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        ImGui::CloseCurrentPopup();
    ImGui::TextDisabled("Remove \"(auto)\" once you have seen the map.");
    ImGui::EndPopup();
}

/* One map row; returns true when its Go button was pressed. */
bool MapRow(int map)
{
    ImGui::PushID(map);
    bool go = ImGui::SmallButton("Go");
    ImGui::SameLine();
    const char *name = TerraMapsName(map);
    const bool here = map == TerraMapsCurrent();
    const bool guess = std::strstr(name, "(auto)") || std::strstr(name, "(?)");
    if (here)
        ImGui::TextColored(Accent(), "%4d  %s  (you are here)", map, name);
    else if (guess || !name[0])
        ImGui::TextDisabled("%4d  %s", map, name[0] ? name : "unnamed");
    else
        ImGui::Text("%4d  %s", map, name);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        s_renaming = map;
        std::snprintf(s_rename_buf, sizeof s_rename_buf, "%s", name);
        s_rename_request = true;
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Right-click to rename%s", TerraMapsVisited(map) ? "\nVisited this session" : "");
    if (TerraMapsVisited(map) && !here) {
        ImGui::SameLine();
        ImGui::TextDisabled("*");
    }
    ImGui::PopID();
    return go;
}

} // namespace

int TerraWarpWindowDraw(bool *open)
{
    const float fs = ImGui::GetFontSize();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - fs * 25.0f, vp->WorkPos.y + fs),
                            ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(fs * 24.0f, vp->WorkSize.y - 2.0f * fs), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Warp", open)) {
        ImGui::End();
        return -1;
    }
    int picked = -1;
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##warpfilter", "Filter by name or number ...", s_warp_filter, sizeof s_warp_filter);
    ImGui::Checkbox("Show unnamed maps", &s_warp_unnamed);
    ImGui::SameLine();
    ImGui::TextDisabled("gray = guessed name");

    if (ImGui::Button("Overworld, flying"))
        picked = 5;
    ImGui::SetItemTooltip("Map 5: Ark on the bird, entered like the script command COP 17 does.");
    ImGui::SameLine();
    if (ImGui::Button("Overworld"))
        picked = 2;
    ImGui::SetItemTooltip("Map 2: the overworld on foot, entered like COP 18. Not tested yet.");
    if (picked == 5)
        TerraMapsWarp(5, 3088, 1600, 1);
    else if (picked == 2)
        TerraMapsWarp(2, 2048, 544, 0);

    std::map<std::string, std::vector<int>> areas;
    std::vector<int> unnamed;
    for (int m = 3; m < TERRA_MAP_ROM_COUNT; m++) {
        if (m == 5 || !TerraMapsSpawn(m))
            continue;
        const char *name = TerraMapsName(m);
        char num[16];
        std::snprintf(num, sizeof num, "%d", m);
        if (!WarpMatches(name) && !WarpMatches(num))
            continue;
        if (name[0])
            areas[AreaOf(name)].push_back(m);
        else if (s_warp_unnamed)
            unnamed.push_back(m);
    }

    ImGui::BeginChild("maps");
    const bool open_all = s_warp_filter[0] != 0;
    for (auto &a : areas) {
        char node[96];
        std::snprintf(node, sizeof node, "%s  (%d)###area_%s", a.first.c_str(), (int)a.second.size(),
                      a.first.c_str());
        if (!ImGui::TreeNodeEx(node, open_all ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            continue;
        for (int m : a.second)
            if (MapRow(m) && TerraMapsWarpTo(m))
                picked = m;
        ImGui::TreePop();
    }
    if (s_warp_unnamed && !unnamed.empty()) {
        char node[48];
        std::snprintf(node, sizeof node, "Unnamed  (%d)###unnamed", (int)unnamed.size());
        if (ImGui::TreeNodeEx(node, open_all ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
            for (int m : unnamed)
                if (MapRow(m) && TerraMapsWarpTo(m))
                    picked = m;
            ImGui::TreePop();
        }
    }
    RenamePopup();
    ImGui::EndChild();
    ImGui::End();
    return picked;
}
