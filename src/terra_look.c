/* The colors of Ark's clothes, see terra_look.h. */

#include "terra_look.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "snes/ppu.h"
#include "types.h"

#define SOURCE     0xB3DDB2u     /* Ark's 16 colors in the ROM */
#define SHADOW     0x10600u      /* $7F:0600, all 256 colors of the screen */
#define WORN       0x064Cu
#define ARMOR      0xA0
#define LOOKS      0x20          /* $A0-$BF */
#define SKIN       0x46FE        /* color 2, nobody changes it */

enum { COLORS = 12 };
static const uint8 kIndex[COLORS] = {3, 4, 5, 11, 12, 13, 14, 6, 7, 8, 9, 10};
static const uint16 kVanilla[COLORS] = {0x0C4D, 0x1095, 0x0D5D, 0x2887, 0x3CEB, 0x5572, 0x6A57,
                                        0x00E9, 0x0970, 0x1A18, 0x129F, 0x437F};
static const uint8 kPart[COLORS] = {0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2};
/* Brightness of the shades in percent, as in the vanilla colors; what is above
 * 100 goes towards white. */
static const uint8 kShade[COLORS] = {46, 74, 100, 34, 54, 80, 100, 30, 52, 78, 100, 145};
const uint32_t kTerraArkColors[TERRA_PARTS] = {0xEE5218, 0xBD94D5, 0xFFA420};

/* RGB of trousers and shoulders, after the armor's picture in the box;
 * 0 = vanilla: the clothes from the start ($A0) and the unused numbers. */
static const struct { uint32 trousers, shoulders; } kLook[LOOKS] = {
    [0xA1 - ARMOR] = {0xB06820, 0xE0A038},   /* Leather */
    [0xA2 - ARMOR] = {0x48A828, 0xB0E078},   /* LeafSuit */
    [0xA3 - ARMOR] = {0x207838, 0xE0A030},   /* Ra Armor */
    [0xA4 - ARMOR] = {0xD82818, 0xF0A030},   /* BirdSuit */
    [0xA5 - ARMOR] = {0xA85020, 0xF8F0D8},   /* Fur Coat */
    [0xA6 - ARMOR] = {0x3870F0, 0xC8E8F8},   /* Ice Suit */
    [0xA8 - ARMOR] = {0xD88820, 0x984C18},   /* MonkRobe */
    [0xA9 - ARMOR] = {0xA048A0, 0xD8F0F8},   /* NiceSuit */
    [0xAA - ARMOR] = {0x2888D0, 0xD088C8},   /* RingMail */
    [0xAB - ARMOR] = {0x606868, 0xD8E0E0},   /* SlvrVest */
    [0xAC - ARMOR] = {0x1870B8, 0xE0E0F8},   /* VestArmr */
    [0xAE - ARMOR] = {0xB8C0C8, 0x3058E0},   /* SlvrArmr */
    [0xAF - ARMOR] = {0xF05818, 0xF8B830},   /* PoshSuit */
    [0xB0 - ARMOR] = {0xD0D8D8, 0x909898},   /* KungFuGi */
    [0xB1 - ARMOR] = {0x2080B0, 0xB848B0},   /* DrgnMail */
    [0xB2 - ARMOR] = {0x807048, 0x9838E8},   /* SoulArmr */
    [0xB3 - ARMOR] = {0x90C828, 0xF8F0B0},   /* HolySuit */
    [0xB4 - ARMOR] = {0xA81820, 0xF8C020},   /* KingArmr */
    [0xB5 - ARMOR] = {0xE81810, 0xB02018},   /* RedArmr */
    [0xB6 - ARMOR] = {0xE8D040, 0xD0C0F0},   /* Rags */
    [0xBC - ARMOR] = {0xF04010, 0xF8D838},   /* HeroArmr */
    [0xBD - ARMOR] = {0xC8C8A0, 0x707058},   /* Pro Armr */
    [0xBE - ARMOR] = {0xF09020, 0xD83018},   /* Sea Mail */
    [0xBF - ARMOR] = {0xF0F4F4, 0xB8C8C8},   /* ElleCape */
};

static int s_look;
static uint32 s_custom[TERRA_PARTS];

static unsigned Shade(unsigned v, int percent)
{
    v = percent <= 100 ? v * (unsigned)percent / 100 : v + (255 - v) * (unsigned)(percent - 100) / 100;
    return v >> 3;
}

