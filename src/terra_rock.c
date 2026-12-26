/* Magirock crystals, see terra_rock.h. */

#include "terra_rock.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "snes/ppu.h"
#include "terra_gear.h"
#include "terra_icon.h"
#include "terra_maps.h"
#include "terra_rando.h"
#include "terra_pack.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_state.h"
#include "terra_story.h"
#include "terra_tower.h"
#include "terra_town.h"

#define MAGIROCKS  0x07EDu
#define TAKEN      0x07E0u   /* bits, flags $900 + n; past what TerraFlag knows */

/* Number of the crystal whose script runs (X = its object). */
static int RockNumber(const CpuState *cpu)
{
    return cpu->ram[(uint16)(cpu->X + 0x26)];
}

/* Some stand for a chest of an old town (terra_town.h). */
static bool RockSeed(int n, uint16 *item)
{
    const int chest = TerraTownRockChest(n);
    return chest ? TerraSeedChest((uint16)chest, item) : TerraSeedRock(n, item);
}

static bool RockItem(const CpuState *cpu, uint16 *item)
{
    return RockSeed(RockNumber(cpu), item);
}

void TerraRockAdd(int n)
{
    int v = (g_ram[MAGIROCKS] & 15) + (g_ram[MAGIROCKS] >> 4) * 10 +
            (g_ram[MAGIROCKS + 1] & 15) * 100 + n;
    if (v > 999)
        v = 999;
    g_ram[MAGIROCKS] = (uint8)(v % 10 | (v / 10 % 10) << 4);
    g_ram[MAGIROCKS + 1] = (uint8)(v / 100);
}

bool TerraRockTaken(int n)
{
    return (g_ram[TAKEN + (unsigned)(n >> 3)] >> (n & 7)) & 1;
}

void TerraRockTake(int n)
{
    g_ram[TAKEN + (unsigned)(n >> 3)] |= (uint8)(1 << (n & 7));
}

void TerraRockReturn(int n)
{
    g_ram[TAKEN + (unsigned)(n >> 3)] &= (uint8)~(1 << (n & 7));
}

/* ---- the picture --------------------------------------------------------- */

/* A list of animations as the crystal's ($A4:C000), but only its number $11 is
 * there: one frame of 16 x 16 pixels. Lies where the ROM has nothing. */
#define LIST        0x97F300u
#define LIST_SIZE   32

/* The first is the game's own place for the picture of an item that Ark holds
 * up, and of a rock he lifts (GreCliff style). The second is for a room with
 * two crystals; there it still has what the game loads first for every map,
 * and what a room needs lies on top of that. */
static const uint8 kTile[2] = {0x6A, 0xE0};
#define VRAM_AT(slot)  (0x4000u + kTile[slot] * 16u)
#define NOTHING     0x50u       /* a tile that is empty in every map */

#define GOLD        0x100       /* picture: gems */

#define PICTURES    0xAA8000u   /* words: + $8000 a record, its 2nd word the frame */
#define PIXELS      0xE48000u
#define PALETTES    0xF3DFB2u
#define COLORS      0xF2FF15u

#define CONTROL     0x097Cu     /* bit 15: Ark opens a chest or holds something up */
#define WAITS       0x048Au     /* bit 8: a text */

static int Word(uint32 addr)
{
    const uint8 *p = RomPtr(addr);
    return p[0] | p[1] << 8;
}

static void Frame(int slot, int palette, bool shown)
{
    static const uint8 kList[] = {
        0x24, 0x00,  0x0F, 0x03, 0x2A, 0x00, 0xFF, 0xFF,
        0x08, 0x08, 0x10, 0x00, 0xF8, 0x10, 0xF8, 0x10, 0xF8, 0x10, 0xF8, 0x10, 0xF8, 0x10, 0xF8, 0x10,
        0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20,
    };
    uint8 *p = RomPtr(LIST + LIST_SIZE * (unsigned)slot);
    memcpy(p, kList, sizeof kList);
    p[sizeof kList - 2] = shown ? kTile[slot] : NOTHING;
    p[sizeof kList - 1] = (uint8)(0x20 | palette << 1);
    p[25] = shown;              /* 16 x 16, else 8 x 8 */
}

static int Distance(int a, int b)
{
    const int r = (a & 31) - (b & 31), g = (a >> 5 & 31) - (b >> 5 & 31), l = (a >> 10 & 31) - (b >> 10 & 31);
    return 3 * r * r + 4 * g * g + 2 * l * l;
}

/* Those palettes of the sprites that are the same in every map. What is not
 * in use has this color. */
static const uint8 kPalette[] = {1, 2, 7};
#define UNUSED_COLOR  0x7C1F

