/* Shop wares and the shops as places of the seed, see terra_shop.h. */

#include "terra_shop.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "terra_gear.h"
#include "terra_icon.h"
#include "terra_places.h"
#include "terra_pack.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"

#define HEADS       0x99CE26u
#define WARES_FIRST 0x99D04Du   /* right behind the shop heads */
#define WARES_END   0x99D4E7u   /* one past the last list's $FF */

/* The save has room for these flags, and the game clears them for a new game. It has some of
 * them itself: $707-$712 for the souls in Zue, $713 for the way to Lily in the Ra Tree. The
 * wares that would be there are behind the last one instead, see Sold() and Move(). */
#define FLAG_SOLD   0x600       /* + n, to TERRA_MAX_SHOPS */
#define FLAG_MOVED  0x72C       /* + 0-12: wares $107-$113 */
#define MOVED_FIRST 0x107
#define MOVED       13
#define FLAG_MOVE_DONE 0x739    /* this game has them there */
#define FIRST_SINGLE 0x20       /* items before it are rings, pins and potions: any number of them */
#define ITEM_TIME_BOMB 0x48
#define ITEM_STARSTONE 0x4C
#define FLAG_LOOKED 0x740       /* + shop head: so it was when Ark last opened it */
#define MAX_HEADS   0x60

#define MAP_NOW     0x047Eu
#define MAP_SAVES   4

static uint8 s_vanilla[WARES_END - WARES_FIRST];
static uint8 s_wares[WARES_END - WARES_FIRST];  /* with those of the seed */
static bool s_saved;
static int s_map = -1;          /* whose wares are in the ROM */
static uint16 s_place[WARES_END - WARES_FIRST];     /* now in the ROM: the place of the seed, 0 none */

static int Word(uint32 addr)
{
    const uint8 *p = RomPtr(addr);
    return p[0] | p[1] << 8;
}

static void PutWord(uint32 addr, int v)
{
    uint8 *p = RomPtr(addr);
    p[0] = (uint8)v;
    p[1] = (uint8)(v >> 8);
}

/* ---- items that the game does not know ---------------------------------- */

#define NAMES       0xD281A4u   /* words: where the name is, in bank $D2 */
#define NAMES_TEXT  0xD283A4u   /* the same behind their first two bytes, for texts */
#define NAMES_ROOM  (0x8799 - 0x86C7)   /* the names "Item 27" to "Item 47" */
#define MORE_FIRST  0x60                /* and "96" to "121", which get the name "95" */
#define MORE_LAST   0x79
#define ICONS       0xAA8000u   /* words: + $8000 a record, its 2nd word the picture */
#define PALETTES    0xF3DFB2u
#define FIRST_ID    0x1B

/* like: the item whose picture it has, if terra_icon.h has none; name: if its own is too long here. */
static const struct { uint16 item; uint8 like; const char *name; } kOurs[] = {
    {TERRA_ITEM_CONTINENT | 1, 0x37}, {TERRA_ITEM_CONTINENT | 2, 0x37, "S. America"},
    {TERRA_ITEM_CONTINENT | 3, 0x37},
    {TERRA_ITEM_CONTINENT | 4, 0x37, "N. America"},
    {TERRA_ITEM_CONTINENT | 5, 0x37}, {TERRA_ITEM_CONTINENT | 6, 0x37}, {TERRA_ITEM_CONTINENT | 7, 0x37},   /* Sapphire */
    {TERRA_ITEM_PORTAL, 0x38}, {TERRA_ITEM_SHIP, 0x38},                                     /* Black Opal */
    {TERRA_ITEM_PLANE, 0x38}, {TERRA_ITEM_BOMBS, 0x48},
    {TERRA_ITEM_LOGS4, 0x5E}, {TERRA_ITEM_LOGS5, 0x5E},
    {TERRA_ITEM_REVIVAL | 1, 0x3A}, {TERRA_ITEM_REVIVAL | 2, 0x3A}, {TERRA_ITEM_REVIVAL | 3, 0x3A},
    {TERRA_ITEM_REVIVAL | 4, 0x3A}, {TERRA_ITEM_REVIVAL | 5, 0x3A},                         /* Topaz */
    {TERRA_ITEM_MAGIROCK, 0x37},
};
#define OURS (int)(sizeof kOurs / sizeof kOurs[0])

