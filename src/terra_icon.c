/* Pictures of our own items, see terra_icon.h. */

#include "terra_icon.h"

#include "common_rtl.h"
#include "terra_seed.h"
#include "terra_select.h"

/* Own drawings, one hexadecimal digit a pixel: a color of one of the game's
 * six palettes for items; 1 is the black edge. */
static const struct { uint16 item; uint8 palette; const char *rows[16]; } kIcons[] = {
    {TERRA_ITEM_CONTINENT | 1, 1, {
        "................", "........1111....", "..1111111AA111..", "111A11AAA99AA111",
        "1A1AAAA999999AA1", "11A9A999999A9811", "11A999999A99811.", "1A99999A9998811.",
        "1A889A999981AA1.", "1111A9989981111.", "...11A81A9811...", "....1A111A9A1...",
        "....111.11A81...", ".........1111...", "................", "................",
    }},
    {TERRA_ITEM_CONTINENT | 2, 1, {
        "....1111........", "...11AA111......", "...1A99AA111....", "...1A999AAA111..",
        "...1A9A9999AA11.", "...1A999999A9A1.", "...1A9999A99811.", "...11A9A999981..",
        "....1A99999811..", "....1A9999811...", "....1A99A811....", "....1AA9811.....",
        "....1A9811......", "....1A811.......", "....1A81........", "....1111........",
    }},
    {TERRA_ITEM_CONTINENT | 3, 1, {
        "..11111111......", ".11AAAAAA1111...", "11AA99999AAA1...", "1A999999A99811..",
        "1A9999A99999A11.", "1A99A999999A9A1.", "11A888899A99981.", ".111111A9999811.",
        "......1A999811..", "......1A99A8111.", "......1AA9981A1.", "......1A99811A1.",
        "......11A981111.", ".......1A811....", ".......1111.....", "................",
    }},
    {TERRA_ITEM_CONTINENT | 4, 1, {
        ".1111.111111....", "11AA111AAAA11111", "1A9AAAA999811AA1", "1A999999A981A981",
        "1A8999A99811A811", "111A899981AA981.", "..111A999A99981.", "....1A9A9999811.",
        "....1A99999981..", "....1A9999A811..", "....11A988811...", ".....1A81111....",
        ".....11AA1A1....", "......11AA11....", ".......111A1....", ".........111....",
    }},
    {TERRA_ITEM_CONTINENT | 5, 1, {
        "................", "....11111111....", "...11AA11AA1....", "..11A99A1A81....",
        ".11A99A9A9811...", "11A9A999999A11..", "1AA999999A99A11.", "1A99999A99999A1.",
        "1A999A999999A81.", "1A9A888999A9811.", "1A88111AA99981..", "1A111.11A88811..",
        "111....111111...", "........1AA1....", "........1111....", "................",
    }},
    {TERRA_ITEM_CONTINENT | 6, 1, {
        "................", "......1111......", ".....11AA11.....", "....11A99A11....",
        "...11A9AA981111.", "..11A99A99811A1.", ".11A9A99981119A1", ".1A9A9999911A981",
        ".1A99999A9AA9981", ".1A9999A99999811", ".11A99999999981.", "..1A99A89999811.",
        "..118998199811..", "...111811881....", ".....1111111....", "................",
    }},
    {TERRA_ITEM_CONTINENT | 7, 1, {
        "................", "..111......111..", ".11AA1....11A11.", ".1A9981...1A981.",
        ".1199811..11811.", "..118811...111..", "...1111..1111...", ".........1AA111.",
        "..1111..11A99A11", ".11AA11.1A9A9981", ".1A99A1.1A999811", ".1A99811119981..",
        ".11988111A8811..", "..11881.11111...", "...1111.........", "................",
    }},
    {TERRA_ITEM_PORTAL, 4, {
        ".....111111.....", "...1199999911...", "..19AAAAAAA991..", ".19AA888888AA91.",
        ".1AA88999988A91.", "19A8899AAA988A91", "19A899AFFAA98A91", "19A89AFFFFA98A91",
        "19A89AFFFFA98A91", "19A899AFFAA98A91", "19A889AAAA988A91", ".1AA88999988A91.",
        ".19AA888888AA91.", "..199AAAAAA991..", "...1199999911...", ".....111111.....",
    }},
    {TERRA_ITEM_SHIP, 4, {
        ".......11.......", "......1F1.......", "..11..1E11......", ".1EE1.1511.11...",
        ".1FFE11511FE1...", ".1FFFE151FFFE1..", "1EFFFE151FFFFE1.", "1EFFFD151FFFFD1.",
        "1EFFFD151FFFFD1.", "1DEEED151EEEED1.", ".1DDD1151DDDD11.", "1111115511111111",
        "17777666666665B1", ".176666555555B1.", "..1B55555544B1..", "...1111111111...",
    }},
    {TERRA_ITEM_PLANE, 2, {
        ".......11.......", "......1FF1......", "......1EC1......", "......1FA1......",
        "......1FA1......", ".....11FA11.....", "....1FFFAA91....", "..11FFFFAAA911..",
        "11FFFFFFAAAAA911", "1FFFAC1FA1CA9991", "1AA9111FA1119991", ".111..1FA1..111.",
        "......1FA1......", "....11FFAA11....", "...1CDDFACCB1...", "....111111111...",
    }},
    {TERRA_ITEM_REVIVAL | 1, 1, {
        ".....111111.....", "...119999A911...", "..199AA9AAAA91..", ".199AAAAA9AAA91.",
        ".89AA9AAAAAAA91.", "189AAAAAA9AA9981", "189999AAAAA99981", "1889A999A9999881",
        ".18899998998881.", "..188888888881..", "...111DE1D111...", ".....1DED1......",
        "......1ED1......", ".....1DED1......", "....1DDEDD1.....", "....111111......",
    }},
    {TERRA_ITEM_REVIVAL | 2, 6, {
        "1..........111..", "91........1FA1..", "9A1......1AA91..", "1AA91...1AAA91..",
        "19AAA911AAAA91..", ".1AAAAAAAAA91...", ".19AAAAAAA911111", "..19AAAAAAAAF116",
        "...19AAAAAAAAA56", "....19AAAAAAA911", "..119AAAFFFA91..", "119AAAFFFFF91...",
        "1AA99119FF91....", "199911..1911....", "1111....1.......", "................",
    }},
    {TERRA_ITEM_REVIVAL | 3, 2, {
        "................", ".......1111.....", "......1EEEE1....", ".....1E11DDE1...",
        ".....1D1.1DD1...", "......1.11DD1...", ".111111DDDD1....", "1EEEEEEDDD1.111.",
        ".1DDDDDD11.1EEE1", "..111111111E1DD1", ".1EEEEEEEEE11DC1", "..1DDDDDDDDDDC1.",
        "...11111CC111...", ".....11.1CC1....", ".....1C11CC1....", "......1CCC1.....",
    }},
    {TERRA_ITEM_REVIVAL | 4, 1, {
        "...11111111.....", ".11DDDDDDDD11...", "1DDDDDDDDDDDD1..", "1DDDEEEEEEDDD11.",
        "1DDEEEEEEEEDDD1.", "1DEEEEEEEEEEDD1.", "1DE1EEEEEE1EDD1.", "1DE1FEEEEF1EDD1.",
        "1DEEEEEEEEEEDD1.", "1DDEEF11FEEDDD1.", "1DDEFF11FFEDDD1.", "1DDDFFFFFFDDD11.",
        ".1DDDF11FDDDD1..", ".11DDDFFDDDD11..", "...11DDDDD11....", "....1111111.....",
    }},
    {TERRA_ITEM_REVIVAL | 5, 1, {
        ".....111111.....", "....1BBBBB11....", "...1BBBBBBBB1...", "...1BEEEEEBB1...",
        "...1EEEEEEDB1...", "...1E1EE1EDB1...", "...1EEEEEEDD1...", "....1EDDEDD1....",
        ".....1EEDD1.....", "...1119DD8111...", "..1AA99EE99A91..", ".1AAA999999A981.",
        ".1AA9AA9999A981.", ".1EE19AA99918D1.", ".1EE11AAA981DD1.", "..1..11111..11..",
    }},
};
#define ICONS (int)(sizeof kIcons / sizeof kIcons[0])