static void Tiles(const uint8 pixel[256], uint16 tiles[4][16])
{
    memset(tiles, 0, 4 * sizeof *tiles);
    for (int i = 0; i < 256; i++) {
        const int x = i & 15, y = i >> 4, bit = 7 - (x & 7), v = pixel[i];
        uint16 *t = &tiles[(y >> 3) * 2 + (x >> 3)][y & 7];
        t[0] |= (uint16)((v & 1) << bit | (v >> 1 & 1) << (bit + 8));
        t[8] |= (uint16)((v >> 2 & 1) << bit | (v >> 3 & 1) << (bit + 8));
    }
}

/* The picture of this item in the colors that come closest; -> the palette. */
static int Draw(int item, uint16 tiles[4][16])
{
    if (item == GOLD) {
        uint8 gold[256];
        TerraIconGold(gold);
        Tiles(gold, tiles);
        return 2;
    }
    const uint32 bank = PICTURES & 0xFF0000u;
    const uint32 record = bank | (uint16)(Word(PICTURES + 2u * (unsigned)item) + 0x8000);
    const uint32 frame = bank | (uint16)(Word(record + 2) + 0x8000);
    const int tile = Word(frame + 22) & 0x1FF;
    const int own = *RomPtr(PALETTES + (unsigned)item);
    const uint32 colors = COLORS + 32u * (unsigned)(own >= 1 && own <= 6 ? own - 1 : 0);
    uint8 pixel[256], best[3][16];
    int count[16] = {0}, sum[3] = {0}, use = 0;

    for (int i = 0; i < 256; i++) {
        const int x = i & 15, y = i >> 4, bit = 7 - (x & 7);
        const uint8 *t = RomPtr(PIXELS + 32u * (unsigned)(tile + (y >> 3) * 16 + (x >> 3)) + 2u * (y & 7));
        pixel[i] = (uint8)((t[0] >> bit & 1) | (t[1] >> bit & 1) << 1 | (t[16] >> bit & 1) << 2 | (t[17] >> bit & 1) << 3);
        count[pixel[i]]++;
    }
    for (int p = 0; p < 3; p++) {
        const uint16 *has = &g_ppu->cgram[0x80 + 16 * kPalette[p]];
        for (int c = 1; c < 16; c++) {
            const int want = c < 2 ? 0 : Word(colors + 2u * (unsigned)c);   /* the first is black in the box */
            int least = 1 << 30;
            for (int k = 1; k < 16; k++) {
                const int d = has[k] == UNUSED_COLOR ? 1 << 29 : Distance(want, has[k]);
                if (d < least) {
                    least = d;
                    best[p][c] = (uint8)k;
                }
            }
            sum[p] += count[c] * least;
        }
        if (sum[p] < sum[use])
            use = p;
    }
    for (int i = 0; i < 256; i++)
        pixel[i] = pixel[i] ? best[use][pixel[i]] : 0;
    Tiles(pixel, tiles);
    return kPalette[use];
}

/* What crystal n looks like, 0: as always. */
static int Picture(int n)
{
    uint16 item;
    if (!RockSeed(n, &item) || item == TERRA_ITEM_MAGIROCK)
        return 0;
    item = TerraGearNext(item);
    if (!TERRA_ITEM_IS_OURS(item) && (item & TERRA_ITEM_GEMS))
        return GOLD;
    return TerraShopPicture(item);
}

/* The crystals of this map with a picture, -1: none. */
static int Slot(int map, int slot)
{
    const int own = map > 1 ? TerraRandoRockIn(map) : -1, town = TerraTownRockIn(map);
    const bool both = own >= 0 && town >= 0 && own != town;
    return slot ? (both ? town : -1) : both || town < 0 ? own : town;
}

uint32 TerraRockAppears(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const int n = RockNumber(cpu);
    if (!Picture(n))
        return 0;
    const int slot = Slot(cpu->ram[0x47E] | cpu->ram[0x47F] << 8, 1) == n;
    const uint32 base = LIST + LIST_SIZE * (unsigned)slot - 2 * 0x11;
    Frame(slot, kPalette[0], false);        /* TerraRockPoll shows it */
    cpu->ram[(uint16)(cpu->X + 0x10)] = (uint8)base;
    cpu->ram[(uint16)(cpu->X + 0x11)] = (uint8)(base >> 8);
    cpu->ram[(uint16)(cpu->X + 0x12)] = (uint8)(base >> 16);
    cpu->ram[(uint16)(cpu->X + 0x13)] = 0;
    return 0;
}

static const uint16 kAt[4] = {0x000, 0x010, 0x100, 0x110};

static bool Same(int slot, uint16 tiles[4][16])
{
    for (int i = 0; i < 4; i++)
        if (memcmp(&g_ppu->vram[VRAM_AT(slot) + kAt[i]], tiles[i], sizeof tiles[i]) != 0)
            return false;
    return true;
}

/* No sprite on the screen has these tiles. What they look like tells nothing:
 * the screen for Ark's name and the rooms before leave their pictures there. */