/* A shop has room for eleven letters, spaces not counted; more of them
 * overwrite the first. These are shown as the unused items from MORE_FIRST on. */
static const struct { uint8 item; const char *name; } kShort[] = {
    {0x32, "Cr. Thread"}, {0x33, "Snow Leaf"}, {0x4A, "Eng. Ring"}, {0x59, "Sleep. Seal"},
    {0x4E, "F. Clothes"}, {0x4F, "Painting"}, {0x56, "Sardines"}, {0x57, "Airf. Plans"},
    {0x5D, "Nirl. Letter"},
};
#define SHORT (int)(sizeof kShort / sizeof kShort[0])
_Static_assert(FIRST_ID + OURS <= 0x30, "item $30 exists");
_Static_assert(MORE_FIRST + SHORT <= MORE_LAST + 1, "unused items for the short names");

/* "Sorry, I have nothing here" ($92:A438) opens a box of its own. A shop that has
 * just sold its last ware still has one open, and the game does not get rid of
 * both again: then the words go into the open box, like all others of the shop. */
#define SOLD_OUT       0x92A438u
#define BOX_CORNER     0x1D502u     /* the text layer where the shop's box begins */
static const uint8 kSoldOut[2][7] = {
    {0xC4, 0x01, 0xC2, 0x02, 0x17, 0x1C, 0x04},     /* open a box */
    {0xC0, 0xC8, 0x00, 0xC8, 0x00, 0xC8, 0x00},     /* clear the open one */
};

/* The game has room for eight: 16 tiles each from tile $C0 on. Behind that
 * come pictures that some maps need, but the last three places are free in
 * every map with a shop. */
#define LETTERS        0x92A42Au   /* how many, in the text that names a ware */
#define LETTERS_OURS   16
#define LETTER_PLACE   0x09A5u
#define LETTER_PLACES  0x09A3u

uint32 TerraShopLetter(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    (void)pc24;
    if (g_ram[LETTER_PLACES] == LETTERS_OURS && g_ram[LETTER_PLACES - 1] == 0x4C && g_ram[LETTER_PLACE] == 8)
        g_ram[LETTER_PLACE] = 13;
    return 0;
}

#define LONGEST     12
#define JEWEL_BOX   0x7A        /* the box is an item of the game */

/* Item id looks like the item `like`, or has the picture of our own item. */
static void Look(int id, int like, int item)
{
    const uint32 bank = ICONS & 0xFF0000u;
    const uint32 to = bank | (uint16)(Word(ICONS + 2u * (unsigned)id) + 0x8000);
    const uint32 from = bank | (uint16)(Word(ICONS + 2u * (unsigned)like) + 0x8000);
    int palette = *RomPtr(PALETTES + (unsigned)like);
    const int own = TerraIcon(item, &palette);
    PutWord(to + 2, own ? own : Word(from + 2));
    *RomPtr(PALETTES + (unsigned)id) = (uint8)palette;
}

static void Name(int id, const char *name, int at)
{
    PutWord(NAMES + 2u * (unsigned)id, at);
    PutWord(NAMES_TEXT + 2u * (unsigned)id, at + 2);
    uint8 *p = RomPtr(0xD20000u | (unsigned)at);
    *p++ = 0xC9;                /* as every name begins */
    *p++ = strlen(name) > 7 ? 3 : 6;        /* how far right it begins, * 4 pixels */
    for (const char *c = name; *c; c++)
        *p++ = (uint8)(*c == ' ' ? 0x20 : *c == '.' ? 0x7F : *c >= '0' && *c <= '9' ? *c - '0' + 0x63 : *c - 0x20);
    *p = 0xD4;
}

/* The id that stands for item in a shop; 0: none can. */
static int ShownAs(uint16 item)
{
    item = TerraGearNext(item);
    if (item == TERRA_ITEM_BOX)
        return JEWEL_BOX;
    for (int i = 0; i < OURS; i++)
        if (kOurs[i].item == item)
            return FIRST_ID + i;
    for (int i = 0; i < SHORT; i++)
        if (kShort[i].item == item)
            return MORE_FIRST + i;
    return item < TERRA_ITEM_COUNT ? item : 0;
}

/* The cursor moved: the ware it is on gets its picture before the game draws it.
 * All at once would not do, terra_icon.c has room for a few only. */
