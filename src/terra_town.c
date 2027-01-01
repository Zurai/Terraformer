/* Towns that grow, see terra_town.h. */

#include "terra_enemy.h"
#include "terra_town.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_box.h"
#include "terra_gear.h"
#include "terra_gift.h"
#include "terra_maps.h"
#include "terra_msg.h"
#include "terra_places.h"
#include "terra_rock.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_story.h"
#include "terra_tower.h"
#include "types.h"

#define FLAG_WORD(f, on) (uint8)(f), (uint8)((f) >> 8 | ((on) ? 0x80 : 0))
#define LONG(a) (uint8)(a), (uint8)((a) >> 8), (uint8)((a) >> 16)
#define NOP 0xEA
#define NOP5 NOP, NOP, NOP, NOP, NOP

#define FLAG_ALWAYS   0x3DE     /* set by terra_revive.c */
#define FLAG_PAID     0x7C0     /* + event; past terra_tower.c's in the save */
#define FLAG_LETTERS  0x7C9     /* the nine are in the pack */

#define ITEM_CLOTHES  0x4E
#define ITEM_LETTERS  0x5D
#define LETTERS       9

#define CLOTHES_SITE  0xCAE90Bu
#define LETTERS_SITE  0xCCE030u

static bool s_on;

/* ---- patches ------------------------------------------------------------ */

#define PATCHES_MAX 128
static struct { uint32 addr; int len; uint8 was[128]; } s_was[PATCHES_MAX];
static int s_patches;

static void Put(uint32 addr, const uint8 *code, int len)
{
    if (s_patches == PATCHES_MAX || len > (int)sizeof s_was[0].was) {
        fprintf(stderr, "[terra] towns: too many patches\n");
        return;
    }
    s_was[s_patches].addr = addr;
    s_was[s_patches].len = len;
    memcpy(s_was[s_patches++].was, RomPtr(addr), (size_t)len);
    memcpy(RomPtr(addr), code, (size_t)len);
}

static void PutBack(void)
{
    while (s_patches > 0) {
        s_patches--;
        memcpy(RomPtr(s_was[s_patches].addr), s_was[s_patches].was, (size_t)s_was[s_patches].len);
    }
}

static uint16 ItemAt(uint32 site, uint16 vanilla)
{
    uint16 item = vanilla;
    TerraSeedGift(site, &item);
    return TerraGearNext(item);
}

typedef struct Patch {
    uint32 addr;
    int len;
    uint8 vanilla[14], ours[14];
} Patch;

