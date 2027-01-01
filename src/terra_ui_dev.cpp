/* The overlay: developer tools, see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include <cstdio>

#include "terra_testplan.h"

extern "C" {
#include "snes_osd.h"
#include "terra_cop_trace.h"
#include "terra_maps.h"
#include "terra_newgame.h"
#include "terra_run.h"
#include "terra_seed.h"
}

namespace ui {

bool g_editor_open, g_warp_open;

/* The current map and a field to name it (maps.txt). The engine has no place
 * names, so the map -> place list is built by playing and typing them in. */
static void MapSection()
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
static void WarpSection()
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
    if (Check("Show map number", &g_settings.show_map,
              "Small badge with the map number in the corner, also with the menu closed."))
        SaveSettings();
    NextColumn(columns);
    Group("Warp");
    if (Action("List of all maps", "Every map with an entry point, by area. Go jumps there."))
        g_warp_open = true;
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
        g_editor_open = true;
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
    if (g_query.empty() && TestPlanPage())
        StartBugReport();
}

} // namespace ui
