/* The overlay: its settings in randomizer.ini, see terra_ui_internal.h. */

#include "terra_ui_internal.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "terra_keys.h"
#include "terra_tracker.h"

extern "C" {
#include "snes_osd.h"
#include "terra_enemy.h"
#include "terra_file.h"
#include "terra_msg.h"
#include "terra_pad.h"
}

namespace ui {

Settings g_settings;

const char *const kMessageKeys[TERRA_MSG_MODES] = {"none", "items", "all"};
const char *const kLookKeys[TERRA_LOOKS] = {"original", "armor", "custom"};
const char *const kSpearKeys[TERRA_SPEARS] = {"weapon", "custom"};
const char *const kMusicKeys[TERRA_MUSIC_MODES] = {"original", "shuffled", "random"};

/* ── Settings file ─────────────────────────────────────────────────────── */

static const char *PadKeyOrDash(int which)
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
        TerraRandoSettingGet(&g_settings.rando, i, value, sizeof value);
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
        kLookKeys[g_settings.ark_look], (unsigned)g_settings.ark_colors[TERRA_PART_TROUSERS],
        (unsigned)g_settings.ark_colors[TERRA_PART_SHOULDERS], (unsigned)g_settings.ark_colors[TERRA_PART_HAIR],
        kSpearKeys[g_settings.spear], (unsigned)g_settings.spear_color,
        kMusicKeys[g_settings.music], (unsigned)g_settings.music_number,
        g_settings.auto_equip ? 1 : 0, g_settings.skip_level_text ? 1 : 0,
        g_settings.save_and_quit ? 1 : 0, g_settings.quit_to_start ? 1 : 0, g_settings.area_levels ? 1 : 0,
        g_settings.less_slowdown ? 1 : 0, g_settings.widescreen ? 1 : 0, g_terra_enemies ? 1 : 0, g_settings.pause ? 1 : 0,
        g_settings.discord ? 1 : 0,
        g_settings.show_map ? 1 : 0, kMessageKeys[g_terra_messages], g_settings.scale_pct,
        PadKeyOrDash(TERRA_PADKEY_MENU), PadKeyOrDash(TERRA_PADKEY_STATES), PadKeyOrDash(TERRA_PADKEY_BUG));
    TerraKeySettingsWrite(f);
    TrackerSettingsWrite(f);
    static bool failed;
    const bool was = failed;
    failed = !TerraFileCommit(f, kIniPath);
    if (failed && !was)             /* once, not with every click */
        snes_osd_push("randomizer.ini cannot be written, the settings are not saved", 6000);
}

static uint32_t ColorOf(const char *text)
{
    return (uint32_t)std::strtoul(text, nullptr, 16) & 0xFFFFFFu;
}

/* Reads what SaveSettings wrote. Keys it does not know are left out and gone with the next
 * SaveSettings. Called before the ROM is there, see TerraRandoSettingSet. */
void LoadSettings()
{
    TerraRandoDefaults(&g_settings.rando);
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
        if (!std::strcmp(key, "PauseWhileOpen"))      g_settings.pause = value != 0;
        else if (!std::strcmp(key, "Discord"))        g_settings.discord = value != 0;
        else if (!std::strcmp(key, "ArmorColors"))    /* until Ark had colors of his own */
            g_settings.ark_look = value ? TERRA_LOOK_ARMOR : TERRA_LOOK_ORIGINAL;
        else if (!std::strcmp(key, "ArkColors")) {
            for (int i = 0; i < TERRA_LOOKS; i++)
                if (!std::strcmp(text, kLookKeys[i]))
                    g_settings.ark_look = i;
        }
        else if (!std::strcmp(key, "ArkTrousers"))    g_settings.ark_colors[TERRA_PART_TROUSERS] = ColorOf(text);
        else if (!std::strcmp(key, "ArkShoulders"))   g_settings.ark_colors[TERRA_PART_SHOULDERS] = ColorOf(text);
        else if (!std::strcmp(key, "ArkHair"))        g_settings.ark_colors[TERRA_PART_HAIR] = ColorOf(text);
        else if (!std::strcmp(key, "SpearColor"))     g_settings.spear_color = ColorOf(text);
        else if (!std::strcmp(key, "Spear")) {
            for (int i = 0; i < TERRA_SPEARS; i++)
                if (!std::strcmp(text, kSpearKeys[i]))
                    g_settings.spear = i;
        }
        else if (!std::strcmp(key, "Music")) {
            for (int i = 0; i < TERRA_MUSIC_MODES; i++)
                if (!std::strcmp(text, kMusicKeys[i]))
                    g_settings.music = i;
        }
        else if (!std::strcmp(key, "MusicNumber"))    g_settings.music_number = (uint32_t)std::strtoul(text, nullptr, 10);
        else if (!std::strcmp(key, "AutoEquip"))      g_settings.auto_equip = value != 0;
        else if (!std::strcmp(key, "SkipLevelText"))  g_settings.skip_level_text = value != 0;
        else if (!std::strcmp(key, "SaveAndQuit"))    g_settings.save_and_quit = value != 0;
        else if (!std::strcmp(key, "QuitToStart"))    g_settings.quit_to_start = value != 0;
        else if (!std::strcmp(key, "AreaLevels"))     g_settings.area_levels = value != 0;
        else if (!std::strcmp(key, "LessSlowdown"))   g_settings.less_slowdown = value != 0;
        else if (!std::strcmp(key, "Widescreen"))     g_settings.widescreen = value != 0;
        else if (!std::strcmp(key, "RandomEnemies"))  g_terra_enemies = value != 0;
        else if (!std::strcmp(key, "ShowMapNumber"))  g_settings.show_map = value != 0;
        else if (!std::strcmp(key, "Messages")) {
            for (int i = 0; i < TERRA_MSG_MODES; i++)
                if (!std::strcmp(text, kMessageKeys[i]))
                    g_terra_messages = i;
        }
        else if (!std::strcmp(key, "Scale"))          g_settings.scale_pct = std::clamp(value, 0, 400);
        else if (!std::strcmp(key, "PadButton"))      TerraPadSetKey(TERRA_PADKEY_MENU, text[0] == '-' ? "" : text);
        else if (!std::strcmp(key, "PadStates"))      TerraPadSetKey(TERRA_PADKEY_STATES, text[0] == '-' ? "" : text);
        else if (!std::strcmp(key, "PadBug"))         TerraPadSetKey(TERRA_PADKEY_BUG, text[0] == '-' ? "" : text);
        else if (!TrackerSettingSet(key, text))
            TerraRandoSettingSet(&g_settings.rando, key, text);
    }
    std::fclose(f);
}

} // namespace ui
