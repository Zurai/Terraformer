/* Starstones, Dryvale and the airship as the goal, see terra_star.h. */

#include "terra_star.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "snes_osd.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_story.h"

#define MAP_CRYSTA        10
#define MAP_DRYVALE       517
#define MAP_SWITCH        623     /* the last of four switches in the Labtower */

#define ITEM_STARSTONE    0x4C
#define STARS             5

/* The game's. */
#define FLAG_BOX_SHUT     0x0FF   /* no menu: a fight or a scene */
#define FLAG_HELD_UP      0x179   /* + 0-4: the places in Dryvale */
#define FLAG_BERUGA       0x196   /* the airship is over, the finale begins */
/* Ours, see terra_revive.c for the others. */
#define FLAG_ALWAYS       0x3DE
#define FLAG_STARS        0x3E3   /* enough of them were held up */
#define FLAG_GOBLET       0x3E5   /* the goblet in Astarica gave its item */

#define FLAG_WORD(f, on) (uint8)(f), (uint8)((f) >> 8 | ((on) ? 0x80 : 0))

/* ---- scripts ------------------------------------------------------------ */

#define GOBLET_SITE       0xD7CB16u   /* as the seed names it: our COP 60 */
#define PENGUIN_SITE      0xC9EDFDu
#define GIRL_SITE         0xD3AB78u
#define MAN_SITE          0xD78B7Bu
#define DESERT_SITE       0xD78045u

typedef struct Patch {
    uint32 addr;
    int len;
    uint8 check[4];     /* what the game has there */
    uint8 ours[80];
} Patch;

