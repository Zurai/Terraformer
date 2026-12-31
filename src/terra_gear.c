/* Progressive weapons and armor, the rocks of Grecliff, see terra_gear.h. */

#include "terra_gear.h"

#include <stdint.h>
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
#include "terra_tower.h"
#include "terra_town.h"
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

/* An item of its own, never the next better weapon. */
static bool OwnRocSpear(void)
{
    return TerraSeedRocks() == TERRA_ROCKS_ALL;
}

static bool Is(int item)
{
    return item != ELLECAPE && TerraItemName(item)[0] && Value(item);
}

int TerraGearBest(bool armor)
{
    const int first = armor ? ARMORS : WEAPONS;
    int best = 0;
    for (int i = first; i < first + 0x20; i++)
        if (Is(i) && TerraInvCount(i) > 0 && (!best || Value(i) > Value(best)))
            best = i;
    return best;
}

uint16_t TerraGearNext(uint16_t item)
{
    const int first = First(item);
    int next = 0;
    if (!first)
        return item;
    const int have = TerraGearBest(first == ARMORS), best = have ? Value(have) : 0;
    for (int i = first; i < first + 0x20; i++)
        if (Is(i) && i != CRYSPEAR && !(i == ROCSPEAR && OwnRocSpear()) && Value(i) > best && (!next || Value(i) < Value(next)))
            next = i;
    return next ? (uint16_t)next : L_BULB;
}

bool TerraGearBreaksRocks(void)
{
    if (TerraInvCount(ROCSPEAR) > 0)
        return true;
    for (int i = WEAPONS; TerraSeedRocks() == TERRA_ROCKS_STRONG && i < ARMORS; i++)
        if (Is(i) && Value(i) >= Value(ROCSPEAR) && TerraInvCount(i) > 0)
            return true;
    return false;
}

/* ---- rocks ---------------------------------------------------------------
 *
 * Both scripts of the rocks ask LDA $064A / CMP #$0083 / BEQ. Ours lies in a part of
 * the ROM that nothing uses. For "strong" it asks the table, for "all" a word behind it
 * that TerraGearPoll keeps: 0, they break. */

#define OUR_CODE      0x97F040u

