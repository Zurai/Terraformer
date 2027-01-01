/* Skips, the chests in the sealed room and changed dialogs, see terra_story.h. */

#include "terra_story.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_tower.h"
#include "terra_cliff.h"
#include "terra_gear.h"
#include "terra_gift.h"
#include "types.h"

#define MAP_SEALED_ROOM  33

#define FLAG_WOKE_UP     0x020   /* end of the wake-up scene, $88:9BBB */
#define FLAG_SEAL        0x022   /* seal on the box broken */
#define FLAG_FROZEN      0x023   /* end of Yomi's scene, village frozen */
#define FLAG_MET_ELDER   0x021   /* at the door, after the village froze */
#define FLAG_CHESTS      0x025
#define FLAG_ASKED       0x027
#define FLAG_HELPING     0x02E   /* Ark agreed to help the guys */
#define FLAG_GATE        0x03C   /* Ark looked at the village gate, $88:8511 */
#define FLAG_TOWER_SEEN  0x100   /* "so this is a tower", $90:9102 */
#define FLAG_FACE_1      0x115   /* talked to the face on tower 1's gate */
#define FLAG_BLUE_DOOR   0x292   /* blue door broken */
#define FLAG_ELDER_SENT  0x296   /* elder sent Ark out of the village */
#define FLAG_HAVE_GIVEN  0x5F7   /* ours: the items of the "have" lines */

/* ---- dialogs ----------------------------------------------------------- */

#define TEXT_END         0xD3
#define TEXT_MAX         1024

typedef struct TextPatch {
    uint32 addr;
    int len;
    uint8 saved[TEXT_MAX];
} TextPatch;

static TextPatch s_text[TERRA_MAX_TEXTS];
static int s_text_count;

/* Bytes up to and including the end mark, 0 if there is none. */
static int TextLength(const uint8 *p)
{
    for (int i = 0; i < TEXT_MAX;) {
        switch (p[i]) {
        case TEXT_END:
            return i + 1;
        case 0xE5: case 0xE6:   /* dictionary word */
        case 0xD2: case 0xC4: case 0xC5: case 0xC6:
            i += 2;
            break;
        case 0xCC:              /* colour or inserted text; its bytes are no end mark */
            i += 1;
            break;
        default:
            i++;
        }
    }
    return 0;
}

/* -> encoded length including the end mark, -1 on a bad character. */
static int TextEncode(const char *s, uint8 *out, int max)
{
    static const struct { char c; uint8 code; } kPunct[] = {
        {' ', 0x20}, {'!', 0x6D}, {',', 0x6E}, {'?', 0x60}, {'\'', 0x76},
        {'-', 0x7C}, {'.', 0x7F}, {'/', 0xCF}, {'|', 0xD5},
    };
    int n = 0;
    while (*s) {
        if (n >= max - 1)
            return max + 1;   /* too long */
        if (strncmp(s, "{ark}", 5) == 0) {
            if (n >= max - 2)
                return max + 1;
            out[n++] = 0xD2;
            out[n++] = 0x00;
            s += 5;
            continue;
        }
        if (*s == '{') {
            s++;
            while (*s && *s != '}') {
                char *end;
                long v = strtol(s, &end, 16);
                if (end == s || v < 0 || v > 0xFF)
                    return -1;
                if (n >= max - 1)
                    return max + 1;
                out[n++] = (uint8)v;
                s = end;
                while (*s == ' ')
                    s++;
            }
            if (*s != '}')
                return -1;
            s++;
            continue;
        }
        if (isalpha((unsigned char)*s)) {
            out[n++] = (uint8)(*s - 32);
        } else if (isdigit((unsigned char)*s)) {
            out[n++] = (uint8)(0x63 + (*s - '0'));
        } else {
            unsigned i;
            for (i = 0; i < sizeof kPunct / sizeof kPunct[0]; i++)
                if (kPunct[i].c == *s)
                    break;
            if (i == sizeof kPunct / sizeof kPunct[0])
                return -1;
            out[n++] = kPunct[i].code;
        }
        s++;
    }
    out[n++] = TEXT_END;
    return n;
}

int TerraStoryEncode(const char *text, uint8 *out, int max)
{
    return TextEncode(text, out, max);
}

/* Gifts say what Ark obtained in a fixed text: "<Ark> obtained/<item>!" and
 * the string end $D4. With another item from the seed the name changes; a
 * long one takes the room of "obtained". */
#define GIFT_TEXT_MAX 40

static const struct { uint32 site, text; } kGiftText[] = {
    {0xC98429, 0x8987A6},
    {0xCFA6E8, 0x8FA761}, {0xD0A844, 0x90A899}, {0xD0DFC1, 0x90E096},
    {0xD68324, 0x9684D5}, {0xD7C2DD, 0x97C38D}, {0xD894A3, 0x989811},
    {0xD39F8F, 0x93A115},
    /* Those whose quests make the towns grow; terra_town.c. */
    {0xCAE90B, 0x8AEBA4}, {0xCADFE7, 0x8AE2AE}, {0xCAC9FB, 0x8AD160}, {0xCAF3D4, 0x8AF541},
    {0xCB8063, 0x8B8117}, {0xCBE27B, 0x8BE6CD}, {0xCCCAFB, 0x8CD2E6}, {0xCCE030, 0x8CE27F},
    {0xCCF8B0, 0x8CF9E7},
    /* The jewels of Sylvain Castle; Elle and Columbus: terra_quest.c. */
    {0xD1A42A, 0x91A492}, {0xD1A4CE, 0x91A52E}, {0xD1A5F1, 0x91A650},
};
#define GIFT_TEXTS (int)(sizeof kGiftText / sizeof kGiftText[0])

