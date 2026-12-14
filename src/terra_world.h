#ifndef TERRA_WORLD_H
#define TERRA_WORLD_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Overworld tiles (map 2 on foot, map 5 in flight): 256 x 256 tiles of
 * 16 px, one byte each, raw in the ROM -- rows 0-127 at $D9:0000, rows
 * 128-255 at $DB:8000. The game streams them into the ring buffer
 * $7E:A000 (64 rows, buffer row = world row mod 64). Deep ocean is $AB.
 *
 * Continent numbers are the tower that revives them: 1 Eurasia,
 * 2 South America, 3 Africa, 4 North America, 5 Australia.
 */

/* Dev switch TERRA_SINK=5 (or 25, 12345 ...): turn the listed continents
 * into ocean in the loaded ROM image. Needs continents.bin next to the
 * game, made by tools/re/worldmap.py --mask. Call once the cart is loaded. */
void TerraWorldInit(void);

#ifdef __cplusplus
}
#endif

#endif