static const Patch kPatch[] = {
    /* Nirlake burns: $0EA, $207 and Beruga's flag, which would change other towns, too. */
    {0x94FD4A, 8, {0x02, 0x09, 0xEA, 0x20, 0x07, 0x22, 0xB9, 0x80},
     {0x02, 0x09, 0xEA, 0x20, 0x07, 0x22, FLAG_WORD(FLAG_ALWAYS, 1)}},
    /* The count of votes: Louis's ending is Jean's. */
    {0x8AAB41, 6, {0x02, 0x08, 0x80, 0x80, 0xC2, 0xAB}, {0x02, 0x08, 0x80, 0x80, 0x9E, 0xAB}},
    /* The vote itself: both answers are Jean, "Vote for Jean!!" in place of Louis. */
    {0x8AB609, 6, {0x35, 0xB6, 0x0F, 0xB6, 0x22, 0xB6}, {0x35, 0xB6, 0x0F, 0xB6, 0x0F, 0xB6}},
    {0x8AB672, 6, {0x2C, 0x4F, 0x55, 0x49, 0x53, 0x6D}, {0x2A, 0x45, 0x41, 0x4E, 0x6D, 0x6D}},
    /* The King in Loire, once Ark has the cure: he has him thrown out and that
     * is the Princess's scene (TerraTownPoll does the rest, up to the vote). The
     * Portrait stays with him. */
    {0x94A557, 14, {0x02, 0x1B, 0xD8, 0xA5, 0x02, 0x1F, 0x02, 0x21, 0x00, 0x00, 0x02, 0x2A, 0x50, 0xFF},
     {0x02, 0x1B, 0xD8, 0xA5, 0x02, 0x1F, 0x02, 0x07, 0x6E, 0x80, 0x02, 0x55, 0x3B, 0x6B}},
    /* Will's airplane: the Dragoon Castle. */
    {0x8CCB40, 4, {0x02, 0x08, 0xB4, 0x80}, {0x02, 0x08, FLAG_WORD(FLAG_ALWAYS, 1)}},
    /* "It's finished, my airplane!" and what comes with it, the points, $409 and
     * $0B5, then on to his favor at once ($CB80): one talk, and he has the plans. */
    {0x8CCB65, 12, {0x02, 0x1B, 0x3B, 0xCE, 0x02, 0x1F, 0x02, 0x4D, 0x84, 0x20, 0x00, 0x02},
     {0x02, 0x4D, 0x84, 0x20, 0x00, 0x02, 0x07, 0x09, 0x84, 0x02, 0x07, 0xB5}},
    {0x8CCB71, 3, {0x07, 0x09, 0x84}, {0x80, 0x80, 0x0C}},
    /* The cook in Nirlake, once told to give up, would never make his burger,
     * and the town could not grow. */
    {0x8CD77A, 6, {0x02, 0x08, 0x1E, 0x82, 0xBF, 0xD8}, {0x02, 0x08, FLAG_WORD(FLAG_ALWAYS, 0), 0xBF, 0xD8}},
    /* ... and whatever he is told, the beef is ground and goes in a bun: his four questions
     * have the right answer twice, "Grind it." and "In a bun.", as with the vote. */
    {0x8CD7B0, 6, {0xD3, 0xD7, 0xDE, 0xD7, 0xD3, 0xD7}, {0xDE, 0xD7, 0xDE, 0xD7, 0xDE, 0xD7}},
    {0x8CD7C2, 6, {0xC8, 0xD7, 0xDE, 0xD7, 0xC8, 0xD7}, {0xDE, 0xD7, 0xDE, 0xD7, 0xDE, 0xD7}},
    {0x8CD7FD, 6, {0x03, 0xD8, 0x0E, 0xD8, 0x03, 0xD8}, {0x0E, 0xD8, 0x0E, 0xD8, 0x0E, 0xD8}},
    {0x8CD829, 6, {0xC8, 0xD7, 0x0E, 0xD8, 0xC8, 0xD7}, {0x0E, 0xD8, 0x0E, 0xD8, 0x0E, 0xD8}},
    /* After an answer he only said "The basics of cooking is love" until Ark came in again.
     * He goes on in the same talk, back at its beginning ($D774), up to the burger. */
    {0x8CD7E8, 3, {0x02, 0x21, 0xB8}, {0x4C, 0x74, 0xD7}},
    {0x8CD818, 3, {0x02, 0x21, 0xB8}, {0x4C, 0x74, 0xD7}},
    /* He begins with his question, without the three boxes about himself before it: the
     * text box opens where the last of them ends. */
    {0x8CD7A0, 4, {0x02, 0x1B, 0xD8, 0xD8}, {0x02, 0x1B, 0x82, 0xD9}},
    {0x8CD982, 3, {0x7F, 0x7F, 0xD5}, {0xC4, 0x01, 0xC1}},
    {0x8CD9A9, 12, {0x32, 0x4F, 0x41, 0x53, 0x54, 0x20, 0x49, 0x54, 0x20, 0x57, 0x48, 0x4F},
     {0x27, 0x52, 0x49, 0x4E, 0x44, 0x20, 0x49, 0x54, 0x7F, 0xC8, 0xFF, 0xD4}},
    {0x8CDB09, 12, {0x27, 0x49, 0x56, 0x45, 0x20, 0x49, 0x54, 0x20, 0x55, 0x50, 0x7F, 0xC8},
     {0x27, 0x52, 0x49, 0x4E, 0x44, 0x20, 0x49, 0x54, 0x7F, 0xC8, 0xFF, 0xD4}},
    {0x8CDB77, 12, {0x37, 0x52, 0x41, 0x50, 0x20, 0x57, 0x7D, 0x4C, 0x45, 0x54, 0x54, 0x55},
     {0x29, 0x4E, 0x20, 0x41, 0x20, 0x42, 0x55, 0x4E, 0x7F, 0xC8, 0xFF, 0xD4}},
    {0x8CDCB1, 12, {0x27, 0x49, 0x56, 0x45, 0x20, 0x49, 0x54, 0x20, 0x55, 0x50, 0x7F, 0xC8},
     {0x29, 0x4E, 0x20, 0x41, 0x20, 0x42, 0x55, 0x4E, 0x7F, 0xC8, 0xFF, 0xD4}},
};

/* COP 5C, gems; paid by TerraTownPoll. text: where the words before "{ark}
 * obtained ... Gems." end, and so does the text box once the item is another. */
static const struct { uint32 addr; uint8 vanilla[5]; int event, flag; const char *from; uint32 text; } kPay[] = {
    {0x89E3B7, {0x02, 0x5C, 0x00, 0x10, 0x00}, 6, 0x0DB, "Rich", 0x89E724},
    {0x8B8242, {0x02, 0x5C, 0x00, 0x01, 0x00}, 7, 0x20B, "Stoma", 0x8B871B},
    {0x8B8242, {0x02, 0x5C, 0x00, 0x01, 0x00}, 8, 0x20C, "Stoma", 0x8B871B},
};
#define PAYS (int)(sizeof kPay / sizeof kPay[0])

/* In place of the gems: Ark holds the item up, with its text (TerraTowerShow). Rich is asked
 * within the talk, so the rest is a script of its own, and then he stands there as before. */
#define PAY_CODE    0x97F460u     /* unused bytes behind our texts, up to terra_box.c's */
#define PAY_SIZE    64
#define MAP_RICH    1100
#define RICH_SITE   0x89E3B7u
#define RICH_STANDS 0x89E34Bu
#define STOMA_NEXT  0x8B8247u
_Static_assert(PAY_CODE + 2 * PAY_SIZE <= 0x97F538u, "nothing else is there");

/* Shops that wait for the story ($99:CE26, 9 bytes each: map, flag, list, ...)
 * are there as well in towns that are fully grown. */
static const struct { uint32 flag; uint8 vanilla[2]; } kStoryShop[] = {
    {0x99CE26 + 9 * 53 + 2, {0x5E, 0x02}}, {0x99CE26 + 9 * 55 + 2, {0x5E, 0x02}},   /* Freedom */
    {0x99CE26 + 9 * 58 + 2, {0x2B, 0x01}},                                          /* Yunkou */
};
#define STORY_SHOPS (int)(sizeof kStoryShop / sizeof kStoryShop[0])

/* The letters: after the first one COP 54 in a loop for the other eight. */
#define LOOP      0x8CE04Bu
static const uint8 kLoop[11] = {0x02, 0x02, 0x08, 0x00, 0x02, 0x54, 0x5D, 0xC6, 0xE0, 0x02, 0x03};

