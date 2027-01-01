/* Enemy scaling, see terra_scale.h.
 *
 * Enemy types: pointers at $8D:BCC3 + 2 * type (1-$62), each to 25 bytes, two
 * bosses have more:
 *
 *   +0   resistances, 8 bytes
 *   +8   level
 *   +9   HP (word)                  copied to $7F:102A when it appears
 *   +B   EXP, BCD (word)
 *   +D   gems, BCD, 12 bits; the top 4 are a mask for their chance
 *   +F   attack, 10 bits            contact
 *   +11  defence (word)
 *   +13  luck: critical hits, states, defence against magic
 *   +14  attack, 10 bits; flags; luck     further attacks, 5 bytes each
 *
 * Everybody's record has that form, Ark's own lies at $00:064E. The damage,
 * $85:DC77 and $85:DDE3:
 *
 *   (level + 7) * attack / 8 + weapon - (target level + 11) * defence / 12
 *
 * and against Ark ($85:DF27, $85:DFA3)
 *
 *   (level + 7) * attack / 8 - (Ark's level + 7) * defence / 12 - armour
 *
 * If nothing is left, it is 1 and a 32nd of the weapon: a low level cannot
 * hurt a high one at all. The game reads the table in the ROM image at every
 * hit, so new numbers there are all it takes. An enemy's own values against
 * the usual ones of its level (kCurve) stay what they are.
 *
 * An armour that Ark finds early is far ahead of his level, and all of it counts:
 * nobody who came down to that level could hurt him. So what came down hits
 * harder: of the attack A against a defence D something like A * A / (A + D)
 * gets through, never more than in the game itself. Better armour always helps.
 */

#include "terra_scale.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_enemy.h"
#include "terra_places.h"
#include "terra_seed.h"
#include "types.h"

#define TYPES      0x63
#define NO_TYPE    0x4A             /* its pointer is 0 */
#define POINTERS   0x8DBCC3u
#define RECORD     25
#define LONGEST    (RECORD + 2 * 5)
#define FIRST_BOSS 0x3C
#define LAST_BOSS  0x49
#define NO_BOSS    0x48

enum { HP, ATTACK, DEFENCE, LUCK, EXP, CURVES };
typedef struct Point { int level, v[CURVES]; } Point;

/* The usual enemy of a level, from all 97. */
static const Point kCurve[] = {
    { 1,   4,  4,  2,  5,   2}, { 2,   9,  6,  3,  5,   4}, { 4,  18,  7,  5,  5,   7},
    { 8,  22, 10,  8,  8,  10}, {11,  30, 13, 10,  9,  14}, {13,  42, 16, 15, 11,  19},
    {15,  55, 18, 20, 13,  23}, {17,  70, 23, 23, 17,  25}, {20, 104, 28, 32, 21,  32},
    {23, 150, 31, 39, 26,  50}, {25, 200, 36, 47, 33,  75}, {28, 235, 41, 53, 40,  98},
    {33, 320, 50, 61, 45, 110}, {37, 420, 56, 70, 50, 150}, {50, 800, 75, 92, 60, 400},
};

typedef struct Ark { int level, hp, strength, weapon, defence, armour; } Ark;
/* The levels of the area Ark is in, with TERRA_SCALE_SEED. from 0: the seed names none. */
typedef struct Range { const TerraLevelArea *area; int from, to; bool random; } Range;

static uint8 s_vanilla[TYPES][LONGEST];
static int s_state;                 /* 0 not looked at, 1 ready, -1 unknown ROM */
static int s_forced = -1, s_mode;   /* of the table as it is */
static Ark s_ark;
static Range s_range;

static int Word(const uint8 *p) { return p[0] | p[1] << 8; }

static uint8 *Record(int type)
{
    const uint8 *p = RomPtr(POINTERS + 2u * (unsigned)type);
    return RomPtr(0x8D0000u | (unsigned)Word(p));
}

static bool Exists(int type) { return type >= 1 && type < TYPES && type != NO_TYPE; }
static int Length(int type) { return RECORD + (type == 0x41 ? 5 : type == 0x45 ? 10 : 0); }
static bool IsBoss(int type) { return type >= FIRST_BOSS && type <= LAST_BOSS && type != NO_BOSS; }

