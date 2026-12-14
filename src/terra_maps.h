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

#define TERRA_MAP_COUNT 0x400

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

#ifdef __cplusplus
}
#endif

#endif
