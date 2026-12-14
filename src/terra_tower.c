/* Tower ends, continents and the portal as items, see terra_tower.h. */

#include "terra_tower.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "snes_osd.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_world.h"
#include "types.h"

#define MAP_OVERWORLD  2
#define MAP_UNDERWORLD 3
#define MAP_FLIGHT     5

typedef struct Tower {
    uint32 jump;          /* COP 14 to map 262 at the top (the COP byte) */
    int top_map[2];       /* maps that script runs on */
    int flag;             /* tower flag, set by the souls scene */
    int x, y;             /* Underworld arrival of the souls scene */
} Tower;

/* $D0:96A7 ... : COP 14 06 01 00 66 78 00 A8 00 (map 262, x 120, y 168).
 * Flags and arrivals from the souls scenes' end, $C7:F6F8 + 17 * (n-1):
 * COP 07 <flag|$8000>, COP 14 03 00 01 10 <x> <y>. */
static const Tower kTowers[6] = {
    {0},
    {0xD096A7u, {261, 261}, 0x101, 208, 816},
    {0xD09CD7u, {268, 268}, 0x103,  80, 608},
    {0xD0A11Eu, {275, 275}, 0x105, 480, 160},
    {0xD0A304u, {282, 283}, 0x107, 736, 208},
    {0xD0A702u, {291, 291}, 0x109, 880, 688},
};

static const char *const kContinent[6] = {
    "", "Eurasia", "South America", "Africa", "North America", "Australia",
};

static uint8 s_saved[6][10];
static bool s_patched;
static int s_last_map = -1;

static void Put16(uint8 *p, int v)
{
    p[0] = (uint8)v;
    p[1] = (uint8)(v >> 8);
}

/* 1 collected, 0 not yet, -1 the seed does not place it. */
static int Collected(uint16 item)
{
    int chest, tower;
    if (!TerraSeedPlacedAt(item, &chest, &tower))
        return -1;
    if (tower > 0)
        return TerraFlag(kTowers[tower].flag);
    return TerraFlag(chest + 0x500);   /* chest opened flag */
}

bool TerraTowerActive(void)
{
    return s_patched;
}

const char *TerraContinentName(int n)
{
    return n >= 1 && n <= 5 ? kContinent[n] : "";
}

bool TerraContinentPresent(int n)
{
    return !s_patched || Collected((uint16)(TERRA_ITEM_CONTINENT | (unsigned)n)) != 0;
}

const char *TerraOurItemName(uint16_t item)
{
    if (item == TERRA_ITEM_PORTAL)
        return "Portal";
    if ((item & 0xFFF8u) == TERRA_ITEM_CONTINENT)
        return TerraContinentName(item & 7);
    return "?";
}

const char *TerraOurItemMessage(uint16_t item)
{
    static char msg[96];
    if (item == TERRA_ITEM_PORTAL)
        snprintf(msg, sizeof msg, "The portal to the surface is open!");
    else
        snprintf(msg, sizeof msg, "%s rose from the sea!", TerraOurItemName(item));
    return msg;
}

/* ---- portal ------------------------------------------------------------
 *
 * Vanilla: the Underworld exit at (41,36) leads to 295 once $074 is set (the
 * elder's speech after tower 5); the guardian there also wants $247
 * (farewell to Elle); then 513 -> chapter text 297 ($06F) -> 296 (wake-up
 * scene, $15D) -> overworld. The way down opens only late ($2AF), and after
 * it 513 never sends Ark up again ($1AF is never cleared). With the portal
 * placed by the seed:
 *   - $074 follows the item (the elder's speech no longer opens it),
 *   - the exit leads straight onto the overworld where 296 lets out,
 *   - walking back into that cave leads straight down again,
 *   - collecting it sets the story flags of the scenes this skips.
 */
