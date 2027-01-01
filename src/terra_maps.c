/*
 * Terranigma — map tracker (see terra_maps.h).
 *
 * Map numbers are the engine's own (the value in $7E:047E, the chest list's
 * "Map" column). The ROM has no table of place names, so names come from the
 * player: the overlay's Dev Tools show the current map and take a name for
 * it. Together with map_log.txt (every change, with the map it came from) this
 * builds the map -> place list the randomizer logic needs.
 */

#include "terra_maps.h"
#include "terra_file.h"
#include "terra_rock.h"
#include "terra_state.h"
#include "terra_tower.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "common_rtl.h"
#include "types.h"

extern uint8 g_ram[0x20000];

#define MAP_CURRENT  0x047E
#define MAP_PREVIOUS 0x0482
#define NAME_LEN     64

static const char kNamesPath[] = "maps.txt";
static const char kLogPath[] = "map_log.txt";

static char s_names[TERRA_MAP_COUNT][NAME_LEN];
static uint8 s_visited[TERRA_MAP_COUNT];
static int s_current = -1;
static FILE *s_log;

static int ReadWord(uint16 addr)
{
    return g_ram[addr] | (g_ram[addr + 1] << 8);
}

static void Trim(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = 0;
    size_t start = strspn(s, " \t");
    if (start)
        memmove(s, s + start, n - start + 1);
}

void TerraMapsLoad(void)
{
    memset(s_names, 0, sizeof s_names);
    FILE *f = fopen(kNamesPath, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#')
            continue;
        char *end;
        long map = strtol(line, &end, 10);
        if (end == line || map < 0 || map >= TERRA_MAP_COUNT)
            continue;
        Trim(end);
        snprintf(s_names[map], NAME_LEN, "%s", end);
    }
    fclose(f);
}

static void SaveNames(void)
{
    FILE *f = TerraFileBegin(kNamesPath, "w");
    if (!f)
        return;
    fprintf(f, "# Terranigma map names: <map number><TAB><name>. Edited in game\n"
               "# (Dev Tools > Map and warp) or by hand. Map number = $7E:047E.\n");
    for (int i = 0; i < TERRA_MAP_COUNT; i++)
        if (s_names[i][0])
            fprintf(f, "%d\t%s\n", i, s_names[i]);
    TerraFileCommit(f, kNamesPath);
}

static const char *Label(int map)
{
    return (map >= 0 && map < TERRA_MAP_COUNT && s_names[map][0]) ? s_names[map] : "?";
}

/* Debug warp (TerraMapsWarp), written into RAM by the next poll. */
static struct { int pending, map, x, y, entry, dir, b490, exit; } s_warp;

static void WriteWord(uint16 addr, int v)
{
    g_ram[addr] = (uint8)v;
    g_ram[addr + 1] = (uint8)(v >> 8);
}

/* Story flag bitfield at $7E:06C0, as $80:BB77 sets it. */
static void SetFlag(int flag)
{
    g_ram[0x06C0 + (flag >> 3)] |= (uint8)(1 << (flag & 7));
}

void TerraMapsWarp(int map, int x, int y, int entry)
{
    if (map <= 0 || map >= TERRA_MAP_COUNT)
        return;
    s_warp.map = map;
    s_warp.x = x;
    s_warp.y = y;
    s_warp.entry = entry;
    s_warp.exit = 0;
    s_warp.pending = 1;
}

void TerraMapsEntryPoint(int *x, int *y)
{
    *x = ReadWord(0x0492);
    *y = ReadWord(0x0494);
}

/* ---- arrival points from the exit table --------------------------------- */

#define EXIT_TABLE 0x818000u

static TerraMapSpawn s_spawns[TERRA_MAP_COUNT];
static bool s_spawns_read;

static int RomW(uint32 a) { return *RomPtr(a) | (*RomPtr(a + 1) << 8); }

