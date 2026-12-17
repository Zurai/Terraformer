/* Shop wares and the shops as places of the seed, see terra_shop.h. */

#include "terra_shop.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "terra_gear.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"

#define HEADS       0x99CE26u
#define WARES_FIRST 0x99D04Du   /* right behind the shop heads */
#define WARES_END   0x99D4E7u   /* one past the last list's $FF */

/* The save has room for these flags, the game uses none above $5FF and clears
 * them for a new game. */
#define FLAG_SOLD   0x600       /* + n */
#define FLAG_SEEN   0x640

#define MAP_NOW     0x047Eu

static uint8 s_vanilla[WARES_END - WARES_FIRST];
static uint8 s_wares[WARES_END - WARES_FIRST];  /* with those of the seed */
static bool s_saved;
static int s_map = -1;          /* whose checks are in the lists */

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
#define ICONS       0xAA8000u   /* words: + $8000 a record, its 2nd word the picture */
#define PALETTES    0xF3DFB2u
#define FIRST_ID    0x1B

/* like: the item whose picture it has; name: if its own is too long here. */
static const struct { uint16 item; uint8 like; const char *name; } kOurs[] = {
    {TERRA_ITEM_CONTINENT | 1, 0x37}, {TERRA_ITEM_CONTINENT | 2, 0x37, "S. America"},
    {TERRA_ITEM_CONTINENT | 3, 0x37},
    {TERRA_ITEM_CONTINENT | 4, 0x37, "N. America"},
    {TERRA_ITEM_CONTINENT | 5, 0x37},                                                       /* Sapphire */
    {TERRA_ITEM_PORTAL, 0x38}, {TERRA_ITEM_BOX, 0x7A}, {TERRA_ITEM_SHIP, 0x38},             /* Black Opal */
    {TERRA_ITEM_PLANE, 0x38}, {TERRA_ITEM_BOMBS, 0x48},
    {TERRA_ITEM_REVIVAL | 1, 0x3A}, {TERRA_ITEM_REVIVAL | 2, 0x3A}, {TERRA_ITEM_REVIVAL | 3, 0x3A},
    {TERRA_ITEM_REVIVAL | 4, 0x3A}, {TERRA_ITEM_REVIVAL | 5, 0x3A},                         /* Topaz */
    {TERRA_ITEM_MAGIROCK, 0x55},
};
#define OURS (int)(sizeof kOurs / sizeof kOurs[0])

/* A shop has room for eleven letters, spaces not counted; more of them
 * overwrite the first. */