#define PIXELS  0xE48000u       /* tiles, 16 x 16 pixels an icon, eight in a row */

/* The game has a frame for each picture that an item uses. Ours lie where the
 * records of the items $5F-$79 are, which do not exist (27 * 6 bytes). */
#define RECORDS     0xAA8000u   /* words: + $8000 a record */
#define NO_ITEM     0x5Fu
#define FRAME_SIZE  24

/* No item has these pictures. Never more than three are to be seen at a time, so the
 * one that came first makes room. */
static const uint8 kPlaces[] = {57, 71, 79, 82, 106, 113};
#define PLACES (int)sizeof kPlaces

static int Frame(int at)
{
    const uint8 *p = RomPtr(RECORDS + 2 * NO_ITEM);
    return (p[0] | p[1] << 8) + FRAME_SIZE * at;
}

static void PutFrame(int at)
{
    static const uint8 kFrame[FRAME_SIZE - 2] = {   /* 16 x 16 pixels, one sprite */
        0x08, 0x08, 0x10, 0x00, 0xF8, 0x10, 0xF8, 0x10, 0xF8, 0x10, 0xF8, 0x10, 0xF8, 0x10, 0xF8, 0x10,
        0x01, 0x01, 0x00, 0x00, 0x00, 0x00,
    };
    const int tile = kPlaces[at] / 8 * 32 + kPlaces[at] % 8 * 2;
    uint8 *p = RomPtr((RECORDS & 0xFF0000u) | (uint16)(Frame(at) + 0x8000));
    for (int i = 0; i < FRAME_SIZE - 2; i++)
        p[i] = kFrame[i];
    p[FRAME_SIZE - 2] = (uint8)tile;
    p[FRAME_SIZE - 1] = (uint8)(0x20 | tile >> 8);
}