#define PORTAL_FLAG        0x074
#define PORTAL_ALT         0x81F046u   /* conditional exit of map 3 at (41,36) */
#define PORTAL_TILE_X      208         /* the cave on the overworld (tile $65): */
#define PORTAL_TILE_Y      141         /* 296 lets Ark out there, he walks a step down */
#define PORTAL_SURFACE_X   3328
#define PORTAL_SURFACE_Y   2272
#define PORTAL_UNDER_X     656         /* below the Underworld entrance, as */
#define PORTAL_UNDER_Y     592         /* 295's own way out leaves Ark */
#define OW_TILE_X          0x0962u     /* player tile on the overworld, */
#define OW_TILE_Y          0x0964u     /* as the exit check reads it ($CD:87C4) */

static uint8 s_portal_saved[10];
static bool s_portal_patched;
static bool s_portal_armed;

static void PortalPatch(bool on)
{
    uint8 *p = RomPtr(PORTAL_ALT);
    if (on && !s_portal_patched) {
        /* flag $0074, map $0127, dir 0, b490 $66, x 248, y 448 */
        if (p[0] != 0x74 || p[1] != 0x00 || p[2] != 0x27 || p[3] != 0x01) {
            fprintf(stderr, "[terra] portal: unexpected exit data at $81:F046, left alone\n");
            fflush(stderr);
            return;
        }
        memcpy(s_portal_saved, p, 10);
        Put16(p + 2, MAP_OVERWORLD);
        p[4] = 0x00;
        p[5] = 0x55;   /* as 296's own exit onto the overworld */
        Put16(p + 6, PORTAL_SURFACE_X);
        Put16(p + 8, PORTAL_SURFACE_Y);
        s_portal_patched = true;
        fprintf(stderr, "[terra] portal: Underworld exit leads straight to the overworld\n");
        fflush(stderr);
    } else if (!on && s_portal_patched) {
        memcpy(p, s_portal_saved, 10);
        s_portal_patched = false;
    }
}

static void PortalCollected(void)
{
    TerraSetFlag(0x247, true);   /* farewell to Elle */
    TerraSetFlag(0x06F, true);   /* chapter text after the portal shown */
    TerraSetFlag(0x15D, true);   /* wake-up scene in 296 seen */
}

static void PortalPoll(int map)
{
    static int last_map = -1;
    static bool wait_landing;   /* came up through the portal, not landed yet */
    const int prev = last_map;
    last_map = map;
    const int got = Collected(TERRA_ITEM_PORTAL);
    if (got < 0 || !s_portal_patched)
        return;
    if (TerraFlag(PORTAL_FLAG) != (got == 1))
        TerraSetFlag(PORTAL_FLAG, got == 1);
    if (got != 1 || map != MAP_OVERWORLD) {
        s_portal_armed = false;
        return;
    }
    if (prev != MAP_OVERWORLD)
        wait_landing = prev == MAP_UNDERWORLD;   /* only the portal leads 3 -> 2 */
    /* While the overworld loads, the tile still holds the old map's values;
     * after the portal Ark lands in the cave and walks a step out of it.
     * So: arm once Ark landed in the cave and then stood outside it;
     * walking back into the cave then leads down. */
    const bool in_cave = g_ram[OW_TILE_X] == PORTAL_TILE_X && g_ram[OW_TILE_Y] == PORTAL_TILE_Y;
    if (wait_landing) {
        if (in_cave)
            wait_landing = false;
        return;
    }
    if (!in_cave) {
        s_portal_armed = true;
    } else if (s_portal_armed) {
        s_portal_armed = false;
        TerraMapsWarpToAt(MAP_UNDERWORLD, PORTAL_UNDER_X, PORTAL_UNDER_Y, 0, 0x55);
    }
}

void TerraOurItemFromChest(uint16_t item)
{
    snes_osd_push(TerraOurItemMessage(item), 5000);
    if (item == TERRA_ITEM_PORTAL)
        PortalCollected();
}

/* ---- tower ends -------------------------------------------------------- */