static double Usual(int what, int level)
{
    const int last = (int)(sizeof kCurve / sizeof kCurve[0]) - 1;
    for (int i = 1; i <= last; i++) {
        const Point *a = &kCurve[i - 1], *b = &kCurve[i];
        if (level <= b->level)
            return a->v[what] + (double)(b->v[what] - a->v[what]) * (level - a->level) /
                                    (b->level - a->level);
    }
    return kCurve[last].v[what];
}

static int Scaled(int value, int what, int from, int to, int max)
{
    if (!value || from == to)
        return value;
    const int v = (int)(value * Usual(what, to) / Usual(what, from) + 0.5);
    return v < 1 ? 1 : v > max ? max : v;
}

static int FromBcd(int v)
{
    return (v >> 12 & 15) * 1000 + (v >> 8 & 15) * 100 + (v >> 4 & 15) * 10 + (v & 15);
}

static int ToBcd(int v)
{
    return (v / 1000 % 10) << 12 | (v / 100 % 10) << 8 | (v / 10 % 10) << 4 | v % 10;
}

/* Hits until it is dead with the attack of one side and the HP of the other. */
static int Hits(int hp, int damage, int least)
{
    if (damage < least)
        damage = least;
    return (hp + damage - 1) / damage;
}

static bool Beatable(const uint8 *r, int level, const Ark *ark, bool boss)
{
    const int from = r[8];
    const int hp = Scaled(Word(r + 9), HP, from, level, 9999);
    const int attack = Scaled(Word(r + 15) & 0x3FF, ATTACK, from, level, 0x3FF);
    const int defence = Scaled(Word(r + 17), DEFENCE, from, level, 0x3FF);
    const int out = (ark->level + 7) * ark->strength / 8 + ark->weapon - (level + 11) * defence / 12;
    const int in = (level + 7) * attack / 8 - (ark->level + 7) * ark->defence / 12 - ark->armour;
    return Hits(hp, out, out > 0 ? 1 : 1 + (ark->weapon >> 5)) <= (boss ? 25 : 5) &&
           Hits(ark->hp, in, 1) >= (boss ? 6 : 5);
}

/* The attack for that level, strong enough for Ark's defence. */
static int Attack(int value, int from, int to, const Ark *ark)
{
    const int least = Scaled(value, ATTACK, from, to, 0x3FF);
    const double raw = (to + 7) * least / 8.0, own = (from + 7) * value / 8.0;
    const double off = (ark->level + 7) * ark->defence / 12 + ark->armour;
    double through = 0.9 * raw * raw / (raw + off);
    if (!value || to >= from)
        return least;
    if (through > 0.15 * ark->hp)
        through = 0.15 * ark->hp;
    if (through > own - off)
        through = own - off;
    const int v = (int)((through + off) * 8 / (to + 7) + 0.999);
    return v < least ? least : v > 0x3FF ? 0x3FF : v;
}

static int NewLevel(int type, const uint8 *r, const Ark *ark, int mode, int *cap)
{
    const bool boss = IsBoss(type);
    int level = ark->level + 1 + (boss && ark->level >= 5);
    if (level > r[8])
        level = mode == TERRA_SCALE_MATCH && ark->level - 1 > r[8] ? ark->level - 1 : r[8];
    *cap = level;
    while (level > 1 && !Beatable(r, level, ark, boss))
        level--;
    return level;
}

/* Where an enemy stands between the weakest and the strongest of the area stays as it is;
 * a boss is the strongest. A random enemy counts by its place among all of the game. */
static int SeedLevel(int type, int level, const Range *range)
{
    int low = range->area->low, high = range->area->high;
    if (IsBoss(type))
        return range->to + (range->to >= 5);
    if (range->random) {
        low = 1;
        high = 33;
    }
    level = level < low ? low : level > high ? high : level;
    return range->from + ((level - low) * (range->to - range->from) * 2 + high - low) / (2 * (high - low));
}

static void Put(uint8 *p, int v)
{
    p[0] = (uint8)v;
    p[1] = (uint8)(v >> 8);
}

/* ark NULL: whatever he wears. */
static void PutAttack(uint8 *p, const uint8 *from, int level, int to, const Ark *ark)
{
    const int v = Word(from);
    Put(p, (v & ~0x3FF) | (ark ? Attack(v & 0x3FF, level, to, ark) : Scaled(v & 0x3FF, ATTACK, level, to, 0x3FF)));
}

/* Writes all enemy types into the ROM image, always from the original values. range->from: the
 * levels of the seed for this area, and Ark's gear does not matter. */