static void GiftTalks(void);

void TerraStoryGiftTexts(void)
{
    static uint8 saved[GIFT_TEXTS][GIFT_TEXT_MAX];
    static int saved_len[GIFT_TEXTS];
    static const uint8 kStart[] = {0xD2, 0x00, 0x20, 'O', 'B', 'T', 'A', 'I', 'N', 'E', 'D', 0xCF};
    static const char *const kForm[] = {
        "{D2 00} obtained/{C6 04}%s{C6 00}!", "{D2 00} got/{C6 04}%s{C6 00}!", "{D2 00} got/%s", "{D2 00} got it!",
    };
    GiftTalks();
    for (int i = 0; i < GIFT_TEXTS; i++) {
        uint8 *p = RomPtr(kGiftText[i].text);
        uint16 item;
        if (saved_len[i])
            memcpy(p, saved[i], saved_len[i]);
        saved_len[i] = 0;
        if (!TerraSeedGift(kGiftText[i].site, &item) || ((item = TerraGearNext(item)) & TERRA_ITEM_GEMS) ||
            item == RomPtr(kGiftText[i].site)[2])
            continue;
        if (memcmp(p, kStart, sizeof kStart) != 0) {
            fprintf(stderr, "[terra] gift text: unexpected bytes at $%06X, left alone\n", (unsigned)kGiftText[i].text);
            fflush(stderr);
            continue;
        }
        int room = 0;
        while (room < GIFT_TEXT_MAX && p[room] != 0xD4)
            room++;
        if (room++ == GIFT_TEXT_MAX)
            continue;
        for (unsigned f = 0; f < sizeof kForm / sizeof kForm[0]; f++) {
            char line[96];
            uint8 code[TEXT_MAX];
            snprintf(line, sizeof line, kForm[f], TerraGiftName(item));
            const int len = TextEncode(line, code, TEXT_MAX);
            if (len < 0 || len > room)
                continue;
            memcpy(saved[i], p, room);
            saved_len[i] = room;
            code[len - 1] = 0xD4;
            memcpy(p, code, len);
            break;
        }
    }
}

/* What is said before a gift, in fewer words. With a site the text names its item. All
 * end with $D4: the window stays for what follows. */
static const struct { uint32 text, site; int room; uint16 item; const char *line; } kGiftTalk[] = {
    {0x8CE135, 0xCCE030, 360, 0x5D, "{C4 01 DA}Please take these/letters to people/in other towns.|{D2 00} "},   /* Nirlake */
    {0x9683B1, 0, 291, 0, "{C4 01 C1}I am the origin of/all plants. Take/this gift.|"},     /* the Ra Tree's spirit */
    {0x98975B, 0, 58, 0, "{C4 01 DA}The wind is back!/Please take this.|"},     /* the King of Birds, */
    {0x989795, 0xD894A3, 150, 0x0C, "{C0 D2 00} "},                             /* ... what he gives */
    {0x939FDC, 0, 312, 0, "{C4 01 C1 C6 04}Nana{6F C6 00}/Please find Servas/at the Great Lakes.|Take this with you."},
    {0x8C80B6, 0xCC806F, 164, 0x0F, "{C4 01 DA}Thank you!/Take this.|{D2 00} "},    /* two mermaids */
};
#define GIFT_TALKS (int)(sizeof kGiftTalk / sizeof kGiftTalk[0])

static void GiftTalks(void)
{
    static uint8 vanilla[GIFT_TALKS][364];
    for (int i = 0; i < GIFT_TALKS; i++) {
        uint8 *p = RomPtr(kGiftTalk[i].text), code[TEXT_MAX];
        if (!vanilla[i][0]) {
            if ((p[0] != 0xC4 && p[0] != 0xC0) || p[kGiftTalk[i].room - 1] != 0xD4) {
                fprintf(stderr, "[terra] gift talk: unexpected bytes at $%06X, left alone\n", (unsigned)kGiftTalk[i].text);
                continue;
            }
            memcpy(vanilla[i], p, kGiftTalk[i].room);
        }
        memcpy(p, vanilla[i], kGiftTalk[i].room);
        if (!TerraSeedActive())
            continue;
        char line[256], end[96] = "";
        if (kGiftTalk[i].site) {
            uint16 item = kGiftTalk[i].item;
            TerraSeedGift(kGiftTalk[i].site, &item);
            const char *name = TerraGiftName(TerraGearNext(item));
            snprintf(end, sizeof end, name[0] ? "obtained/{C6 04}%s{C6 00}!" : "got it!", name);
        }
        snprintf(line, sizeof line, "%s%s", kGiftTalk[i].line, end);
        const int len = TextEncode(line, code, TEXT_MAX);
        if (len < 1 || len > kGiftTalk[i].room) {
            fprintf(stderr, "[terra] gift talk: no room at $%06X\n", (unsigned)kGiftTalk[i].text);
            continue;
        }
        code[len - 1] = 0xD4;
        memcpy(p, code, len);
    }
}