void TerraTowerInit(void)
{
    int chest, tower;
    PortalPatch(TerraSeedPlacedAt(TERRA_ITEM_PORTAL, &chest, &tower));

    const bool want = TerraSeedTowerCount() > 0;
    for (int n = 1; n <= 5; n++) {
        uint8 *p = RomPtr(kTowers[n].jump);
        if (want && !s_patched) {
            memcpy(s_saved[n], p, 10);
            if (p[0] != 0x02 || p[1] != 0x14 || p[2] != 0x06 || p[3] != 0x01) {
                fprintf(stderr, "[terra] tower %d: no COP 14 to map 262 at $%06X, left alone\n", n,
                        (unsigned)kTowers[n].jump);
                fflush(stderr);
                continue;
            }
            /* COP 14 <map> <dir> <b490> <x> <y> as the souls scene uses it. */
            Put16(p + 2, MAP_UNDERWORLD);
            p[4] = 0x01;
            p[5] = 0x10;
            Put16(p + 6, kTowers[n].x);
            Put16(p + 8, kTowers[n].y);
        } else if (!want && s_patched) {
            memcpy(p, s_saved[n], 10);
        }
    }
    if (want != s_patched) {
        fprintf(stderr, "[terra] tower ends %s\n", want ? "lead back to the Underworld" : "vanilla");
        fflush(stderr);
    }
    s_patched = want;
}

static int Bcd(int v)
{
    int out = 0, mul = 1;
    for (; v; v >>= 4, mul *= 10)
        out += (v & 15) * mul;
    return out;
}

static void GiveTowerItem(int n)
{
    uint16 item;
    char msg[96];
    if (!TerraSeedTower(n, &item))
        return;
    if (TERRA_ITEM_IS_OURS(item)) {
        /* Nothing to hand out: the tower flag is what counts. */
        snprintf(msg, sizeof msg, "%s", TerraOurItemMessage(item));
        if (item == TERRA_ITEM_PORTAL)
            PortalCollected();
    } else if (item & TERRA_ITEM_GEMS) {
        int gems = Bcd(item & 0x7FFF);
        TerraSetGems(TerraGems() + gems);
        snprintf(msg, sizeof msg, "Tower %d: %d gems", n, gems);
    } else if (item < TERRA_ITEM_COUNT) {
        int have = TerraInvCount(item);
        if (have < TerraInvMaxCount(item) && TerraInvSet(item, have + 1))
            snprintf(msg, sizeof msg, "Tower %d: %s", n, TerraItemName(item));
        else
            snprintf(msg, sizeof msg, "Tower %d: %s (no room)", n, TerraItemName(item));
    } else {
        snprintf(msg, sizeof msg, "Tower %d: unknown item $%04X", n, item);
    }
    snes_osd_push(msg, 5000);
    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "tower %d item=%04X (%s)\n", n, item, msg);
        fflush(log);
    }
}

void TerraTowerPoll(void)
{
    const int map = TerraMapsCurrent();
    if (map != s_last_map && s_patched && map == MAP_UNDERWORLD) {
        /* The patched jump at a tower top is the only way from there
         * straight to the Underworld. */
        for (int n = 1; n <= 5; n++) {
            const Tower *t = &kTowers[n];
            if ((s_last_map == t->top_map[0] || s_last_map == t->top_map[1]) && !TerraFlag(t->flag)) {
                TerraSetFlag(t->flag, true);
                GiveTowerItem(n);
            }
        }
    }
    s_last_map = map;
    PortalPoll(map);

    /* Sink or raise continents while the overworld is not on screen, so
     * it reads the new tiles the next time it loads. */
    if (s_patched && map != MAP_OVERWORLD && map != MAP_FLIGHT && TerraWorldReady()) {
        unsigned mask = 0;
        for (int n = 1; n <= 5; n++)
            if (!TerraContinentPresent(n))
                mask |= 1u << n;
        TerraWorldSetSunk(mask);
    }
}