static uint16 Shaded(uint32 rgb, int percent)
{
    return (uint16)(Shade(rgb >> 16 & 255, percent) | Shade(rgb >> 8 & 255, percent) << 5 |
                    Shade(rgb & 255, percent) << 10);
}

static void Colors(int look, int armor, uint16 *out)
{
    uint32 rgb[TERRA_PARTS];
    const int i = armor - ARMOR;
    memcpy(rgb, look == TERRA_LOOK_CUSTOM ? s_custom : kTerraArkColors, sizeof rgb);
    if (look == TERRA_LOOK_ARMOR && i >= 0 && i < LOOKS && kLook[i].trousers) {
        rgb[TERRA_PART_TROUSERS] = kLook[i].trousers;
        rgb[TERRA_PART_SHOULDERS] = kLook[i].shoulders;
    }
    for (int c = 0; c < COLORS; c++)
        out[c] = rgb[kPart[c]] == kTerraArkColors[kPart[c]] ? kVanilla[c] : Shaded(rgb[kPart[c]], kShade[c]);
}

static uint16 Word(const uint8 *p)
{
    return (uint16)(p[0] | p[1] << 8);
}

static void Put(uint8 *palette, const uint16 *colors)
{
    for (int c = 0; c < COLORS; c++) {
        palette[kIndex[c] * 2] = (uint8)colors[c];
        palette[kIndex[c] * 2 + 1] = (uint8)(colors[c] >> 8);
    }
}

static bool Is(const uint8 *palette, const uint16 *colors)
{
    for (int c = 0; c < COLORS; c++)
        if (Word(palette + kIndex[c] * 2) != colors[c])
            return false;
    return true;
}

/* Ark in any colors that we may have given him, also in a save state made with
 * another setting: every part is as in vanilla or has our shades of one color. */
static bool IsArk(const uint8 *palette)
{
    if (Word(palette + 4) != SKIN)
        return false;
    for (int part = 0; part < TERRA_PARTS; part++) {
        bool vanilla = true, ours = true;
        int full = 0;
        for (int c = 0; c < COLORS; c++)
            if (kPart[c] == part && kShade[c] == 100)
                full = Word(palette + kIndex[c] * 2);
        for (int c = 0; c < COLORS; c++) {
            if (kPart[c] != part)
                continue;
            const int have = Word(palette + kIndex[c] * 2);
            vanilla &= have == kVanilla[c];
            for (int s = 0; s < 15; s += 5) {
                /* the 3 bits that the console drops: between these two */
                const unsigned low = (unsigned)(full >> s & 31) << 3, v = (unsigned)(have >> s & 31);
                ours &= v >= Shade(low, kShade[c]) && v <= Shade(low + 7, kShade[c]);
            }
        }
        if (!vanilla && !ours)
            return false;
    }
    return true;
}

void TerraLookSet(int look, const uint32_t custom[TERRA_PARTS])
{
    s_look = look;
    for (int i = 0; i < TERRA_PARTS; i++)
        s_custom[i] = custom[i];
}

static uint16 s_rom[COLORS];    /* what the ROM holds */

static bool Ready(void)
{
    static int ready;           /* -1: another ROM */
    if (!ready) {
        ready = Is(RomPtr(SOURCE), kVanilla) ? 1 : -1;
        if (ready < 0) {
            fprintf(stderr, "[terra] unexpected colors at $%06X, Ark keeps his\n", (unsigned)SOURCE);
            fflush(stderr);
        }
        memcpy(s_rom, kVanilla, sizeof s_rom);
    }
    return ready > 0;
}

void TerraLookPoll(void)
{
    uint16 want[COLORS];

    if (!Ready())
        return;
    Colors(s_look, g_ram[WORN], want);
    if (memcmp(s_rom, want, sizeof s_rom) != 0) {
        memcpy(s_rom, want, sizeof s_rom);
        Put(RomPtr(SOURCE), want);      /* for the next time it is loaded */
    }

    /* What is loaded. Some rooms have him in a second palette. */
    for (int n = 0; n < 8; n++) {
        uint8 *palette = &g_ram[SHADOW + 0x100 + n * 0x20];
        if (Is(palette, want) || !IsArk(palette))
            continue;
        Put(palette, want);
        for (int c = 0; c < COLORS; c++)
            g_ppu->cgram[0x80 + n * 16 + kIndex[c]] = want[c];
    }
}

