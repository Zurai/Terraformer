/* Text boxes that only hold the player up, see terra_skip.h. */

#include "terra_skip.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_story.h"
#include "types.h"

#define FLAG_YOMI     0x19C
#define ITEM_LEAVES   0x7C
#define FLAG_GOODBYE  0x1B7     /* Storkolm: Meilin has said goodbye */

/* A text box and, but for the last one, the wait for it. */
typedef struct Box {
    uint32 at;
    uint8 len;
    uint8 vanilla[7];
} Box;

static const Box kLevel[] = {
    {0x85F433u, 7, {0x02, 0x1C, 0x92, 0x46, 0x80, 0x02, 0x1F}},
    {0x85F452u, 7, {0x02, 0x1C, 0x92, 0x5F, 0x80, 0x02, 0x1F}},
    {0x85F468u, 7, {0x02, 0x1C, 0x92, 0x73, 0x80, 0x02, 0x1F}},
    {0x85F47Eu, 7, {0x02, 0x1C, 0x92, 0x84, 0x80, 0x02, 0x1F}},
    {0x85F494u, 7, {0x02, 0x1C, 0x92, 0x9B, 0x80, 0x02, 0x1F}},
    {0x85F49Fu, 5, {0x02, 0x1C, 0x92, 0xAF, 0x80}},
};

/* Elle at the altar has six pages, whenever Ark talks to her. */
#define ELLE 0x97D5B4u
static const uint8 kElleVanilla[] = {0xC4, 0x01, 0xDA, 0xC8, 0x03, 0xD2};
static const uint8 kElleOurs[] = {
    0xC4, 0x01, 0xDA, 0xC8, 0x03,
    0x23, 0x48, 0x55, 0x47, 0x20, 0x54, 0x48, 0x49, 0x53, 0x6D,   /* Chug this! */
    0xD3,
};

/* All or nothing: BRA over the box. */
static void Skip(const Box *box, int count, bool skip, const char *name)
{
    for (int i = 0; i < count; i++) {
        const uint8 *have = RomPtr(box[i].at);
        if (memcmp(have, box[i].vanilla, box[i].len) != 0 && !(have[0] == 0x80 && have[1] == box[i].len - 2)) {
            fprintf(stderr, "[terra] %s: unexpected bytes at $%06X, left alone\n", name, (unsigned)box[i].at);
            fflush(stderr);
            return;
        }
    }
    for (int i = 0; i < count; i++) {
        uint8 *at = RomPtr(box[i].at);
        memcpy(at, box[i].vanilla, box[i].len);
        if (!skip)
            continue;
        memset(at, 0xEA, box[i].len);
        at[0] = 0x80;
        at[1] = (uint8)(box[i].len - 2);
    }
}

void TerraSkipSetLevelText(bool skip)
{
    Skip(kLevel, (int)(sizeof kLevel / sizeof kLevel[0]), skip, "level up");
}

/* Yomi in the Ra Tree's flower room: "So you can't swim?", five boxes, each
 * time Ark comes in with the Giant Leaves. The game clears $19C, which says
 * it was seen, whenever Ark leaves the area, and the room asks before
 * TerraSkipPoll sets it again: so the room no longer asks. */
#define YOMI 0x97C5A5u
static const uint8 kYomiVanilla[5] = {0x02, 0x57, ITEM_LEAVES, 0xAB, 0xC5};    /* COP 57: has the leaves */
static const uint8 kYomiOurs[5] = {0xEA, 0xEA, 0xEA, 0xEA, 0xEA};

