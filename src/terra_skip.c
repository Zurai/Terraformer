/* Text boxes that only hold the player up, see terra_skip.h. */

#include "terra_skip.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "types.h"

#define FLAG_YOMI     0x19C
#define ITEM_LEAVES   0x7C

/* A text box and, but for the last one, the wait for it. */
typedef struct Box {
    uint32 at;
    uint8 len;
    uint8 vanilla[7];
} Box;

static const Box kLevel[] = {
    {0x85F433u, 7, {0x02, 0x1C, 0x92, 0x46, 0x80, 0x02, 0x1F}},
    {0x85F452u, 7, {0x02, 0x1C, 0x92, 0x5F, 0x80, 0x02, 0x1F}},
    {0x85F468u, 7, {0x02, 0x1C, 0x92, 0x73, 0x80, 0x02, 0x1F}},
    {0x85F47Eu, 7, {0x02, 0x1C, 0x92, 0x84, 0x80, 0x02, 0x1F}},
    {0x85F494u, 7, {0x02, 0x1C, 0x92, 0x9B, 0x80, 0x02, 0x1F}},
    {0x85F49Fu, 5, {0x02, 0x1C, 0x92, 0xAF, 0x80}},
};

/* Elle at the altar has six pages, whenever Ark talks to her. */
#define ELLE 0x97D5B4u
static const uint8 kElleVanilla[] = {0xC4, 0x01, 0xDA, 0xC8, 0x03, 0xD2};
static const uint8 kElleOurs[] = {
    0xC4, 0x01, 0xDA, 0xC8, 0x03,
    0x23, 0x48, 0x55, 0x47, 0x20, 0x54, 0x48, 0x49, 0x53, 0x6D,   /* Chug this! */
    0xD3,
};

/* All or nothing: BRA over the box. */
static void Skip(const Box *box, int count, bool skip, const char *name)
{
    for (int i = 0; i < count; i++) {
        const uint8 *have = RomPtr(box[i].at);
        if (memcmp(have, box[i].vanilla, box[i].len) != 0 && !(have[0] == 0x80 && have[1] == box[i].len - 2)) {
            fprintf(stderr, "[terra] %s: unexpected bytes at $%06X, left alone\n", name, (unsigned)box[i].at);
            fflush(stderr);
            return;
        }
    }
    for (int i = 0; i < count; i++) {
        uint8 *at = RomPtr(box[i].at);
        memcpy(at, box[i].vanilla, box[i].len);
        if (!skip)
            continue;
        memset(at, 0xEA, box[i].len);
        at[0] = 0x80;
        at[1] = (uint8)(box[i].len - 2);
    }
}

void TerraSkipSetLevelText(bool skip)
{
    Skip(kLevel, (int)(sizeof kLevel / sizeof kLevel[0]), skip, "level up");
}

/* Yomi in the Ra Tree's flower room: "So you can't swim?", five boxes, each
 * time Ark comes in with the Giant Leaves. The game clears $19C, which says
 * it was seen, whenever Ark leaves the area, and the room asks before
 * TerraSkipPoll sets it again: so the room no longer asks. */
#define YOMI 0x97C5A5u
static const uint8 kYomiVanilla[5] = {0x02, 0x57, ITEM_LEAVES, 0xAB, 0xC5};    /* COP 57: has the leaves */
static const uint8 kYomiOurs[5] = {0xEA, 0xEA, 0xEA, 0xEA, 0xEA};

void TerraSkipInit(void)
{
    if (!memcmp(RomPtr(YOMI), kYomiVanilla, sizeof kYomiVanilla) ||
        !memcmp(RomPtr(YOMI), kYomiOurs, sizeof kYomiOurs))
        memcpy(RomPtr(YOMI), TerraSeedActive() ? kYomiOurs : kYomiVanilla, sizeof kYomiOurs);
    static uint8 vanilla[sizeof kElleOurs];
    if (!vanilla[0]) {
        if (memcmp(RomPtr(ELLE), kElleVanilla, sizeof kElleVanilla) != 0)
            return;         /* another ROM */
        memcpy(vanilla, RomPtr(ELLE), sizeof vanilla);
    }
    memcpy(RomPtr(ELLE), TerraSeedActive() ? kElleOurs : vanilla, sizeof vanilla);
}

void TerraSkipPoll(void)
{
    if (TerraSeedActive() && TerraInvCount(ITEM_LEAVES) > 0 && !TerraFlag(FLAG_YOMI))
        TerraSetFlag(FLAG_YOMI, true);
}