/* COP 56, room for the item? site -> the item byte. */
static const struct { uint32 site; uint32 room; uint8 item; } kRoom[] = {
    {CLOTHES_SITE, 0x8AE8F4, 0x4E}, {0xCADFE7, 0x8ADFD0, 0x51}, {0xCAC9FB, 0x8AC9E4, 0x4F},
    {0xCAF3D4, 0x8AF68C, 0x53}, {0xCB8063, 0x8B805A, 0x40}, {0xCBE27B, 0x8BE2F9, 0x56},
    {0xCCCAFB, 0x8CCB9B, 0x57}, {LETTERS_SITE, 0x8CE0A9, 0x5D}, {0xCCF8B0, 0x8CF933, 0x52},
};

/* Where a talk begins to ask what has happened: first of all this. */
typedef struct Giver {
    uint32 site;
    uint8 vanilla[6];       /* COP 08 or 0A, jumps if true */
    int given, wants;       /* flags; wants 0: nothing */
    uint32 give;            /* 0: our own talk (Marily) */
    int only;               /* in this map; elsewhere on as in the game */
    int bare;               /* a map without the things his scene needs: */
    uint32 at_once;         /* there he gives it right away */
} Giver;

static const Giver kGiver[] = {
    {0x8AC91A, {0x02, 0x08, 0xDC, 0x80, 0x2C, 0xCA}, 0x08F, 0x078, 0x8AC9D0, 0},     /* Matis */
    {0x8AC99C, {0x02, 0x08, 0x11, 0x82, 0xA7, 0xC9}, 0x08F, 0x078, 0x8AC9D0, 0},
    {0x8ADE40, {0x02, 0x08, 0xD9, 0x80, 0xFA, 0xDF}, 0x086, 0, 0x8ADE4C, 0,
     806, 0x8ADFCE},                                /* winemaker; the largest Loire has no glass to drink from */
    {0x8AF615, {0x02, 0x0A, 0xF5, 0x00, 0xB0, 0xF6}, 0x0E3, 0, 0x8AF68A, 245},       /* Pierre */
    {0x8BE2A1, {0x02, 0x08, 0x0C, 0x82, 0x24, 0xE3}, 0x0DF, 0, 0x8BE2AD, 0},         /* sailor in Litz */
    {0x8CF8DD, {0x02, 0x08, 0x16, 0x84, 0x6F, 0xFC}, 0x20A, 0, 0x8CF8F7, 0},         /* rancher */
    {0x8CCB20, {0x02, 0x08, 0xEC, 0x80, 0x33, 0xCD}, 0x0E7, 0x0E4, 0x8CCB80, 0},     /* Will: plans */
    {0x8CE060, {0x02, 0x0A, 0x36, 0x04, 0xE2, 0xE0}, 0x0DD, 0, 0x8CE08E, 0},         /* Nirlake's letters */
    {0x8AFBB2, {0x02, 0x08, 0x12, 0x82, 0xBD, 0xFB}, 0x084, 0, 0, 0},                /* Marily */
};
#define GIVERS (int)(sizeof kGiver / sizeof kGiver[0])

/* In parts of bank $97 that nothing uses. */
#define CODE          0x97E6A0u
#define CODE_END      0x97E800u
#define TEXT_CLOTHES  0x97F340u
#define TEXT_FULL     0x97F3D0u
#define TEXT_ROOM     0x90

static uint8 s_code[CODE_END - CODE];
static int s_size;
static uint32 s_clothes_site;   /* our COP 60 */

static int At(void) { return (int)(CODE & 0xFFFF) + s_size; }

static void Emit(const uint8 *code, int len)
{
    if (s_size + len > (int)sizeof s_code) {
        fprintf(stderr, "[terra] towns: code too long\n");
        return;
    }
    memcpy(s_code + s_size, code, (size_t)len);
    s_size += len;
}

#define EMIT(...) do { const uint8 c_[] = {__VA_ARGS__}; Emit(c_, (int)sizeof c_); } while (0)

/* if flag (or not flag) goto, the place comes later: -> where to write it */
static int EmitIf(int flag, bool on)
{
    EMIT(0x02, 0x08, FLAG_WORD(flag, on), 0, 0);
    return s_size - 2;
}

static void Here(int at)
{
    const int to = At();
    s_code[at] = (uint8)to;
    s_code[at + 1] = (uint8)(to >> 8);
}

static void EmitJump(uint32 to) { EMIT(0x5C, LONG(to)); }

static void EmitMarily(void)
{
    EMIT(0x02, 0x56, TerraGiftRoom(ItemAt(CLOTHES_SITE, ITEM_CLOTHES)), 0, 0);
    const int full = s_size - 2;
    EMIT(0x02, 0x21, 0, 0,  0xA9, 0x00, 0x01, 0x0C, 0x8A, 0x04,
         0x02, 0x1B, (uint8)TEXT_CLOTHES, (uint8)(TEXT_CLOTHES >> 8), 0x02, 0x1F,  0x02, 0x2A, 0x50, 0xFF);
    s_clothes_site = 0xD70000u | (uint32)At();
    EMIT(0x02, 0x60, ITEM_CLOTHES, 0x50, 0x00, 0x34);
    const uint32 rest = 0x970000u | (uint32)(At() + 6);
    EMIT(0x02, 0xC0, LONG(rest), 0x6B);
    /* As she ends it in her old house ($CA:E883). */
    EMIT(0x02, 0xC1, 0x5A, 0x00,  0xA9, 0x00, 0x01, 0x1C, 0x8A, 0x04,  0x02, 0x1C, 0x98, 0x20, 0xE4,  /* TERRA_PACK_TAIL */  0x02, 0x1F,
         0x02, 0x21, 0, 0,  0x02, 0x07, FLAG_WORD(0x084, 1),  0x02, 0x29, 0x50, 0xFF,
         0x02, 0xC0, 0xA1, 0xFB, 0x8A,  0x6B);
    Here(full);
    EMIT(0x02, 0x1B, (uint8)TEXT_FULL, (uint8)(TEXT_FULL >> 8), 0x02, 0x1F, 0x6B);
}