uint32 TerraShopPicked(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    (void)pc24;
    const int i = g_ram[0x0DD0] - FIRST_ID;
    if (TerraSeedShopCount() && i >= 0 && i < OURS)
        Look(FIRST_ID + i, kOurs[i].like, kOurs[i].item);
    return 0;
}

/* A = where the picked ware's name begins; a long one starts further left near
 * the right edge of the picture. */
uint32 TerraShopNameAt(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (!TerraSeedShopCount())
        return 0;
    const int id = g_ram[0x0DD0];
    int length = 0;
    if ((id >= FIRST_ID && id < FIRST_ID + OURS) || (id >= MORE_FIRST && id < MORE_FIRST + SHORT)) {
        const uint8 *p = RomPtr(0xD20000u | (unsigned)Word(NAMES_TEXT + 2u * (unsigned)id));
        while (length < LONGEST && p[length] != 0xD4)
            length++;
    } else {
        length = (int)strlen(TerraItemName(id));
    }
    const int last = 244 - 12 * length;
    if (cpu->A > last && last > 0)
        cpu->A = (uint16)last;
    return 0;
}

int TerraShopPicture(int item)
{
    if (item == TERRA_ITEM_BOX)
        return JEWEL_BOX;
    for (int i = 0; i < OURS; i++)
        if (kOurs[i].item == item) {
            Look(FIRST_ID + i, kOurs[i].like, item);
            return FIRST_ID + i;
        }
    return item > 0 && item < TERRA_ITEM_COUNT ? item : 0;
}

static void NameOurs(void)
{
    static bool done;
    if (done)
        return;     /* nothing else looks at these ids */
    done = true;
    int at = Word(NAMES + 2 * FIRST_ID), end = at + NAMES_ROOM;
    int more = Word(NAMES + 2 * MORE_FIRST);
    const int more_end = Word(NAMES + 2 * (MORE_LAST + 1));
    for (int id = MORE_FIRST; id <= MORE_LAST; id++) {
        PutWord(NAMES + 2u * (unsigned)id, Word(NAMES + 2 * (MORE_FIRST - 1)));
        PutWord(NAMES_TEXT + 2u * (unsigned)id, Word(NAMES_TEXT + 2 * (MORE_FIRST - 1)));
    }
    for (int i = 0; i < OURS + SHORT; i++) {
        const char *name = i >= OURS ? kShort[i - OURS].name :
                           kOurs[i].name ? kOurs[i].name : TerraOurItemName(kOurs[i].item);
        if (more && at + (int)strlen(name) + 3 > end) {
            at = more;
            end = more_end;
            more = 0;
        }
        if (at + (int)strlen(name) + 3 > end) {
            fprintf(stderr, "[terra] no room for the name of \"%s\"\n", name);
            break;              /* never: they are all above */
        }
        const int id = i < OURS ? FIRST_ID + i : MORE_FIRST + i - OURS;
        Name(id, name, at);
        at += (int)strlen(name) + 3;
        if (i >= OURS) {            /* the record of the item itself: those of the unused ids are terra_icon.c's */
            const unsigned like = kShort[i - OURS].item;
            PutWord(ICONS + 2u * (unsigned)id, Word(ICONS + 2u * like));
            *RomPtr(PALETTES + (unsigned)id) = *RomPtr(PALETTES + like);
        }
    }
}

/* The mage in Crysta only talks while Ark has no Magirock; what
 * the seed sells there may cost none. */
#define MAGE_TALKS  0x88D74Cu   /* LDA $07ED / BNE "he sells" */

/* ---- wares --------------------------------------------------------------- */

/* A town that grows, or a later part of the story, has other shops. What the
 * older ones had of the seed is for sale in the new one, too. By head. */
