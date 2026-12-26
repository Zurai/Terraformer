/* The bridge at Colorado and its logs, see terra_bridge.h. */

#include "terra_bridge.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_box.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"
#include "types.h"

#define ITEM_LOG      0x5E
#define LOGS          9
#define FLAG_PROMISED 0x0E9     /* the man has them */
#define FLAG_STANDS   0x2B1     /* the bridge is there */
#define MAP_COLORADO  120
#define FLAG_NINE     0x3FD     /* ours: all nine are in the pack; $3E8-$3FB are the gifts (terra_run.c) */
#define NOP           0xEA

typedef struct Patch {
    uint32 addr;
    int len;
    uint8 vanilla[12], ours[12];
    bool places;        /* only where the logs are items of the seed */
} Patch;

static const Patch kPatch[] = {
    /* The entrances from the east and from the west: $161 for $09D. */
    {0x81EF14, 4, {0x9D, 0x00, 0x78, 0x00}, {0x61, 0x01, 0x78, 0x00}, false},
    {0x81EF20, 4, {0x9D, 0x00, 0x78, 0x00}, {0x61, 0x01, 0x78, 0x00}, false},
    /* COP 48, no man without $09C. */
    {0x8CE93A, 4, {0x02, 0x48, 0x9C, 0x00}, {NOP, NOP, NOP, NOP}, false},
    /* COP 58, a log in Ark's hand, and COP 08, has he asked before? Now: are there nine? */
    {0x8CE96C, 11, {0x02, 0x58, 0x5E, 0x90, 0xE9, 0x02, 0x08, 0x05, 0x82, 0x82, 0xE9},
     {0x02, 0x08, FLAG_NINE & 0xFF, FLAG_NINE >> 8 | 0x80, 0x90, 0xE9, NOP, NOP, NOP, NOP, NOP}, false},
    /* No question whether he may have them, and no answer. */
    {0x8CE990, 6, {0x02, 0x1B, 0xF9, 0xE9, 0x02, 0x1F}, {0x4C, 0xAF, 0xE9, NOP, NOP, NOP}, false},
    {0x8CE9B5, 6, {0x02, 0x1B, 0xF6, 0xEA, 0x02, 0x1F}, {NOP, NOP, NOP, NOP, NOP, NOP}, false},
    /* COP 55 takes one, then he counts. Now: on to his thanks, the poll takes the others. */
    {0x8CE9BB, 5, {0x02, 0x55, 0x5E, 0x02, 0x4D}, {0x02, 0x55, 0x5E, 0x80, 0x28}, false},
    /* What the creatures leave is a chest without a flag of its own. */
    {0x99E41A, 7, {0x13, 0x08, 0x00, 0x5E, 0x00, 0x00, 0x00}, {0x13, 0x08, 0x00, 0x5E, 0x00, TERRA_LOG_CHEST, 0x00}, true},
    {0x99E421, 7, {0x0C, 0x11, 0x00, 0x5E, 0x00, 0x00, 0x00}, {0x0C, 0x11, 0x00, 0x5E, 0x00, TERRA_LOG_CHEST + 1, 0x00}, true},
};
#define PATCHES (int)(sizeof kPatch / sizeof kPatch[0])

static bool s_done[PATCHES], s_on;

void TerraBridgeInit(void)
{
    uint16 item;
    const bool places = TerraSeedChest(TERRA_LOG_CHEST, &item) && TerraSeedChest(TERRA_LOG_CHEST + 1, &item);
    s_on = TerraSeedActive();
    for (int i = 0; i < PATCHES; i++) {
        const Patch *p = &kPatch[i];
        uint8 *at = RomPtr(p->addr);
        const bool on = s_on && (!p->places || places);
        if (on == s_done[i])
            continue;
        if (memcmp(at, on ? p->vanilla : p->ours, (size_t)p->len) != 0) {
            fprintf(stderr, "[terra] bridge: unexpected bytes at $%06X, left alone\n", (unsigned)p->addr);
            fflush(stderr);
            continue;
        }
        memcpy(at, on ? p->ours : p->vanilla, (size_t)p->len);
        s_done[i] = on;
    }
}

void TerraBridgePoll(void)
{
    static int missing;
    if (!s_on)
        return;
    const int have = TerraInvCount(ITEM_LOG);
    const bool promised = TerraFlag(FLAG_PROMISED);
    if (promised && have)
        TerraInvSet(ITEM_LOG, 0);
    /* He builds it at once: the picture fades, and Ark comes in from the east, where he came
     * from, over the bridge. The game waits until Ark is on the world map. */
    if (promised && !TerraFlag(FLAG_STANDS) && TerraMapsCurrent() == MAP_COLORADO && TerraBoxFreeFrames() > 1) {
        TerraSetFlag(FLAG_STANDS, true);
        TerraMapsWarpToAt(MAP_COLORADO, 464, 112, 0, 7);
    }
    if (TerraFlag(FLAG_NINE) != (have >= LOGS && !promised))
        TerraSetFlag(FLAG_NINE, have >= LOGS && !promised);

    /* What Ark has found is in his pack: at once, as soon as there is room, and again if he
     * threw it away. */
    const int found = 4 * (TerraItemCollected(TERRA_ITEM_LOGS4) == 1) + 5 * (TerraItemCollected(TERRA_ITEM_LOGS5) == 1);
    missing = !promised && have < found ? missing + 1 : 0;
    if (missing >= 30) {
        missing = 0;
        TerraInvSet(ITEM_LOG, found);
    }
}