static void Rewrite(const Ark *ark, int mode, const Range *range)
{
    int changed = 0;
    for (int type = 1; type < TYPES; type++) {
        if (!Exists(type))
            continue;
        const uint8 *r = s_vanilla[type];
        uint8 *rom = Record(type);
        memcpy(rom, r, (size_t)Length(type));
        if (mode == TERRA_SCALE_OFF || !r[8])
            continue;
        int cap;
        const int from = r[8], to = range->from ? SeedLevel(type, from, range) : NewLevel(type, r, ark, mode, &cap);
        if (range->from)
            cap = to;
        if (to == from && cap == from)
            continue;
        rom[8] = (uint8)to;
        Put(rom + 9, Scaled(Word(r + 9), HP, from, to, 9999));
        /* Poor gear must not cost experience as well: by the cap. */
        Put(rom + 11, ToBcd(Scaled(FromBcd(Word(r + 11)), EXP, from, cap, 9999)));
        PutAttack(rom + 15, r + 15, from, to, range->from ? NULL : ark);
        int defence = Scaled(Word(r + 17), DEFENCE, from, to, 0x3FF);
        if (range->from && to > from) {
            /* The boss of Tower 5 has twice the usual one: far above his level
             * Ark's weapons would do nothing to him. */
            const int most = (int)(1.4 * Usual(DEFENCE, to));
            if (defence > most)
                defence = most > Word(r + 17) ? most : Word(r + 17);
        }
        Put(rom + 17, defence);
        rom[19] = (uint8)Scaled(r[19], LUCK, from, to, 0xFF);
        for (int i = 20; i < Length(type); i += 5) {
            PutAttack(rom + i, r + i, from, to, range->from ? NULL : ark);
            rom[i + 4] = (uint8)Scaled(r[i + 4], LUCK, from, to, 0xFF);
        }
        changed++;
    }
    if (range->from)
        fprintf(stderr, "[terra] enemies: %s, levels %d-%d\n", range->area->area, range->from, range->to);
    fprintf(stderr, "[terra] enemies: mode %d, Ark level %d, HP %d, weapon %d, armour %d: %d of 97 types changed\n",
            mode, ark->level, ark->hp, ark->weapon, ark->armour, changed);
    fflush(stderr);
}

static int Ready(void)
{
    if (s_state)
        return s_state;
    const char *env = getenv("TERRA_SCALE");
    if (env && env[0] >= '0' && env[0] <= '3')
        s_forced = env[0] - '0';
    s_state = -1;
    const uint8 *last = Record(0x41);       /* the final boss: level 37, 972 HP */
    if (Word(RomPtr(POINTERS + 2)) != 0xBD89 || last[8] != 37 || Word(last + 9) != 972)
        return s_state;
    for (int type = 1; type < TYPES; type++)
        if (Exists(type))
            memcpy(s_vanilla[type], Record(type), (size_t)Length(type));
    return s_state = 1;
}

void TerraScalePoll(void)
{
    if (Ready() < 0)
        return;
    Ark ark = {
        .level = g_ram[0x656], .hp = Word(g_ram + 0x657), .strength = Word(g_ram + 0x662) & 0x3FF,
        .weapon = Word(g_ram + 0x659), .defence = Word(g_ram + 0x65F), .armour = Word(g_ram + 0x65B),
    };
    int mode = s_forced >= 0 ? s_forced : TerraSeedScale();
    if (!ark.level || ark.level > 99 || !ark.hp)
        mode = TERRA_SCALE_OFF;             /* no game yet */
    if (mode == TERRA_SCALE_OFF)
        memset(&ark, 0, sizeof ark);
    Range range = {0};
    if (mode == TERRA_SCALE_SEED) {
        const char *area = TerraPlaceAreaOf(Word(g_ram + 0x47E));
        if (TerraSeedLevels(area, &range.from, &range.to))
            range.area = &kLevelArea[TerraLevelAreaOf(area)];
        range.random = g_terra_enemies;
    }
    if (mode == s_mode && memcmp(&ark, &s_ark, sizeof ark) == 0 && range.area == s_range.area &&
        range.from == s_range.from && range.to == s_range.to && range.random == s_range.random)
        return;
    s_mode = mode;
    s_ark = ark;
    s_range = range;
    Rewrite(&ark, mode, &range);
}