static const struct { int head; uint16 older[4]; } kOlder[] = {
    {1, {0xD04D}},                                                  /* Crysta */
    {3, {0xD077}}, {4, {0xD077}}, {5, {0xD0AE}},                    /* Lumina, Sanctuar */
    {15, {0xD125}}, {18, {0xD125, 0xD147}},                         /* Loire */
    {16, {0xD136}}, {17, {0xD136, 0xD15C}}, {50, {0xD304}}, {51, {0xD304, 0xD31D}},
    {23, {0xD19C}}, {26, {0xD19C}}, {24, {0xD1B1}}, {27, {0xD1B1, 0xD1CA}}, {28, {0xD1D7}},     /* Freedom */
    {53, {0xD377}}, {54, {0xD377, 0xD390}}, {55, {0xD377, 0xD390, 0xD3AD}},
    {56, {0xD377, 0xD390, 0xD3AD, 0xD3D2}},
    {31, {0xD19C}}, {32, {0xD206}}, {41, {0xD19C}},                 /* Litz, Nirlake */
    {58, {0xD471}}, {39, {0xD26F}}, {60, {0xD3FB}},                 /* Yunkou, Suncoast */
};

/* What a shop sells: at: in s_wares, place: of the seed, 0: an ordinary ware. */
typedef struct Goods { int at, place; } Goods;
#define MAX_GOODS 64

static int s_heads;
static uint16 s_list[MAX_HEADS];                    /* of each head, as in the ROM */
static uint16 s_number[WARES_END - WARES_FIRST];    /* of the ware that lies there, 1 on */

static int HeadMap(int head)
{
    return Word(HEADS + 9u * (unsigned)head);
}

static bool Magic(int head)
{
    return *RomPtr(HEADS + 9u * (unsigned)head + 8) == 3;
}

static void ReadLists(void)
{
    int n = 0;
    while (s_heads < MAX_HEADS && HeadMap(s_heads) < 0x8000) {
        s_list[s_heads] = (uint16)Word(HEADS + 9u * (unsigned)s_heads + 4);
        s_heads++;
    }
    for (int at = 0; at < (int)sizeof s_vanilla; at++)
        if (s_vanilla[at] != 0xFF) {
            s_number[at] = (uint16)++n;
            at += 3;
        }
}

static const uint16 *Older(int head)
{
    static const uint16 kNone[4] = {0};
    for (int i = 0; i < (int)(sizeof kOlder / sizeof kOlder[0]); i++)
        if (kOlder[i].head == head)
            return kOlder[i].older;
    return kNone;
}

static int AddList(int list, bool places, Goods *out, int n)
{
    for (int at = list - (int)(WARES_FIRST & 0xFFFF); s_wares[at] != 0xFF && n < MAX_GOODS; at += 4) {
        if (TerraSeedWareGone(s_number[at]))
            continue;
        const TerraShopPlace *p = TerraSeedShop(s_number[at]);
        if (p && !ShownAs(p->item))
            p = NULL;
        if (p || !places)
            out[n++] = (Goods){at, p ? s_number[at] : 0};
    }
    return n;
}

/* The same whatever Ark has bought, so that it holds while he is there. */
static int GoodsOf(int head, Goods *out)
{
    int n = AddList(s_list[head], false, out, 0);
    for (int i = 0; i < 4 && Older(head)[i]; i++)
        n = AddList(Older(head)[i], true, out, n);
    return n;
}

int TerraShopOnceWares(TerraShopOnce *out, int max)
{
    Goods g[MAX_GOODS];
    int n = 0;
    for (int h = 0; h < s_heads; h++) {
        if (!TerraFlag(FLAG_LOOKED + h))
            continue;
        const int count = GoodsOf(h, g), first = s_list[h] - (int)(WARES_FIRST & 0xFFFF);
        for (int i = 0; i < count && n < max; i++) {
            const uint8 *w = &s_wares[g[i].at];
            if (g[i].place || !w[3])
                continue;
            out[n++] = (TerraShopOnce){s_number[first], h << 8 | i, HeadMap(h), w[0], w[1] | w[2] << 8,
                                       Magic(h) && !TerraSeedRingsFree() ? Word(0x92EBEFu + 2u * w[0]) : 0, Magic(h),
                                       TerraInvCount(w[0]) > 0};
        }
    }
    return n;
}