/* ---- his picture ---------------------------------------------------------- */

/* Where his tiles are, 8x8 pixels of 4 bits, and where they go; the first lie
 * in front. He looks to the left with the mirrored tiles of the right. */
typedef struct Tile {
    uint8 x, y;
    uint16 addr;                /* in bank $E0 */
} Tile;
#define TILES 14
static const Tile kFront[TILES] = {
    {1, 0, 0x89DE}, {9, 0, 0x89FE}, {1, 8, 0x8BDE}, {9, 8, 0x8BFE}, {1, 8, 0x885E},
    {10, 17, 0x907E}, {1, 16, 0x8A5E}, {9, 16, 0x8A7E}, {1, 24, 0x8C5E}, {9, 24, 0x8C7E},
    {10, 9, 0x8E7E}, {9, 8, 0x887E}, {0, 9, 0x8E5E}, {0, 17, 0x905E},
};
static const Tile kRight[TILES] = {
    {0, 11, 0x8EDE}, {8, 11, 0x8EFE}, {0, 19, 0x90DE}, {8, 19, 0x90FE}, {0, 0, 0x91DE},
    {8, 0, 0x91FE}, {0, 8, 0x93DE}, {8, 8, 0x93FE}, {8, 11, 0x88FE}, {0, 11, 0x88DE},
    {0, 19, 0x8ADE}, {8, 19, 0x8AFE}, {0, 27, 0x8CDE}, {8, 27, 0x8CFE},
};
static const Tile kBack[TILES] = {
    {0, 16, 0x909E}, {0, 8, 0x8E9E}, {0, 0, 0x8DDE}, {8, 0, 0x8DFE}, {0, 8, 0x8FDE},
    {8, 8, 0x8FFE}, {9, 8, 0x8EBE}, {8, 8, 0x88BE}, {0, 8, 0x889E}, {0, 16, 0x8A9E},
    {8, 16, 0x8ABE}, {0, 24, 0x8C9E}, {8, 24, 0x8CBE}, {9, 16, 0x90BE},
};
static const struct {
    const Tile *tiles;
    uint8 x, y;                 /* in the picture: all stand on its lower edge */
    bool mirrored;
} kView[TERRA_ARK_VIEWS] = {{kFront, 0, 3, false}, {kRight, 1, 0, false}, {kBack, 0, 3, false}, {kRight, 1, 0, true}};

bool TerraLookPicture(int view, uint32_t pixels[TERRA_ARK_H][TERRA_ARK_W])
{
    uint16 own[COLORS];
    uint32 color[16];

    memset(pixels, 0, sizeof(uint32_t) * TERRA_ARK_H * TERRA_ARK_W);
    if (view < 0 || view >= TERRA_ARK_VIEWS || !Ready())
        return false;
    Colors(s_look, g_ram[WORN], own);
    for (int i = 0; i < 16; i++) {
        unsigned v = Word(RomPtr(SOURCE) + i * 2);
        for (int c = 0; c < COLORS; c++)
            if (kIndex[c] == i)
                v = own[c];
        const unsigned r = v & 31, g = v >> 5 & 31, b = v >> 10 & 31;
        color[i] = 0xFF000000u | (b << 3 | b >> 2) << 16 | (g << 3 | g >> 2) << 8 | (r << 3 | r >> 2);
    }
    for (int n = TILES - 1; n >= 0; n--) {
        const Tile *t = &kView[view].tiles[n];
        const uint8 *p = RomPtr(0xE00000u | t->addr);
        for (int i = 0; i < 64; i++) {
            const int row = i / 8, bit = 7 - i % 8;
            const int c = (p[row * 2] >> bit & 1) | (p[row * 2 + 1] >> bit & 1) << 1 |
                          (p[row * 2 + 16] >> bit & 1) << 2 | (p[row * 2 + 17] >> bit & 1) << 3;
            int x = kView[view].x + t->x + i % 8;
            const int y = kView[view].y + t->y + row;
            if (kView[view].mirrored)
                x = TERRA_ARK_W - 1 - x;
            if (c && x >= 0 && x < TERRA_ARK_W && y < TERRA_ARK_H)
                pixels[y][x] = color[c];
        }
    }
    return true;
}