static const Patch kPatch[] = {
    /* The skeleton in the desert and the man on Airsrock are there from the
     * start, not only late in the story. */
    {0x978005, 4, {0x02, 0x48, 0xB9, 0x00}, {0x02, 0x48, FLAG_WORD(FLAG_ALWAYS, 0)}},
    {0x978B47, 4, {0x02, 0x48, 0xB9, 0x00}, {0x02, 0x48, FLAG_WORD(FLAG_ALWAYS, 0)}},
    /* Airsrock: no question, straight to the gift. */
    {0x978BC1, 6, {0x02, 0x1B, 0xF4, 0x8B}, {0x02, 0xC0, 0x5C, 0x8B, 0x97, 0x6B}},
    {0x978B75, 4, {0x02, 0x1B, 0x0E, 0x8F}, {0x02, 0x1B, 0x60, 0x8D}},    /* our text */
    /* Desert: one text, and Yomi stays out of it. */
    {0x97801C, 6, {0x02, 0x1B, 0x8D, 0x80}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {0x978026, 8, {0x02, 0x07, 0x02, 0x80}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {0x97803F, 4, {0x02, 0x1B, 0x8B, 0x82}, {0x02, 0x1B, 0xA0, 0x81}},
    /* Neotokio: no call from the transceiver after the gift. */
    {0x93AB99, 2, {0x02, 0xC1, 0x3C, 0x00}, {0x80, 0x15}},
    /* Penginea: the penguin wants no flower, and takes none. */
    {0x89EDD5, 5, {0x02, 0x58, 0x5A, 0xE1}, {0x80, 0x0A, 0xEA, 0xEA, 0xEA}},
    {0x89EDFA, 3, {0x02, 0x55, 0x5A, 0x02}, {0xEA, 0xEA, 0xEA}},
    /* Astarica: the goblet gives an item, once, instead of a dream of the past.
     * The same steps as the man on Airsrock takes ($97:8B5C). */
    {0x97CAF7, 76, {0x02, 0x08, 0x2A, 0x81},
     {0x02, 0x08, FLAG_WORD(FLAG_GOBLET, 1), 0xCE, 0xCB,    /* "nothing in the goblet" */
      0x02, 0x21, 0x00, 0x00,  0x02, 0x2A, 0x50, 0xFF,      /* nobody to talk to, Ark waits */
      0xA9, 0x00, 0x01, 0x0C, 0x8A, 0x04,
      0x02, 0x56, ITEM_STARSTONE, 0x3B, 0xCB,               /* room? else $CB3B */
      0x02, 0x1B, 0xD5, 0xCB,  0x02, 0x1F,
      0x02, 0x60, ITEM_STARSTONE, 0xA4, 0x01, 0x34,         /* GOBLET_SITE */
      0x02, 0xC1, 0xE0, 0x01,  0x02, 0x07, FLAG_WORD(FLAG_GOBLET, 1),
      0x02, 0x1B, 0x09, 0x90,  0x02, 0x1F,                  /* closes the window */
      0xA9, 0x00, 0x01, 0x1C, 0x8A, 0x04,                   /* $CB2A */
      0x02, 0x21, 0xF7, 0xCA,  0x02, 0x29, 0x50, 0xFF,
      0x4C, 0xE7, 0xCA,
      0x02, 0x1B, 0x00, 0x00,  0x02, 0x1F,  0x80, 0xE7}},   /* $CB3B: the pack is full */
    /* ... and the way behind it is open without that dream. */
    {0x97DB67, 4, {0x02, 0x08, 0x7F, 0x01}, {0x02, 0x08, FLAG_WORD(FLAG_ALWAYS, 0)}},
    /* Dryvale: by our flag, so that Storkolm stays as it is. After the voice
     * no shadow and no long fade; the light carries Ark outside. */
    {0x9784C0, 4, {0x02, 0x48, 0x86, 0x81}, {0x02, 0x48, FLAG_WORD(FLAG_STARS, 1)}},
    {0x978530, 13, {0x02, 0xA1, 0x25, 0x86},
     {0x02, 0xDF, 0x3F, 0x86, 0x97, 0x02, 0x80, 0x00, 0x02, 0x8E, 0x02, 0xA7, 0x6B}},
    {0x978651, 18, {0x02, 0xC1, 0x58, 0x02},
     {0x02, 0xC1, 0x3C, 0x00, 0x02, 0x07, FLAG_WORD(FLAG_STARS, 1),
      0x02, 0x14, 0x02, 0x00, 0x00, 0x56, 0xE0, 0x08, 0xC0, 0x0E}},
    /* Beruga is gone: to Crysta, as from the Underworld. */
    {0x93CAF4, 10, {0x02, 0x14, 0x8C, 0x02},
     {0x02, 0x14, MAP_CRYSTA, 0x00, 0x00, 0x66, 0xF0, 0x01, 0xC0, 0x03}},
    /* The Elder: a save continues in Crysta, not at the portal above, which the
     * seed may not have opened. */
    {0x9799DE, 16, {0x02, 0x19, 0x28, 0x01},
     {0x02, 0x19, MAP_CRYSTA, 0x00, 0x05, 0xF0, 0x01, 0xC0, 0x03,
      0x03, 0x00, 0x00, 0x10, 0x02, 0x10, 0x02}},
};
#define PATCHES (int)(sizeof kPatch / sizeof kPatch[0])
#define GOBLET_FULL       0x97CB3Du   /* the address of that text */

/* Texts as terra_story.h has them. Those with a site name the item of the seed and
 * end with $D4: the window stays until the jingle is over. */
typedef struct Text {
    uint32 addr, site;
    int room;
    const char *text;
} Text;

static const Text kText[] = {
    {0x97CBD5, GOBLET_SITE, 95,
     "{C4 01 DA}A light gleams in/the goblet.|{ark} obtained/{C6 04}%s{C6 00}!"},
    {0x89EE23, PENGUIN_SITE, 113,
     "{C4 01 DA}The penguin gives/{ark} a present.|{ark} obtained/{C6 04}%s{C6 00}!"},
    {0x93AC0B, GIRL_SITE, 250,
     "{C4 01 C1 C6 04}Girl{6F C6 00}/The lion got quiet/when he saw you.|"
     "Take this. It will/give you courage.|{ark} obtained/{C6 04}%s{C6 00}!"},
    /* Two texts each, with the question for room in between. The second one lies
     * in what the first leaves free. */
    {0x978CE7, 0, 120,
     "{C4 01 C1 C6 04}Man{6F C6 00}/A voice told me to/give this to a boy/with a rod."},
    {0x978D60, MAN_SITE, 80, "{C4 01 C1}{ark} obtained/{C6 04}%s{C6 00}!"},
    {0x97811B, 0, 130, "{C4 01 C1}Something gleams/in the sand..."},
    {0x9781A0, DESERT_SITE, 80, "{C4 01 C1}{ark} obtained/{C6 04}%s{C6 00}!"},
    {0x97CC34, 0, 34, "{C4 01 DA}But the pack is/full!"},
    {0x9786FE, 0, 223,
     "{C4 01 C1}A voice echoed in/{ark}'s head.|{C8 04}The stars know you/now, hero.|"
     "The last switch in/the Labtower will/obey you now.|The airship waits."},
    {0x93BC32, 0, 131,
     "{C4 01 C1}This is the switch/for the shutters.|The airship waits/behind them. There/is no way back."},
    {0x93CB0A, 0, 250,
     "{C4 01 C1 C6 04}Beruga{6F C6 00}/You have done/remarkably well.|But I am a/scientist. My shoes/can fly."},
    {0x93CC54, 0, 250,
     "{C4 01 C1}And your rocket/belts are dead.|Farewell forever!"},
};
#define TEXTS (int)(sizeof kText / sizeof kText[0])
#define TEXT_ROOM 256

static int s_stars;         /* 0: nothing is patched */
static uint8 s_code[PATCHES][80], s_words[TEXTS][TEXT_ROOM];

static bool PatchesFit(void)
{
    for (int i = 0; i < PATCHES; i++)
        if (memcmp(RomPtr(kPatch[i].addr), kPatch[i].check, sizeof kPatch[i].check) != 0)
            return false;
    return true;
}

static void PatchIn(void)
{
    for (int i = 0; i < PATCHES; i++) {
        uint8 *p = RomPtr(kPatch[i].addr);
        memcpy(s_code[i], p, kPatch[i].len);
        memcpy(p, kPatch[i].ours, kPatch[i].len);
    }
    for (int i = 0; i < TEXTS; i++) {
        const Text *t = &kText[i];
        uint8 *p = RomPtr(t->addr), code[TEXT_ROOM];
        uint16 item = ITEM_STARSTONE;
        char line[TEXT_ROOM];
        memcpy(s_words[i], p, t->room);
        if (t->site)
            TerraSeedGift(t->site, &item);
        snprintf(line, sizeof line, t->text, TerraItemName(item));
        const int len = TerraStoryEncode(line, code, t->room);
        if (len < 1 || len > t->room) {
            fprintf(stderr, "[terra] stars: no room for a text at $%06X\n", (unsigned)t->addr);
            continue;
        }
        if (t->site)
            code[len - 1] = 0xD4;
        memcpy(p, code, len);
    }
    uint16 item;
    if (TerraSeedGift(GOBLET_SITE, &item))
        RomPtr(0x97CAF7u)[22] = (uint8)item;    /* room for what it really gives */
    RomPtr(GOBLET_FULL)[0] = 0x34;
    RomPtr(GOBLET_FULL)[1] = 0xCC;
}

static void PatchOut(void)
{
    for (int i = 0; i < TEXTS; i++)
        memcpy(RomPtr(kText[i].addr), s_words[i], kText[i].room);
    for (int i = 0; i < PATCHES; i++)
        memcpy(RomPtr(kPatch[i].addr), s_code[i], kPatch[i].len);
}

void TerraStarInit(void)
{
    if (s_stars)
        PatchOut();
    s_stars = TerraSeedStars();
    if (s_stars && !PatchesFit()) {
        fprintf(stderr, "[terra] stars: unexpected bytes, left alone\n");
        s_stars = 0;
    }
    if (s_stars) {
        PatchIn();
        fprintf(stderr, "[terra] goal: %d Starstones for the airship\n", s_stars);
    }
    fflush(stderr);
}

/* ---- poll --------------------------------------------------------------- */

static int HeldUp(void)
{
    int n = 0;
    for (int i = 0; i < STARS; i++)
        n += TerraFlag(FLAG_HELD_UP + i);
    return n;
}

void TerraStarPoll(void)
{
    static int last_map = -1, last_n;
    const int map = TerraMapsCurrent(), prev = last_map;
    last_map = map;
    if (!s_stars || map <= 1)
        return;
    const bool open = TerraFlag(FLAG_STARS);
    char msg[80];
    if (map == MAP_DRYVALE && !open) {
        const int n = HeldUp();
        if (prev != map || (n != last_n && n < s_stars)) {
            snprintf(msg, sizeof msg, "Equip a Starstone, hold it up (X) at a skull: %d of %d", n, s_stars);
            snes_osd_push(msg, 5000);
        }
        last_n = n;
        if (n >= s_stars && n < STARS)
            for (int i = 0; i < STARS; i++)
                TerraSetFlag(FLAG_HELD_UP + i, true);
    }
    if (map == MAP_SWITCH && prev != map && !open) {
        snprintf(msg, sizeof msg, "The switch needs %d Starstones, held up in Dryvale", s_stars);
        snes_osd_push(msg, 5000);
    }
    if (map == MAP_CRYSTA && prev != map && TerraFlag(FLAG_BERUGA)) {
        TerraSetFlag(FLAG_BOX_SHUT, false);
        TerraStoryPlaceCrysta();    /* else a save would go on in the airship */
        snes_osd_push("The finale begins: go to the Elder's house", 6000);
    }
}