static void TextsApply(void)
{
    /* Undo in reverse order, in case two lines named the same text. */
    while (s_text_count > 0) {
        TextPatch *t = &s_text[--s_text_count];
        memcpy(RomPtr(t->addr), t->saved, t->len);
    }
    for (int i = 0; i < TerraSeedTextCount(); i++) {
        uint32_t addr;
        const char *text = TerraSeedText(i, &addr);
        uint8 code[TEXT_MAX];
        uint8 *p = RomPtr(addr);
        const int room = TextLength(p);
        const int len = TextEncode(text, code, TEXT_MAX);
        if (len < 0 || len > room) {
            fprintf(stderr, "[terra] text $%06X: %s (%d bytes, room for %d), left alone\n",
                    (unsigned)addr, len < 0 ? "character the game has no letter for" : "too long",
                    len, room);
            fflush(stderr);
            continue;
        }
        TextPatch *t = &s_text[s_text_count++];
        t->addr = addr;
        t->len = len;
        memcpy(t->saved, p, len);
        memcpy(p, code, len);
    }
    if (TerraSeedTextCount()) {
        fprintf(stderr, "[terra] %d of %d dialogs changed\n", s_text_count, TerraSeedTextCount());
        fflush(stderr);
    }
}

/* ---- ROM patches ------------------------------------------------------- */

#define PATCH_MAX 16

typedef struct RomPatch {
    const char *name;
    uint32 addr;
    int len;
    uint8 vanilla[PATCH_MAX], ours[PATCH_MAX];
} RomPatch;

/* New game: $87:81B1 is COP 14 "warp to map 297", the chapter card, as long
 * as $020 is not set. Straight to what the card itself warps to at the end
 * ($90:886F): map 15, Ark in bed. */
static const RomPatch kChapterCard = {
    "chapter card", 0x8781B1u, 10,
    {0x02, 0x14, 0x29, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x02, 0x14, 0x0F, 0x00, 0x01, 0x00, 0x28, 0x01, 0x60, 0x00},
};

/* Elle's script after the two gifts: lock Ark, wait 2 seconds, three dialogs.
 * Wait 2 frames instead, then BRA to $88:9BAB, what follows the dialogs
 * (continue point, set $020). The wait matters: the script of the bed
 * ($88:8BD3) would otherwise see $020 and put Ark to sleep. */
static const RomPatch kElle = {
    "Elle", 0x889B91u, 8,
    {0x02, 0x2A, 0x50, 0xFF, 0x02, 0xC1, 0x78, 0x00},
    {0x02, 0xC1, 0x02, 0x00, 0x80, 0x14, 0x78, 0x00},
};

/* The sealed box (map 33): act as if the seal was broken long ago, i.e. only
 * set the light of the room and leave (BRA $B5D5). */
static const RomPatch kBoxActor = {
    "sealed box", 0x88B555u, 6,
    {0x02, 0x08, 0x22, 0x80, 0xD5, 0xB5},
    {0x80, 0x7E, 0x22, 0x80, 0xD5, 0xB5},
};

/* The voice calling from the box: leave at once (COP A7 / RTL). */
static const RomPatch kBoxVoice = {
    "box voice", 0x88B5E4u, 4,
    {0x02, 0x48, 0x22, 0x80},
    {0x02, 0xA7, 0x6B, 0x80},
};

/* Gates of towers 2-5: BCS "the tower before is done" -> BRA. */
static const RomPatch kTowerGates = {
    "tower gates", 0x90919Eu, 4,
    {0xB0, 0x4C, 0x02, 0x3F},
    {0x80, 0x4C, 0x02, 0x3F},
};

/* Chest list of map 33 (format: tools/re/chests.py), in unused zero bytes at
 * the end of the bank of the chest lists. */
#define LIST_ADDR      0xFF00u
#define CHEST_Y        12
#define CHEST_LEFT_X   7
#define CHEST_RIGHT_X  9
#define FLAG_CHEST_1   0x0F8
#define FLAG_CHEST_2   0x0F9

static const RomPatch kChestList = {
    "chest list", 0x990000u | LIST_ADDR, 15,
    {0},
    {CHEST_LEFT_X, CHEST_Y, 0x00, 0x01, 0x80, FLAG_CHEST_1, 0x00,
     CHEST_RIGHT_X, CHEST_Y, 0x00, 0x81, 0x00, FLAG_CHEST_2, 0x00, 0xFF},
};
static const RomPatch kChestPointer = {
    "chest pointer", 0x99D859u + 2 * MAP_SEALED_ROOM, 2,
    {0x05, 0xE1},
    {LIST_ADDR & 0xFF, LIST_ADDR >> 8},
};

/* Remarks without a flag of their own. Mermaid Tower: after the boss. Neotokio
 * Sewers: the voice in the radio. Sylvain Castle: The acid in the courtyard: no
 * dialog. On the roof Ark jumps across to the dragon's eye: BRA
 * to $91:AB6D, past the dialogs and the look at the eye, then no dialog. */