/* The script of one giver in our code, and the jump to it from the original: first whether the
 * item was given, only then what else has happened. */
static void PutGiver(const Giver *g)
{
    const uint32 begin = 0x970000u | (uint32)At();
    /* Will has no plans before his airplane flies. */
    if (g->given == 0x0E7) {
        const int flies = EmitIf(0x0B5, true);
        EmitJump(0x8CCB65);
        Here(flies);
    }
    const int given = EmitIf(g->given, true);
    const int lacks = g->wants ? EmitIf(g->wants, false) : 0;
    int here = 0;
    if (g->only) {
        EMIT(0x02, 0x0A, (uint8)g->only, (uint8)(g->only >> 8), 0, 0);
        here = s_size - 2;
    }
    if (g->bare) {
        EMIT(0x02, 0x0A, (uint8)g->bare, (uint8)(g->bare >> 8), 0, 0);
        const int bare = s_size - 2;
        EmitJump(g->give);
        Here(bare);
        EmitJump(g->at_once);
    } else if (!g->only) {
        if (g->give)
            EmitJump(g->give);
        else
            EmitMarily();
    }
    Here(given);
    if (lacks)
        Here(lacks);
    Emit(g->vanilla, 4);
    EMIT(0, 0);
    const int jumps = s_size - 2;
    EmitJump(g->site + 6);
    Here(jumps);
    EmitJump((g->site & 0xFF0000u) | g->vanilla[4] | (uint32)g->vanilla[5] << 8);
    if (here) {
        Here(here);
        EmitJump(g->give);
    }
    const uint8 to_us[] = {0x5C, LONG(begin), NOP, NOP};
    Put(g->site, to_us, sizeof to_us);
}

static void PutText(uint32 addr, const char *text, const char *item)
{
    char line[256];
    uint8 code[256];
    snprintf(line, sizeof line, text, item);
    const int len = TerraStoryEncode(line, code, TEXT_ROOM);
    if (len < 1 || len > TEXT_ROOM) {
        fprintf(stderr, "[terra] towns: no room for a text at $%06X\n", (unsigned)addr);
        return;
    }
    if (item)
        code[len - 1] = 0xD4;   /* the window stays until the jingle is over */
    Put(addr, code, len > 128 ? 128 : len);
    if (len > 128)
        Put(addr + 128, code + 128, len - 128);
}

/* ---- crystals in the new towns, and for what lies about ------------------ */

/* Rooms of the grown towns; and the four where a chest is a thing that lies about.
 * That is part of the map, looks the same whatever the seed has put there, and
 * the Tin Sheet is hard to tell from the scrap around it. The room's list of
 * objects goes where its bank is empty, with the crystal behind the others;
 * flag: only once that is set. The list is found at $8000 of the same bank. */
static const struct { int map, n, x, y; uint32 list; int room, flag; } kRock[] = {
    {857, 0x54, 44, 27, 0x83F980, 116}, {882, 0x54, 44, 27, 0x83FB80, 112},      /* Bell's */
    {902, 0x4E, 18, 27, 0x83FE76, 100},                                          /* Tom's */
    {930, 0x31, 40, 26, 0x83FEFE, 122},                                          /* Litz, cannery */
    {1079, 0x32, 3, 42, 0x83FA7E, 94},                                           /* Nirlake */
    {953, 0x33, 22, 89, 0x83FC82, 76},                                           /* Will's, Tin Sheet */
    {315, 0x34, 18, 18, 0x82FBFC, 120, 0x1A0},          /* Ra Tree, Giant Leaves: Lily is saved */
    {437, 0x35, 11, 11, 0x82FB00, 90},                                           /* Meilin's, Red Scarf */
    {714, 0x36, 5, 27, 0x82FA00, 110},                                           /* Mushroom Forest */
};
#define ROCKS (int)(sizeof kRock / sizeof kRock[0])

static bool s_there[ROCKS];

/* entry: where the list of chests has the flag of what lies about, less $500.
 * With one that is always set the game lays the floor without it. */
static const struct { int n, chest; uint32 entry; } kChest[] = {
    {0x31, 0x010}, {0x32, 0x011},
    {0x33, 0x00C, 0x99E454}, {0x34, 0x08C, 0x99E1FC}, {0x35, 0x08F, 0x99E2FE}, {0x36, 0x00F, 0x99E43C},
};
#define CHESTS (int)(sizeof kChest / sizeof kChest[0])

int TerraTownRockChest(int n)
{
    for (int i = 0; i < CHESTS; i++)
        if (kChest[i].n == n)
            return kChest[i].chest;
    return 0;
}

int TerraTownRockIn(int map)
{
    for (int i = 0; i < ROCKS; i++)
        if (s_there[i] && kRock[i].map == map)
            return kRock[i].n;
    return -1;
}

static uint32 ChestEntry(int n)
{
    for (int i = 0; i < CHESTS; i++)
        if (kChest[i].n == n)
            return kChest[i].entry;
    return 0;
}

/* How long the list is without its end mark; 0: not one we understand. */
static int ListLength(const uint8 *list)
{
    int a = 2;
    while (list[a] != 0xFF) {
        const int t = list[a];
        if (t == 0xFA || t == 0xFC || a > 100)
            return 0;
        a += t == 0xFB || t == 0xFE ? 5 : t == 0xFD ? 7 : (list[a + 3] & 0xC0) == 0xC0 ? 16 : 10;
    }
    return a;
}

