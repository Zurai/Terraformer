/* Tower ends and continents as items, see terra_tower.h. */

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

#define MAP_UNDERWORLD 3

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
    int chest, tower;
    if (!s_patched || !TerraSeedContinentAt(n, &chest, &tower))
        return true;
    if (tower > 0)
        return TerraFlag(kTowers[tower].flag);
    return TerraFlag(chest + 0x500);   /* chest opened flag */
}

void TerraTowerInit(void)
{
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
    if ((item & 0xFFF8u) == TERRA_ITEM_CONTINENT && (item & 7) >= 1 && (item & 7) <= 5) {
        /* Nothing to hand out: the tower flag is what makes it rise. */
        snprintf(msg, sizeof msg, "%s rose from the sea!", kContinent[item & 7]);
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

    /* Sink or raise continents while the overworld is not on screen, so
     * it reads the new tiles the next time it loads. */
    if (s_patched && map != 2 && map != 5 && TerraWorldReady()) {
        unsigned mask = 0;
        for (int n = 1; n <= 5; n++)
            if (!TerraContinentPresent(n))
                mask |= 1u << n;
        TerraWorldSetSunk(mask);
    }
}
