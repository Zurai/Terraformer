/*
 * Terranigma — map tracker (see terra_maps.h).
 *
 * Map numbers are the engine's own (the value in $7E:047E, the chest list's
 * "Map" column). The ROM has no table of place names, so names come from the
 * player: the overlay's Debug menu shows the current map and takes a name for
 * it. Together with map_log.txt (every change, with the map it came from) this
 * builds the map -> place list the randomizer logic needs.
 */

#include "terra_maps.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
    FILE *f = fopen(kNamesPath, "w");
    if (!f)
        return;
    fprintf(f, "# Terranigma map names: <map number><TAB><name>. Edited in game\n"
               "# (Debug menu) or by hand. Map number = $7E:047E.\n");
    for (int i = 0; i < TERRA_MAP_COUNT; i++)
        if (s_names[i][0])
            fprintf(f, "%d\t%s\n", i, s_names[i]);
    fclose(f);
}

static const char *Label(int map)
{
    return (map >= 0 && map < TERRA_MAP_COUNT && s_names[map][0]) ? s_names[map] : "?";
}

void TerraMapsPoll(void)
{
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
