/* The flower girl in Loire, see terra_flower.h. */

#include "terra_flower.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_box.h"
#include "terra_gear.h"
#include "terra_gift.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_state.h"
#include "terra_story.h"
#include "terra_tower.h"
#include "types.h"

#define ITEM_FLOWER   0x5A
#define FLAG_GIVEN    0x0ED     /* the silent girl has it */

/* In a part of bank $97 that nothing uses. */
#define CODE          0x97FBFCu
#define CODE_END      0x97FD5Bu
#define LOW(a)        (uint8)(a), (uint8)((a) >> 8)

/* Her talk: "Buy some flowers?" ($A7DC), the sale ($A7EE: gems, $A7F6: COP 54, $A7FB: she
 * takes them), "I'll buy one" and whether he wants another ($A802). */
#define TALK          0x8AA7DCu
#define SOLD          0x8AA802u
static const uint8 kTalk[4] = {0x02, 0x1B, 0x86, 0xA8}, kSold[4] = {0x02, 0x1B, 0x79, 0xA9};
/* Freedom's lottery: 35 to 49 of 64 are a flower. Then they are S.Bulbs, too. */
#define LOTTERY       0x95DB36u
static const uint8 kLottery[3] = {0xC9, 0x23, 0x00}, kNoFlower[3] = {0xC9, 0x32, 0x00};

static uint8 s_was[CODE_END - CODE], s_code[CODE_END - CODE];
static int s_size;
static bool s_on, s_known;

static uint16 Text(const char *text)
{
    const int at = s_size, len = TerraStoryEncode(text, s_code + at, (int)sizeof s_code - at);
    if (len < 1 || at + len > (int)sizeof s_code) {
        fprintf(stderr, "[terra] flower girl: no room for a text\n");
        fflush(stderr);
        return 0;
    }
    s_size += len;
    return (uint16)((CODE & 0xFFFF) + (unsigned)at);
}

/* Puts the script together in s_code: she offers the item for 5 gems, or says that she has
 * nothing else (flag is set). The places of the original that it jumps back into are in the
 * comments beside it. False: a text has no room. */
static bool Build(uint16 item, int flag)
{
    enum { BUYS = 24, NOTHING = 56, GETS = 64, TEXTS = 108, BASE = CODE & 0xFFFF };
    char line[160];
    item = TerraGearNext(item);
    s_size = TEXTS;
    snprintf(line, sizeof line, "{C4 01 DA}Look what I found/among my flowers/{C6 04}%s{C6 00}.|Just 5 Gems!/"
             "{C8 00 20}I'll buy it./ No.{C8 FF}", TerraGiftName(item));
    const uint16 offer = Text(line);
    s_code[s_size - 1] = 0xD4;          /* he chooses in this window */
    snprintf(line, sizeof line, "{C0}{ark} obtained/{C6 04}%s{C6 00}!", TerraGiftName(item));
    const uint16 got = Text(line);      /* in the window of the question: a second one stayed open */
    const uint16 nothing = Text("{C4 01 DA}Thank you!/I have nothing/else for you.");
    if (!offer || !got || !nothing)
        return false;
    uint8 code[TEXTS] = {
        0x02, 0x08, (uint8)flag, (uint8)(flag >> 8 | 0x80), LOW(BASE + NOTHING),    /* sold */
        0x02, 0x1B, LOW(offer), 0x02, 0x1F,
        0x02, 0x1A, 0x01, LOW(BASE + 18), 0x6B,
        LOW(BASE + 40), LOW(BASE + BUYS), LOW(BASE + 40),                           /* 18: B, yes, no */
        0x02, 0x56, TerraGiftRoom(item), LOW(BASE + 36),                            /* 24: room? */
        0x5C, 0xEE, 0xA7, 0x8A, 0xEA, 0xEA, 0xEA,                                   /* her sale */
        0x5C, 0x28, 0xA8, 0x8A,                                                     /* 36: the pack is full */
        0x5C, 0x13, 0xA8, 0x8A,                                                     /* 40: "I don't need a flower" */
        0x4C, LOW(BASE + GETS), 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA,   /* 44: from $A802 */
        0x02, 0x1B, LOW(nothing), 0x02, 0x1F, 0x6B, 0xEA,                           /* 56 */
    };
    /* He holds it up as long as the text is there; a text stops him, so his arms go up
     * one frame earlier. With more of them the window would be black until then. */
    const uint8 rest[] = {
        0x02, 0xC1, 0x01, 0x00,
        0x02, 0x1B, LOW(got), 0x02, 0x1F,
        0xDA, 0xAE, 0xEA, 0x0D, 0xA9, 0x01, 0x00, 0x9F, 0x20, 0x10, 0x7F, 0xFA,     /* the pose ends */
        0x02, 0xC1, 0x0A, 0x00, 0x02, 0x29, 0x50, 0xFF, 0x6B,
    };
    _Static_assert(GETS + TERRA_BOX_HOLD_SIZE + sizeof rest <= TEXTS, "the code ends before the texts");
    const int picture = item & TERRA_ITEM_GEMS ? item : TerraShopPicture(item);
    TerraBoxHoldCode(picture ? picture : TERRA_ITEM_GEMS, code + GETS);
    memcpy(code + GETS + TERRA_BOX_HOLD_SIZE, rest, sizeof rest);
    memcpy(s_code, code, sizeof code);
    return true;
}

static void PatchOut(void)
{
    if (!s_on)
        return;
    memcpy(RomPtr(TALK), kTalk, sizeof kTalk);
    memcpy(RomPtr(SOLD), kSold, sizeof kSold);
    memcpy(RomPtr(LOTTERY), kLottery, sizeof kLottery);
    memcpy(RomPtr(CODE), s_was, sizeof s_was);
    s_on = false;
}

void TerraFlowerInit(void)
{
    uint16 item;
    PatchOut();
    if (!TerraSeedGift(TERRA_FLOWER_SITE, &item))
        return;
    if (!s_known && (memcmp(RomPtr(TALK), kTalk, sizeof kTalk) != 0 || memcmp(RomPtr(SOLD), kSold, sizeof kSold) != 0 ||
                     memcmp(RomPtr(LOTTERY), kLottery, sizeof kLottery) != 0)) {
        fprintf(stderr, "[terra] flower girl: unexpected bytes, left alone\n");
        fflush(stderr);
        return;
    }
    s_known = true;
    if (!Build(item, TerraRunGiftFlag(TERRA_FLOWER_SITE)))
        return;
    static const uint8 kToTalk[4] = {0x5C, 0xFC, 0xFB, 0x97}, kToSold[4] = {0x5C, 0x28, 0xFC, 0x97};
    memcpy(s_was, RomPtr(CODE), sizeof s_was);
    memcpy(RomPtr(CODE), s_code, (size_t)s_size);
    memcpy(RomPtr(TALK), kToTalk, sizeof kToTalk);
    memcpy(RomPtr(SOLD), kToSold, sizeof kToSold);
    memcpy(RomPtr(LOTTERY), kNoFlower, sizeof kNoFlower);
    s_on = true;
}

void TerraFlowerPoll(void)
{
    static int frames;
    if (!s_on || TerraFlag(FLAG_GIVEN) || TerraInvCount(ITEM_FLOWER) > 0) {
        frames = 0;
        return;
    }
    /* Thrown away, or a penguin has it. */
    if (++frames < 60)
        return;
    frames = 0;
    if (TerraItemCollected(ITEM_FLOWER) == 1)
        TerraInvSet(ITEM_FLOWER, 1);
}
