/* Ark's colors by armor, see terra_look.h. */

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

enum { COLORS = 7 };
static const uint8 kIndex[COLORS] = {3, 4, 5, 11, 12, 13, 14};
static const uint16 kVanilla[COLORS] = {0x0C4D, 0x1095, 0x0D5D, 0x2887, 0x3CEB, 0x5572, 0x6A57};
/* Brightness of the shades in percent, as in the vanilla colors */
static const uint8 kShade[COLORS] = {46, 74, 100, 34, 54, 80, 100};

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

static bool s_on;

static void Colors(int armor, uint16 *out)
{
    const int i = armor - ARMOR;
    if (!s_on || i < 0 || i >= LOOKS || !kLook[i].trousers) {
        memcpy(out, kVanilla, sizeof kVanilla);
        return;
    }
    for (int c = 0; c < COLORS; c++) {
        const uint32 rgb = c < 3 ? kLook[i].trousers : kLook[i].shoulders;
        const unsigned r = (rgb >> 16 & 255) * kShade[c] / 800, g = (rgb >> 8 & 255) * kShade[c] / 800,
                       b = (rgb & 255) * kShade[c] / 800;
        out[c] = (uint16)(r | g << 5 | b << 10);
    }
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

void TerraLookSetEnabled(bool on)
{
    s_on = on;
}

void TerraLookPoll(void)
{
    static uint16 now[COLORS];  /* what the ROM holds */
    static int ready;           /* -1: another ROM */
    uint8 *source = RomPtr(SOURCE);
    uint16 want[COLORS];

    if (!ready) {
        ready = Is(source, kVanilla) ? 1 : -1;
        if (ready < 0) {
            fprintf(stderr, "[terra] unexpected colors at $%06X, Ark keeps his\n", (unsigned)SOURCE);
            fflush(stderr);
        }
        memcpy(now, kVanilla, sizeof now);
    }
    if (ready < 0)
        return;
    Colors(g_ram[WORN], want);
    if (memcmp(now, want, sizeof now) != 0) {
        memcpy(now, want, sizeof now);
        Put(source, want);      /* for the next time it is loaded */
    }

    /* What is loaded: Ark in any of his colors, also from a save state made
     * with another setting. Some rooms have him in a second palette. */
    for (int n = 0; n < 8; n++) {
        uint8 *palette = &g_ram[SHADOW + 0x100 + n * 0x20];
        if (Word(palette + 4) != 0x46FE || Is(palette, want))
            continue;
        const bool on = s_on;
        bool ark = Is(palette, kVanilla);
        s_on = true;
        for (int i = 0; i < LOOKS && !ark; i++) {
            uint16 other[COLORS];
            Colors(ARMOR + i, other);
            ark = Is(palette, other);
        }
        s_on = on;
        if (!ark)
            continue;
        Put(palette, want);
        for (int c = 0; c < COLORS; c++)
            g_ppu->cgram[0x80 + n * 16 + kIndex[c]] = want[c];
    }
}