static bool Unused(int slot)
{
    for (int i = 0; i < 128; i++) {
        const uint16 at = g_ppu->oam[2 * i], what = g_ppu->oam[2 * i + 1];
        const int y = at >> 8, right = (kTile[slot] - what) & 15, down = (kTile[slot] >> 4) - (what >> 4 & 15);
        if (y >= 224 && y < 240)
            continue;                           /* put away */
        if (!(what & 0x100) && (right <= 1 || right == 15) && down >= -1 && down <= 1)
            return false;
    }
    return true;
}

static void PollSlot(int slot, int map, bool entered)
{
    static struct {
        uint16 ours[4][16], colors[3][16];
        int drawn, palette, free_for;
    } s[2];
    uint16 (*const ours)[16] = s[slot].ours, (*const colors)[16] = s[slot].colors;
    if (entered)
        s[slot].free_for = 1000;    /* what is there is of the map before */
    const int n = Slot(map, slot);
    if (n < 0)
        return;
    const int item = TerraRockTaken(n) ? s[slot].drawn : Picture(n);
    const uint16 *fixed = &g_ppu->cgram[0x80 + 16 * 2];
    if (!item || fixed[1] != 0x7BDE || fixed[7] != 0x2B3E)      /* the colors fade */
        return;
    uint16 tiles[4][16], have[3][16];
    for (int p = 0; p < 3; p++)
        memcpy(have[p], &g_ppu->cgram[0x80 + 16 * kPalette[p]], sizeof have[p]);
    const bool untouched = s[slot].drawn && Same(slot, ours);
    if (item != s[slot].drawn || memcmp(have, colors, sizeof have) != 0) {
        memcpy(colors, have, sizeof have);
        s[slot].palette = Draw(item, tiles);
        memcpy(ours, tiles, sizeof tiles);
        s[slot].drawn = item;
    }
    /* A chest or a present shows its own picture in the same place. */
    const bool busy = (g_ram[CONTROL + 1] & 0x80) || (g_ram[WAITS + 1] & 1);
    s[slot].free_for = busy ? 0 : s[slot].free_for + (s[slot].free_for < 1000);
    bool shown = Same(slot, ours);
    /* Not while a sprite of the game has the tiles: a lifted rock would carry
     * the picture. The crystal is gone until he has thrown it. */
    if (!shown && (untouched || (s[slot].free_for > 20 && Unused(slot)))) {
        for (int i = 0; i < 4; i++)
            memcpy(&g_ppu->vram[VRAM_AT(slot) + kAt[i]], ours[i], sizeof ours[i]);
        shown = true;
    }
    Frame(slot, s[slot].palette, shown);
}

void TerraRockPoll(void)
{
    static int map = -1;
    const int now = TerraMapsCurrent();
    const bool entered = now != map;
    map = now;
    for (int slot = 0; slot < 2; slot++)
        PollSlot(slot, map, entered);
}

/* ---- touched, taken ------------------------------------------------------ */

uint32 TerraRockTouch(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    uint16 item;
    char name[40];
    if (!RockItem(cpu, &item) || item == TERRA_ITEM_MAGIROCK) {
        TerraStoryRockText(NULL, NULL);
        return 0;
    }
    item = TerraGearNext(item);
    if (TERRA_ITEM_IS_OURS(item))
        snprintf(name, sizeof name, "%s", TerraOurItemTextName(item));
    else if (item & TERRA_ITEM_GEMS)
        snprintf(name, sizeof name, "%X Gems", item & 0x7FFFu);
    else
        snprintf(name, sizeof name, "%s", TerraItemName(item));
    /* Room for it now and not when it is his, so that the text can name the potion. */
    if (!TERRA_ITEM_IS_OURS(item) && !(item & TERRA_ITEM_GEMS))
        TerraPackMakeRoom(item);
    const char *aside = TerraPackAside();
    if (TerraStoryRockText(name, aside) && aside)
        TerraPackTold();
    return 0;
}

uint32 TerraRockGive(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    uint16 item;
    const int n = RockNumber(cpu);
    const bool ours = RockItem(cpu, &item);
    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "rock map=%d n=%02X %s%04X\n", cpu->ram[0x47E] | cpu->ram[0x47F] << 8, n,
                ours ? "item=" : "vanilla ", ours ? item : TERRA_ITEM_MAGIROCK);
        fflush(log);
    }
    if (!ours || item == TERRA_ITEM_MAGIROCK)
        return 0;   /* the game's own STA $07ED counts one more */
    TerraGiveItemSilent("Crystal", item);
    cpu->A = (uint16)(cpu->ram[MAGIROCKS] | cpu->ram[MAGIROCKS + 1] << 8);
    return 0;
}

void TerraRockInstall(void)
{
    snes_mod_hook_arm(0x84DD67u, true);
    snes_mod_hook_arm(0x84DD8Au, true);
    snes_mod_hook_arm(0x84DE53u, true);
}
