/* Overworld tiles and continents, see terra_world.h. */

#include "terra_world.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_rando.h"
#include "types.h"

#define WORLD_TILES 0x10000
#define SHELF 0xAA   /* shallow sea around the continents (light) */
#define CAVE  0x65   /* cave mouth, the tile of the portal in South America */
#define JETTY 0x89   /* the ship only halts in front of $88-$8F ($80:C495) */
#define SHORE 0xBB   /* coast the ship can lie at; it sails on $A0-$BF */

static uint8 s_mask[WORLD_TILES];      /* continent 0-5 per tile */
static uint8 s_rom[WORLD_TILES];       /* tiles as the ROM has them */
static uint8 s_original[WORLD_TILES];  /* with our cave and jetties */
static int s_cave = -1;
static TerraDock s_dock[TERRA_MAX_DOCKS];
static int s_dock_count;
static bool s_ready;
static unsigned s_forced;              /* TERRA_SINK */
static unsigned s_sunk;
static unsigned s_hidden;

/* ---- tiles that change --------------------------------------------------
 *
 * $DA:0000: one pointer per row of the overworld (row y at index y + 1) to
 * entries of 10 bytes, $FFFF ends: map, condition (flag $400 + n), tiles,
 * count - 1, x, y. The game lays them over the map it has loaded: towns that
 * grow, harbours, airfields. On sunken land they would stand in the sea, so
 * there their map becomes one that does not exist. */
#define CHANGE_BANK   0xDA0000u
#define CHANGE_MAX    256
#define CHANGE_NO_MAP 0x7FFE

static struct { uint8 *entry; uint8 map, continent; } s_change[CHANGE_MAX];
static int s_changes;

/* Some lie on tiles that are sea until then: up to two off the coast. */
static int ContinentNear(int x, int y, int count)
{
    for (int r = 0; r <= 2; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx < count + r; dx++) {
                const int n = s_mask[((y + dy) & 255) * 256 + ((x + dx) & 255)];
                if (n)
                    return n;
            }
    return 0;
}

static void ChangesFind(void)
{
    for (int y = 0; y < 255; y++) {
        const uint8 *row = RomPtr(CHANGE_BANK + 2u * (unsigned)(y + 1));
        const unsigned at = row[0] | (unsigned)row[1] << 8;
        if (at < 0x200 || at > 0xFF00)
            continue;
        for (uint8 *e = RomPtr(CHANGE_BANK + at); (e[0] & e[1]) != 0xFF && s_changes < CHANGE_MAX;
             e += 10) {
            if ((e[0] != 2 && e[0] != 5) || e[1])
                continue;
            s_change[s_changes].entry = e;
            s_change[s_changes].map = e[0];
            s_change[s_changes++].continent = (uint8)ContinentNear(e[8], y, e[6] + 1);
        }
    }
}

static void ChangesSink(unsigned mask)
{
    for (int i = 0; i < s_changes; i++) {
        const int n = s_change[i].continent;
        const int map = n && (mask & (1u << n)) ? CHANGE_NO_MAP : s_change[i].map;
        s_change[i].entry[0] = (uint8)map;
        s_change[i].entry[1] = (uint8)(map >> 8);
    }
}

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
    ChangesSink(mask);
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
    TerraRandoContinents(s_mask);
    if (!memchr(s_mask, 1, sizeof s_mask)) {
        fprintf(stderr, "[terra] unknown ROM: continents cannot sink\n");
        fflush(stderr);
        return;
    }
    for (int i = 0; i < WORLD_TILES; i++)
        s_rom[i] = s_original[i] = *RomPtr(TileAddr(i));
    ChangesFind();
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

static int Tile(int x, int y)
{
    return (y & 255) * 256 + (x & 255);
}

/* Towns the ROM's map always shows: the map they lead to, where they are,
 * and the ground around them. Loire Castle goes with its moat. */
static const struct { short map; uint8 x, y, w, h, ground[2]; } kTown[] = {
    {113, 35, 91, 1, 1, {0x2C}},        /* Toll */
    {115, 55, 61, 1, 1, {0x00}},        /* Molly */
    {144, 30, 120, 1, 1, {0x01}},       /* Caravan */
    {149, 224, 54, 1, 1, {0x02}},       /* Penginea */
    {156, 38, 85, 5, 5, {0x00}},        /* Loire Castle */
    {190, 38, 90, 2, 1, {0x2B, 0x2C}},  /* Loire */
    {910, 29, 98, 1, 1, {0x33}},        /* Litz */
    {1004, 124, 157, 1, 1, {0x00}},     /* Suncoast */
    {1036, 67, 73, 2, 1, {0x00, 0x2C}}, /* Mosque */
    {1098, 31, 77, 1, 1, {0x28}},       /* Rich's */
};
#define TOWNS (int)(sizeof kTown / sizeof kTown[0])