/* Writes the lists of this map's shops, one behind the other. */
static void Stock(int map)
{
    s_map = map;
    if (!TerraSeedShopCount())
        return;
    memset(s_place, 0, sizeof s_place);
    int to = 0;
    for (int h = 0; h < s_heads; h++) {
        Goods g[MAX_GOODS];
        if (HeadMap(h) != map)
            continue;
        const int n = GoodsOf(h, g);
        PutWord(HEADS + 9u * (unsigned)h + 4, (int)(WARES_FIRST & 0xFFFF) + to);
        uint8 *rom = RomPtr(WARES_FIRST);
        for (int i = 0; i < n && to + 5 <= (int)sizeof s_wares; i++, to += 4) {
            const TerraShopPlace *p = g[i].place ? TerraSeedShop(g[i].place) : NULL;
            memcpy(rom + to, s_wares + g[i].at, 4);
            s_place[to] = (uint16)g[i].place;
            if (!p)
                continue;
            rom[to] = (uint8)ShownAs(p->item);
            rom[to + 1] = (uint8)p->price;
            rom[to + 2] = (uint8)(p->price >> 8);
            rom[to + 3] = 1;    /* one at a time, and it asks us below */
        }
        rom[to++] = 0xFF;
    }
}

/* The place of the seed that this ware is, 0: an ordinary one. */
static int CheckAt(uint32 addr)
{
    return TerraSeedShopCount() && addr >= WARES_FIRST && addr < WARES_END ? s_place[addr - WARES_FIRST] : 0;
}

void TerraShopInit(void)
{
    uint8 *rom = RomPtr(WARES_FIRST);
    if (!s_saved) {
        memcpy(s_vanilla, rom, sizeof s_vanilla);
        s_saved = true;
        ReadLists();
    }
    memcpy(rom, s_vanilla, sizeof s_vanilla);
    for (int h = 0; h < s_heads; h++)
        PutWord(HEADS + 9u * (unsigned)h + 4, s_list[h]);
    int done = 0;
    for (int i = 0; i < TerraSeedWareCount(); i++) {
        const TerraWare *w = TerraSeedWare(i);
        const uint32 at = w->addr - WARES_FIRST;
        if (w->addr < WARES_FIRST || w->addr + 4 > WARES_END || s_vanilla[at] == 0xFF ||
            w->item == 0 || w->item >= 0xC0) {
            fprintf(stderr, "[terra] ware at $%06X: no such place or item, left alone\n",
                    (unsigned)w->addr);
            continue;
        }
        rom[at] = (uint8)w->item;
        rom[at + 1] = (uint8)w->price;
        rom[at + 2] = (uint8)(w->price >> 8);
        rom[at + 3] = (uint8)w->limit;
        done++;
    }
    memcpy(s_wares, rom, sizeof s_wares);
    *RomPtr(MAGE_TALKS) = TerraSeedShopCount() ? 0x80 : 0xD0;       /* BRA, BNE */
    memcpy(RomPtr(SOLD_OUT), kSoldOut[0], sizeof kSoldOut[0]);
    *RomPtr(LETTERS) = TerraSeedShopCount() ? LETTERS_OURS : 8;
    if (TerraSeedShopCount())
        NameOurs();
    s_map = -1;                 /* TerraShopPoll writes the lists */
    if (TerraSeedWareCount() || TerraSeedShopCount()) {
        fprintf(stderr, "[terra] %d shop wares placed, %d places\n", done, TerraSeedShopCount());
        fflush(stderr);
    }
}

void TerraShopRestock(void)
{
    s_map = -1;
}

/* The flag of ware n. */
static int Sold(int n)
{
    _Static_assert(FLAG_SOLD + TERRA_MAX_SHOPS <= FLAG_MOVED && FLAG_MOVE_DONE < FLAG_LOOKED, "flags overlap");
    return n >= MOVED_FIRST && n < MOVED_FIRST + MOVED ? FLAG_MOVED + n - MOVED_FIRST : FLAG_SOLD + n;
}

/* A game from before the 13 had flags of their own: what is set may be a sale, a soul that Ark
 * set free in Zue, or the way to Lily ($713). Nothing tells them apart for sure, and to get a ware
 * twice is better than never: it is for sale, unless Ark has it and a seed has but one. The
 * game's own flags stay as they are. */
static void Move(void)
{
    for (int i = 0; i < MOVED; i++) {
        const int n = MOVED_FIRST + i;
        const TerraShopPlace *p = TerraSeedShop(n);
        if (!p || !TerraFlag(FLAG_SOLD + n))
            continue;
        const bool one = p->item >= FIRST_SINGLE && p->item < TERRA_ITEM_COUNT
                         && p->item != ITEM_TIME_BOMB && p->item != ITEM_STARSTONE;
        const bool sold = one && TerraInvCount(p->item) > 0;
        TerraSetFlag(Sold(n), sold);
        fprintf(stderr, "[terra] shops: ware %03X from before, %s\n", n, sold ? "sold" : "for sale");
        fflush(stderr);
    }
    TerraSetFlag(FLAG_MOVE_DONE, true);
}

