#ifndef TERRA_WORLD_H
#define TERRA_WORLD_H

#include <stdbool.h>

#include "terra_seed.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Overworld tiles (map 2 on foot, map 5 in flight): 256 x 256 tiles of
 * 16 px, one byte each, raw in the ROM -- rows 0-127 at $D9:0000, rows
 * 128-255 at $DB:8000. The game streams them into the ring buffer
 * $7E:A000 (64 rows, buffer row = world row mod 64) when the overworld is
 * entered and while it scrolls, so a change made in the ROM image shows the
 * next time the overworld loads. $AA is shelf sea, $AB deep ocean.
 *
 * The small map in the corner is a picture of its own; there the same land
 * goes under.
 *
 * Continent numbers are the tower that revives them: 1 Eurasia,
 * 2 South America, 3 Africa, 4 North America, 5 Australia. Which tile
 * belongs to which continent: TerraRandoContinents (terra_rando.h).
 */

/* Keeps a copy of the original tiles; after TerraRandoInit. Dev switch
 * TERRA_SINK=5 (or 25, 12345 ...) sinks those continents for good. Call
 * once the cart is loaded. */
void TerraWorldInit(void);
/* False with an unknown ROM: then nothing can sink. */
bool TerraWorldReady(void);
/* Bit n set = continent n is under water. Restores the original tiles of
 * the others. Cheap when nothing changes. */
void TerraWorldSetSunk(unsigned mask);
/* The seed in play decides how the land is split into continents (its "world" line). */
void TerraWorldUseSeed(void);
/* The mask of the last TerraWorldSetSunk. */
unsigned TerraWorldSunk(void);
/* The 256 x 256 tiles as they are with every continent risen: with the cave and
 * the jetties of the seed, and what has come since (towns, harbours, Mu). */
const unsigned char *TerraWorldTiles(void);
/* The game draws most towns only once the humans are back (flag $400); some
 * are in the map from the start. Bit n set = those behind a "gate" of deed n
 * are bare ground. As TerraWorldSetCave. */
void TerraWorldSetHidden(unsigned deeds);
/* This tile is such a town, hidden right now. */
bool TerraWorldHiddenAt(int x, int y);
/* Draws a cave mouth at this tile, x < 0: none. Only while the overworld is
 * not on screen. */
void TerraWorldSetCave(int x, int y);
/* Builds these jetties, besides those of the game. The ship (flag $0F4) can
 * land and be boarded at every one. As TerraWorldSetCave. */
void TerraWorldSetDocks(const TerraDock *docks, int count);
/* Once per frame. */
void TerraWorldPoll(int map);
/* This tile, or the coast it stands at, is under water. */
bool TerraWorldSunkAt(int x, int y);
/* Continent of a tile, 0 = none. */
int TerraWorldContinentAt(int x, int y);

#ifdef __cplusplus
}
#endif

#endif