/* The crystals of ours (kRock): a copy of the map's list of objects with one more, in a part of
 * the ROM that nothing uses, and the map's pointer to it. */
static void PutRocks(void)
{
    for (int i = 0; i < ROCKS; i++) {
        uint16 item;
        const int chest = TerraTownRockChest(kRock[i].n);
        const uint32 entry = ChestEntry(kRock[i].n);
        s_there[i] = false;
        if (!s_on && !entry)
            continue;           /* the towns are as always */
        if (chest ? !TerraSeedChest((uint16)chest, &item) : !TerraSeedRock(kRock[i].n, &item))
            continue;
        const uint32 bank = kRock[i].list & 0xFF0000u, pointer = bank + 0x8000u + 2u * (unsigned)kRock[i].map;
        const uint8 *old = RomPtr(bank | RomPtr(pointer)[0] | (uint32)RomPtr(pointer)[1] << 8);
        const int len = ListLength(old);
        const uint8 crystal[] = {0x00, (uint8)kRock[i].x, (uint8)kRock[i].y, (uint8)kRock[i].n,
                                 0x38, 0xDD, 0x84, 0x6D, 0xF9, 0x82};
        uint8 list[128];
        /* Behind the end mark $FF: what the game calls the room, to its $D4. */
        int rest = 1;
        while (len && rest < 30 && old[len + rest - 1] != 0xD4)
            rest++;
        /* With a flag: go on with a list of the crystal alone, or end here. */
        const int more = kRock[i].flag ? 5 + rest : 0, second = (int)(kRock[i].list & 0xFFFF) + len + more;
        const uint8 go[5] = {0xFA, FLAG_WORD(kRock[i].flag, 0), (uint8)second, (uint8)(second >> 8)};
        const int size = len + more + (int)sizeof crystal + rest;
        if (!len || rest == 30 || size > kRock[i].room) {
            fprintf(stderr, "[terra] towns: no crystal for map %d\n", kRock[i].map);
            continue;
        }
        memcpy(list, old, (size_t)len);
        if (more) {
            memcpy(list + len, go, sizeof go);
            memcpy(list + len + sizeof go, old + len, (size_t)rest);
        }
        memcpy(list + len + more, crystal, sizeof crystal);
        memcpy(list + len + more + sizeof crystal, old + len, (size_t)rest);
        Put(kRock[i].list, list, size);
        const uint8 to[] = {(uint8)kRock[i].list, (uint8)(kRock[i].list >> 8)};
        Put(pointer, to, 2);
        s_there[i] = true;
        if (entry) {
            static const uint8 kGone[2] = {(uint8)(FLAG_ALWAYS - 0x500), (uint8)((FLAG_ALWAYS - 0x500) >> 8 & 0xFF)};
            TerraChestCount();      /* the save editor reads the list as it was */
            Put(entry, kGone, 2);
        }
    }
}

/* Chest and crystal are one place. */
static void RocksPoll(void)
{
    for (int i = 0; i < CHESTS; i++) {
        uint16 item;
        const int flag = 0x500 + kChest[i].chest;
        if (kChest[i].entry ? !TerraSeedChest((uint16)kChest[i].chest, &item) : !s_on)
            continue;
        if (kChest[i].entry && !TerraFlag(FLAG_ALWAYS))
            TerraSetFlag(FLAG_ALWAYS, true);    /* terra_revive.c may be off */
        if (TerraFlag(flag) && !TerraRockTaken(kChest[i].n))
            TerraRockTake(kChest[i].n);
        else if (!TerraFlag(flag) && TerraRockTaken(kChest[i].n))
            TerraSetFlag(flag, true);
    }
}

/* ---- growing ------------------------------------------------------------- */

/* Marily's boutique: its doors in both grown versions of Loire ask for $2A5. The house
 * itself stands there with $2A5 or, in the largest, $2BB: Freedom gives both at once. */
static const uint32 kBoutique[] = {0x81F0FC, 0x81F108};

static void SetAll(const int *flag, int n)
{
    for (int i = 0; i < n; i++)
        if (!TerraFlag(flag[i]))
            TerraSetFlag(flag[i], true);
}
#define SET_ALL(a) SetAll(a, (int)(sizeof (a) / sizeof (a)[0]))

static void GrowPoll(void)
{
    static const int kLoire[] = {0x078, 0x406, 0x079, 0x407, 0x2BD};
    static const int kOthers[] = {0x415, 0x404, 0x405, 0x0EB, 0x3B6, 0x413, 0x0EC, 0x414, 0x416};
    const int mode = TerraSeedTowns();
    if (mode == TERRA_TOWNS_FULL && TerraItemCollected(TERRA_ITEM_REVIVAL | 5) == 1) {
        SET_ALL(kLoire);
        SET_ALL(kOthers);
    } else if (mode == TERRA_TOWNS_VOTE && TerraFlag(0x078)) {
        SET_ALL(kLoire);
    }
    if ((mode || TerraFlag(0x2A5)) && TerraFlag(0x079) && !TerraFlag(0x2BB))
        TerraSetFlag(0x2BB, true);      /* or there is a table where her door is */
}

/* Nirlake burns to the ground, but not before Ark has what is in it. The game
 * raises these flags again at every change of maps. */
static bool NirlakeHolds(void)
{
    uint16 item;
    return TerraSeedTowns() != TERRA_TOWNS_FULL && TerraSeedChest(0x011, &item) && !TerraFlag(0x500 + 0x011) &&
           !TerraSeedExcluded('c', 0x011);
}