/* Scenes cut short in a seed: the bytes are switched with it, like Yomi's. */
typedef struct Cut {
    uint32 at;
    uint8 len;
    uint8 vanilla[28], ours[28];
} Cut;
static const Cut kCut[] = {
    /* Dragoon Castle, the trap in the dungeon: once Ark is caught ($29F) Fyda
     * lets the chain down at once ("Grab this chain", $0BD; BRL to $D4:BBF3).
     * Meilin's scolding, the talk in the cell and the throne room are left out,
     * TerraSkipPoll sets their flags. */
    {0x94B5CD, 7, {0x02, 0x29, 0x50, 0xFF, 0x02, 0xA7, 0x6B}, {0x82, 0x23, 0x06, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* ... Meilin, who would scold Ark on his way to the chain, and the voice
     * in the cell once she has: they go. */
    {0x94B648, 4, {0x02, 0x2A, 0x50, 0xFF}, {0x02, 0xA7, 0x6B, 0xEA}},
    {0x94B902, 4, {0x02, 0xC1, 0x3C, 0x00}, {0x02, 0xA7, 0x6B, 0xEA}},
    /* Astarica, the altar: no wait for the music once Elle has spoken, none
     * after the goblet but half a second, and no new music for it. */
    {0x97D265, 2, {0x02, 0x33}, {0xEA, 0xEA}},
    {0x97D2FF, 5, {0x02, 0x30, 0x01, 0x02, 0x33}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {0x97D310, 4, {0x02, 0xC1, 0x90, 0x01}, {0x02, 0xC1, 0x1E, 0x00}},
    /* ... the temple of the dream: Ark gets up sooner and says nothing
     * ("Whew... Strange dream..."). */
    {0x97DAFD, 1, {0x78}, {0x10}},
    {0x97DB09, 1, {0x3C}, {0x10}},
    {0x97DB14, 6, {0x02, 0x1B, 0x23, 0xDB, 0x02, 0x1F}, {0x80, 0x04, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* Great Lakes, Hitoderon is beaten: shorter waits, no "Defeated
     * Hitoderon!", the item (its box stays) and then Will's house, where the
     * game would take Ark after Will's rescue. Will is saved ($12B, $2C5) and
     * has told him of his airplane ($0B3) with the flags the boxes leave. */
    {0x8FA6C5, 2, {0x02, 0x33}, {0xEA, 0xEA}},
    {0x8FA6CC, 4, {0x02, 0xC1, 0x78, 0x00}, {0x02, 0xC1, 0x10, 0x00}},
    {0x8FA6D6, 6, {0x02, 0x1B, 0x26, 0xA7, 0x02, 0x1F}, {0x02, 0x07, 0xC5, 0x82, 0xEA, 0xEA}},
    {0x8FA6EE, 4, {0x02, 0xC1, 0xA4, 0x01}, {0x02, 0xC1, 0x10, 0x00}},
    {0x8FA6F7, 4, {0x02, 0xC1, 0x3C, 0x00}, {0x02, 0xC1, 0x08, 0x00}},
    {0x8FA6FB, 6, {0x02, 0x1B, 0x79, 0xA7, 0x02, 0x1F}, {0x02, 0x07, 0x2B, 0x81, 0xEA, 0xEA}},
    {0x8FA70D, 4, {0x02, 0xC1, 0x3C, 0x00}, {0x02, 0x07, 0xB3, 0x80}},
    {0x8FA719, 10, {0x02, 0x14, 0x4B, 0x02, 0x01, 0x02, 0xA0, 0x01, 0x90, 0x01},
     {0x02, 0x14, 0xB9, 0x03, 0x01, 0x20, 0xA0, 0x01, 0xA0, 0x05}},
    /* The spirit of the Ra Tree: as the gifts in kGift, and no wait for the music. */
    {0x96832A, 6, {0x02, 0xC1, 0xA4, 0x01, 0x02, 0x33}, {0x02, 0xC1, 0x5A, 0x00, 0xEA, 0xEA}},
    /* The sailor with the Tin Sheet: he took it, then it needed another visit. On
     * to what he says then (JMP $E2F7). */
    {0x8BE2EB, 5, {0x02, 0x07, 0x01, 0x80, 0x6B}, {0x4C, 0xF7, 0xE2, 0xEA, 0xEA}},
    /* The ship in Litz: the door to its hold, where the storage chest is, was locked
     * there and open in Freedom only. Nothing stands in the way any more. */
    {0x8BE870, 3, {0x02, 0x3B, 0x02}, {0x02, 0xA7, 0x6B}},
    /* The way from the overworld to the chickens (map 118) ends on a post of their
     * pen, and one step up Ark is locked in: two tiles to the right. */
    {0x81EF70, 1, {0x80}, {0xA0}},
    /* Norfest, the entrance: nobody stands there who warns Ark of the forest, with
     * the Protect Bell or without. He opens nothing. */
    {0x89DFC2, 6, {0x02, 0x47, 0x61, 0x10, 0x99, 0x82}, {0x02, 0xA7, 0x6B, 0xEA, 0xEA, 0xEA}},
    /* Freedom, the children's house: no guest, no names, the boy goes at once. */
    {0x8B9C1F, 2, {0x02, 0xC1}, {0x80, 0x55}},
    /* Freedom, Eddy: his machine waits for a push as soon as Ark comes in, and he says so. */
    {0x8B9EA0, 11, {0x02, 0x2A, 0x50, 0xFF, 0x02, 0x07, 0x14, 0x80, 0x02, 0xC1, 0x28}, {0x02, 0x07, 0x14, 0x80, 0x02, 0x21, 0x13, 0x9F, 0x4C, 0xC9, 0x9E}},
    {0x8B9EDA, 4, {0x02, 0xC1, 0xB4, 0x00}, {0x02, 0xC1, 0x10, 0x00}},
    /* ... in the grown town: at once what he wants, no countdown, no wait for the music. */
    {0x8BA20F, 3, {0x02, 0x1B, 0xAF}, {0x4C, 0x5F, 0xA2}},
    /* Nirlake, the man with the nine letters: no question. */
    {0x8CE08E, 6, {0x02, 0x1B, 0xE9, 0xE0, 0x02, 0x1F}, {0x4C, 0xA7, 0xE0, 0xEA, 0xEA, 0xEA}},
    {0x8BA1A6, 6, {0x02, 0x1B, 0x79, 0xA4, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {0x8BA1DE, 2, {0x02, 0x33}, {0xEA, 0xEA}},
    /* ... and the bed is free at once, not only after the talk with Meilin and her mother ($053). */
    {0x89BF0C, 4, {0x02, 0x48, 0x53, 0x00}, {0xEA, 0xEA, 0xEA, 0xEA}},
    /* Louran, the night in the inn: Ark is awake at once, no walking corpses, no Yomi. */
    {0x938496, 7, {0x02, 0x48, 0x32, 0x81, 0x02, 0x07, 0x32}, {0x02, 0x07, 0x32, 0x81, 0x02, 0xA7, 0x6B}},
    /* Eklemata, the cave under the avalanche: Ark gets up, and the goat has said it all
     * ($297: the avalanche lies outside; $16C, $29C, $16D: its later scenes). */
    {0x90E651, 24, {0x02, 0xDF, 0xA2, 0xE7, 0x90, 0x02, 0xC1, 0x78, 0x00, 0x02, 0x1B, 0xAA, 0xE7, 0x02, 0x1F, 0x02, 0xDF, 0xA0, 0xF8, 0x90, 0x02, 0xC1, 0x0F, 0x00},
     {0x02, 0x07, 0x97, 0x82, 0x02, 0x07, 0x6C, 0x81, 0x02, 0x07, 0x9C, 0x82, 0x02, 0x07, 0x6D, 0x81, 0x02, 0xCB, 0x01, 0xC1, 0x87, 0x84, 0x80, 0x20}},
    {0x90E689, 3, {0x07, 0x97, 0x82}, {0x02, 0xA7, 0x6B}},
    /* Suncoast, the rancher: no question, no speech, just what he gives. */
    {0x8CF8F7, 12, {0x02, 0x1B, 0xE0, 0xFB, 0x02, 0x1F, 0x02, 0x1A, 0x02, 0x18, 0xF9, 0x6B},
     {0x4C, 0x25, 0xF9, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {0x8CF92B, 6, {0x02, 0x1B, 0x57, 0xF9, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* The window that his speech had opened. */
    {0x8CF93C, 1, {0xE6}, {0xE4}},
    {0x8CF9E4, 3, {0xD5, 0xD4, 0xC0}, {0xC4, 0x01, 0xDA}},
    /* ... the mayor: one box (MAYOR), and he has the Airfield Plans. */
    {0x8CF0F6, 5, {0x02, 0x1A, 0x02, 0x0A, 0xF1}, {0x4C, 0x1D, 0xF1, 0xEA, 0xEA}},
    /* The pause after a boss, which seven scenes call: two seconds, till Ark is done
     * with what he does, one second, and up to ten more for a button. The explosion
     * keeps a second, and Ark still finishes his move. */
    {0x97BC0C, 4, {0x02, 0xC1, 0x78, 0x00}, {0x02, 0xC1, 0x3C, 0x00}},
    {0x97BC1B, 8, {0x02, 0xC1, 0x3C, 0x00, 0x02, 0x02, 0x58, 0x02},
     {0x02, 0xC1, 0x08, 0x00, 0x02, 0x02, 0x02, 0x00}},
    /* Tower 4: the last one is beaten ($97:BC0C waits three seconds and up to ten
     * more for a button). The closing words come at once. */
    {0x9997C2, 9, {0x02, 0x00, 0x0C, 0xBC, 0x97, 0x02, 0xC1, 0x78, 0x00},
     {0x02, 0xC1, 0x08, 0x00, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
};

/* A gift that Ark holds up: seven seconds in that pose (the word behind the item of
 * COP 60), and COP C1 waits eight for the jingle. A second and a half is enough to
 * read what it is. */
static const uint32 kPose[] = {
    0x88C9C8, 0x89D423, 0x89EDFD, 0x8AC9FB, 0x8AD4B3, 0x8ADFE7, 0x8AE90B, 0x8AF3D4, 0x8B8063, 0x8BD04D, 0x8BE27B,
    0x8C806F, 0x8CA307, 0x8CCAFB, 0x8CE030, 0x8CF8B0, 0x90A844, 0x90DFC1, 0x91F884, 0x91F894, 0x91FC24, 0x91FC34,
    0x939F8F, 0x93A223, 0x93AB78, 0x93D8B6, 0x94AF83, 0x968324, 0x96C7B7, 0x978045, 0x978B7B, 0x97C2DD, 0x9894A3,
};
static const uint32 kGift[] = {
    0x89D429, 0x8AC8FE, 0x8AD4B9, 0x8ADE1B, 0x8AE883, 0x8AF3DA, 0x8B8069, 0x8BD053, 0x8BE281, 0x8C8075,
    0x8CA30D, 0x8CCB01, 0x8CE036, 0x8CF8B6, 0x90A84A, 0x90DFC7, 0x91F88A, 0x91F89A, 0x91FC2A, 0x91FC3A,
    0x939F95, 0x93A229, 0x93AB7E, 0x93D8DA, 0x94AF2D, 0x96C737, 0x97804B, 0x978B81, 0x97C2E3, 0x9894A9,
};
static const uint8 kLong[4] = {0x02, 0xC1, 0xE0, 0x01}, kQuick[4] = {0x02, 0xC1, 0x5A, 0x00};

static void Gifts(bool on)
{
    for (unsigned i = 0; i < sizeof kPose / sizeof kPose[0]; i++) {
        uint8 *at = RomPtr(kPose[i]);
        const bool ours = at[3] == 0x50 && at[4] == 0x00, theirs = at[3] == 0xA4 && at[4] == 0x01;
        if (at[0] == 0x02 && at[1] == 0x60 && (ours || theirs)) {
            at[3] = on ? 0x50 : 0xA4;
            at[4] = on ? 0x00 : 0x01;
        } else {
            fprintf(stderr, "[terra] gifts: unexpected bytes at $%06X, left alone\n", (unsigned)kPose[i]);
        }
    }
    for (unsigned i = 0; i < sizeof kGift / sizeof kGift[0]; i++) {
        uint8 *at = RomPtr(kGift[i]);
        if (!memcmp(at, kLong, 4) || !memcmp(at, kQuick, 4))
            memcpy(at, on ? kQuick : kLong, 4);
        else
            fprintf(stderr, "[terra] gifts: unexpected bytes at $%06X, left alone\n", (unsigned)kGift[i]);
    }
}

/* No fanfare for them either: the music of the map goes on, as with a chest. COP 60
 * ends within COP 30 and so plays the song behind its item, always $34; it steps
 * over that now. The pose ($84:BEA2) then has the song of the map again, which would
 * begin anew: only if another one was playing (a boss, a scene), by $044E. */
#define MAP_MUSIC 0x97FF80u     /* unused bytes at the end of the bank */
static const Cut kFanfare[] = {
    {0x809A58, 6, {0xA3, 0x01, 0xAA, 0x4C, 0xD6, 0x90}, {0xFA, 0xE6, 0x36, 0x4C, 0x6F, 0x9A}},
    {0x84BF07, 6, {0x9C, 0xC7, 0x09, 0x02, 0x32, 0xFF}, {0x22, 0x80, 0xFF, 0x97, 0xEA, 0xEA}},
    /* The three jewels in Sylvain Castle, which are no COP 60. */
    {0x91A66C, 9, {0x02, 0x30, 0x34, 0x02, 0x33, 0x02, 0xC1, 0xA4, 0x01},
     {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0x02, 0xC1, 0x5A, 0x00}},
    {0x91A682, 5, {0x02, 0x32, 0xFF, 0x02, 0x33}, {0x22, 0x80, 0xFF, 0x97, 0xEA}},
};
static const uint8 kMapMusic[] = {
    0x9C, 0xC7, 0x09,               /* STZ $09C7 */
    0xDA, 0xAD, 0xB2, 0x04,         /* PHX : LDA $04B2, the song of the map less 1 */
    0x1A, 0x0A, 0x0A, 0xAA,         /* INC : ASL : ASL : TAX */
    0xBF, 0xEA, 0xF9, 0x99,         /* LDA $99F9EA,X */
    0xCD, 0x4E, 0x04, 0xD0, 0x09,   /* CMP $044E : BNE play */
    0xBF, 0xEB, 0xF9, 0x99,         /* LDA $99F9EB,X */
    0xCD, 0x4F, 0x04, 0xF0, 0x05,   /* CMP $044F : BEQ done */
    0xFA, 0x02, 0x32, 0xFF, 0x6B,   /* play: PLX : COP 32 FF : RTL */
    0xFA, 0x6B,                     /* done: PLX : RTL */
};

static void Fanfare(bool on)
{
    enum { N = sizeof kFanfare / sizeof kFanfare[0] };
    for (int i = 0; i < N; i++) {
        const Cut *c = &kFanfare[i];
        const uint8 *at = RomPtr(c->at);
        if (memcmp(at, c->vanilla, c->len) != 0 && memcmp(at, c->ours, c->len) != 0) {
            fprintf(stderr, "[terra] fanfare: unexpected bytes at $%06X, left alone\n", (unsigned)c->at);
            return;
        }
    }
    memcpy(RomPtr(MAP_MUSIC), kMapMusic, sizeof kMapMusic);
    for (int i = 0; i < N; i++)
        memcpy(RomPtr(kFanfare[i].at), on ? kFanfare[i].ours : kFanfare[i].vanilla, kFanfare[i].len);
}

/* What the mayor of Suncoast says as he gets the plans, in place of a longer text. */
#define MAYOR 0x8CF2B4u
static void Mayor(bool on)
{
    static uint8 was[128];
    static bool in;
    uint8 text[sizeof was];
    if (in)
        memcpy(RomPtr(MAYOR), was, sizeof was);
    in = false;
    const int len = TerraStoryEncode("{C4 01 DA}Airfield Plans?/Thank you!|The stone up there/is yours once the/town has grown.",
                                     text, (int)sizeof text);
    if (!on || len < 1 || len > (int)sizeof text)
        return;
    memcpy(was, RomPtr(MAYOR), sizeof was);
    memcpy(RomPtr(MAYOR), text, (size_t)len);
    in = true;
}

static void Cuts(bool on)
{
    for (unsigned i = 0; i < sizeof kCut / sizeof kCut[0]; i++) {
        const Cut *c = &kCut[i];
        uint8 *at = RomPtr(c->at);
        if (memcmp(at, c->vanilla, c->len) != 0 && memcmp(at, c->ours, c->len) != 0) {
            fprintf(stderr, "[terra] scenes: unexpected bytes at $%06X, left alone\n", (unsigned)c->at);
            return;
        }
    }
    for (unsigned i = 0; i < sizeof kCut / sizeof kCut[0]; i++)
        memcpy(RomPtr(kCut[i].at), on ? kCut[i].ours : kCut[i].vanilla, kCut[i].len);
    Mayor(on);
}

void TerraSkipInit(void)
{
    Cuts(TerraSeedActive());
    Gifts(TerraSeedActive());
    Fanfare(TerraSeedActive());
    if (!memcmp(RomPtr(YOMI), kYomiVanilla, sizeof kYomiVanilla) ||
        !memcmp(RomPtr(YOMI), kYomiOurs, sizeof kYomiOurs))
        memcpy(RomPtr(YOMI), TerraSeedActive() ? kYomiOurs : kYomiVanilla, sizeof kYomiOurs);
    static uint8 vanilla[sizeof kElleOurs];
    if (!vanilla[0]) {
        if (memcmp(RomPtr(ELLE), kElleVanilla, sizeof kElleVanilla) != 0)
            return;         /* another ROM */
        memcpy(vanilla, RomPtr(ELLE), sizeof vanilla);
    }
    memcpy(RomPtr(ELLE), TerraSeedActive() ? kElleOurs : vanilla, sizeof vanilla);
}

/* Litz, the ship once the town has grown: it sails as soon as Ark is on the
 * gangplank, but down in its storage is a chest. Until that is empty he can go
 * aboard: the box of tiles that the man at the harbour waits for (COP 0C 7F, x y x y)
 * is one where Ark never is. */
#define CHEST_SHIP 0x012
static const struct { uint32 at; uint8 vanilla[4]; } kPlank[] = {
    {0x89D7E8, {0x10, 0x09, 0x12, 0x0B}}, {0x89D805, {0x11, 0x08, 0x13, 0x0A}},
};

/* Grecliff: the ledge of room 330 is that of room 331 in the background, with its chest, but
 * the game opens it only in its own room. */
#define MAP_LEDGE   330
#define CHEST_LEDGE 0x0A3
static void Ledge(void)
{
    if (TerraMapsCurrent() != MAP_LEDGE || !TerraFlag(0x500 + CHEST_LEDGE))
        return;
    const uint32 at = (uint32)(g_ram[0x832] | g_ram[0x833] << 8) + 2u * (37u * ((g_ram[0x826] | g_ram[0x827] << 8) / 16u) + 10u);
    if (at < 0x10000 && g_ram[at] == 0xF0 && !(g_ram[at + 1] & 1))
        g_ram[at] = 0xF1;
}

static void Plank(void)
{
    static const uint8 kNowhere[4] = {0xFE, 0xFE, 0xFF, 0xFF};
    uint16 item;
    const bool wait = TerraSeedActive() && TerraSeedChest(CHEST_SHIP, &item) && !TerraSeedExcluded('c', CHEST_SHIP) &&
                      !TerraFlag(0x500 + CHEST_SHIP);
    for (int i = 0; i < 2; i++) {
        uint8 *at = RomPtr(kPlank[i].at);
        if (!memcmp(at, kPlank[i].vanilla, 4) || !memcmp(at, kNowhere, 4))
            memcpy(at, wait ? kNowhere : kPlank[i].vanilla, 4);
    }
}

void TerraSkipPoll(void)
{
    Plank();
    if (TerraSeedActive())
        Ledge();
    if (TerraSeedActive() && TerraInvCount(ITEM_LEAVES) > 0 && !TerraFlag(FLAG_YOMI))
        TerraSetFlag(FLAG_YOMI, true);
    /* Storkolm: with the Portrait Meilin says goodbye at the end of the village,
     * and until then its entrance is walled off ($91:8820). In a seed Ark may
     * have it before he ever gets there. */
    if (TerraSeedActive() && !TerraFlag(FLAG_GOODBYE))
        TerraSetFlag(FLAG_GOODBYE, true);
    /* Dragoon Castle: the chain is down, what came before it counts as seen.
     * Meilin's scolding ($0C3), the throne room ($0BC), her words upstairs
     * ($0C2); $002 lets the one in the cell stop. */
    if (TerraSeedActive() && TerraFlag(0x0BD) && !TerraFlag(0x0C3)) {
        static const uint16 kSeen[] = {0x0C3, 0x0BC, 0x0C2, 0x002};
        for (unsigned i = 0; i < sizeof kSeen / sizeof kSeen[0]; i++)
            TerraSetFlag(kSeen[i], true);
        fprintf(stderr, "[terra] Dragoon Castle: the chain is down\n");
    }
}
