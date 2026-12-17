/* Progressive weapons and armor, the rocks of Grecliff, see terra_gear.h. */

#include "terra_gear.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_quest.h"
#include "terra_revive.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_star.h"
#include "terra_state.h"
#include "terra_story.h"
#include "types.h"

#define VALUES        0x8DBB5Bu     /* 4 bytes each, from item $80 on */
#define WEAPONS       0x80
#define ARMORS        0xA0
#define LISTED        0x1C          /* of each kind, the first ones share a list; the others have their own place */
#define ROCSPEAR      0x83
#define ELLECAPE      0xBF
#define CRYSPEAR      0x81          /* the seed has it as itself */
#define L_BULB        0x12
#define EQUIPPED      0x064Au       /* weapon, armor */

static int Value(int item)
{
    return *RomPtr(VALUES + 4u * (unsigned)(item - WEAPONS));
}

static int First(uint16_t item)
{
    return item == TERRA_ITEM_WEAPON ? WEAPONS : item == TERRA_ITEM_ARMOR ? ARMORS : 0;
}

static bool Is(int item)
{
    return item != ELLECAPE && TerraItemName(item)[0] && Value(item);
}

uint16_t TerraGearNext(uint16_t item)
{
    const int first = First(item);
    int best = 0, next = 0;
    if (!first)
        return item;
    for (int i = first; i < first + 0x20; i++)
        if (Is(i) && Value(i) > best && TerraInvCount(i) > 0)
            best = Value(i);
    for (int i = first; i < first + 0x20; i++)
        if (Is(i) && i != CRYSPEAR && Value(i) > best && (!next || Value(i) < Value(next)))
            next = i;
    return next ? (uint16_t)next : L_BULB;
}

bool TerraGearBreaksRocks(void)
{
    if (TerraInvCount(ROCSPEAR) > 0)
        return true;
    for (int i = WEAPONS; TerraSeedStrongRocks() && i < ARMORS; i++)
        if (Is(i) && Value(i) >= Value(ROCSPEAR) && TerraInvCount(i) > 0)
            return true;
    return false;
}

/* ---- rocks ---------------------------------------------------------------
 *
 * Both scripts of the rocks ask LDA $064A / CMP #$0083 / BEQ. Ours asks the
 * table; it lies in a part of the ROM that nothing uses. */

#define OUR_CODE      0x97F040u

static const uint32 kAsk[] = {0x90A8CDu, 0x90AA15u};
static const uint8 kVanilla[6] = {0xAD, 0x4A, 0x06, 0xC9, 0x83, 0x00};
static const uint8 kOurs[6] = {0x22, 0x40, 0xF0, 0x97, 0xEA, 0xEA};    /* JSL */
static const uint8 kCode[] = {
    0xDA,                           /* PHX */
    0xAD, 0x4A, 0x06,               /* LDA $064A */
    0x38, 0xE9, 0x80, 0x00,         /* SEC, SBC #$0080 */
    0xC9, 0x20, 0x00, 0xB0, 0x14,   /* CMP #$0020, BCS no */
    0x0A, 0x0A, 0xAA,               /* ASL, ASL, TAX */
    0xBF, 0x5B, 0xBB, 0x8D,         /* LDA $8DBB5B,x */
    0x29, 0xFF, 0x00,               /* AND #$00FF */
    0xC9, 0x08, 0x00, 0x90, 0x05,   /* CMP #$0008 (the RocSpear's), BCC no */
    0xA9, 0x00, 0x00, 0x80, 0x03,   /* yes: LDA #$0000, BRA out */
    0xA9, 0x01, 0x00,               /* no: LDA #$0001 */
    0xFA, 0xC9, 0x00, 0x00, 0x6B,   /* out: PLX, CMP #$0000, RTL */
};

static void Rocks(bool on)
{
    static bool patched;
    if (patched == on)
        return;
    for (int i = 0; i < 2; i++)
        if (memcmp(RomPtr(kAsk[i]), on ? kVanilla : kOurs, sizeof kOurs) != 0) {
            fprintf(stderr, "[terra] rocks: unexpected bytes at $%06X, left alone\n", (unsigned)kAsk[i]);
            return;
        }
    memcpy(RomPtr(OUR_CODE), kCode, sizeof kCode);
    for (int i = 0; i < 2; i++)
        memcpy(RomPtr(kAsk[i]), on ? kOurs : kVanilla, sizeof kOurs);
    patched = on;
    fprintf(stderr, "[terra] rocks of Grecliff: %s\n", on ? "strong weapons break them" : "vanilla");
}

/* ---- pack ---------------------------------------------------------------- */

/* Room for one more; what Ark wears stays, and the CrySpear. */
static void MakeRoom(int first)
{
    const int worn = g_ram[EQUIPPED + (first == ARMORS ? 2 : 0)];
    int used, total, weakest = 0;
    TerraInvSlots(first, &used, &total);
    if (used < total)
        return;
    for (int i = first; i < first + LISTED; i++)
        if (Is(i) && i != worn && i != CRYSPEAR && TerraInvCount(i) > 0 && (!weakest || Value(i) < Value(weakest)))
            weakest = i;
    if (weakest)
        TerraInvSet(weakest, 0);
}

static bool s_weapons, s_armor;     /* the seed has them */
static int s_next[2];

void TerraGearInit(void)
{
    int key;
    s_weapons = TerraSeedPlacedAt(TERRA_ITEM_WEAPON, &key) != TERRA_PLACE_NONE || TerraSeedGiftHas(TERRA_ITEM_WEAPON);
    s_armor = TerraSeedPlacedAt(TERRA_ITEM_ARMOR, &key) != TERRA_PLACE_NONE || TerraSeedGiftHas(TERRA_ITEM_ARMOR);
    s_next[0] = s_next[1] = 0;
    Rocks(TerraSeedStrongRocks());
    fflush(stderr);
}

void TerraGearPoll(void)
{
    if (!s_weapons && !s_armor)
        return;
    if (s_weapons)
        MakeRoom(WEAPONS);
    if (s_armor)
        MakeRoom(ARMORS);
    const int now[2] = {TerraGearNext(TERRA_ITEM_WEAPON), TerraGearNext(TERRA_ITEM_ARMOR)};
    if (now[0] == s_next[0] && now[1] == s_next[1])
        return;
    s_next[0] = now[0];
    s_next[1] = now[1];
    /* Who hands out the next one names it, and asks for room for it. */
    TerraStoryGiftTexts();
    TerraReviveGifts();
    TerraStarGifts();
    TerraQuestInit();
    TerraShopRestock();
}