/* Arrival data at a: dir, b490 bytes, then x and y words. */
static void AddSpawn(int src, int dest, uint32 a)
{
    if (dest <= 0 || dest >= TERRA_MAP_COUNT || s_spawns[dest].valid)
        return;
    TerraMapSpawn *sp = &s_spawns[dest];
    sp->valid = true;
    sp->from = src;
    sp->dir = *RomPtr(a);
    sp->b490 = *RomPtr(a + 1);
    sp->x = RomW(a + 2);
    sp->y = RomW(a + 4);
}

/* The first exit (lowest source map) that leads to a map gives its arrival
 * point: the same values the engine copies at $CD:884C. */
static void ReadSpawns(void)
{
    s_spawns_read = true;
    for (int src = 0; src < TERRA_MAP_ROM_COUNT; src++) {
        int ptr = RomW(EXIT_TABLE + 2u * (uint32)src);
        if (ptr < 0x8000)
            continue;
        uint32 a = 0x810000u | (uint32)ptr;
        for (int i = 0; i < 64 && *RomPtr(a) != 0xFF; i++, a += 12) {
            int dest = RomW(a + 4);
            if (dest < 0x8000) {
                AddSpawn(src, dest, a + 6);
                continue;
            }
            /* Conditional exit ($CD:8911): 10-byte alternatives (flag, map,
             * dir, b490, x, y) until $FFFF; every one is a way in. */
            uint32 c = 0x810000u | (uint32)dest;
            for (int k = 0; k < 32 && RomW(c) != 0xFFFF; k++, c += 10)
                AddSpawn(src, RomW(c + 2), c + 4);
        }
    }
}

const TerraMapSpawn *TerraMapsSpawn(int map)
{
    if (map <= 0 || map >= TERRA_MAP_COUNT)
        return NULL;
    if (!s_spawns_read)
        ReadSpawns();
    return s_spawns[map].valid ? &s_spawns[map] : NULL;
}

bool TerraMapsWarpTo(int map)
{
    const TerraMapSpawn *sp = TerraMapsSpawn(map);
    if (!sp)
        return false;
    s_warp.map = map;
    s_warp.x = sp->x;
    s_warp.y = sp->y;
    s_warp.dir = sp->dir;
    s_warp.b490 = sp->b490;
    s_warp.entry = 0;
    s_warp.exit = 1;
    s_warp.pending = 1;
    return true;
}

void TerraMapsWarpToAt(int map, int x, int y, int dir, int b490)
{
    s_warp.map = map;
    s_warp.x = x;
    s_warp.y = y;
    s_warp.dir = dir;
    s_warp.b490 = b490;
    s_warp.entry = 0;
    s_warp.exit = 1;
    s_warp.pending = 1;
}

bool TerraMapsWarping(void)
{
    return s_warp.pending != 0;
}

bool TerraMapsEnterAgain(bool (*mine)(int map))
{
    const int list = RomW(EXIT_TABLE + 2u * 2u);    /* the world map's exits */
    if (list < 0x8000)
        return false;
    uint32 a = 0x810000u | (uint32)list;
    for (int i = 0; i < 64 && *RomPtr(a) != 0xFF; i++, a += 12) {
        const int dest = RomW(a + 4);
        if (dest < 0x8000)
            continue;
        const bool inverse = (*RomPtr(a + 6) & 0x80) != 0;
        uint32 pick = 0;
        for (uint32 c = 0x810000u | (uint32)dest, k = 0; k < 32 && RomW(c) != 0xFFFF && !pick; k++, c += 10) {
            const int flag = RomW(c);
            if (flag == 0 || TerraFlag(flag) != inverse)
                pick = c;
        }
        if (!pick || !mine(RomW(pick + 2)))
            continue;
        TerraMapsWarpToAt(RomW(pick + 2), RomW(pick + 6), RomW(pick + 8), *RomPtr(pick + 4), *RomPtr(pick + 5));
        return true;
    }
    return false;
}

