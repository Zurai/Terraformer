/* Overworld tiles and continents, see terra_world.h. */

#include "terra_world.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "types.h"

#define WORLD_TILES 0x10000
#define SHELF 0xAA   /* shallow sea around the continents (light) */

static uint8 s_mask[WORLD_TILES];      /* continent 0-5 per tile */
static uint8 s_original[WORLD_TILES];  /* tiles as the ROM has them */
static bool s_ready;
static unsigned s_forced;              /* TERRA_SINK */
static unsigned s_sunk;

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

static int Apply(unsigned mask)
{
    for (int i = 0; i < WORLD_TILES; i++)
        *RomPtr(TileAddr(i)) = s_original[i];
    if (!mask)
        return 0;
    /* Land becomes shelf sea; then, twice, coast tiles touching what sank
     * follow it, so no beach is left floating. The outer shelf edge stays
     * and reads as the drowned continent's outline. */
    static uint8 sunk[WORLD_TILES], next[WORLD_TILES];
    int changed = 0;
    for (int i = 0; i < WORLD_TILES; i++) {
        sunk[i] = s_mask[i] && (mask & (1u << s_mask[i]));
        if (sunk[i]) {
            *RomPtr(TileAddr(i)) = SHELF;
            changed++;
        }
    }
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < WORLD_TILES; i++) {
            next[i] = sunk[i];
            if (sunk[i] || !IsCoast(s_original[i]))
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
    return changed;
}

void TerraWorldInit(void)
{
    FILE *f = fopen("continents.bin", "rb");
    size_t got = f ? fread(s_mask, 1, sizeof s_mask, f) : 0;
    if (f)
        fclose(f);
    if (got != sizeof s_mask) {
        fprintf(stderr, "[terra] continents.bin missing or short (%zu bytes): continents cannot sink\n",
                got);
        fflush(stderr);
        return;
    }
    for (int i = 0; i < WORLD_TILES; i++)
        s_original[i] = *RomPtr(TileAddr(i));
    s_ready = true;

    const char *sink = getenv("TERRA_SINK");
    for (const char *p = sink ? sink : ""; *p; p++)
        if (*p >= '1' && *p <= '5')
            s_forced |= 1u << (*p - '0');
    if (s_forced) {
        TerraWorldSetSunk(0);
        fprintf(stderr, "[terra] TERRA_SINK=%s: always under water\n", sink);
        fflush(stderr);
    }
}

bool TerraWorldReady(void)
{
    return s_ready;
}

void TerraWorldSetSunk(unsigned mask)
{
    mask = (mask | s_forced) & 0x3Eu;
    if (!s_ready || mask == s_sunk)
        return;
    int changed = Apply(mask);
    s_sunk = mask;
    fprintf(stderr, "[terra] continents under water: mask %02X, %d tiles\n", mask, changed);
    fflush(stderr);
}

unsigned TerraWorldSunk(void)
{
    return s_sunk;
}
