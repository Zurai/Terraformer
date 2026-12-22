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
#define TOWER_CODE  0x97F540u     /* 20 bytes each, towers 1-5 */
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

void TerraBoxTowerCode(int tower, const unsigned char *jump, unsigned char *out_jml)
{
    const uint32 at = TOWER_CODE + 20u * (uint32)(tower - 1);
    uint8 *p = RomPtr(at);
    const uint8 say[6] = {0x02, 0x1B, (uint8)TOWER_TEXT, (uint8)(TOWER_TEXT >> 8), 0x02, 0x1F};
    const uint8 end[3] = {0x02, 0xBC, 0x6B};
    memcpy(p, say, 6);
    memcpy(p + 6, jump, 10);
    memcpy(p + 16, end, 3);
    out_jml[0] = 0x5C;
    out_jml[1] = (uint8)at;
    out_jml[2] = (uint8)(at >> 8);
    out_jml[3] = (uint8)(at >> 16);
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

void TerraBoxPoll(void)
{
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
