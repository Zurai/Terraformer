/* Overworld tiles and continents, see terra_world.h. */

#include "terra_world.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "common_rtl.h"
#include "types.h"

#define WORLD_TILES 0x10000
#define SHELF 0xAA   /* shallow sea around the continents (light) */
#define DEEP  0xAB   /* open ocean (dark) */

/* Coast and reef tiles: water, but drawn as the edge of the land
 * (tools/re/worldmap.py WATER minus $AA/$AB). */
static bool IsCoast(uint8 v)
{
    return v == 0xA6 || v == 0xA7 || v == 0xAE || v == 0xAF || (v >= 0xB2 && v <= 0xBF) ||
           v == 0xC6 || v == 0xC7 || v == 0xCE || v == 0xCF;
}

static uint32 TileAddr(int i)
{
    return i < 0x8000 ? 0xD90000u + (uint32)i : 0xDB8000u + (uint32)(i - 0x8000);
}

void TerraWorldInit(void)
{
    const char *sink = getenv("TERRA_SINK");
    if (!sink || !*sink)
        return;
    unsigned wanted = 0;
    for (const char *p = sink; *p; p++)
        if (*p >= '1' && *p <= '5')
            wanted |= 1u << (*p - '0');
    static uint8 mask[WORLD_TILES];
    FILE *f = fopen("continents.bin", "rb");
    size_t got = f ? fread(mask, 1, sizeof mask, f) : 0;
    if (f)
        fclose(f);
    if (got != sizeof mask) {
        fprintf(stderr, "[terra] TERRA_SINK: continents.bin missing or short (%zu bytes)\n", got);
        return;
    }
    /* Land becomes shelf sea; then, twice, coast tiles touching what sank
     * follow it, so no beach is left floating. The outer shelf edge stays
     * and reads as the drowned continent's outline. */
    static uint8 sunk[WORLD_TILES];
    int changed = 0;
    for (int i = 0; i < WORLD_TILES; i++) {
        sunk[i] = mask[i] && (wanted & (1u << mask[i]));
        if (sunk[i]) {
            *RomPtr(TileAddr(i)) = SHELF;
            changed++;
        }
    }
    for (int pass = 0; pass < 2; pass++) {
        static uint8 next[WORLD_TILES];
        for (int i = 0; i < WORLD_TILES; i++) {
            next[i] = sunk[i];
            if (sunk[i] || !IsCoast(*RomPtr(TileAddr(i))))
                continue;
            int x = i & 255, y = i >> 8;
            for (int dy = -1; dy <= 1 && !next[i]; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int ny = y + dy;
                    if (ny < 0 || ny > 255)
                        continue;
                    if (sunk[ny * 256 + ((x + dx) & 255)]) {
                        next[i] = 1;
                        break;
                    }
                }
        }
        for (int i = 0; i < WORLD_TILES; i++) {
            if (next[i] && !sunk[i]) {
                *RomPtr(TileAddr(i)) = SHELF;
                changed++;
            }
            sunk[i] = next[i];
        }
    }
    (void)DEEP;
    fprintf(stderr, "[terra] TERRA_SINK=%s: %d overworld tiles turned into ocean\n", sink, changed);
}
