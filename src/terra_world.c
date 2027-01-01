/* Overworld tiles and continents, see terra_world.h. */

#include "terra_world.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "snes/ppu.h"
#include "terra_rando.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "types.h"

#define WORLD_TILES 0x10000
#define SHELF 0xAA   /* shallow sea around the continents (light) */
#define CAVE  0x65   /* cave mouth, the tile of the portal in South America */
#define JETTY 0x89   /* the ship only halts in front of $88-$8F ($80:C495) */
#define JETTY_SNOW 0x8A   /* one of these that no map has: ours, SnowJetty() */
#define SNOW  0x02
#define SNOW_COAST 0xAE   /* snow in the east, the sea in the west */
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
static bool s_minimap_stale, s_docks_stale;     /* other continents or jetties: to be made anew */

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

static struct { uint8 *entry; uint8 map, continent, y; } s_change[CHANGE_MAX];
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
            s_change[s_changes].y = (uint8)y;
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

/* ---- what else lies around a continent ------------------------------------
 *
 * Far out there are still cliffs and reefs. They go with the nearest land; that
 * of Antarctica, Mu and Polynesia never sinks. */
#define NO_CONTINENT 6
static uint8 s_nearest[WORLD_TILES];

static bool IsLeftover(uint8 v)
{
    return v == 0xB2 || v == 0xB3 || v == 0xBA || v == 0xBB || v == 0xC6 || v == 0xC7 || v == 0xCE || v == 0xCF;
}

static bool IsIsland(int x, int y)
{
    return (x >= 150 && x <= 170 && y >= 143 && y <= 163) || (x >= 130 && x <= 150 && y >= 96 && y <= 110);
}

static void NearestFind(void)
{
    static uint16 queue[WORLD_TILES];
    int head = 0, tail = 0;
    for (int i = 0; i < WORLD_TILES; i++) {
        const uint8 v = s_rom[i];
        const bool water = (v >= 0xA0 && v <= 0xBF) || IsLeftover(v);
        s_nearest[i] = s_mask[i] ? s_mask[i] : !water || IsIsland(i & 255, i >> 8) ? NO_CONTINENT : 0;
        if (s_nearest[i])
            queue[tail++] = (uint16)i;
    }
    while (head < tail) {
        static const int kStep[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        const int i = queue[head++], x = i & 255, y = i >> 8;
        for (int d = 0; d < 4; d++) {
            const int ny = y + kStep[d][1], to = (ny & 255) * 256 + ((x + kStep[d][0]) & 255);
            if (ny < 0 || ny > 255 || s_nearest[to])
                continue;
            s_nearest[to] = s_nearest[i];
            queue[tail++] = (uint16)to;
        }
    }
}

/* A straight coast is drawn on the sea next to the land: $BB has it in the west,
 * $BA in the east, $B3 in the north, $B2 in the south. */
static int Beside(int i, int side)      /* 0 west, 1 east, 2 north, 3 south; -1: off the map */
{
    const int x = i & 255, y = i >> 8;
    if (side < 2)
        return y * 256 + ((x + (side ? 1 : -1)) & 255);
    const int ny = y + (side == 2 ? -1 : 1);
    return ny < 0 || ny > 255 ? -1 : ny * 256 + x;
}

static bool IsLand(uint8 v)
{
    return !IsCoast(v) && v != 0xAA && v != 0xAB;
}

/* Rivers, with a bank on both sides. The Nile runs where Africa is cut off. */
static bool IsRiver(uint8 v)
{
    return v == 0xDA || v == 0xDB || v == 0xE2 || v == 0xE3 || v == 0xEB;
}

static bool Stands(int i, int side, const uint8 *sunk)
{
    /* Slanted tiles have the sea on two sides: $DC west and north, $DD east and north,
     * $E4 west and south, $E5 east and south. */
    static const uint8 kSea[4][2] = {{0xDD, 0xE5}, {0xDC, 0xE4}, {0xE4, 0xE5}, {0xDC, 0xDD}};
    const int at = Beside(i, side);
    if (at < 0 || sunk[at])
        return false;
    const uint8 v = s_original[at];
    return IsLand(v) && v != kSea[side][0] && v != kSea[side][1];
}

/* The coast of land that is still there: it stays when an island next to it sinks. */
static bool KeepsCoast(int i, const uint8 *sunk)
{
    static const uint8 kSide[4] = {0xBB, 0xBA, 0xB3, 0xB2};
    for (int side = 0; side < 4; side++)
        if (s_original[i] == kSide[side])
            return Stands(i, side, sunk);
    return false;
}

/* Where two continents touch the map has no coast: one for the land that stays,
 * in a corner the slanted tiles. */
static uint8 NewCoast(int i, const uint8 *sunk)
{
    const bool west = Stands(i, 0, sunk), east = Stands(i, 1, sunk);
    const bool north = Stands(i, 2, sunk), south = Stands(i, 3, sunk);
    if (west != east && north != south)
        return north ? west ? 0xE5 : 0xE4 : west ? 0xDD : 0xDC;
    return west ? 0xBB : east ? 0xBA : north ? 0xB3 : south ? 0xB2 : SHELF;
}

/* Writes the overworld with these continents under water into the ROM image, always from the
 * original tiles. -> how many tiles were changed. */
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
    /* Of a river along the cut only the far bank would be left: twice, it runs aslant. */
    for (int pass = 0; pass < 2; pass++) {
        memcpy(next, sunk, sizeof next);
        for (int i = 0; i < WORLD_TILES; i++)
            for (int side = 0; side < 4 && !next[i] && IsRiver(s_original[i]); side++) {
                const int at = Beside(i, side);
                next[i] = at >= 0 && sunk[at];
            }
        for (int i = 0; i < WORLD_TILES; i++)
            if (next[i] && !sunk[i]) {
                *RomPtr(TileAddr(i)) = SHELF;
                sunk[i] = 1;
                changed++;
            }
    }
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < WORLD_TILES; i++) {
            next[i] = sunk[i];
            if (sunk[i] || !IsCoast(s_original[i]) || KeepsCoast(i, sunk))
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
    for (int i = 0; i < WORLD_TILES; i++)
        if (!sunk[i] && IsLeftover(s_original[i]) && !KeepsCoast(i, sunk) && (mask >> s_nearest[i] & 1)) {
            *RomPtr(TileAddr(i)) = SHELF;
            changed++;
        }
    for (int i = 0; i < WORLD_TILES; i++)
        if (sunk[i])
            *RomPtr(TileAddr(i)) = NewCoast(i, sunk);
    return changed;
}

