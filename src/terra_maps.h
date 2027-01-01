#ifndef TERRA_MAPS_H
#define TERRA_MAPS_H

#include <stdbool.h>

/*
 * Map tracker: which map the player is on, a log of every map change, and
 * names for map numbers that the player types in through the overlay.
 *
 * RAM (found 2026-12-14, map change code at $CD:86F8):
 *   $7E:047C  requested map: non-zero makes the engine load that map
 *   $7E:047E  current map number
 *   $7E:0480  current map number x 2 (index into per-map tables)
 *   $7E:0482  previous map number
 *
 * Files in the working directory (beside seed.txt):
 *   maps.txt     "<map>\t<name>" per line, decimal map numbers; read at start,
 *                rewritten when a name changes
 *   map_log.txt  one line per map change while the log is on
 */

#ifdef __cplusplus
extern "C" {
#endif

#define TERRA_MAP_COUNT 0x800 /* room for every map number */
#define TERRA_MAP_ROM_COUNT 1110 /* maps in the game (chest and exit pointer tables) */

/* Reads maps.txt. */
void TerraMapsLoad(void);
/* Once per simulated frame: notices map changes and logs them. */
void TerraMapsPoll(void);

/* $7E:047E: 0 boot, 1 title, 2 and 5 overworld, 3 Underworld, 4 save screen. */
int TerraMapsCurrent(void);
/* $7E:0482. */
int TerraMapsPrevious(void);
/* "" when the map has no name yet. */
const char *TerraMapsName(int map);
/* Sets (or clears, with "") a name and rewrites maps.txt. */
void TerraMapsSetName(int map, const char *name);
/* How many maps have a name. */
int TerraMapsNamedCount(void);
/* Maps entered this session. */
int TerraMapsVisitedCount(void);
/* This one was entered in this session. */
bool TerraMapsVisited(int map);

/* map_log.txt: on goes on at its end. */
void TerraMapsLogSetEnabled(bool on);
/* It is being written. */
bool TerraMapsLogEnabled(void);

/*
 * Debug warp, applied at the end of the next simulated frame. Does what the
 * script commands do: $0492/$0494 = x/y, $0484 = 1, $0490 = 0, $047C = map.
 * Map 5 and map 2 are entered the way COP 17 and COP 18 enter them
 * ($80:8AC0 / $80:8AF7): COP 17 also sets flag $F3 and $048C = entry,
 * COP 18 sets flag $F2 and $048E = entry. Map 0 cannot be requested. The
 * warp waits until a real map (not map 0, the boot/title state) has been
 * stable for 30 frames with no map change pending.
 */
void TerraMapsWarp(int map, int x, int y, int entry);
/* Entry point of the current map ($0492/$0494, set by the last map change). */
void TerraMapsEntryPoint(int *x, int *y);

/*
 * Arrival points from the exit table at $81:8000 (one word per map, a list
 * of 12-byte exits: x, y, w, h in tiles, destination map word, facing
 * ($0484), $0490 byte, arrival x and y words; $FF ends the list; a map
 * word >= $8000 points to conditional alternatives, see exits.py). A map's
 * arrival point is the first exit that leads to it; maps only reached by
 * script or from a world map have none.
 */
typedef struct TerraMapSpawn {
    bool valid;
    int from, dir, b490, x, y;
} TerraMapSpawn;
/* Never NULL; valid says whether there is one. */
const TerraMapSpawn *TerraMapsSpawn(int map);
/* Warp to a map's arrival point, the way its exit enters it. False if the
 * map has no arrival point. */
bool TerraMapsWarpTo(int map);
/* Warp with an arrival of our own, as a script's COP 14 gives it. */
void TerraMapsWarpToAt(int map, int x, int y, int dir, int b490);
/* A warp was asked for and has not begun yet. */
bool TerraMapsWarping(void);
/* Into a town the way the world map's entrance leads now: the first of the
 * world map's conditional exits whose way, as the flags pick it today, leads
 * into a map of the town (as "mine" says). False if there is none. */
bool TerraMapsEnterAgain(bool (*mine)(int map));

#ifdef __cplusplus
}
#endif

#endif
