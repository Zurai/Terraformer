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

/* Scenes cut short in a seed: the bytes are switched with it, like Yomi's. */
typedef struct Cut {
    uint32 at;
    uint8 len;
    uint8 vanilla[12], ours[12];
} Cut;
static const Cut kCut[] = {
    /* Dragoon Castle, the trap in the dungeon: once Ark is caught ($29F) Fyda
     * lets the chain down at once ("Grab this chain", $0BD; BRL to $D4:BBF3).
     * Meilin's scolding, the talk in the cell and the throne room are left out,
     * TerraSkipPoll sets their flags. */
    {0x94B5CD, 7, {0x02, 0x29, 0x50, 0xFF, 0x02, 0xA7, 0x6B}, {0x82, 0x23, 0x06, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* ... Meilin, who would scold Ark on his way to the chain, and the voice
     * in the cell once she has: they go. */
    {0x94B648, 4, {0x02, 0x2A, 0x50, 0xFF}, {0x02, 0xA7, 0x6B, 0xEA}},
    {0x94B902, 4, {0x02, 0xC1, 0x3C, 0x00}, {0x02, 0xA7, 0x6B, 0xEA}},
    /* Astarica, the altar: no wait for the music once Elle has spoken, none
     * after the goblet but half a second, and no new music for it. */
    {0x97D265, 2, {0x02, 0x33}, {0xEA, 0xEA}},
    {0x97D2FF, 5, {0x02, 0x30, 0x01, 0x02, 0x33}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {0x97D310, 4, {0x02, 0xC1, 0x90, 0x01}, {0x02, 0xC1, 0x1E, 0x00}},
    /* ... the temple of the dream: Ark gets up sooner and says nothing
     * ("Whew... Strange dream..."). */
    {0x97DAFD, 1, {0x78}, {0x10}},
    {0x97DB09, 1, {0x3C}, {0x10}},
    {0x97DB14, 6, {0x02, 0x1B, 0x23, 0xDB, 0x02, 0x1F}, {0x80, 0x04, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* Great Lakes, Hitoderon is beaten: shorter waits, no "Defeated
     * Hitoderon!", the item (its box stays) and then Will's house, where the
     * game would take Ark after Will's rescue. Will is saved ($12B, $2C5) and
     * has told him of his airplane ($0B3) with the flags the boxes leave. */
    {0x8FA6C5, 2, {0x02, 0x33}, {0xEA, 0xEA}},
    {0x8FA6CC, 4, {0x02, 0xC1, 0x78, 0x00}, {0x02, 0xC1, 0x10, 0x00}},
    {0x8FA6D6, 6, {0x02, 0x1B, 0x26, 0xA7, 0x02, 0x1F}, {0x02, 0x07, 0xC5, 0x82, 0xEA, 0xEA}},
    {0x8FA6EE, 4, {0x02, 0xC1, 0xA4, 0x01}, {0x02, 0xC1, 0x10, 0x00}},
    {0x8FA6F7, 4, {0x02, 0xC1, 0x3C, 0x00}, {0x02, 0xC1, 0x08, 0x00}},
    {0x8FA6FB, 6, {0x02, 0x1B, 0x79, 0xA7, 0x02, 0x1F}, {0x02, 0x07, 0x2B, 0x81, 0xEA, 0xEA}},
    {0x8FA70D, 4, {0x02, 0xC1, 0x3C, 0x00}, {0x02, 0x07, 0xB3, 0x80}},
    {0x8FA719, 10, {0x02, 0x14, 0x4B, 0x02, 0x01, 0x02, 0xA0, 0x01, 0x90, 0x01},
     {0x02, 0x14, 0xB9, 0x03, 0x01, 0x20, 0xA0, 0x01, 0xA0, 0x05}},
};

static void Cuts(bool on)
{
    for (unsigned i = 0; i < sizeof kCut / sizeof kCut[0]; i++) {
        const Cut *c = &kCut[i];
        uint8 *at = RomPtr(c->at);
        if (memcmp(at, c->vanilla, c->len) != 0 && memcmp(at, c->ours, c->len) != 0) {
            fprintf(stderr, "[terra] scenes: unexpected bytes at $%06X, left alone\n", (unsigned)c->at);
            return;
        }
    }
    for (unsigned i = 0; i < sizeof kCut / sizeof kCut[0]; i++)
        memcpy(RomPtr(kCut[i].at), on ? kCut[i].ours : kCut[i].vanilla, kCut[i].len);
}

void TerraSkipInit(void)
{
    Cuts(TerraSeedActive());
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
    /* Dragoon Castle: the chain is down, what came before it counts as seen.
     * Meilin's scolding ($0C3), the throne room ($0BC), her words upstairs
     * ($0C2); $002 lets the one in the cell stop. */
    if (TerraSeedActive() && TerraFlag(0x0BD) && !TerraFlag(0x0C3)) {
        static const uint16 kSeen[] = {0x0C3, 0x0BC, 0x0C2, 0x002};
        for (unsigned i = 0; i < sizeof kSeen / sizeof kSeen[0]; i++)
            TerraSetFlag(kSeen[i], true);
        fprintf(stderr, "[terra] Dragoon Castle: the chain is down\n");
    }
}
