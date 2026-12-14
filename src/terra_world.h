#ifndef TERRA_WORLD_H
#define TERRA_WORLD_H

#include <stdbool.h>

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
 * Continent numbers are the tower that revives them: 1 Eurasia,
 * 2 South America, 3 Africa, 4 North America, 5 Australia. Which tile
 * belongs to which continent comes from continents.bin next to the game,
 * made by tools/re/worldmap.py --mask.
 */

/* Reads continents.bin and keeps a copy of the original tiles. Dev switch
 * TERRA_SINK=5 (or 25, 12345 ...) sinks those continents for good. Call
 * once the cart is loaded. */
void TerraWorldInit(void);
/* False if continents.bin is missing: then nothing can sink. */
bool TerraWorldReady(void);
/* Bit n set = continent n is under water. Restores the original tiles of
 * the others. Cheap when nothing changes. */
void TerraWorldSetSunk(unsigned mask);
unsigned TerraWorldSunk(void);

#ifdef __cplusplus
}
#endif

#endif