static void ApplyWarp(void)
{
    s_warp.pending = 0;
    if (s_warp.map == 5) {          /* COP 17 */
        SetFlag(0xF3);
        WriteWord(0x048C, s_warp.entry & 0xFF);
    } else if (s_warp.map == 2 && s_warp.exit) {    /* on foot, not in the ship */
        g_ram[0x06C0 + (0xF2 >> 3)] &= (uint8)~(1 << (0xF2 & 7));
    } else if (s_warp.map == 2) {   /* COP 18: on board */
        SetFlag(0xF2);
        WriteWord(0x048E, s_warp.entry & 0xFF);
    }
    if (s_warp.exit) {          /* bytes, as the exit code at $CD:884F stores them */
        g_ram[0x0484] = (uint8)s_warp.dir;
        g_ram[0x0490] = (uint8)s_warp.b490;
    } else {                    /* words, as COP 17 / COP 18 store them */
        WriteWord(0x0484, 1);
        WriteWord(0x0490, 0);
    }
    WriteWord(0x0492, s_warp.x);
    WriteWord(0x0494, s_warp.y);
    WriteWord(0x047C, s_warp.map);
    if (s_log) {
        fprintf(s_log, "# warp to map %d (%s), x %d y %d entry %d\n", s_warp.map,
                Label(s_warp.map), s_warp.x, s_warp.y, s_warp.entry);
        fflush(s_log);
    }
}

/* Dev switch TERRA_GIVE_ITEMS=7C,3F,...: one of each goes into the pack, after a second in a
 * playable map, without a warp and with the item in use as it is: for the test plan's states. */
static void GiveStep(int now, int stable_frames)
{
    static bool done;
    if (done || now <= 1 || stable_frames < 60)
        return;
    done = true;
    for (const char *i = getenv("TERRA_GIVE_ITEMS"); i && *i;) {
        char *e;
        const long item = strtol(i, &e, 16);
        if (e == i)
            break;
        if (item >= 0xC0)       /* one of ours, 4011 is the box */
            TerraDevItemGive((uint16_t)item);
        else if (TerraInvCount((int)item) < 1 && !TerraInvSet((int)item, 1))
            fprintf(stderr, "[terra] no room for item %02lX\n", item);
        i = *e ? e + 1 : e;
    }
}

/* Dev switch TERRA_WARP_TOUR=984,1004,...: once a playable map (> 1) has
 * been on screen for 5 seconds, warp to the next map of the list, and so on,
 * to look at many maps without opening the overlay each time. */
static void TourStep(int now, int stable_frames)
{
    static const char *next;
    static bool started;
    if (!started) {
        started = true;
        next = getenv("TERRA_WARP_TOUR");
    }
    if (!next || !*next || s_warp.pending || ReadWord(0x047C) || now <= 1 || stable_frames < 300)
        return;
    static bool flags_set;
    if (!flags_set) {
        /* TERRA_SET_FLAGS=074,1AF: set these flags (hex; -074: clear it; 9xx: crystal xx) right before the
         * first warp, i.e. after a save state was loaded. */
        flags_set = true;
        const char *f = getenv("TERRA_SET_FLAGS");
        while (f && *f) {
            char *e;
            long flag = strtol(f, &e, 16);
            if (e == f)
                break;
            if (flag >= 0x900)
                TerraRockTake((int)flag - 0x900);
            else if (flag <= -0x900)
                TerraRockReturn(-(int)flag - 0x900);
            else
                TerraSetFlag((int)labs(flag), flag >= 0);
            if (s_log) {
                fprintf(s_log, "# tour: flag %03lX %s\n", labs(flag), flag < 0 ? "cleared" : "set");
                fflush(s_log);
            }
            f = *e ? e + 1 : e;
        }
        /* TERRA_SET_ITEMS=4F,5D: these are in the pack, the last one in Ark's hand
         * ($0648), as people want to see it (COP 58). */
        for (const char *i = getenv("TERRA_SET_ITEMS"); i && *i;) {
            char *e;
            const long item = strtol(i, &e, 16);
            if (e == i)
                break;
            TerraInvSet((int)item, 1);
            g_ram[0x648] = (uint8)item;
            i = *e ? e + 1 : e;
        }
    }
    char *end;
    long map = strtol(next, &end, 10);
    if (*end == '@' && map > 0 && map < TERRA_MAP_COUNT) {
        /* "262@120:168:0:102": arrive at x:y with dir and b490 as a script's
         * COP 14 gives them, for maps no exit leads to. */
        long v[4] = {0, 0, 0, 0};
        for (int i = 0; i < 4 && (i == 0 ? *end == '@' : *end == ':'); i++)
            v[i] = strtol(end + 1, &end, 10);
        TerraMapsWarpToAt((int)map, (int)v[0], (int)v[1], (int)v[2], (int)v[3]);
        map = 0;
    }
    next = *end ? end + 1 : end;   /* skip the comma; "" ends the tour */
    if (map > 0 && !TerraMapsWarpTo((int)map) && s_log) {
        fprintf(s_log, "# tour: map %ld has no arrival point\n", map);
        fflush(s_log);
    }
}