static const RomPatch kRemarks[] = {
    {"mermaids", 0x939B2Du, 6, {0x02, 0x1B, 0x40, 0x9B, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"radio", 0x93ABAAu, 6, {0x02, 0x1B, 0xFB, 0xAE, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"acid", 0x91AA6Cu, 6, {0x02, 0x1B, 0x75, 0xAA, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"dragon's eye", 0x91AB43u, 6, {0x02, 0x1B, 0x3E, 0xAC, 0x02, 0x1F}, {0x80, 0x28, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* Towers. 1: the wisp opens the way by itself (its scene from the door on,
     * without the camera), the figure at the top says nothing before and after
     * the fight. 2-4: nor do the others; 5: straight
     * from the Shadowkeeper to the way out (BRA past both texts). */
    {"tower 1, wisp", 0x9092C4u, 13,
     {0x02, 0x08, 0x0B, 0x81, 0xD1, 0x92, 0x02, 0x21, 0x6B, 0x93, 0x4C, 0xB8, 0xF8},
     {0x02, 0x07, 0x0B, 0x81, 0x02, 0x08, 0x82, 0x82, 0xD1, 0x92, 0x4C, 0xD8, 0x92}},
    {"tower 1, door", 0x9092E0u, 6, {0x02, 0x21, 0x00, 0x00, 0x02, 0xDF}, {0x02, 0xC1, 0x1E, 0x00, 0x80, 0x20}},
    {"tower 1, door open", 0x909349u, 3, {0x02, 0xC1, 0x3C}, {0x4C, 0xD1, 0x92}},
    {"tower 1, figure", 0x9094F8u, 6, {0x02, 0x1B, 0x08, 0x95, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"tower 1, voice", 0x909675u, 6, {0x02, 0x1B, 0xC1, 0x96, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"tower 2, figure", 0x909C40u, 6, {0x02, 0x1B, 0x54, 0x9C, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"tower 3, voice", 0x909FB9u, 6, {0x02, 0x1B, 0x1B, 0xA0, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* ... once they are beaten the way opens at once ($11A): no shaking, no "So it shall be". */
    {"tower 3, end", 0x909FE9u, 9, {0x02, 0xDF, 0x8D, 0xF8, 0x90, 0x02, 0x30, 0x01, 0x02},
     {0x02, 0x30, 0x01, 0x02, 0x07, 0x1A, 0x81, 0x80, 0x0D}},
    {"tower 4, voice", 0x90A311u, 6, {0x02, 0x1B, 0x24, 0xA3, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"tower 5, figure", 0x90A144u, 6, {0x02, 0x1B, 0x8A, 0xA1, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"tower 5, end", 0x90A6F6u, 6, {0x02, 0x1B, 0x0F, 0xA7, 0x02, 0x1F}, {0x80, 0x0A, 0xEA, 0xEA, 0xEA, 0xEA}},
    /* Kumari in Lhasa: just the gift. The text in the place of his greeting opens
     * the window and goes on with "obtained"; or it is the one for a full pack. */
    {"Kumari, greeting", 0x8985ADu, 6, {0x02, 0x1B, 0x59, 0x86, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
    {"Kumari, gift", 0x8985C0u, 4, {0x02, 0x1B, 0x41, 0x87}, {0x02, 0x1B, 0x59, 0x86}},
    {"Kumari, gift later", 0x8985EFu, 4, {0x02, 0x1B, 0x3B, 0x87}, {0x02, 0x1B, 0x59, 0x86}},
    /* The monk who announces Meihou gives the pad back ($89:9299), and he does not
     * come (RemarksSkip, $04F): Kumari does it, in the place of a wait of 8 frames. */
    {"Kumari, pad", 0x898440u, 4, {0x02, 0xC1, 0x08, 0x00}, {0x02, 0x29, 0x50, 0xFF}},
    /* Without the long scene of a great find: given in silence, his text says what it is. */
    {"Kumari, give", 0x898429u, 6, {0x02, 0x60, 0x0D, 0xA4, 0x01, 0x34}, {0x02, 0x54, 0x0D, 0x2F, 0x84, 0xEA}},
    {"Kumari, wait", 0x89842Fu, 4, {0x02, 0xC1, 0xE0, 0x01}, {0x02, 0xC1, 0x5A, 0x00}},
    {"Kumari, no room", 0x8985CCu, 4, {0x02, 0x1B, 0xFD, 0x86}, {0x02, 0x1B, 0xF7, 0x86}},
    {"Kumari, text", 0x898659u, 6, {0xC4, 0x01, 0xDA, 0xE5, 0x4B, 0x46}, {0xC4, 0x01, 0xDA, 0xCB, 0xA6, 0x87}},
    /* Bell in Freedom: no question, at once what he says to who forgot. */
    {"Bell", 0x8BAC61u, 6, {0x02, 0x1B, 0x73, 0xB1, 0x02, 0x1F}, {0x02, 0x07, 0x02, 0x82, 0x80, 0x1E}},
    {"Bell, text", 0x8BB39Fu, 4, {0xD5, 0xCB, 0x27, 0xB3}, {0xD3, 0xCB, 0x27, 0xB3}},
    {"roofs", 0x91AB76u, 6, {0x02, 0x1B, 0xE6, 0xAC, 0x02, 0x1F}, {0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA}},
};

/* -> whether the patch is in place now. */
static bool Patch(const RomPatch *r, bool on)
{
    uint8 *p = RomPtr(r->addr);
    if (memcmp(p, r->vanilla, r->len) != 0 && memcmp(p, r->ours, r->len) != 0) {
        fprintf(stderr, "[terra] %s: unexpected bytes at $%06X, left alone\n",
                r->name, (unsigned)r->addr);
        fflush(stderr);
        return false;
    }
    memcpy(p, on ? r->ours : r->vanilla, r->len);
    return on;
}

/* Texts that get shorter with the scenes, and (always) those that are wrong in
 * any seed. */
static const struct { uint32 addr; const char *text; bool always; } kShort[] = {
    {0x8CDEE1, "{C4 01 DA}What? Bell sent/you? Tell him to/work hard. Haha!", false},     /* Amanda */
    /* Eddy in the grown town, right away what he wants (terra_skip.c). */
    {0x8BA4A5, "{C4 01 DA}You're back! Press/the switch left of/the machine.", true},
    {0x8BA63E, "{C4 01 C1}Yeah, we did it!", true},     /* ... and once the light is on */
    {0x989831, "{D7}", true},       /* the King of Birds, after his gift: nothing of the gulls, the box closes */
    {0x8CEBCA, "{C4 01 DA}Nine good logs!/Thank you! Here is/your bridge.", true},     /* Colorado */
    /* The rooms of Mu and Polynesia, second page. The original asks for the five
     * continents, but its script ($97:BD99) checks $109, the end of tower 5. */
    {0x97BF53, "Return only when/you have cleared/Tower 5.", true},
};
#define SHORTS (int)(sizeof kShort / sizeof kShort[0])

static void ShortTexts(bool scenes)
{
    static uint8 saved[SHORTS][64];
    static int len[SHORTS];
    for (int i = 0; i < SHORTS; i++) {
        uint8 *p = RomPtr(kShort[i].addr), code[64];
        memcpy(p, saved[i], (size_t)len[i]);
        len[i] = 0;
        const bool on = kShort[i].always ? TerraSeedActive() : scenes;
        const int n = on ? TextEncode(kShort[i].text, code, sizeof code) : 0;
        if (n < 1 || n > (int)sizeof code || n > TextLength(p))     /* more: it did not fit */
            continue;
        memcpy(saved[i], p, (size_t)n);
        memcpy(p, code, (size_t)n);
        len[i] = n;
    }
}

/* ---- text of chests with randomizer-only items -------------------------- */

/* $87:94C0 shows the gems text with COP 1C <bank> <address>, $84:DE44 that of
 * the Magirock crystals. Our text goes into unused zero bytes behind the
 * chest list of map 33. */
#define CHEST_TEXT_PTR   0x8794C2u
#define CHEST_ITEM_PTR   0x87950Bu    /* that of an item of the game */
#define ROCK_TEXT_PTR    0x84DE46u
#define CHEST_TEXT_BANK  0x99
#define CHEST_TEXT_LOW   0xFF10u
#define CHEST_TEXT_ROOM  0x48   /* $FF5A holds a stray byte */

/* aside: a potion that made room, named on a second page. -> all of it is there */
static bool ItemText(uint32 ptr_addr, const uint8 kVanilla[3], const char *words, const char *name, const char *aside)
{
    static const uint8 kOurs[3] = {CHEST_TEXT_BANK, CHEST_TEXT_LOW & 0xFF, CHEST_TEXT_LOW >> 8};
    static bool checked, usable;
    uint8 *ptr = RomPtr(ptr_addr);
    uint8 *text = RomPtr(((uint32)CHEST_TEXT_BANK << 16) | CHEST_TEXT_LOW);
    if (!checked) {
        checked = true;
        usable = true;
        for (int i = 0; i < CHEST_TEXT_ROOM; i++)
            usable = usable && text[i] == 0;
        if (!usable) {
            fprintf(stderr, "[terra] chest text: unexpected bytes, left alone\n");
            fflush(stderr);
        }
    }
    if (!usable || (memcmp(ptr, kVanilla, 3) != 0 && memcmp(ptr, kOurs, 3) != 0))
        return false;
    memcpy(ptr, kVanilla, 3);
    if (!name)
        return false;
    /* As the vanilla texts: window, "<Ark> obtained", colour, jingle. */
    char line[128];
    uint8 code[CHEST_TEXT_ROOM];
    static const char *const kAside[] = {"|%s/set aside for now.", "|%s/set aside."};
    int len = -1, said = 0;
    for (unsigned i = 0; i < 3 && (len < 0 || len > CHEST_TEXT_ROOM); i++) {
        int n = snprintf(line, sizeof line, "{C4 01 DA}%s/{C6 04 CA 05 9F 1B}%s{C6 00}!", words, name);
        said = aside && i < 2;
        if (said)
            snprintf(line + n, sizeof line - (size_t)n, kAside[i], aside);
        len = TextEncode(line, code, CHEST_TEXT_ROOM);
    }
    if (len < 0 || len > CHEST_TEXT_ROOM)
        return false;
    memcpy(text, code, len);
    memcpy(ptr, kOurs, 3);
    return said != 0;
}

void TerraStoryChestText(const char *name)
{
    static const uint8 kGems[3] = {0x92, 0x31, 0x81};
    ItemText(CHEST_TEXT_PTR, kGems, "{ark} obtained", name, NULL);
}

void TerraStoryChestFull(const char *name)
{
    static const uint8 kGems[3] = {0x92, 0x31, 0x81};
    ItemText(CHEST_TEXT_PTR, kGems, "No room for another", name, NULL);
}

bool TerraStoryChestItem(const char *name, const char *aside)
{
    static const uint8 kItem[3] = {0x92, 0x51, 0x81};
    return ItemText(CHEST_ITEM_PTR, kItem, "{ark} obtained", name, aside);
}

bool TerraStoryRockText(const char *name, const char *aside)
{
    static const uint8 kMagirock[3] = {0x84, 0x83, 0xDE};
    return ItemText(ROCK_TEXT_PTR, kMagirock, "{ark} obtained", name, aside);
}

/* ---- two chests instead of the sealed box ------------------------------ */

#define TILE_CHEST    0x0F0u       /* closed chest, part of the room's tileset */
#define MAP_TILES     0xA000u      /* $7E:A000, map 33 is 16 tiles wide */
#define TILE_ATTR     0x10000u     /* $7F:0000, one byte per tile */

static bool s_room_chests;

static void RoomPatch(void)
{
    uint16 item;
    int key;
    /* Not without the box in the seed: its scene would be gone for good. */
    const bool want = (TerraSeedPlacedAt(TERRA_ITEM_BOX, &key) != TERRA_PLACE_NONE ||
                       TerraSeedHas(TERRA_ITEM_BOX)) &&
                      TerraSeedChest(FLAG_CHEST_1, &item) && TerraSeedChest(FLAG_CHEST_2, &item);
    s_room_chests = Patch(&kChestList, want) && Patch(&kChestPointer, true) &&
                    Patch(&kBoxActor, true) && Patch(&kBoxVoice, true);
    if (!s_room_chests) {
        Patch(&kChestPointer, false);
        Patch(&kBoxActor, false);
        Patch(&kBoxVoice, false);
    }
}

uint32 TerraStoryMapChests(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    const int map = cpu->ram[0x047E] | (cpu->ram[0x047F] << 8);
    TerraCliffTiles(map);
    if (!s_room_chests || map != MAP_SEALED_ROOM)
        return 0;
    /* A map word is the tile number with the tile's attributes (solid and so
     * on) above it, as $8D:920B builds it. The vanilla code that follows
     * turns the chests into open ones if their flags are set. */
    const uint16 word = (uint16)(TILE_CHEST | ((cpu->ram[TILE_ATTR + TILE_CHEST] & 0x7F) << 9));
    static const int kX[] = {CHEST_LEFT_X, CHEST_RIGHT_X};
    for (int i = 0; i < 2; i++) {
        uint8 *p = cpu->ram + MAP_TILES + (CHEST_Y * 16 + kX[i]) * 2;
        p[0] = (uint8)word;
        p[1] = (uint8)(word >> 8);
    }
    return 0;
}

void TerraStoryInstall(void)
{
    snes_mod_hook_arm(0x8D912Eu, true);
}

/* What the vanilla scene leaves behind. $0FE, the box itself, is not among
 * them: that is an item now. */
static void FreezeVillage(void)
{
    static const int kFlags[] = {FLAG_SEAL, 0x240, 0x241, 0x242, 0x243, 0x244, FLAG_FROZEN};
    for (unsigned i = 0; i < sizeof kFlags / sizeof kFlags[0]; i++)
        TerraSetFlag(kFlags[i], true);
}

static void RoomDone(void)
{
    if (TerraFlag(FLAG_FROZEN))
        return;
    if (TerraFlag(FLAG_CHEST_1 + 0x500) || TerraFlag(FLAG_CHEST_2 + 0x500))
        FreezeVillage();
}

/* ---- skips ------------------------------------------------------------- */

/* Scenes on the way from the elder to the first tower. */
static void WayOutSkip(void)
{
    if (!TerraFlag(FLAG_TOWER_SEEN))
        TerraSetFlag(FLAG_TOWER_SEEN, true);
    if (!TerraFlag(FLAG_FACE_1))
        TerraSetFlag(FLAG_FACE_1, true);
    /* The elder only has something to say once the village is frozen. */
    if (!TerraFlag(FLAG_FROZEN) || TerraFlag(FLAG_GATE))
        return;
    TerraSetFlag(FLAG_MET_ELDER, true);
    TerraSetFlag(FLAG_ELDER_SENT, true);
    TerraSetFlag(FLAG_GATE, true);
}

/* The gate scene walks Ark down through the gate and sets its flag last. Who
 * enters the village from below (after a warp, or in an old save state) is out
 * before that, every time. Outside of the village it is over in any case. */
static void GateSeen(void)
{
    if (TerraFlag(FLAG_ELDER_SENT) && !TerraFlag(FLAG_GATE))
        TerraSetFlag(FLAG_GATE, true);
}

static void OpenHouse(void)
{
    static const int kFlags[] = {0x026, 0x028, 0x02F, 0x042, FLAG_ASKED};
    for (unsigned i = 0; i < sizeof kFlags / sizeof kFlags[0]; i++)
        TerraSetFlag(kFlags[i], true);
}

/* Ark (or who is with him) comments on a room he sees for the first time.
 * Each of these scenes asks for its own flag and does nothing else that
 * lasts: with the flag set it never starts. */
#define ITEM_DOG_WHISTLE 0x43
#define MAP_STORKOLM     500
static void RemarksSkip(void)
{
    static const int kFlags[] = {
        0x038,          /* Lumina: three halts on the way to the tree, $96:8003 */
        0x121,          /* Ra Tree: "an underground cavern", $97:C13D */
        0x1A3,          /* Zue: the rock wall, $90:B11C */
        0x1B8,          /* Eklemata: the avalanche, $90:F723 */
        0x1A7,          /* ... the Yeti in the hot spring, $90:DBC5 and $90:DBE9; he takes the Snowgrass as before */
        0x044,          /* Safarium: no animals, $98:989F */
        0x17E,          /* Dryvale, $97:82D2 */
        0x046,          /* Gobi: sand storm, $89:B582 */
        0x142, 0x143,   /* Louran by night: "walking corpses", the scarf, $93:8540, $93:8603 */
        0x04F,          /* Lhasa: the monk who announces Meihou, $89:9262 */
        0x299,          /* Norfest: "something is trailing me", $91:81BC */
        0x13F,          /* ... the dark forest: a shape crosses the way, $91:80E1. The exit north asks for it */
        0x141,          /* ... "a sudden scream from behind", and Meilin, $91:8376 */
        0x059,          /* Loire Castle: the three maids in the kitchen, $94:8F40 */
        0x05A, 0x060,   /* ... the suitors' queue: Ark is one of them, his turn has come, $94:84F3 */
        0x061, 0x062, 0x063, 0x0E8,     /* ... butler, Queen, Princess, King: he has seen them all, $94:A05D */
        0x140,          /* Storkolm: the village */
        0x168,          /* Great Lakes Cavern: the shadow, $91:BB53 */
        0x16F, 0x1A9,   /* Neotokio Sewers: stench, scream, $93:A83D, $93:A68E */
        0x1AA, 0x170,   /* ... the lion; with $1A9 the door wants just its key. The chase, $93:A745, $93:A966 */
        0x171,          /* ... the lion is tame, the girl can be spoken to at once, $93:AAF5, and it does not growl at Ark, $93:AAEC */
        0x135,          /* Sylvain Castle: the painting, $91:928C */
        0x264,          /* Sylvain Castle: the oil can, $96:F889 */
        0x1AD,          /* Lab: the computer, $91:D0B1 */
        0x173, 0x174, 0x175, 0x176,     /* Labtower: friends, camera, robot, $93:B750 */
        0x177, 0x192, 0x193,    /* ... the crane, lasers, Fyda, $93:C1DE, $93:C2F9, $93:C011 */
        0x194, 0x198,   /* airship: it takes off, $93:C4FC; the portal after it, $90:8024 */
        0x12A,          /* Astarica: the two at the altar, $97:D199 */
        0x2A6, 0x2A7,   /* ... both shutters: Fyda's lever, the cannon, $93:C184, $93:BE0B */
    };
    for (unsigned i = 0; i < sizeof kFlags / sizeof kFlags[0]; i++)
        if (!TerraFlag(kFlags[i]))
            TerraSetFlag(kFlags[i], true);
    /* Storkolm: the wolves chase Ark out of it ($91:8A8B), unless he has the Dog Whistle or
     * had it there before. Not while he stands in the village. */
    const bool safe = TerraInvCount(ITEM_DOG_WHISTLE) > 0 || TerraFlag(0x3E1) || TerraFlag(0x186);
    if (safe != TerraFlag(0x19F) && (safe || TerraMapsCurrent() != MAP_STORKOLM))
        TerraSetFlag(0x19F, safe);
}

/* What follows by itself once something is done. Amanda in Nirlake heard what
 * Bell has to say: his thanks wait at his house, he is neither asked what she
 * said nor fetched from the pub. Kumari gave his item: Meihou is with him
 * already, no monk announces him. */
static void QuestsSkip(void)
{
    static const struct { int done, next[2]; } kNext[] = {
        {0x203, {0x204, 0x207}}, {0x049, {0x04B, 0x04C}},
    };
    for (unsigned i = 0; i < sizeof kNext / sizeof kNext[0]; i++)
        for (int k = 0; TerraFlag(kNext[i].done) && k < 2; k++)
            if (!TerraFlag(kNext[i].next[k]))
                TerraSetFlag(kNext[i].next[k], true);
}

static void CrystaSkip(void)
{
    if (!TerraFlag(FLAG_WOKE_UP))
        return;
    RemarksSkip();
    QuestsSkip();
    if (!TerraFlag(FLAG_CHESTS))
        TerraSetFlag(FLAG_CHESTS, true);
    WayOutSkip();
    /* Only before the door scene: a save from later keeps its own story. */
    if (!TerraFlag(FLAG_ASKED) && !TerraFlag(FLAG_HELPING) && !TerraFlag(FLAG_SEAL))
        OpenHouse();
    /* The village has no gate until it is frozen, so it is from the start. */
    if (s_room_chests && !TerraFlag(FLAG_FROZEN)) {
        FreezeVillage();
        TerraSetFlag(FLAG_BLUE_DOOR, true);
        WayOutSkip();
    }
}

/* ---- start of the game somewhere else ---------------------------------- */

#define ITEM_JEWEL_BOX   0x7A
#define ITEM_CLOTHES     0xA0
#define SAVED_PLACE      0x0600u   /* where a save continues: map, b490 - 1, x, y */
#define OUTSIDE_PLACE    0x0608u   /* the same for the place on the world map */
#define MAP_CRYSTA       10
#define MAP_ARKS_ROOM    15
#define MAP_OVERWORLD    2
#define MAP_UNDERWORLD   3

static void PutPlace(uint32 at, int map, int b490, int x, int y)
{
    const int v[4] = {map, (b490 & 0x0F) ? (b490 & 0x0F) - 1 : 0, x, y};
    for (int i = 0; i < 4; i++) {
        g_ram[at + 2 * i] = (uint8)v[i];
        g_ram[at + 2 * i + 1] = (uint8)(v[i] >> 8);
    }
}

/* The jump of a new game (kChapterCard) leads to the start of the seed. */
static void StartPatch(void)
{
    static bool patched;
    uint8 *p = RomPtr(kChapterCard.addr);
    const TerraStart *s = TerraSeedStart();
    if (patched)
        memcpy(p, kChapterCard.vanilla, kChapterCard.len);
    patched = false;
    if (!s) {
        Patch(&kChapterCard, TerraSeedSkipIntro());
        return;
    }
    if (!Patch(&kChapterCard, true))
        return;
    const int v[4] = {s->map, (s->dir & 0xFF) | (s->b490 << 8), s->x, s->y};
    for (int i = 0; i < 4; i++) {
        p[2 + 2 * i] = (uint8)v[i];
        p[3 + 2 * i] = (uint8)(v[i] >> 8);
    }
    patched = true;
}

static void GiveHave(void)
{
    if (TerraFlag(FLAG_HAVE_GIVEN))
        return;
    TerraSetFlag(FLAG_HAVE_GIVEN, true);
    for (int i = 0; i < TerraSeedHaveCount(); i++)
        TerraGiveItem("Start", TerraSeedHave(i));
}

/* A new game arrived at the start: what the bed scene would have done. */
static void StartArrive(const TerraStart *s)
{
    TerraSetFlag(FLAG_WOKE_UP, true);
    TerraInvSet(ITEM_JEWEL_BOX, 1);
    TerraInvSet(ITEM_CLOTHES, 1);
    GiveHave();
    /* Crysta has no gate until the village is frozen: whoever comes from
     * outside would stand among the trees. The frozen guys break no door. */
    OpenHouse();   /* CrystaSkip leaves a frozen village alone */
    FreezeVillage();
    TerraSetFlag(FLAG_BLUE_DOOR, true);
    if (s->out_map == MAP_OVERWORLD) {
        TerraSetFlag(0x06F, true);   /* chapter text after the portal shown */
        TerraSetFlag(0x15D, true);   /* wake-up scene on the surface seen */
    }
    TerraStoryPlaceStart(s);
}

void TerraStoryPlaceStart(const TerraStart *s)
{
    PutPlace(SAVED_PLACE, s->map, s->b490, s->x, s->y);
    PutPlace(OUTSIDE_PLACE, s->out_map, 1, s->out_x, s->out_y);
}

bool TerraStoryStart(TerraStart *out)
{
    const TerraStart *s = TerraSeedStart();
    const TerraMapSpawn *door = s ? NULL : TerraMapsSpawn(MAP_ARKS_ROOM);
    if (!s && !door)
        return false;
    *out = s ? *s : (TerraStart){MAP_ARKS_ROOM, door->x, door->y, door->dir, door->b490, MAP_UNDERWORLD, 528, 528};
    return true;
}

bool TerraStoryCanWarp(void)
{
    return TerraMapsCurrent() > 1 && TerraMapsCurrent() != 4 && TerraFlag(FLAG_WOKE_UP);
}

void TerraStoryPlaceAt(int map, int b490, int x, int y)
{
    PutPlace(SAVED_PLACE, map, b490, x, y);
}

void TerraStoryPlaceCrysta(void)
{
    PutPlace(SAVED_PLACE, MAP_CRYSTA, 0x66, 496, 960);
    PutPlace(OUTSIDE_PLACE, MAP_UNDERWORLD, 1, 528, 528);
}

void TerraStoryInit(void)
{
    TerraStoryGiftTexts();
    TextsApply();
    StartPatch();
    Patch(&kTowerGates, TerraSeedSkipTowers());
    Patch(&kElle, TerraSeedSkipIntro());
    for (unsigned i = 0; i < sizeof kRemarks / sizeof kRemarks[0]; i++)
        Patch(&kRemarks[i], TerraSeedSkipCrysta());
    ShortTexts(TerraSeedSkipCrysta());
    RoomPatch();
}

void TerraStoryPoll(void)
{
    const int map = TerraMapsCurrent();
    if (map <= 1)
        return;
    if (map == MAP_OVERWORLD || map == MAP_UNDERWORLD)
        GateSeen();
    const TerraStart *start = TerraSeedStart();
    if (start && map == start->map && !TerraFlag(FLAG_WOKE_UP))
        StartArrive(start);
    if (!start && TerraSeedHaveCount() && TerraFlag(FLAG_WOKE_UP))
        GiveHave();
    if (TerraSeedSkipCrysta())
        CrystaSkip();
    if (s_room_chests && map == MAP_SEALED_ROOM)
        RoomDone();
}
