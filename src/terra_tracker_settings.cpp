/* The settings of the trackers in randomizer.ini, see terra_tracker_internal.h. */

#include "terra_tracker_internal.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>

extern "C" {
#include "desktop/display_aspect.h"
}

namespace tracker {

/* One hex digit for four switches. */
static void ReadBits(const char *value, bool *bits, int count)
{
    for (int i = 0; i < count && value[i / 4]; i++) {
        const char c = value[i / 4];
        const int digit = c >= 'A' ? (c & 0xDF) - 'A' + 10 : c - '0';
        bits[i] = digit >> (i & 3) & 1;
    }
}

static std::string WriteBits(const bool *bits, int count)
{
    std::string out;
    for (int i = 0; i < count; i += 4) {
        int digit = 0;
        for (int b = 0; b < 4; b++)
            digit |= bits[i + b] << b;
        out += "0123456789ABCDEF"[digit];
    }
    return out;
}

static const struct { const char *key; bool *on; } kSwitch[] = {
    {"ItemTracker", &g_tracker.items}, {"TrackerFoundOnly", &g_tracker.found_only},
    {"LocationTracker", &g_tracker.checks}, {"LocationsToDo", &g_tracker.checks_quest},
    {"LocationsUnsure", &g_tracker.checks_unsure}, {"LocationsOutOfReach", &g_tracker.checks_shut},
    {"LocationsSkipped", &g_tracker.checks_skipped}, {"TrackerSwap", &g_tracker.swap},
    {"TrackerBestGear", &g_tracker.best_gear}, {"LocationsOnlyHere", &g_tracker.only_here},
    {"MapTracker", &g_tracker.map}, {"MapFollowsArk", &g_tracker.map_follow}, {"MapFollowsInside", &g_tracker.map_inside},
    {"MapNames", &g_tracker.map_names}, {"MapDone", &g_tracker.map_done},
    {"MapRed", &g_tracker.map_red}, {"LocationsDone", &g_tracker.checks_done},
    {"LocationsLast", &g_tracker.checks_last},
    {"LocationsLevels", &g_tracker.checks_levels},
};

static const char *const kGroupKey[TRACK_GROUPS] = {"TrackerRings", "TrackerConsumables", "TrackerWeapons",
                                                    "TrackerArmor", "TrackerOther", "TrackerOurs"};

static const struct { const char *key; int *at; } kWindow[] = {
    {"MapWindow", g_tracker.map_window}, {"GameWindow", g_tracker.game_window},
    {"TrackerWindow", g_tracker.items_window}, {"LocationsWindow", g_tracker.checks_window},
};

static int *WindowOf(const char *key)
{
    for (const auto &w : kWindow)
        if (!std::strcmp(key, w.key))
            return w.at;
    return nullptr;
}

/* Those for 16:9 have "Wide" in front. */
static bool LayoutSet(const char *key, const char *value)
{
    const bool wide = !std::strncmp(key, "Wide", 4);
    TrackerLayout &to = g_tracker.over[wide];
    const int n = std::atoi(value);
    key += wide ? 4 : 0;
    if (!std::strcmp(key, "OverSize")) {
        to.size = std::clamp(n, kOverLeast, kOverMost);
    } else if (!std::strcmp(key, "OverColumns")) {
        to.columns = std::clamp(n, 0, 24);
    } else if (!std::strcmp(key, "OverBackground")) {
        to.back = std::clamp(n, 0, 100);
    } else if (!std::strcmp(key, "OverOwn")) {
        to.own = n != 0;
    } else if (!std::strcmp(key, "OverAt")) {
        int r[2];
        if (std::sscanf(value, "%d,%d", &r[0], &r[1]) == 2)
            for (int i = 0; i < 2; i++)
                to.at[i] = std::clamp(r[i], 0, 1000);
    } else if (!std::strcmp(key, "OverSpots")) {
        to.spots.clear();
        for (const char *p = value; p && *p; p = std::strchr(p, ';'), p = p ? p + 1 : p) {
            TrackerSpot spot;
            unsigned item;
            if (std::sscanf(p, "%x,%d,%d,%d", &item, &spot.x, &spot.y, &spot.size) != 4)
                continue;
            const int ours = (int)item - OURS_FIRST;    /* the ROM and its names are not read yet */
            const bool known = item == BEST_WEAPON || item == BEST_ARMOR ||
                               (item > 0 && item < 0xC0 && (kIcon[item] || (ours >= 0 && ours < (int)std::size(kOurs))));
            spot.item = (int)item;
            if (!known || std::any_of(to.spots.begin(), to.spots.end(), [&](const TrackerSpot &o) { return o.item == spot.item; }))
                continue;
            spot.x = std::clamp(spot.x, -1500, 1500);
            spot.y = std::clamp(spot.y, 0, 1000);
            spot.size = spot.size ? std::clamp(spot.size, kOverLeast, kOverMost) : 0;
            to.spots.push_back(spot);
        }
    } else {
        return false;
    }
    to.used = true;
    return true;
}

static void LayoutWrite(FILE *f, const TrackerLayout &from, const char *front)
{
    if (!from.used)
        return;
    std::fprintf(f, "%sOverSize = %d\n%sOverColumns = %d\n%sOverBackground = %d\n%sOverAt = %d,%d\n%sOverOwn = %d\n",
                 front, from.size, front, from.columns, front, from.back, front, from.at[0], from.at[1], front, from.own);
    if (from.spots.empty())
        return;
    std::fprintf(f, "%sOverSpots = ", front);
    for (const TrackerSpot &spot : from.spots)
        std::fprintf(f, "%02X,%d,%d,%d;", (unsigned)spot.item, spot.x, spot.y, spot.size);
    std::fprintf(f, "\n");
}

} // namespace tracker