void TerraMapsPoll(void)
{
    /* A warp waits until a real map (not the boot/title state, map 0) has
     * been on screen for half a second with no map change requested, so a
     * save state loaded right after asking for it does not swallow it. */
    static int stable_map = -1, stable_frames;
    int now = ReadWord(MAP_CURRENT);
    if (now != stable_map) {
        stable_map = now;
        stable_frames = 0;
    } else if (stable_frames < 1000) {
        stable_frames++;
    }
    if (s_warp.pending && now != 0 && stable_frames >= 30 && ReadWord(0x047C) == 0)
        ApplyWarp();
    GiveStep(now, stable_frames);
    TourStep(now, stable_frames);
    int map = ReadWord(MAP_CURRENT);
    if (map == s_current || map < 0 || map >= TERRA_MAP_COUNT)
        return;
    int from = s_current;
    s_current = map;
    s_visited[map] = 1;
    if (s_log && from >= 0) {
        char stamp[16];
        time_t now = time(NULL);
        strftime(stamp, sizeof stamp, "%H:%M:%S", localtime(&now));
        fprintf(s_log, "%s  %4d -> %4d   %s -> %s\n", stamp, from, map, Label(from), Label(map));
        fflush(s_log);
    }
}

int TerraMapsCurrent(void)
{
    return s_current;
}

int TerraMapsPrevious(void)
{
    return ReadWord(MAP_PREVIOUS);
}

const char *TerraMapsName(int map)
{
    return (map >= 0 && map < TERRA_MAP_COUNT) ? s_names[map] : "";
}

void TerraMapsSetName(int map, const char *name)
{
    if (map < 0 || map >= TERRA_MAP_COUNT)
        return;
    snprintf(s_names[map], NAME_LEN, "%s", name ? name : "");
    Trim(s_names[map]);
    SaveNames();
}

int TerraMapsNamedCount(void)
{
    int n = 0;
    for (int i = 0; i < TERRA_MAP_COUNT; i++)
        n += s_names[i][0] != 0;
    return n;
}

bool TerraMapsVisited(int map)
{
    return map >= 0 && map < TERRA_MAP_COUNT && s_visited[map];
}

int TerraMapsVisitedCount(void)
{
    int n = 0;
    for (int i = 0; i < TERRA_MAP_COUNT; i++)
        n += s_visited[i];
    return n;
}

void TerraMapsLogSetEnabled(bool on)
{
    if (on && !s_log) {
        s_log = fopen(kLogPath, "a");
        if (s_log) {
            fprintf(s_log, "# map log started, current map %d (%s)\n", s_current, Label(s_current));
            fflush(s_log);
        }
    } else if (!on && s_log) {
        fclose(s_log);
        s_log = NULL;
    }
}

bool TerraMapsLogEnabled(void)
{
    return s_log != NULL;
}