static void NirlakeWaits(void)
{
    static const int kBurns[] = {0x0EB, 0x3B6, 0x413, 0x0EC, 0x414};
    static bool told;
    if (!NirlakeHolds())
        return;
    for (int i = 0; i < 5; i++)
        if (TerraFlag(kBurns[i])) {
            TerraSetFlag(kBurns[i], false);
            if (!told)
                TerraMsgHint("Nirlake will change once its old chest is open");
            told = true;
        }
}

/* ---- all of it ----------------------------------------------------------- */

static bool Expected(uint32 addr, const uint8 *vanilla, int len)
{
    if (memcmp(RomPtr(addr), vanilla, (size_t)len) == 0)
        return true;
    fprintf(stderr, "[terra] towns: unexpected bytes at $%06X, left alone\n", (unsigned)addr);
    fflush(stderr);
    return false;
}

/* Stoma with food: straight to the last words before his reward. No "Let me
 * sample some?", no word on where the food is from, one bite of three. */
static void StomaShort(void)
{
    static const uint8 kToSure[2][2] = {{0x80, 0x27}, {0x80, 0x1B}};    /* BRA $82D6 */
    Put(0x8B82AD, kToSure[0], 2);           /* the Sardines, after flag 001 */
    Put(0x8B82B9, kToSure[1], 2);           /* the Tasty Meat */
    static const uint8 kNop6[6] = {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA};
    Put(0x8B82DC, kNop6, 6);                /* "It's beef from Suncoast" */
    Put(0x8B82F8, kNop6, 6);                /* "It's tinned sardines from Litz" */
    static const uint8 kNop22[22] = {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA,
                                     0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA};
    Put(0x8B8221, kNop22, 22);              /* two bites: "appearance", "aroma" */
    /* The third bite's words: only the box "I must reward you ... Please take this." */
    uint8 last[60] = {0xC4, 0x01, 0xDA};
    const int box = 0x871B - 0x86EC;
    memcpy(last + 3, RomPtr(0x8B86EC), (size_t)box);
    last[3 + box] = 0xD3;
    Put(0x8B867D, last, 4 + box);
}

static void PutPay(int i)
{
    const bool rich = kPay[i].addr == RICH_SITE;
    const uint32 at = PAY_CODE + (rich ? 0 : PAY_SIZE), hold = TerraBoxHold(), text = TERRA_BOX_TOWER_TEXT;
    uint8 code[PAY_SIZE];
    int n = 0;
#define PAY(...) do { const uint8 c_[] = {__VA_ARGS__}; memcpy(code + n, c_, sizeof c_); n += (int)sizeof c_; } while (0)
    PAY(0x22, LONG(hold));
    if (rich) {
        const uint32 rest = at + (uint32)n + 6;
        PAY(0x02, 0xC0, LONG(rest), 0x6B);
    }
    PAY(0x02, 0xC1, 0x5A, 0x00,  0x02, 0x1B, (uint8)text, (uint8)(text >> 8), 0x02, 0x1F,
        0xDA, 0xAE, 0xEA, 0x0D, 0xA9, 0x01, 0x00, 0x9F, 0x20, 0x10, 0x7F, 0xFA,     /* the pose ends */
        0x02, 0xC1, 0x0A, 0x00);
    if (rich)
        PAY(0x02, 0x29, 0x50, 0xFF,  0x02, 0xC0, LONG(RICH_STANDS), 0x6B);
    else
        PAY(0x02, 0xC0, LONG(STOMA_NEXT), 0x6B);    /* no JML: the waiting above has left our bank
                                                     * with him, and his next one keeps it */
#undef PAY
    const uint8 to_us[5] = {0x5C, LONG(at), NOP};
    Put(at, code, n);
    Put(kPay[i].addr, to_us, sizeof to_us);
}

/* All patches of this file. It looks first whether every place has the bytes it expects and
 * changes nothing if one does not: then false. */
