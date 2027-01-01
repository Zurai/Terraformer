/* Text boxes of the randomizer, see terra_box.h. */

#include "terra_box.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes_osd.h"
#include "terra_maps.h"
#include "terra_story.h"
#include "types.h"

/* Unused bytes at $97:F53A-$F7FF; $F300 belongs to terra_rock.c. */
#define SAY_CODE    0x97F2F0u
#define TOWER_CODE  0x97F540u     /* TOWER_SIZE bytes each, towers 1-5 */
#define TOWER_SIZE  34u
#define HOLD_CODE   0x97FFB0u     /* unused bytes behind terra_skip.c's, up to the end of the bank */
#define WIND_CODE   0x97F7D0u     /* unused bytes behind terra_tower.c's */
#define TOWER_TEXT  TERRA_BOX_TOWER_TEXT
#define SAY_TEXT    0x97F690u
#define TOWER_ROOM  (int)(SAY_TEXT - TOWER_TEXT)
#define SAY_ROOM    0xF8

#define ARK         0x0DEAu       /* his actor */
#define TEXT_BUSY   0x0DC2u       /* bank of the text on screen */
#define PLAYER      0x097Cu
#define LOCKED      0x048Au

#define LINE        18
#define LINES       3
#define QUEUE       6
#define WAIT_FRAMES 180
#define ARRIVING(p) ((p) >= 0xA120 && (p) <= 0xA14A)   /* $84: Ark is being put in his place */

static char s_queue[QUEUE][96];
static int s_count, s_wait;
static int s_free;                /* frames Ark has been able to move */

static int Word(uint32 at)
{
    return g_ram[at] | g_ram[at + 1] << 8;
}

/* Breaks a message into lines and pages and encodes it. */
static bool Write(const char *text, uint32 at, int room)
{
    char out[256] = "{C4 01 C1}";
    uint8 code[256];
    int n = (int)strlen(out), col = 0, line = 0;
    while (*text) {
        int len = (int)strcspn(text, " ");
        if (col && col + 1 + len > LINE) {
            if (++line == LINES) {
                out[n++] = '|';
                line = 0;
            } else {
                out[n++] = '/';
            }
            col = 0;
        } else if (col) {
            out[n++] = ' ';
            col++;
        }
        for (int i = 0; i < len; i++) {
            if (n > (int)sizeof out - 8)
                return false;
            if (text[i] == ':') {
                memcpy(out + n, "{6F}", 4);
                n += 4;
            } else {
                out[n++] = text[i];
            }
            col++;
        }
        text += len;
        while (*text == ' ')
            text++;
    }
    out[n] = 0;
    const int size = TerraStoryEncode(out, code, (int)sizeof code);
    if (size < 1 || size > room)
        return false;
    memcpy(RomPtr(at), code, (size_t)size);
    return true;
}

void TerraBoxSay(const char *text)
{
    if (s_count == QUEUE) {
        snes_osd_push(text, 5000);
        return;
    }
    snprintf(s_queue[s_count++], sizeof s_queue[0], "%s", text);
    s_wait = 0;
}

void TerraBoxTowerText(const char *text)
{
    if (!Write(text, TOWER_TEXT, TOWER_ROOM))
        Write("You found something!", TOWER_TEXT, TOWER_ROOM);
}

/* What COP 60 does ($80:9A0C) once the item is in the pack: Ark goes into the pose
 * ($84:BEA2). He stays in it, for the jump takes him out of it. */