/* ---- names on the overworld ------------------------------------------------
 *
 * $92:BC4B, 14 bytes each: text, x1, y1, x2, y2 (pixels), flag, 0. The name is
 * shown while Ark is in there; not where the land is under water. */
#define AREA_TABLE 0x92BC4Bu
#define AREA_ENTRY 14
#define AREAS      24

static bool s_areas_known;

static void AreasSink(unsigned mask)
{
    static uint8 vanilla[AREAS * AREA_ENTRY];
    static uint8 continent[AREAS];
    static bool vanilla_kept;
    uint8 *table = RomPtr(AREA_TABLE);
    if (!vanilla_kept)
        memcpy(vanilla, table, sizeof vanilla);
    vanilla_kept = true;
    if (!s_areas_known) {
        for (int i = 0; i < AREAS; i++) {
            int box[4], count[6] = {0}, most = 0;
            for (int k = 0; k < 4; k++)
                box[k] = (vanilla[i * AREA_ENTRY + 2 + 2 * k] | vanilla[i * AREA_ENTRY + 3 + 2 * k] << 8) >> 4;
            for (int y = box[1]; y <= box[3] && y < 256; y++)
                for (int x = box[0]; x <= box[2]; x++)
                    count[s_mask[y * 256 + (x & 255)]]++;
            for (int n = 1; n <= 5; n++)
                if (count[n] > count[most] || (!most && count[n]))
                    most = n;
            continent[i] = (uint8)most;
        }
    }
    s_areas_known = true;
    memcpy(table, vanilla, sizeof vanilla);
    for (int i = 0; i < AREAS; i++)
        if (continent[i] && (mask >> continent[i] & 1))
            memset(table + i * AREA_ENTRY + 2, 0, 8);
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
    NearestFind();
    s_ready = true;
    TerraWorldUseSeed();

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

void TerraWorldUseSeed(void)
{
    static int now = -1;
    const int world = TerraSeedWorld();
    if (!s_ready || world == now)
        return;
    const bool first = now < 0;
    now = world;
    TerraRandoWorld(world);
    ChangesSink(0);             /* the entries' own maps again, ChangesFind wants them */
    TerraRandoContinents(s_mask);
    s_changes = 0;
    ChangesFind();
    NearestFind();
    s_areas_known = false;
    s_minimap_stale = s_docks_stale = true;
    if (!first) {
        Apply(s_sunk);
        AreasSink(s_sunk);
        fprintf(stderr, "[terra] continents as in world %d\n", world);
        fflush(stderr);
    }
}

bool TerraWorldSunkAt(int x, int y)
{
    const int n = IsIsland(x, y) ? 0 : ContinentNear(x, y, 1);
    return s_ready && n && (s_sunk >> n & 1);
}

void TerraWorldSetSunk(unsigned mask)
{
    mask = (mask | s_forced) & 0x3Eu;
    if (!s_ready || mask == s_sunk)
        return;
    int changed = Apply(mask);
    s_sunk = mask;
    AreasSink(mask);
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
    return (s_hidden & TerraSeedGate(kTown[i].map)) != 0;
}

/* $2800: the four 8x8 pictures of each tile of the world. The game's jetty is part of the coast,
 * with the sea to the south, and lies in grass even at the South Pole; ours for Greenland is the
 * same one in snow. Its two pictures are those of a railway bridge (tiles $40, $41) that no map
 * has: the game's jetty, with snow for each pixel of grass. */
#define PIER_LEFT  0x6E
#define PIER_RIGHT 0x7E
static void SnowJetty(void)
{
    static const uint8 kJetty[4] = {0x03, 0x03, 0x68, 0x69}, kSnow[4] = {4, 4, 4, 4},
                       kOurs[4] = {4, 4, PIER_LEFT, PIER_RIGHT},
                       kOlder[4] = {PIER_LEFT, PIER_RIGHT, PIER_LEFT, PIER_RIGHT};     /* in save states */
    uint8 *mine = g_ram + 0x2800 + JETTY_SNOW * 4;
    if (memcmp(g_ram + 0x2800 + JETTY * 4, kJetty, 4) ||
        (memcmp(mine, kSnow, 4) && memcmp(mine, kOurs, 4) && memcmp(mine, kOlder, 4)))
        return;
    memcpy(mine, kOurs, 4);
    for (int half = 0; half < 2; half++)
        for (int i = 0; i < 64; i++) {
            uint16 *to = &g_ppu->vram[(half ? PIER_RIGHT : PIER_LEFT) * 64 + i];
            const uint8 wood = (uint8)(g_ppu->vram[kJetty[2 + half] * 64 + i] >> 8);
            const bool grass = wood == 0x36 || wood == 0x37 || wood == 0x54;
            *to = (uint16)((*to & 0xFF) | (grass ? g_ppu->vram[kSnow[0] * 64 + i] & 0xFF00 : wood << 8));
        }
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
        const bool snow = !d->north && s_rom[Tile(d->x, d->y - 1)] == SNOW;
        s_original[Tile(d->x, d->y)] = snow ? JETTY_SNOW : JETTY;
        if (*sea < 0xA0 || *sea > 0xBF)
            *sea = SHORE;
        if (snow) {         /* the coast goes on to the jetty, and no iceberg lies in the ship's way */
            s_original[Tile(d->x - 1, d->y)] = SNOW_COAST;
            s_original[Tile(d->x - 1, d->y + 1)] = SHELF;
        }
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
    TerraDock dock[TERRA_MAX_DOCKS];
    memcpy(dock, docks, (size_t)count * sizeof *docks);
    /* Older seeds have Greenland's in the north, where the game's jetty does not fit. */
    for (int i = 0; i < count; i++)
        if ((dock[i].x == 214 && dock[i].y == 40) || (dock[i].x == 213 && dock[i].y == 39))
            dock[i] = (TerraDock){216, 60, false};
    if (count == s_dock_count && memcmp(dock, s_dock, (size_t)count * sizeof *docks) == 0)
        return;
    memcpy(s_dock, dock, (size_t)count * sizeof *docks);
    s_dock_count = count;
    s_docks_stale = true;
    Rebuild();
}

/* Where a continent is under water no jetty of the game may be left. */
#define DOCKS 37
static uint8 s_docks_rom[DOCKS * DOCK_ENTRY];

static void DocksWrite(const TerraDock *near)
{
    uint8 *table = RomPtr(DOCK_TABLE);
    static bool known;
    if (!known)
        memcpy(s_docks_rom, table, sizeof s_docks_rom);
    known = true;
    memcpy(table, s_docks_rom, sizeof s_docks_rom);
    for (int i = 0; i < DOCKS; i++) {
        uint8 *e = table + i * DOCK_ENTRY;
        const int n = IsIsland(e[0], e[1]) ? 0 : ContinentNear(e[0], e[1], 1);
        if (n && (s_sunk >> n & 1)) {
            e[0] = e[1] = 0xFE;
            e[2] = e[3] = 0;
        }
    }
    if (!near)
        return;
    memset(table, 0, 2 * DOCK_ENTRY);
    uint8 *sea = table, *land = table + DOCK_ENTRY;
    sea[0] = land[0] = (uint8)near->x;
    land[1] = (uint8)near->y;
    sea[1] = (uint8)(near->north ? near->y - 1 : near->y + 1);
    sea[2] = sea[3] = land[2] = land[3] = 1;
    sea[5] = near->north ? BUTTON_DOWN : BUTTON_UP;
    land[5] = near->north ? BUTTON_UP : BUTTON_DOWN;
}

/* ---- minimap -------------------------------------------------------------
 *
 * 16 sprites of 16 x 16, always the same picture of the whole world: one of
 * its pixels is 4 x 4 tiles. The game unpacks it to VRAM with the overworld.
 * Land has the colors 4-8, the sea 13. What is under water becomes sea there,
 * too. The picture is known by its checksum, so nothing else is ever touched. */
#define MINIMAP_VRAM  0x5C00        /* words */
#define MINIMAP_WORDS 0x400
#define MINIMAP_SUM   0xBD4EDCD9u   /* FNV-1a of its bytes */
#define MINIMAP_SEA   13
#define SOUTH_POLE    50            /* from this pixel row on; it never sinks */

static uint32 Sum(const uint16 *words)
{
    uint32 sum = 2166136261u;
    for (int i = 0; i < 2 * MINIMAP_WORDS; i++)
        sum = (sum ^ (uint8)(words[i / 2] >> (i & 1 ? 8 : 0))) * 16777619u;
    return sum;
}

/* The continent of the land at a pixel. The picture is not exact: the nearest
 * one within five pixels. */
static int MinimapContinent(int px, int py)
{
    const int cx = px * 4 + 2, cy = py * 4 + 2;
    int best = 0, least = 20 * 20 + 1;
    for (int y = cy - 20; y <= cy + 20; y++)
        for (int x = cx - 20; x <= cx + 20; x++) {
            const int far = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (y >= 0 && y < 256 && far < least && s_mask[Tile(x, y)]) {
                least = far;
                best = s_mask[Tile(x, y)];
            }
        }
    return best;
}

static void MinimapSink(uint16 *words, unsigned mask)
{
    static uint8 continent[64][64];
    static bool known;
    known &= !s_minimap_stale;
    s_minimap_stale = false;
    for (int y = 3; y < SOUTH_POLE; y++)
        for (int x = 3; x < 61; x++) {
            /* Two rows of sprites lie side by side in VRAM, 16 tiles wide. */
            const int tile = (y >> 5) * 8 + (y >> 3 & 3) * 16 + (x >> 3);
            uint16 *row = words + tile * 16 + (y & 7);
            const int bit = 7 - (x & 7);
            const int color = (row[0] >> bit & 1) | (row[0] >> (bit + 8) & 1) << 1 |
                              (row[8] >> bit & 1) << 2 | (row[8] >> (bit + 8) & 1) << 3;
            if (!known)
                continent[y][x] = (uint8)(color >= 4 && color <= 8 ? MinimapContinent(x, y) : 0);
            if (!continent[y][x] || !(mask >> continent[y][x] & 1))
                continue;
            const uint16 both = (uint16)(0x101 << bit);
            row[0] = (uint16)((row[0] & ~both) | (MINIMAP_SEA & 1) << bit | (MINIMAP_SEA >> 1 & 1) << (bit + 8));
            row[8] = (uint16)((row[8] & ~both) | (MINIMAP_SEA >> 2 & 1) << bit | (MINIMAP_SEA >> 3 & 1) << (bit + 8));
        }
    known = true;
}

/* Mu and Polynesia rise from the sea, but the picture has no land there. */
static const struct { short flag; uint8 x, y; const char *rows[4]; } kRisen[] = {
    {0x11F, 38, 36, {".###.", "#####", "#####", ".###."}},
    {0x120, 33, 25, {".##..", "#.##.", "", ""}},
};
#define RISEN (int)(sizeof kRisen / sizeof kRisen[0])
#define MINIMAP_LAND 6

static unsigned Risen(void)
{
    unsigned out = 0;
    for (int i = 0; i < RISEN; i++)
        out |= (unsigned)TerraFlag(kRisen[i].flag) << i;
    return out;
}

static void MinimapRise(uint16 *words, unsigned risen)
{
    for (int i = 0; i < RISEN; i++)
        for (int r = 0; (risen >> i & 1) && r < 4; r++)
            for (int c = 0; kRisen[i].rows[r][c]; c++) {
                if (kRisen[i].rows[r][c] != '#')
                    continue;
                const int x = kRisen[i].x + c, y = kRisen[i].y + r, bit = 7 - (x & 7);
                uint16 *row = words + ((y >> 5) * 8 + (y >> 3 & 3) * 16 + (x >> 3)) * 16 + (y & 7);
                const uint16 both = (uint16)(0x101 << bit);
                row[0] = (uint16)((row[0] & ~both) | (MINIMAP_LAND & 1) << bit | (MINIMAP_LAND >> 1 & 1) << (bit + 8));
                row[8] = (uint16)((row[8] & ~both) | (MINIMAP_LAND >> 2 & 1) << bit | (MINIMAP_LAND >> 3 & 1) << (bit + 8));
            }
}

static void MinimapPoll(void)
{
    static uint16 vanilla[MINIMAP_WORDS], ours[MINIMAP_WORDS];
    static bool known;
    static unsigned drawn;
    uint16 *words = &g_ppu->vram[MINIMAP_VRAM];
    const bool is_ours = known && memcmp(words, ours, sizeof ours) == 0;
    const unsigned want = s_sunk | Risen() << 8;
    if (is_ours && drawn == want && !s_minimap_stale)
        return;
    if (!is_ours && !(known && memcmp(words, vanilla, sizeof vanilla) == 0)) {
        if (Sum(words) != MINIMAP_SUM)
            return;
        memcpy(vanilla, words, sizeof vanilla);
        known = true;
    }
    memcpy(ours, vanilla, sizeof ours);
    MinimapSink(ours, s_sunk);
    MinimapRise(ours, Risen());
    drawn = want;
    memcpy(words, ours, sizeof ours);
}

void TerraWorldPoll(int map)
{
    if ((map == 2 || map == 5) && s_ready) {
        SnowJetty();
        MinimapPoll();
    }
    static int at = -1;
    static unsigned sunk;
    int near = -1;
    if (map == 2 && s_ready) {
        const int x = g_ram[0x0962], y = g_ram[0x0964];   /* Ark's or the ship's tile */
        for (int i = 0; i < s_dock_count && near < 0; i++) {
            const int n = ContinentNear(s_dock[i].x, s_dock[i].y, 1);
            if (abs(x - s_dock[i].x) <= 3 && abs(y - s_dock[i].y) <= 3 && !(n && (s_sunk >> n & 1)))
                near = i;
        }
    }
    if (near == at && sunk == s_sunk && !s_docks_stale)
        return;
    at = near;
    sunk = s_sunk;
    s_docks_stale = false;
    if (s_ready)
        DocksWrite(at < 0 ? NULL : &s_dock[at]);
}

int TerraWorldContinentAt(int x, int y)
{
    return s_ready ? s_mask[(y & 255) * 256 + (x & 255)] : 0;
}

unsigned TerraWorldSunk(void)
{
    return s_sunk;
}

const unsigned char *TerraWorldTiles(void)
{
    static uint8 now[WORLD_TILES];
    memcpy(now, s_original, sizeof now);
    for (int i = 0; i < s_changes; i++) {
        const uint8 *e = s_change[i].entry;
        if (s_change[i].map != 2 || !TerraFlag(0x400 + ((e[2] | e[3] << 8) & 0xFFF)))
            continue;
        const uint8 *tiles = RomPtr(CHANGE_BANK + (unsigned)(e[4] | e[5] << 8));
        for (int k = 0; k <= e[6]; k++)
            now[Tile(e[8] + k, s_change[i].y)] = tiles[k];
    }
    return now;
}
