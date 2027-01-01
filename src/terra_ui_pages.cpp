/* The overlay: its smaller pages, see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include "terra_tracker.h"

extern "C" {
#include "desktop/host_api.h"
#include "terra_discord.h"
#include "terra_enemy.h"
#include "terra_gear.h"
#include "terra_msg.h"
#include "terra_pause.h"
#include "terra_skip.h"
#include "terra_sound.h"
#include "terra_speed.h"
#include "terra_wide.h"
}

namespace ui {

bool g_arrange;

void GameplayPage()
{
    if (Check("Put on better weapons and armor", &g_settings.auto_equip,
              "Ark puts on what he finds or buys if it is better than what he wears.\n"
              "You can still change it; the ElleCape stays on.")) {
        TerraGearSetAutoEquip(g_settings.auto_equip);
        SaveSettings();
    }
    if (Check("No text box at level up", &g_settings.skip_level_text,
              "The game goes on at once. The values rise as always.")) {
        TerraSkipSetLevelText(g_settings.skip_level_text);
        SaveSettings();
    }
    if (Check("Save and quit in the pause", &g_settings.save_and_quit,
              "Start, then \"Save and quit\" or just Select: saves and goes to the title screen.\n"
              "The save continues where the seed began. Not in fights and scenes.\n"
              "Randomizer games only.")) {
        TerraPauseSetEnabled(g_settings.save_and_quit);
        SaveSettings();
    }
    ImGui::BeginDisabled(!g_settings.save_and_quit);
    ImGui::Indent();
    if (Check("Straight back to the start", &g_settings.quit_to_start,
              "No title screen: the game is saved and Ark is at once where the seed began.")) {
        TerraPauseSetStay(g_settings.quit_to_start);
        SaveSettings();
    }
    ImGui::Unindent();
    ImGui::EndDisabled();
}

void PerformancePage()
{
    if (Check("Less slowdown", &g_settings.less_slowdown,
              "The game gets a faster CPU than the console's and so drops no frames,\n"
              "above all in the last fight.")) {
        TerraSpeedSetEnabled(g_settings.less_slowdown);
        SaveSettings();
    }
}

void GeneralPage()
{
    static const int kScales[] = {0, 100, 125, 150, 200, 250};
    static const char *const kNames[] = {"Follows the window", "100 %", "125 %", "150 %", "200 %", "250 %"};
    if (Check("Pause the game while the menu is open", &g_settings.pause,
              "Off: the game goes on behind the menu. The controller is the game's then."))
        SaveSettings();
    if (Check("Show the game in Discord", &g_settings.discord,
              "Your profile there shows Terraformer with the area, the Starstones and the time of the run.\n"
              "Only if Discord runs on this computer and shares your activity.")) {
        TerraDiscordSetEnabled(g_settings.discord);
        SaveSettings();
    }
    int now = 0;
    for (int i = 0; i < IM_ARRAYSIZE(kScales); i++)
        if (kScales[i] == g_settings.scale_pct)
            now = i;
    if (Pick("Size of the menu", &now, kNames, IM_ARRAYSIZE(kNames), nullptr)) {
        g_settings.scale_pct = kScales[now];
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
    if (Check("Widescreen (16:9)", &g_settings.widescreen,
              "Rooms and world maps show more at the left and right, with everything that is there. "
              "In a window wider than 16:9 they fill it, up to 21:9. "
              "Small rooms, menus and the scenes of the story keep black sides. Seen as soon as the menu is closed. The window grows along.")) {
        TerraWideSetEnabled(g_settings.widescreen);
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
        if (g_we_paused)
            TerraSoundPreview();
    }
    if (g_we_paused)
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
    if (g_tracker.checks_place == TRACK_BESIDE || !g_query.empty())
        changed |= Slide("Width of the list", &g_tracker.checks_width, 70, 200, "%d", "Beside the picture.");
    changed |= Check("Places with something to do first", &g_tracker.checks_quest,
                     "Marked with !: minigames and errands. The mouse shows what it takes.");
    changed |= Check("Places that are not sure", &g_tracker.checks_unsure,
                     "Marked with ?: they should be in reach, but nobody has proven it yet.");
    changed |= Check("Open only the area where Ark is", &g_tracker.only_here,
                     "The others are folded, with the number of places in reach. "
                     "A click opens one until Ark gets to another area.");
    NextColumn(columns);
    if (g_query.empty())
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
    if (g_query.empty()) {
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
    const bool all = !g_query.empty();      /* the search finds what does not count now too */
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
        g_arrange = true;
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

} // namespace ui