using namespace tracker;

bool TrackerSettingSet(const char *key, const char *value)
{
    const int n = std::atoi(value);
    for (const auto &s : kSwitch)
        if (!std::strcmp(key, s.key)) {
            *s.on = n != 0;
            return true;
        }
    if (LayoutSet(key, value))
        return true;
    if (!std::strcmp(key, "TrackerWidth"))
        g_tracker.width = std::clamp(n, 60, 160);
    else if (!std::strcmp(key, "LocationsWidth"))
        g_tracker.checks_width = std::clamp(n, 70, 200);
    else if (!std::strcmp(key, "TrackerColumns"))
        g_tracker.columns = std::clamp(n, 0, 24);
    else if (!std::strcmp(key, "TrackerPlace"))
        g_tracker.items_place = std::clamp(n, 0, TRACK_PLACES - 1);
    else if (!std::strcmp(key, "LocationsPlace"))
        g_tracker.checks_place = std::clamp<int>(n, 0, TRACK_WINDOW);
    else if (WindowOf(key)) {
        int r[4];
        if (std::sscanf(value, "%d,%d,%d,%d", &r[0], &r[1], &r[2], &r[3]) == 4)
            std::copy(r, r + 4, WindowOf(key));
    } else if (!std::strcmp(key, "TrackerHidden"))
        ReadBits(value, g_tracker.hidden, 0xC0);
    else if (!std::strcmp(key, "LocationsHidden"))
        ReadBits(value, g_tracker.area_hidden, TRACK_AREAS);
    else if (!std::strcmp(key, "LocationsFolded"))
        ReadBits(value, g_tracker.area_folded, TRACK_AREAS);
    else {
        for (int g = 0; g < TRACK_GROUPS; g++)
            if (!std::strcmp(key, kGroupKey[g])) {
                g_tracker.group[g] = n != 0;
                return true;
            }
        return false;
    }
    return true;
}

void TrackerSettingsWrite(FILE *f)
{
    std::fprintf(f, "\n[Tracker]\n");
    for (const auto &s : kSwitch)
        std::fprintf(f, "%s = %d\n", s.key, *s.on);
    std::fprintf(f, "TrackerWidth = %d\nLocationsWidth = %d\n", g_tracker.width, g_tracker.checks_width);
    for (int g = 0; g < TRACK_GROUPS; g++)
        std::fprintf(f, "%s = %d\n", kGroupKey[g], g_tracker.group[g]);
    for (const auto &w : kWindow)
        if (w.at[2] > 0)
            std::fprintf(f, "%s = %d,%d,%d,%d\n", w.key, w.at[0], w.at[1], w.at[2], w.at[3]);
    std::fprintf(f, "# 0 beside the picture, 1 a window of its own, 2 over the picture\nTrackerPlace = %d\nLocationsPlace = %d\n",
                 g_tracker.items_place, g_tracker.checks_place);
    std::fprintf(f, "TrackerColumns = %d\n", g_tracker.columns);
    std::fprintf(f, "# Over the picture, Wide: in 16:9. Spots: item, from the middle, from the top, size\n");
    LayoutWrite(f, g_tracker.over[0], "");
    LayoutWrite(f, g_tracker.over[1], "Wide");
    std::fprintf(f, "# One bit for every item and every area that is hidden\nTrackerHidden = %s\nLocationsHidden = %s\n"
                    "LocationsFolded = %s\n",
                 WriteBits(g_tracker.hidden, 0xC0).c_str(), WriteBits(g_tracker.area_hidden, TRACK_AREAS).c_str(),
                 WriteBits(g_tracker.area_folded, TRACK_AREAS).c_str());
}