static const uint8 kHold[] = {
    0x02, 0x2A, 0x50, 0xFF,         /* COP 2A: the buttons do nothing, as with a gift */
    0xA9, 0x00, 0x80,               /* LDA #item, by TerraBoxTowerPicture */
    0x8D, 0xC7, 0x09,               /* STA $09C7 */
    0xDA, 0xAE, 0xEA, 0x0D,         /* PHX : LDX $0DEA */
    0xA9, 0xA2, 0xBE, 0x9D, 0x0A, 0x00,
    0xA9, 0x84, 0x00, 0x9D, 0x0C, 0x00,
    0x9E, 0x0E, 0x00, 0x9C, 0x80, 0x09,
    0xA9, 0xFF, 0x7F, 0x9F, 0x20, 0x10, 0x7F,       /* how long: longer than the text */
    0xBD, 0x06, 0x00, 0x29, 0xFF, 0xFB, 0x9D, 0x06, 0x00,
    0xAE, 0xEE, 0x0D,               /* LDX $0DEE */
    0xA9, 0xE3, 0xB7, 0x9D, 0x0A, 0x00, 0x9F, 0x04, 0x00, 0x7F,
    0xA9, 0x84, 0x00, 0x9D, 0x0C, 0x00, 0x9F, 0x06, 0x00, 0x7F,
    0xFA, 0x6B,                     /* PLX : RTL */
};
#define HOLD_ITEM 5
_Static_assert(sizeof kHold <= 0x980000u - HOLD_CODE, "the code ends with the bank");
_Static_assert(TOWER_CODE + 5 * TOWER_SIZE <= TOWER_TEXT, "the code ends before the text");

void TerraBoxTowerPicture(int item)
{
    RomPtr(HOLD_CODE)[HOLD_ITEM] = (uint8)item;
    RomPtr(HOLD_CODE)[HOLD_ITEM + 1] = (uint8)(item >> 8);
}

void TerraBoxHoldCode(int item, unsigned char out[TERRA_BOX_HOLD_SIZE])
{
    /* The towers may have put their picture there already: it stays, ours is in A. */
    const uint32 at = HOLD_CODE + HOLD_ITEM + 2;
    if (memcmp(RomPtr(HOLD_CODE), kHold, HOLD_ITEM) != 0)
        memcpy(RomPtr(HOLD_CODE), kHold, sizeof kHold);
    memcpy(out, kHold, HOLD_ITEM);
    out[HOLD_ITEM] = (uint8)item;
    out[HOLD_ITEM + 1] = (uint8)(item >> 8);
    out[HOLD_ITEM + 2] = 0x22;
    out[HOLD_ITEM + 3] = (uint8)at;
    out[HOLD_ITEM + 4] = (uint8)(at >> 8);
    out[HOLD_ITEM + 5] = (uint8)(at >> 16);
}

uint32_t TerraBoxHold(void)
{
    if (memcmp(RomPtr(HOLD_CODE), kHold, HOLD_ITEM) != 0)
        memcpy(RomPtr(HOLD_CODE), kHold, sizeof kHold);
    return HOLD_CODE;
}

void TerraBoxTowerCode(int tower, const unsigned char *jump, unsigned char *out_jml)
{
    const uint32 at = TOWER_CODE + TOWER_SIZE * (uint32)(tower - 1);
    uint8 *p = RomPtr(at);
    const uint8 say[21] = {0x22, (uint8)HOLD_CODE, (uint8)(HOLD_CODE >> 8), (uint8)(HOLD_CODE >> 16),
                           0x02, 0xC1, 0x5A, 0x00,      /* so long as a gift, see terra_skip.c */
                           0x02, 0x1B, (uint8)TOWER_TEXT, (uint8)(TOWER_TEXT >> 8), 0x02, 0x1F,
                           0x9C, 0xC7, 0x09,            /* STZ $09C7 */
                           0x02, 0x29, 0x50, 0xFF};
    const uint8 end[3] = {0x02, 0xBC, 0x6B};
    memcpy(RomPtr(HOLD_CODE), kHold, sizeof kHold);
    memcpy(p, say, sizeof say);
    memcpy(p + sizeof say, jump, 10);
    memcpy(p + sizeof say + 10, end, 3);
    out_jml[0] = 0x5C;
    out_jml[1] = (uint8)at;
    out_jml[2] = (uint8)(at >> 8);
    out_jml[3] = (uint8)(at >> 16);
}