static const uint32 kAsk[] = {0x90A8CDu, 0x90AA15u};
static const uint8 kVanilla[6] = {0xAD, 0x4A, 0x06, 0xC9, 0x83, 0x00};
static const uint8 kOurs[6] = {0x22, 0x40, 0xF0, 0x97, 0xEA, 0xEA};    /* JSL */
static const uint8 kAll[] = {0xAF, 0x46, 0xF0, 0x97, 0x6B, 0x00, 0x01, 0x00};    /* LDA $97F046, RTL */
#define ALL_WORD      (OUR_CODE + 6)
static const uint8 kStrong[] = {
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

static void Rocks(int how)
{
    static int patched = TERRA_ROCKS_VANILLA;
    if (patched == how)
        return;
    const bool was = patched != TERRA_ROCKS_VANILLA, on = how != TERRA_ROCKS_VANILLA;
    for (int i = 0; i < 2; i++)
        if (memcmp(RomPtr(kAsk[i]), was ? kOurs : kVanilla, sizeof kOurs) != 0) {
            fprintf(stderr, "[terra] rocks: unexpected bytes at $%06X, left alone\n", (unsigned)kAsk[i]);
            return;
        }
    if (how == TERRA_ROCKS_ALL)
        memcpy(RomPtr(OUR_CODE), kAll, sizeof kAll);
    else
        memcpy(RomPtr(OUR_CODE), kStrong, sizeof kStrong);
    for (int i = 0; i < 2; i++)
        memcpy(RomPtr(kAsk[i]), on ? kOurs : kVanilla, sizeof kOurs);
    patched = how;
    fprintf(stderr, "[terra] rocks of Grecliff: %s\n", how == TERRA_ROCKS_ALL ? "every weapon breaks them once Ark has the RocSpear"
            : on ? "strong weapons break them" : "vanilla");
}

/* ---- pack ---------------------------------------------------------------- */

/* Room for one more; what Ark wears stays, and the CrySpear and the RocSpear. */
static void MakeRoom(int first)
{
    const int worn = g_ram[EQUIPPED + (first == ARMORS ? 2 : 0)];
    int used, total, weakest = 0;
    TerraInvSlots(first, &used, &total);
    if (used < total)
        return;
    for (int i = first; i < first + LISTED; i++)
        if (Is(i) && i != worn && i != CRYSPEAR && !(i == ROCSPEAR && OwnRocSpear()) && TerraInvCount(i) > 0 && (!weakest || Value(i) < Value(weakest)))
            weakest = i;
    if (weakest)
        TerraInvSet(weakest, 0);
}

/* ---- auto equip ----------------------------------------------------------- */

#define BONUS         0x85F68Au     /* 4 signed bytes each: life, strength, defense, luck */

static bool s_auto;

void TerraGearSetAutoEquip(bool on)
{
    s_auto = on;
}

static int Word(uint32 at)
{
    return g_ram[at] | g_ram[at + 1] << 8;
}

static void Put(uint32 at, int value)
{
    g_ram[at] = (uint8)value;
    g_ram[at + 1] = (uint8)(value >> 8);
}

/* Ark's values from his own and from what he wears, as $85:F555 does it. */
static void Values(void)
{
    static const uint16 kAttack[2] = {0x0659, 0x065B};
    int bonus[4] = {0};
    for (int i = 0; i < 2; i++) {
        const int item = Word(EQUIPPED + 2u * (uint32)i);
        Put(kAttack[i], 0);
        Put(i ? 0x064E : 0x0664, 0);
        if (i)
            Put(0x0650, 0);
        if (item < WEAPONS || item > ELLECAPE)
            continue;
        const uint8 *row = RomPtr(VALUES + 4u * (unsigned)(item - WEAPONS));
        const int value = row[0] | row[1] << 8;
        if (value & 0x8000)
            for (int k = 0; k < 4; k++)
                bonus[k] += (int8_t)*RomPtr(BONUS + (unsigned)((value & 0x7C00) >> 8) + (unsigned)k);
        Put(kAttack[i], value & 0x03FF);
        Put(i ? 0x064E : 0x0664, row[2] | row[3] << 8);
    }
    Put(0x0698, bonus[0]);
    Put(0x069A, bonus[3]);
    int life = Word(0x069C) + bonus[0], luck = Word(0x069E) + bonus[3];
    const int strength = Word(0x06A0) + bonus[1], defense = Word(0x06A2) + bonus[2];
    life = life < 1 ? 1 : life > 999 ? 999 : life;
    luck = luck < 1 ? 1 : luck;
    Put(0x0657, life);
    if (Word(0x065D) > life)
        Put(0x065D, life);
    g_ram[0x0661] = g_ram[0x0666] = (uint8)luck;
    Put(0x0662, strength < 0 ? 0 : strength);
    Put(0x065F, defense < 0 ? 0 : defense);
}

/* Ark wears what lies in the Box: not before he has it. */
static bool HasBox(void)
{
    return TerraItemCollected(TERRA_ITEM_BOX) != 0;
}

static void PutOn(int item)
{
    const uint32 slot = EQUIPPED + (item >= ARMORS ? 2 : 0);
    const int worn = Word(slot);
    if (!item || worn == ELLECAPE || (worn && Value(item) <= Value(worn)))
        return;
    Put(slot, item);
    Values();
    fprintf(stderr, "[terra] %s put on\n", TerraItemName(item));
    fflush(stderr);
}

/* One new item at a time is a find; more are another game being loaded. With
 * the Box comes the best of what Ark found before it. */
static void AutoEquip(void)
{
    static bool had[0x40], had_box = true;
    const bool box = HasBox(), opened = box && !had_box;
    had_box = box;
    int found = 0, lost = 0, item = 0;
    for (int i = 0; i < 0x40; i++) {
        const bool has = TerraInvCount(WEAPONS + i) > 0;
        if (has && !had[i]) {
            found++;
            item = WEAPONS + i;
        }
        lost += had[i] && !has;
        had[i] = has;
    }
    if (!s_auto || !box || found > 1 || lost)
        return;
    if (opened) {
        PutOn(TerraGearBest(false));
        PutOn(TerraGearBest(true));
    } else if (found && Is(item)) {
        PutOn(item);
    }
}

static bool s_weapons, s_armor;     /* the seed has them */
static int s_next[2];

void TerraGearInit(void)
{
    int key;
    s_weapons = TerraSeedPlacedAt(TERRA_ITEM_WEAPON, &key) != TERRA_PLACE_NONE;
    s_armor = TerraSeedPlacedAt(TERRA_ITEM_ARMOR, &key) != TERRA_PLACE_NONE;
    s_next[0] = s_next[1] = 0;
    Rocks(TerraSeedRocks());
    fflush(stderr);
}

void TerraGearPoll(void)
{
    AutoEquip();
    if (OwnRocSpear())
        *RomPtr(ALL_WORD) = !(TerraInvCount(ROCSPEAR) > 0 && Word(EQUIPPED));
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
    TerraTownInit();
    TerraShopRestock();
}