static bool PatchIn(void)
{
    static const uint8 kTailor[2] = {0xA5, 0x02};
    uint16 item;
    bool good = Expected(LOOP, kLoop, sizeof kLoop);
    for (int i = 0; i < STORY_SHOPS; i++)
        good &= Expected(kStoryShop[i].flag, kStoryShop[i].vanilla, 2);
    for (unsigned i = 0; i < sizeof kPatch / sizeof kPatch[0]; i++)
        good &= Expected(kPatch[i].addr, kPatch[i].vanilla, kPatch[i].len);
    for (int i = 0; i < PAYS; i++)
        good &= Expected(kPay[i].addr, kPay[i].vanilla, 5);
    for (int i = 0; i < GIVERS; i++)
        good &= Expected(kGiver[i].site, kGiver[i].vanilla, 6);
    for (unsigned i = 0; i < sizeof kRoom / sizeof kRoom[0]; i++)
        good &= Expected(kRoom[i].room, &kRoom[i].item, 1);
    for (int i = 0; i < 2; i++)
        good &= Expected(kBoutique[i], kTailor, 2);
    if (!good)
        return false;

    for (unsigned i = 0; i < sizeof kPatch / sizeof kPatch[0]; i++)
        Put(kPatch[i].addr, kPatch[i].ours, kPatch[i].len);
    s_size = 0;
    for (int i = 0; i < GIVERS; i++)
        PutGiver(&kGiver[i]);
    for (int at = 0; at < s_size; at += 128)
        Put(CODE + (unsigned)at, s_code + at, s_size - at > 128 ? 128 : s_size - at);
    PutText(TEXT_CLOTHES, "{C4 01 DA}/I made these, but/nobody knows me.|Would you take them/along?|"
            "{ark} obtained/{C6 04}%s{C6 00}!", TerraGiftName(ItemAt(CLOTHES_SITE, ITEM_CLOTHES)));
    PutText(TEXT_FULL, "{C4 01 DA}/I have something for/you, but your pack/is full.", NULL);
    for (unsigned i = 0; i < sizeof kRoom / sizeof kRoom[0]; i++) {
        const uint8 id = TerraGiftRoom(ItemAt(kRoom[i].site, kRoom[i].item));
        Put(kRoom[i].room, &id, 1);
    }
    static const uint8 kNops[11] = {NOP5, NOP5, NOP};
    if (TerraSeedGift(LETTERS_SITE, &item))
        Put(LOOP, kNops, sizeof kNops);
    for (int i = 0; i < 2; i++)     /* Stoma's two are one place in the code */
        if (TerraSeedEvent(kPay[i].event, &item)) {
            static const uint8 kEnd = 0xD3;
            PutPay(i);
            Put(kPay[i].text, &kEnd, 1);
        }
    if (TerraSeedEvent(7, &item) || TerraSeedEvent(8, &item))
        StomaShort();
    PutText(0x94A576, "{C4 01 DA}Visit Storkolm and/bring a Portrait.", NULL);
    PutText(0x94A5D8, "{C4 01 DA}You? Cure her?/Nonsense!|Guards! Throw/this clown out!", NULL);
    if (TerraSeedTowns()) {
        static const uint8 kOpen[2] = {FLAG_WORD(FLAG_ALWAYS, 0)};
        for (int i = 0; i < 2; i++)
            Put(kBoutique[i], kOpen, 2);
    }
    if (TerraSeedTowns() == TERRA_TOWNS_FULL) {
        static const uint8 kGrown[2] = {FLAG_WORD(0x078, 0)};
        for (int i = 0; i < STORY_SHOPS; i++)
            Put(kStoryShop[i].flag, kGrown, 2);
    }
    return true;
}

void TerraTownInit(void)
{
    const bool was = s_on;
    TerraEnemyReset();          /* PutRocks moves lists of objects */
    PutBack();
    s_on = TerraSeedEventCount() > 0 && PatchIn();
    PutRocks();
    if (s_on != was) {
        fprintf(stderr, "[terra] towns %s\n", s_on ? "grow in any order" : "vanilla");
        fflush(stderr);
    }
}

bool TerraTownPaid(int event)
{
    return TerraFlag(FLAG_PAID + event);
}

uint32_t TerraTownGiftSite(uint32_t site)
{
    return s_on && site == s_clothes_site ? CLOTHES_SITE : site;
}

/* The script at $D4:FC86 lets a town grow only as Ark leaves one of its maps
 * for the world map, a good way off. Ours lets it grow at once: away from the
 * town right away, in it once Ark may walk again, and then he comes into the
 * grown town again from the world map. Nirlake waits until Ark is outside, as in
 * the game: he has just handed over a letter and stands among the people. So does its
 * fire: the game also wants the last save to be anywhere but in its inn. */
static const struct { const char *town; int need[10], sets[3]; bool outside; } kStage[] = {
    {"Loire", {0x081}, {0x406, 0x078}},
    {"Loire", {0x20F, 0x0D9, 0x0DC, 0x0E3, 0x2A5}, {0x407, 0x2BD, 0x079}},
    {"Litz", {0x20E, 0x0B6, 0x09D}, {0x415}},
    {"Freedom", {0x09B, 0x209, 0x09C}, {0x404}},
    {"Freedom", {0x20F, 0x22A, 0x0B5}, {0x405}},
    {"Nirlake", {0x0EA, 0x207}, {0x0EB, 0x3B6, 0x413}, true},
    {"Nirlake", {0x20F, 0x210, 0x211, 0x212, 0x213, 0x214, 0x215, 0x216, 0x217, 0x218}, {0x0EC, 0x414}, true},
    {"Suncoast", {0x20F, 0x20D, 0x20B, 0x250, 0x251, 0x252}, {0x416}},
};
#define STAGES (int)(sizeof kStage / sizeof kStage[0])
#define FREE_FRAMES 30

/* From the King to the vote in Loire, which takes a good while in the game:
 * the Princess's scene (the King throws Ark out, $06E), the room next to the
 * throne ($071), the voice through the portal ($25B), waking up in the inn
 * ($072), the innkeeper ($073), Jean's speech ($07B) and the ballot box set up
 * ($07C). Ark wakes up in the inn with all that done. A vote then is counted at
 * once ($07D, $07A, $081 and the town's 20 points that Jean's count gives). */