void TerraBoxWindCode(void)
{
    static const uint8 kCode[] = {
        0x22, (uint8)HOLD_CODE, (uint8)(HOLD_CODE >> 8), (uint8)(HOLD_CODE >> 16),
        0x02, 0xC1, 0x5A, 0x00,
        0x02, 0x1B, (uint8)TOWER_TEXT, (uint8)(TOWER_TEXT >> 8), 0x02, 0x1F,
        0xDA, 0xAE, 0xEA, 0x0D, 0xA9, 0x01, 0x00, 0x9F, 0x20, 0x10, 0x7F, 0xFA,    /* the pose ends */
        0x02, 0xC1, 0x0A, 0x00,
        0x02, 0x29, 0x50, 0xFF, 0x02, 0xA7, 0x6B,
    };
    _Static_assert(sizeof kCode <= 0x97F800u - WIND_CODE, "it ends before the game's own");
    memcpy(RomPtr(HOLD_CODE), kHold, sizeof kHold);
    memcpy(RomPtr(WIND_CODE), kCode, sizeof kCode);
}

static void Pop(void)
{
    s_count--;
    memmove(s_queue[0], s_queue[1], sizeof s_queue[0] * (QUEUE - 1));
    s_wait = 0;
}

int TerraBoxFreeFrames(void)
{
    return s_free;
}

/* A state saved while a box was open runs on in SAY_CODE, but what stood there was not
 * saved. Until the first message, a harmless one is there, and Ark goes back to standing. */
static void Prepare(void)
{
    static const uint8 kCode[11] = {0x02, 0x1B, (uint8)SAY_TEXT, (uint8)(SAY_TEXT >> 8), 0x02, 0x1F,
                                    0x02, 0x06, 0xE3, 0xB7, 0x84};
    static bool ready;
    if (ready)
        return;
    ready = true;
    memset(RomPtr(SAY_TEXT), 0xD3, SAY_ROOM);       /* the end of a text */
    Write("Welcome back!", SAY_TEXT, SAY_ROOM);
    memcpy(RomPtr(SAY_CODE), kCode, sizeof kCode);
}

void TerraBoxPoll(void)
{
    Prepare();
    const int map = TerraMapsCurrent();
    /* Dev switch TERRA_SAY="text": says it on every map that can show it. */
    static int said = -1;
    if (map != said) {
        const char *say = getenv("TERRA_SAY");
        said = map;
        if (say && map > 5)
            TerraBoxSay(say);
    }
    const int ark = Word(ARK);
    const bool world = map == 2 || map == 3 || map == 5;
    const bool may = map > 5 && ark && !Word(0x047C) && !Word(TEXT_BUSY) &&
                     !(Word(PLAYER) & 0x0800) && !(Word(LOCKED) & 0x0100) && !Word(0x0488) && !Word(0x04B8) &&
                     (g_ram[ark + 0x0C] & 0x7F) == 0x04 &&
                     !ARRIVING(Word((uint32)ark + 0x0A)) && (g_ppu->inidisp & 0x8F) == 0x0F &&
                     !Word(0x10000u + (uint32)ark + 4);
    s_free = may ? s_free + 1 : 0;
    if (!s_count)
        return;
    if (world && ++s_wait > WAIT_FRAMES) {
        snes_osd_push(s_queue[0], 5000);
        Pop();
        return;
    }
    if (s_free < 12)
        return;
    if (!Write(s_queue[0], SAY_TEXT, SAY_ROOM)) {
        snes_osd_push(s_queue[0], 5000);
        Pop();
        return;
    }
    const uint8 code[11] = {0x02, 0x1B, (uint8)SAY_TEXT, (uint8)(SAY_TEXT >> 8), 0x02, 0x1F,
                            0x02, 0x06, g_ram[ark + 0x0A], g_ram[ark + 0x0B], g_ram[ark + 0x0C]};
    memcpy(RomPtr(SAY_CODE), code, sizeof code);
    g_ram[ark + 0x0A] = (uint8)SAY_CODE;
    g_ram[ark + 0x0B] = (uint8)(SAY_CODE >> 8);
    g_ram[ark + 0x0C] = (uint8)(SAY_CODE >> 16);
    g_ram[ark + 0x0E] = g_ram[ark + 0x0F] = 0;      /* he may wait for an animation */
    s_free = 0;
    Pop();
}
