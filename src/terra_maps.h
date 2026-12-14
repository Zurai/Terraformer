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

#define TERRA_MAP_COUNT 0x800 /* the game has 1110 maps (chest pointer table) */

/* Reads maps.txt. */
void TerraMapsLoad(void);
/* Once per simulated frame: notices map changes and logs them. */
void TerraMapsPoll(void);

int TerraMapsCurrent(void);
int TerraMapsPrevious(void);
/* "" when the map has no name yet. */
const char *TerraMapsName(int map);
/* Sets (or clears, with "") a name and rewrites maps.txt. */
void TerraMapsSetName(int map, const char *name);
int TerraMapsNamedCount(void);
/* Maps entered this session. */
int TerraMapsVisitedCount(void);

void TerraMapsLogSetEnabled(bool on);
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

#ifdef __cplusplus
}
#endif

#endif