static void LoireShort(void)
{
    if (!TerraSeedActive())
        return;
    if (TerraFlag(0x06E) && !TerraFlag(0x071) && TerraBoxFreeFrames() >= 30) {
        static const uint16 kSeen[] = {0x06D, 0x071, 0x25B, 0x072, 0x073, 0x07B, 0x07C};
        for (unsigned i = 0; i < sizeof kSeen / sizeof kSeen[0]; i++)
            TerraSetFlag(kSeen[i], true);
        g_ram[0x65D] = g_ram[0x657];        /* a night in the inn */
        g_ram[0x65E] = g_ram[0x658];
        TerraMapsWarpToAt(198, 0x1D8, 0x360, 1, 0);
        fprintf(stderr, "[terra] Loire: from the King to the inn\n");
    }
    /* A game from before that, or from somewhere in the middle: awake in the inn,
     * and no ballot box yet. On the street it is there once Ark comes in again. */
    if (TerraFlag(0x06E) && TerraFlag(0x072) && !TerraFlag(0x07C) && !TerraFlag(0x07A) && TerraBoxFreeFrames() >= 30) {
        const int map = TerraMapsCurrent();
        TerraSetFlag(0x073, true);
        TerraSetFlag(0x07B, true);
        TerraSetFlag(0x07C, true);
        if (map == 190)
            TerraMapsWarpToAt(map, g_ram[0x966] | g_ram[0x967] << 8, g_ram[0x968] | g_ram[0x969] << 8,
                              g_ram[0x0484], g_ram[0x0490]);
        fprintf(stderr, "[terra] Loire: the ballot box is set up\n");
    }
    if (TerraFlag(0x07E) && !TerraFlag(0x07A)) {
        TerraSetFlag(0x07D, true);
        TerraSetFlag(0x07A, true);
        TerraSetFlag(0x081, true);          /* Jean, whoever got the vote (see kPatch) */
        uint8 *points = g_ram + 0x18160;    /* COP 4D 80 20 00: BCD, at most 9999 */
        int v = (points[0] & 15) + (points[0] >> 4) * 10 + (points[1] & 15) * 100 + (points[1] >> 4) * 1000 + 20;
        if (v > 9999)
            v = 9999;
        points[0] = (uint8)(v % 10 | (v / 10 % 10) << 4);
        points[1] = (uint8)(v / 100 % 10 | (v / 1000) << 4);
        fprintf(stderr, "[terra] Loire: the vote is counted\n");
    }
}

static const char *s_growing;
static bool InGrowing(int map)
{
    return !strcmp(TerraPlaceAreaOf(map), s_growing);
}

static void GrowNow(void)
{
    const int map = TerraMapsCurrent();
    const bool outside = map == 2;
    if (!TerraSeedActive() || (map <= 5 && !outside))
        return;
    const char *again = NULL;
    for (int i = 0; i < STAGES; i++) {
        const int *sets = kStage[i].sets;
        bool due = !TerraFlag(sets[0]) && (!outside || kStage[i].outside);
        for (int k = 0; k < 10 && kStage[i].need[k] && due; k++)
            due = TerraFlag(kStage[i].need[k]);
        if (!due)
            continue;
        if (sets[0] == 0x0EB && NirlakeHolds())
            continue;
        const bool here = !strcmp(TerraPlaceAreaOf(map), kStage[i].town);
        if (here && (kStage[i].outside || TerraBoxFreeFrames() < FREE_FRAMES))
            continue;
        for (int k = 0; k < 3 && sets[k]; k++)
            TerraSetFlag(sets[k], true);
        fprintf(stderr, "[terra] %s grows%s\n", kStage[i].town, here ? ", Ark is there" : "");
        fflush(stderr);
        if (here)
            again = kStage[i].town;
    }
    if (!again)
        return;
    /* The grown town is a map of its own: in again from the world map. */
    s_growing = again;
    if (!TerraMapsEnterAgain(InGrowing))
        TerraMapsWarpToAt(map, g_ram[0x966] | g_ram[0x967] << 8, g_ram[0x968] | g_ram[0x969] << 8,
                          g_ram[0x0484], g_ram[0x0490]);
}

void TerraTownPoll(void)
{
    uint16 item;
    if (TerraMapsCurrent() <= 1)
        return;
    RocksPoll();
    /* Will draws the plans for the airfield once his airplane flies: no walk to
     * the mayor of Suncoast, who wants one. In every seed, the logic counts on
     * it; old seeds wanted that walk and only get there sooner. */
    if (TerraSeedActive() && TerraFlag(0x0B5) && !TerraFlag(0x0E4))
        TerraSetFlag(0x0E4, true);
    /* The scene of Ark's first night in Loire, the bill for 1,000,000 gems in
     * the pub, counts as seen: in a seed Ark often comes there only after the
     * King. Else only Luki in Lhasa asks for it, and says his later words. */
    if (TerraSeedActive() && !TerraFlag(0x05E))
        TerraSetFlag(0x05E, true);
    /* Tom has shown his skateboard in Freedom: the children's house is open.
     * Else a woman next to it speaks of him. */
    if (TerraSeedActive() && !TerraFlag(0x09A))
        TerraSetFlag(0x09A, true);
    LoireShort();
    GrowNow();
    if (!s_on)
        return;
    /* Whoever Ark is with shows him the item, in PutPay's code. */
    const int map = TerraMapsCurrent();
    const bool stoma = map == 852 || map == 861 || map == 903;
    for (int i = 0; i < PAYS; i++) {
        const bool here = kPay[i].addr == RICH_SITE ? map == MAP_RICH : stoma;
        if (TerraTownPaid(kPay[i].event) || !TerraSeedEvent(kPay[i].event, &item))
            continue;
        if (!TerraFlag(kPay[i].flag)) {
            /* Stoma has two: flag 001, the sardines. */
            if (here && (kPay[i].addr == RICH_SITE || TerraFlag(0x001) == (kPay[i].event == 8)))
                TerraTowerShow(kPay[i].from, item);
        } else {
            TerraSetFlag(FLAG_PAID + kPay[i].event, true);
            if (here)
                TerraGiveItemSilent(kPay[i].from, item);
            else
                TerraGiveItem(kPay[i].from, item);
        }
    }
    if (!TerraFlag(FLAG_LETTERS) && TerraSeedGift(LETTERS_SITE, &item) && TerraInvCount(ITEM_LETTERS) > 0) {
        TerraSetFlag(FLAG_LETTERS, true);
        TerraInvSet(ITEM_LETTERS, LETTERS);
    }
    GrowPoll();
    NirlakeWaits();
}