void TerraShopPoll(void)
{
    const int map = g_ram[MAP_NOW] | g_ram[MAP_NOW + 1] << 8;
    if (TerraSeedShopCount() && map > 1 && map != MAP_SAVES && !TerraFlag(FLAG_MOVE_DONE)) {
        Move();
        s_map = -1;
    }
    if (map != s_map)
        Stock(map);
}

bool TerraShopSold(int n)
{
    return TerraFlag(Sold(n));
}

bool TerraShopSeen(int n)
{
    Goods g[MAX_GOODS];
    for (int h = 0; h < s_heads; h++)
        if (TerraFlag(FLAG_LOOKED + h))
            for (int i = GoodsOf(h, g) - 1; i >= 0; i--)
                if (g[i].place == n)
                    return true;
    return false;
}

bool TerraShopEmpty(int list)
{
    Goods g[MAX_GOODS];
    for (int i = AddList(list, true, g, 0) - 1; i >= 0; i--)
        if (!TerraShopSold(g[i].place) && !TerraSeedExcluded('s', g[i].place))
            return false;
    return true;
}

/* ---- the shop's script ($92:E2F7) ---------------------------------------- */

/* The actor x is the shop: $7F201A,x its list, $0016,x the cursor. */
static uint32 WareOf(uint16 x)
{
    const uint8 *list = &g_ram[0x10000u + (uint16)(x + 0x201A)];
    return HEADS + (uint16)((list[0] | list[1] << 8) + 4 * (g_ram[(uint16)(x + 0x16)] | g_ram[(uint16)(x + 0x17)] << 8));
}

/* The shop looks up its list: the checks must be in it. */
uint32 TerraShopAppears(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    (void)pc24;
    Stock(g_ram[MAP_NOW] | g_ram[MAP_NOW + 1] << 8);
    return 0;
}

/* Ark opens the shop. */
uint32 TerraShopOpens(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const uint8 *list = &g_ram[0x10000u + (uint16)(cpu->X + 0x201A)];
    const uint16 at = (uint16)(HEADS + (uint32)(list[0] | list[1] << 8));
    for (int h = 0; h < s_heads; h++) {
        if (HeadMap(h) != s_map || Word(HEADS + 9u * (unsigned)h + 4) != at)
            continue;
        TerraSetFlag(FLAG_LOOKED + h, true);
        for (int i = 0; i < 4 && Older(h)[i]; i++)      /* those are gone */
            for (int k = 0; k < s_heads; k++)
                if (s_list[k] == Older(h)[i] &&
                    strcmp(TerraPlaceAreaOf(HeadMap(k)), TerraPlaceAreaOf(s_map)) == 0)
                    TerraSetFlag(FLAG_LOOKED + k, false);
    }
    return 0;
}

/* Is the ware at X still for sale? The game asks how many Ark has. */
static uint32 ForSale(const CpuState *cpu, uint32 yes, uint32 no)
{
    const int n = CheckAt(HEADS + cpu->X);
    return !n ? 0 : TerraShopSold(n) ? no : yes;
}

uint32 TerraShopCursor(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    return ForSale(cpu, 0x92E6F1u, 0x92E6EDu);
}

uint32 TerraShopFirst(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const bool open = TerraSeedShopCount() && g_ram[BOX_CORNER] == 0x10 && g_ram[BOX_CORNER + 1] == 0x20;
    memcpy(RomPtr(SOLD_OUT), kSoldOut[open], sizeof kSoldOut[0]);
    return ForSale(cpu, 0x92E738u, 0x92E72Fu);
}

/* A = its price in Magirocks; the shop's actor lies on the stack. */
uint32 TerraShopMagirocks(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const uint16 x = (uint16)(g_ram[(uint16)(cpu->S + 1)] | g_ram[(uint16)(cpu->S + 2)] << 8);
    const TerraShopPlace *p = TerraSeedShop(CheckAt(WareOf(x)));
    if (p)
        cpu->A = (uint16)p->rocks;
    else if (TerraSeedRingsFree())
        cpu->A = 0;
    return 0;
}

