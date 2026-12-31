/* Elle, the jewels and Columbus, see terra_quest.h. */

#include "terra_quest.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_gear.h"
#include "terra_gift.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_story.h"
#include "types.h"

#define ITEM_THREAD       0x32
#define ITEM_CAPE         0xBF
#define ITEM_HEROPIKE     0x9C
#define FLAG_CAPE         0x02D     /* the game's: Elle gave it */
#define FLAG_COLUMBUS     0x3E7     /* ours, see terra_revive.c for the others */

#define FLAG_WORD(f, on) (uint8)(f), (uint8)((f) >> 8 | ((on) ? 0x80 : 0))

#define ELLE_SITE       0xC8C9C8u
#define COLUMBUS_SITE     0xD7F136u     /* as the seed names it: our COP 60 */

typedef struct Patch {
    uint32 addr;
    int len;
    uint8 check[4];     /* what the game has there */
    uint8 ours[112];
} Patch;

static const Patch kPatch[] = {
    /* Elle is there and awake, whatever the towers and the nights did. */
    {0x88C852, 10, {0x02, 0x48, 0x27, 0x00}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {0x88C85C, 8, {0x02, 0x09, 0x01, 0x11}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* Given? -> $C9D4. The thread? -> $C959. Else what she would need. */
    {0x88C92F, 18, {0x02, 0x08, 0x2C, 0x80},
     {0x02, 0x08, FLAG_WORD(FLAG_CAPE, 1), 0xD4, 0xC9,
      0x02, 0x57, ITEM_THREAD, 0x59, 0xC9,
      0x02, 0x1B, 0x38, 0xCF,  0x02, 0x1F,  0x6B}},
    /* Room? else $C9DB. Takes the thread, then the rest of the morning. */
    {0x88C959, 17, {0x02, 0x09, 0x01, 0x21},
     {0x02, 0x56, ITEM_CAPE, 0xDB, 0xC9,
      0x02, 0x55, ITEM_THREAD,
      0x4C, 0xB4, 0xC9}},
    /* Behind her gift: the wait of terra_skip.c's, then the window closes ($88:DEE1), no
     * word on being careful. */
    {0x88C90D, 10, {0x02, 0xC1, 0xE0, 0x01}, {0x02, 0xC1, 0x5A, 0x00, 0x02, 0x1B, 0xE1, 0xDE, 0x02, 0x1F}},
    /* "Don't! Please don't come in!": with $074, the portal in a seed, someone stands behind
     * her door and keeps Ark out for good once $247 is set. Nobody does. */
    {0x96C496, 4, {0x02, 0x48, 0x74, 0x00}, {0x02, 0xA7, 0x6B, 0xEA}},
    /* The shop of Crysta has more to sell in the night after Ark gave her the thread
     * ($0D8), which is gone here: from then on. Its second head, list $D062. */
    {0x99CE31, 2, {0xD8, 0x00, 0x62, 0xD0}, {FLAG_WORD(FLAG_CAPE, 0)}},
    /* Columbus: whoever speaks to him, and what follows his story. */
    {0x91B32A, 4, {0x02, 0x08, 0x63, 0x81}, {0x5C, 0x00, 0xF1, 0x97}},
    {0x91B317, 5, {0x02, 0x14, 0x96, 0x03}, {0x02, 0xBF, 0x30, 0xF1, 0x97}},
    /* In a part of the ROM that nothing uses. */
    {0x97F100, 97, {0xFF, 0xFF, 0xFF, 0xFF},
     {0x02, 0x08, FLAG_WORD(FLAG_COLUMBUS, 1), 0x22, 0xF1,      /* given -> $F122 */
      0x02, 0x08, 0x63, 0x81, 0x10, 0xF1,                       /* the curse is lifted -> $F110 */
      0x5C, 0x30, 0xB3, 0x91,                                   /* as it was */
      0x02, 0x56, ITEM_HEROPIKE, 0x1B, 0xF1,                    /* $F110: room? else $F11B */
      0x02, 0xC0, 0xB2, 0xB2, 0x91,  0x6B,                      /* he wakes up, as it was */
      0x02, 0x1B, 0x10, 0xF2,  0x02, 0x1F,  0x6B,               /* $F11B: the pack is full */
      0x02, 0x1B, 0x80, 0xF2,  0x02, 0x1F,                      /* $F122 */
      0x02, 0xC0, 0x4A, 0xF1, 0x97,  0x6B,  0xEA, 0xEA,
      0x02, 0x1B, 0x90, 0xF1,  0x02, 0x1F,                      /* $F130 */
      0x02, 0x60, ITEM_HEROPIKE, 0x50, 0x00, 0x34,              /* COLUMBUS_SITE */
      0x02, 0xC1, 0x5A, 0x00,  0x02, 0x07, FLAG_WORD(FLAG_COLUMBUS, 1),
      0x02, 0x1B, 0x09, 0x90,  0x02, 0x1F,                      /* closes the window */
      0xA9, 0x00, 0x01, 0x1C, 0x8A, 0x04,  0x02, 0x29, 0x50, 0xFF,      /* $F14A: Ark may walk */
      0x02, 0x14, 0xD8, 0x01, 0x00, 0x66, 0xF8, 0x01, 0x90, 0x02,       /* the hall, as from outside */
      0x02, 0xBC, 0x6B}},
};
#define PATCHES (int)(sizeof kPatch / sizeof kPatch[0])

/* The item bytes behind "room for": site -> address. */
static const struct { uint32 site, room; } kRoom[] = {
    {ELLE_SITE, 0x88C95B}, {COLUMBUS_SITE, 0x97F112},
};

/* Texts as terra_story.h has them. Those with a site name its item and end with
 * $D4: the window stays until the jingle is over. */
static const struct { uint32 addr, site; int room; const char *text; } kText[] = {
    {0x88CF38, 0, 177,
     "{C4 01 C1 D2 02}/Oh hello, {ark}.|I would like to/weave something/for you.|"
     "But it takes a/thread of crystal,/and I have none."},
    {0x88CD96, ELLE_SITE, 245,
     "{C4 01 C1 D2 02}/Crystal thread!/Take this for it.|{ark} obtained/{C6 04}%s{C6 00}!"},
    {0x88C9E2, 0, 95, "{C4 01 DA}I want to give you/this...|But you appear/overburdened."},
    {0x91A44D, 0, 68, "{C4 01 C1}Something gleams/where the acid/was.|"},
    {0x91A4F1, 0, 60, "{C4 01 C1}Something lies in/the soot of the/fireplace.|"},
    {0x91A614, 0, 59, "{C4 01 C1}Something is in/the eye of the/serpent.|"},
    {0x91B7CB, 0, 28, "Now let's get out/of here."},    /* to Litz, in the vanilla game */
    {0x97F190, COLUMBUS_SITE, 0x80,
     "{C4 01 C1 C6 04}Columbus{6F C6 00}/Take this with my/thanks.|{ark} obtained/{C6 04}%s{C6 00}!"},
    {0x97F210, 0, 0x70,
     "{C4 01 C1 C6 04}Columbus{6F C6 00}/I have something/for you, but your/pack is full."},
    {0x97F280, 0, 0x70,
     "{C4 01 C1 C6 04}Columbus{6F C6 00}/I will find my own/way home.|Let me show you/the way out."},
};
#define TEXTS (int)(sizeof kText / sizeof kText[0])
#define TEXT_ROOM 256

static bool s_on;
static uint8 s_code[PATCHES][112], s_words[TEXTS][TEXT_ROOM];

static uint16 ItemAt(uint32 site, uint16 vanilla)
{
    uint16 item = vanilla;
    TerraSeedGift(site, &item);
    return TerraGearNext(item);
}

static void PatchOut(void)
{
    for (int i = 0; i < TEXTS; i++)
        memcpy(RomPtr(kText[i].addr), s_words[i], (size_t)kText[i].room);
    for (int i = 0; i < PATCHES; i++)
        memcpy(RomPtr(kPatch[i].addr), s_code[i], (size_t)kPatch[i].len);
}

static bool PatchIn(void)
{
    for (int i = 0; i < PATCHES; i++)
        if (memcmp(RomPtr(kPatch[i].addr), kPatch[i].check, sizeof kPatch[i].check) != 0) {
            fprintf(stderr, "[terra] quests: unexpected bytes at $%06X, left alone\n", (unsigned)kPatch[i].addr);
            fflush(stderr);
            return false;
        }
    for (int i = 0; i < PATCHES; i++) {
        uint8 *p = RomPtr(kPatch[i].addr);
        memcpy(s_code[i], p, (size_t)kPatch[i].len);
        memcpy(p, kPatch[i].ours, (size_t)kPatch[i].len);
    }
    for (int i = 0; i < 2; i++)
        *RomPtr(kRoom[i].room) = TerraGiftRoom(ItemAt(kRoom[i].site, i ? ITEM_HEROPIKE : ITEM_CAPE));
    for (int i = 0; i < TEXTS; i++) {
        uint8 *p = RomPtr(kText[i].addr), code[TEXT_ROOM];
        char line[TEXT_ROOM];
        memcpy(s_words[i], p, (size_t)kText[i].room);
        snprintf(line, sizeof line, kText[i].text,
                 TerraGiftName(ItemAt(kText[i].site, kText[i].site == ELLE_SITE ? ITEM_CAPE : ITEM_HEROPIKE)));
        const int len = TerraStoryEncode(line, code, kText[i].room);
        if (len < 1 || len > kText[i].room) {
            fprintf(stderr, "[terra] quests: no room for a text at $%06X\n", (unsigned)kText[i].addr);
            continue;
        }
        if (kText[i].site || line[strlen(line) - 1] == '|')
            code[len - 1] = 0xD4;
        memcpy(p, code, (size_t)len);
    }
    return true;
}

void TerraQuestInit(void)
{
    const bool was = s_on;
    if (s_on)
        PatchOut();
    s_on = TerraSeedTowerCount() > 0 && PatchIn();
    if (s_on != was) {
        fprintf(stderr, "[terra] Elle and Columbus %s\n", s_on ? "give items" : "vanilla");
        fflush(stderr);
    }
}