static bool TownHidden(int i)
{
    return (s_hidden >> TerraSeedGate(kTown[i].map)) & 1;
}

static void Rebuild(void)
{
    if (!s_ready)
        return;
    memcpy(s_original, s_rom, sizeof s_original);
    for (int i = 0; i < TOWNS; i++)
        for (int n = 0; TownHidden(i) && n < kTown[i].w * kTown[i].h; n++)
            s_original[Tile(kTown[i].x + n % kTown[i].w, kTown[i].y + n / kTown[i].w)] =
                kTown[i].ground[kTown[i].h == 1 ? n : 0];
    for (int i = 0; i < s_dock_count; i++) {
        const TerraDock *d = &s_dock[i];
        uint8 *sea = &s_original[Tile(d->x, d->north ? d->y - 1 : d->y + 1)];
        s_original[Tile(d->x, d->y)] = JETTY;
        if (*sea < 0xA0 || *sea > 0xBF)
            *sea = SHORE;
    }
    if (s_cave >= 0)
        s_original[s_cave] = CAVE;
    Apply(s_sunk);
}

void TerraWorldSetHidden(unsigned deeds)
{
    deeds &= 0x3Eu;         /* gate 0: none */
    if (!s_ready || deeds == s_hidden)
        return;
    s_hidden = deeds;
    Rebuild();
    fprintf(stderr, "[terra] towns hidden: deeds %02X\n", deeds);
    fflush(stderr);
}

bool TerraWorldHiddenAt(int x, int y)
{
    for (int i = 0; i < TOWNS; i++)
        if (x >= kTown[i].x && x < kTown[i].x + kTown[i].w && y >= kTown[i].y &&
            y < kTown[i].y + kTown[i].h)
            return TownHidden(i);
    return false;
}

void TerraWorldSetCave(int x, int y)
{
    const int to = x < 0 ? -1 : Tile(x, y);
    if (to == s_cave)
        return;
    s_cave = to;
    Rebuild();
}

/* ---- jetties -------------------------------------------------------------
 *
 * $99:FAF3: where the ship lands and is boarded, 14 bytes each, checked by
 * $C4:FA52 once flag $0F4 is set: x, y, w, h (tiles), the button that must be
 * held, a map or 0 (go ashore one tile on), then that map's arrival. Boarding
 * puts the ship in front of Ark wherever it was, so it waits at every jetty.
 * The list is full. Near a jetty of ours its first pair, one on the other side
 * of the world, lends its place.
 */
#define DOCK_TABLE 0x99FAF3u
#define DOCK_ENTRY 14
#define BUTTON_UP   0x08   /* high byte of the pad word */
#define BUTTON_DOWN 0x04

void TerraWorldSetDocks(const TerraDock *docks, int count)
{
    if (count == s_dock_count && memcmp(docks, s_dock, (size_t)count * sizeof *docks) == 0)
        return;
    memcpy(s_dock, docks, (size_t)count * sizeof *docks);
    s_dock_count = count;
    Rebuild();
}

void TerraWorldPoll(int map)
{
    static uint8 saved[2 * DOCK_ENTRY];
    static int at = -1;
    uint8 *table = RomPtr(DOCK_TABLE);
    int near = -1;
    if (map == 2 && s_ready) {
        const int x = g_ram[0x0962], y = g_ram[0x0964];   /* Ark's or the ship's tile */
        for (int i = 0; i < s_dock_count && near < 0; i++)
            if (abs(x - s_dock[i].x) <= 3 && abs(y - s_dock[i].y) <= 3)
                near = i;
    }
    if (near == at)
        return;
    if (at >= 0)
        memcpy(table, saved, sizeof saved);
    at = near;
    if (at < 0)
        return;
    const TerraDock *d = &s_dock[at];
    memcpy(saved, table, sizeof saved);
    memset(table, 0, sizeof saved);
    uint8 *sea = table, *land = table + DOCK_ENTRY;
    sea[0] = land[0] = (uint8)d->x;
    land[1] = (uint8)d->y;
    sea[1] = (uint8)(d->north ? d->y - 1 : d->y + 1);
    sea[2] = sea[3] = land[2] = land[3] = 1;
    sea[5] = d->north ? BUTTON_DOWN : BUTTON_UP;
    land[5] = d->north ? BUTTON_UP : BUTTON_DOWN;
}

int TerraWorldContinentAt(int x, int y)
{
    return s_ready ? s_mask[(y & 255) * 256 + (x & 255)] : 0;
}

unsigned TerraWorldSunk(void)
{
    return s_sunk;
}