/* ---- shops that take no gems --------------------------------------------- */

#define SHOP_KIND   0x0DE8u     /* 3: magic */
#define PRICE       0x09CBu     /* of what is picked, BCD, 4 bytes */
#define SCREEN      0x1D000u    /* $7F:D000, 64 bytes a row */

/* Clears digits or an icon, two rows high, at the shop's place on the screen. The
 * actor that draws them lies on the stack, that place is its $26. */
static void Wipe(const CpuState *cpu, int from, int tiles)
{
    const uint16 x = (uint16)(g_ram[(uint16)(cpu->S + 1)] | g_ram[(uint16)(cpu->S + 2)] << 8);
    const int at = (g_ram[(uint16)(x + 0x26)] | g_ram[(uint16)(x + 0x27)] << 8) + from;
    for (int row = 0; row < 2; row++) {
        const int to = at + 64 * row;
        if (to >= 0 && to + 2 * tiles <= 0x1000)
            memset(&g_ram[SCREEN + (unsigned)to], 0, 2u * (unsigned)tiles);
    }
}

/* Nothing in this map's magic shop costs gems. */
static bool NoGems(void)
{
    if (!TerraSeedShopCount() || g_ram[SHOP_KIND] != 3)
        return false;
    bool any = false;
    for (int h = 0; h < s_heads; h++) {
        if (HeadMap(h) != s_map || !Magic(h))
            continue;
        const uint32 first = HEADS + (uint16)(Word(HEADS + 9u * (unsigned)h + 4) - (HEADS & 0xFFFF));
        for (uint32 at = first; at < WARES_END && *RomPtr(at) != 0xFF; at += 4, any = true)
            if (Word(at + 1))
                return false;
    }
    return any;
}

/* Ark's gems and the bag beside them. */
uint32 TerraShopGems(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (NoGems())
        Wipe(cpu, 0x100 - 4, 7);
    return 0;
}

uint32 TerraShopPrice(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (TerraSeedShopCount() && g_ram[SHOP_KIND] == 3 && !g_ram[PRICE] && !g_ram[PRICE + 1] && !g_ram[PRICE + 2])
        Wipe(cpu, 0, 5);
    return 0;
}

uint32 TerraShopGemIcon(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    (void)pc24;
    return NoGems() ? 0x92EBECu : 0;
}

/* What does not go into the pack: ours, money. */
static bool NoItem(uint16 item)
{
    return item >= TERRA_ITEM_COUNT;
}

/* Is there room in the pack? */
uint32 TerraShopRoom(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const TerraShopPlace *p = TerraSeedShop(CheckAt(WareOf(cpu->X)));
    if (!p) {
        TerraPackMakeRoom((uint16)(cpu->A & 0xFF));
        return 0;
    }
    const uint16 item = TerraGearNext(p->item);
    if (NoItem(item))
        return 0x92E7A0u;
    TerraPackMakeRoom(item);
    cpu->A = item;              /* it may be shown as another */
    return 0;
}

/* Sold: the item in A goes into the pack. */
uint32 TerraShopSell(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const int n = CheckAt(WareOf(cpu->X));
    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "shop map=%d shown=%02X check=%03X\n", s_map, cpu->A, n);
        fflush(log);
    }
    const TerraShopPlace *p = TerraSeedShop(n);
    if (!p)
        return 0;
    TerraSetFlag(Sold(n), true);
    const uint16 item = TerraGearNext(p->item);
    if (!NoItem(item)) {
        cpu->A = item;
        return 0;
    }
    TerraGiveItem("Shop", item);
    return 0x92E4C3u;
}

void TerraShopInstall(void)
{
    static const uint32 kHook[] = {0x92E34Du, 0x92E3EEu, 0x92E4BCu, 0x92E6E7u, 0x92E729u, 0x92E776u, 0x92E78Du,
                                   0x92E795u, 0x92E85Du, 0x92E98Du, 0x92E9BDu, 0x92EB6Eu, 0x8590E9u};
    for (int i = 0; i < (int)(sizeof kHook / sizeof kHook[0]); i++)
        snes_mod_hook_arm(kHook[i], true);
}