static const struct { uint8 item; const char *name; } kShort[] = {
    {0x32, "Crys. Thread"}, {0x33, "Snow Leaf"}, {0x4A, "Engag. Ring"}, {0x59, "Sleepl. Seal"},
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

/* These and sums of money get an id as they come; no map has more than two
 * checks. */
#define SPARES      2
#define SPARE_ROOM  15
#define MONEY_LIKE  0x39        /* Ruby */
static uint16 s_spare[SPARES];
static int s_spares_at;         /* where their names go, in bank $D2 */

static void Name(int id, const char *name, int like, int at)
{
    PutWord(NAMES + 2u * (unsigned)id, at);
    PutWord(NAMES_TEXT + 2u * (unsigned)id, at + 2);
    uint8 *p = RomPtr(0xD20000u | (unsigned)at);
    *p++ = 0xC9;                /* as every name begins */
    *p++ = strlen(name) > 7 ? 3 : 6;        /* how far right it begins, * 4 pixels */
    for (const char *c = name; *c; c++)
        *p++ = (uint8)(*c == ' ' ? 0x20 : *c == '.' ? 0x7F : *c >= '0' && *c <= '9' ? *c - '0' + 0x63 : *c - 0x20);
    *p = 0xD4;
    const uint32 bank = ICONS & 0xFF0000u;
    const uint32 to = bank | (uint16)(Word(ICONS + 2u * (unsigned)id) + 0x8000);
    const uint32 from = bank | (uint16)(Word(ICONS + 2u * (unsigned)like) + 0x8000);
    PutWord(to + 2, Word(from + 2));
    *RomPtr(PALETTES + (unsigned)id) = *RomPtr(PALETTES + (unsigned)like);
}

/* The id that stands for item in a shop; -1: none can. */
static int ShownAs(uint16 item)
{
    item = TerraGearNext(item);
    char name[SPARE_ROOM - 2] = "";
    int like = item;
    for (int i = 0; i < OURS; i++)
        if (kOurs[i].item == item)
            return FIRST_ID + i;
    for (int i = 0; i < (int)(sizeof kShort / sizeof kShort[0]); i++)
        if (kShort[i].item == item)
            snprintf(name, sizeof name, "%s", kShort[i].name);
    if (item & TERRA_ITEM_GEMS) {
        snprintf(name, sizeof name, "%X Gems", item & 0x7FFFu);
        like = MONEY_LIKE;
    }
    if (!name[0])
        return item > 0 && item < TERRA_ITEM_COUNT ? item : -1;
    for (int i = 0; i < SPARES; i++) {
        if (s_spare[i] && s_spare[i] != item)
            continue;
        s_spare[i] = item;
        Name(FIRST_ID + OURS + i, name, like, s_spares_at + i * SPARE_ROOM);
        return FIRST_ID + OURS + i;
    }
    return -1;
}

/* A = where the picked ware's name begins; a long one starts further left near
 * the right edge of the picture. */
uint32 TerraShopNameAt(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (!TerraSeedStallCount())
        return 0;
    const int id = g_ram[0x0DD0];
    int length = 0;
    if (id >= FIRST_ID && id < FIRST_ID + OURS + SPARES) {
        const uint8 *p = RomPtr(0xD20000u | (unsigned)Word(NAMES_TEXT + 2u * (unsigned)id));
        while (length < SPARE_ROOM && p[length] != 0xD4)
            length++;
    } else {
        length = (int)strlen(TerraItemName(id));
    }
    const int last = 244 - 12 * length;
    if (cpu->A > last && last > 0)
        cpu->A = (uint16)last;
    return 0;
}

static void NameOurs(void)
{
    static bool done;
    if (done)
        return;     /* nothing else looks at these ids */
    done = true;
    int at = Word(NAMES + 2 * FIRST_ID);
    s_spares_at = at + NAMES_ROOM - SPARES * SPARE_ROOM;
    for (int i = 0; i < OURS; i++) {
        const char *name = kOurs[i].name ? kOurs[i].name : TerraOurItemName(kOurs[i].item);
        if (at + (int)strlen(name) + 3 > s_spares_at)
            break;              /* never: they are all in kOurs */
        Name(FIRST_ID + i, name, kOurs[i].like, at);
        at += (int)strlen(name) + 3;
    }
}

/* The mage in Crysta only talks while Ark has no Magirock; that of the seed
 * costs none. */
#define MAGE_TALKS  0x88D74Cu   /* LDA $07ED / BNE "he sells" */

/* ---- wares --------------------------------------------------------------- */

static int HeadMap(int head)
{
    return Word(HEADS + 9u * (unsigned)head);
}

/* Puts the checks of this map's shops into their lists. */
static void Stock(int map)
{
    s_map = map;
    if (!TerraSeedStallCount())
        return;
    memset(s_spare, 0, sizeof s_spare);
    memcpy(RomPtr(WARES_FIRST), s_wares, sizeof s_wares);
    for (int i = 0; i < TerraSeedStallCount(); i++) {
        const TerraStall *s = TerraSeedStall(i);
        uint16 item;
        int price;
        if (HeadMap(s->head) != map || !TerraSeedShop(s->shop, &item, &price) || ShownAs(item) < 0)
            continue;
        uint8 *p = RomPtr(s->addr);
        p[0] = (uint8)ShownAs(item);
        p[1] = (uint8)price;
        p[2] = (uint8)(price >> 8);
        p[3] = 1;               /* one at a time, and it asks us below */
    }
}

/* The shop whose check lies at this address, 0: an ordinary ware. */
static int CheckAt(uint32 addr)
{
    for (int i = 0; i < TerraSeedStallCount(); i++)
        if (TerraSeedStall(i)->addr == addr && HeadMap(TerraSeedStall(i)->head) == s_map)
            return TerraSeedStall(i)->shop;
    return 0;
}

void TerraShopInit(void)
{
    uint8 *rom = RomPtr(WARES_FIRST);
    if (!s_saved) {
        memcpy(s_vanilla, rom, sizeof s_vanilla);
        s_saved = true;
    }
    memcpy(rom, s_vanilla, sizeof s_vanilla);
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
    *RomPtr(MAGE_TALKS) = TerraSeedStallCount() ? 0x80 : 0xD0;      /* BRA, BNE */
    *RomPtr(LETTERS) = TerraSeedStallCount() ? LETTERS_OURS : 8;
    if (TerraSeedStallCount())
        NameOurs();
    s_map = -1;                 /* TerraShopPoll puts the checks in */
    if (TerraSeedWareCount() || TerraSeedStallCount()) {
        fprintf(stderr, "[terra] %d shop wares placed, %d with a check\n", done, TerraSeedStallCount());
        fflush(stderr);
    }
}

void TerraShopRestock(void)
{
    s_map = -1;
}

void TerraShopPoll(void)
{
    const int map = g_ram[MAP_NOW] | g_ram[MAP_NOW + 1] << 8;
    if (map != s_map)
        Stock(map);
}

bool TerraShopSold(int n)
{
    return TerraFlag(FLAG_SOLD + n);
}

bool TerraShopSeen(int n)
{
    return TerraFlag(FLAG_SEEN + n);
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
    uint32 at = HEADS + (uint32)(list[0] | list[1] << 8);
    for (; *RomPtr(at) != 0xFF; at += 4)
        if (CheckAt(at))
            TerraSetFlag(FLAG_SEEN + CheckAt(at), true);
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
    return ForSale(cpu, 0x92E738u, 0x92E72Fu);
}

/* A = its price in Magirocks; the shop's actor lies on the stack. */
uint32 TerraShopMagirocks(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const uint16 x = (uint16)(g_ram[(uint16)(cpu->S + 1)] | g_ram[(uint16)(cpu->S + 2)] << 8);
    if (CheckAt(WareOf(x)))
        cpu->A = 0;
    return 0;
}

/* What does not go into the pack: ours, money. */
static bool NoItem(uint16 item)
{
    return item >= TERRA_ITEM_COUNT;
}

/* Is there room in the pack? */
uint32 TerraShopRoom(CpuState *cpu, uint32 pc24)
{
    uint16 item;
    int price;
    (void)pc24;
    const int n = CheckAt(WareOf(cpu->X));
    if (!n || !TerraSeedShop(n, &item, &price))
        return 0;
    item = TerraGearNext(item);
    if (NoItem(item))
        return 0x92E7A0u;
    cpu->A = item;              /* it may be shown as another */
    return 0;
}

/* Sold: the item in A goes into the pack. */
uint32 TerraShopSell(CpuState *cpu, uint32 pc24)
{
    uint16 item;
    int price;
    (void)pc24;
    const int n = CheckAt(WareOf(cpu->X));
    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "shop map=%d shown=%02X check=%02X\n", s_map, cpu->A, n);
        fflush(log);
    }
    if (!n || !TerraSeedShop(n, &item, &price))
        return 0;
    TerraSetFlag(FLAG_SOLD + n, true);
    item = TerraGearNext(item);
    if (!NoItem(item)) {
        cpu->A = item;
        return 0;
    }
    TerraGiveItem("Shop", item);
    return 0x92E4C3u;
}

void TerraShopInstall(void)
{
    static const uint32 kHook[] = {0x92E34Du, 0x92E3EEu, 0x92E4BCu, 0x92E6E7u, 0x92E729u, 0x92E78Du,
                                   0x92E795u, 0x92E85Du, 0x8590E9u};
    for (int i = 0; i < (int)(sizeof kHook / sizeof kHook[0]); i++)
        snes_mod_hook_arm(kHook[i], true);
}