/* The game's own Magirock, as it stands in the world and next to a price at a mage:
 * the left half, two tiles of the sprites that are there in every map; the other half is
 * its mirror image. Its colors are none of an item's. Both tables of these have room for
 * a seventh palette that no item uses: one for the box, black from color 8 to 14, and
 * one for shops and what Ark holds up, which only has these colors. */
#define SPRITES         0xEBF02Fu   /* packed */
#define CRYSTAL_TILE    41          /* the lower one is 16 further */
#define CRYSTAL_PALETTE 7
#define BOX_COLORS      (0xF2FF15u + 32 * (CRYSTAL_PALETTE - 1))
#define SHOP_COLORS     (0xF1E991u + 32 * (CRYSTAL_PALETTE - 1))

static const unsigned char *CommonSprites(void)
{
    static uint8 tiles[256 * 32];
    if (!tiles[CRYSTAL_TILE * 32 + 14])
        TerraUnpack(SPRITES, tiles, sizeof tiles);
    return tiles;
}

/* The left half is at tile, the other one is its mirror image. */
static void Mirrored(int tile, uint8 out[256])
{
    for (int y = 0; y < 16; y++) {
        const uint8 *t = CommonSprites() + (tile + (y >> 3) * 16) * 32 + 2 * (y & 7);
        for (int x = 0; x < 16; x++) {
            const int bit = x < 8 ? 7 - x : x - 7;      /* both share the column in the middle */
            out[y * 16 + x] = (uint8)(bit > 7 ? 0 : (t[0] >> bit & 1) | (t[1] >> bit & 1) << 1 |
                                                    (t[16] >> bit & 1) << 2 | (t[17] >> bit & 1) << 3);
        }
    }
}

#define GOLD_TILE  0x2F

void TerraIconGold(unsigned char out[256])
{
    Mirrored(GOLD_TILE, out);
}

static void Crystal(uint8 out[256])
{
    static const uint16 kColors[4] = {0x3902, 0x5DC6, 0x7ACD, 0x7373};     /* 12 to 15 of the sprites' third palette */
    for (int i = 0; i < 8; i++) {           /* as 10 to 13 */
        const uint8 v = (uint8)(kColors[i / 2] >> (i & 1) * 8);
        *RomPtr(BOX_COLORS + 20u + (unsigned)i) = v;
        *RomPtr(SHOP_COLORS + 20u + (unsigned)i) = v;
    }
    Mirrored(CRYSTAL_TILE, out);
    for (int i = 0; i < 256; i++)
        out[i] = (uint8)(out[i] >= 12 ? out[i] - 2 : out[i] ? 1 : 0);
}

bool TerraIconPixels(int item, unsigned char out[256], int *palette)
{
    if (item == TERRA_ITEM_MAGIROCK) {
        Crystal(out);
        *palette = CRYSTAL_PALETTE;
        return true;
    }
    for (int i = 0; i < ICONS; i++) {
        if (kIcons[i].item != item)
            continue;
        for (int at = 0; at < 256; at++) {
            const char c = kIcons[i].rows[at / 16][at % 16];
            out[at] = (unsigned char)(c == '.' ? 0 : c >= 'A' ? c - 'A' + 10 : c - '0');
        }
        *palette = kIcons[i].palette;
        return true;
    }
    return false;
}

static void Paint(const uint8 *pixels, int place)
{
    const uint32 first = PIXELS + 32u * (unsigned)(place / 8 * 32 + place % 8 * 2);
    for (int y = 0; y < 16; y++)
        for (int half = 0; half < 2; half++) {
            uint8 plane[4] = {0};
            for (int x = 0; x < 8; x++) {
                const int v = pixels[y * 16 + half * 8 + x];
                for (int b = 0; b < 4; b++)
                    plane[b] |= (uint8)((v >> b & 1) << (7 - x));
            }
            uint8 *t = RomPtr(first + 32u * (unsigned)((y >> 3) * 16 + half) + 2u * (unsigned)(y & 7));
            t[0] = plane[0];
            t[1] = plane[1];
            t[16] = plane[2];
            t[17] = plane[3];
        }
}

int TerraIcon(int item, int *palette)
{
    static int shown[sizeof kPlaces], next;
    uint8 pixels[256];
    if (!TerraIconPixels(item, pixels, palette))
        return 0;
    int at = 0;
    while (at < PLACES && shown[at] != item)
        at++;
    if (at == PLACES) {
        at = next;
        next = (next + 1) % PLACES;
        shown[at] = item;
        Paint(pixels, kPlaces[at]);
        PutFrame(at);
    }
    return Frame(at);
}
