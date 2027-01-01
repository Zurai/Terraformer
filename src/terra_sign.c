/* See terra_sign.h. While a map loads, the game puts a pointer to its name into $7F:0806
 * ($C0:F4AC; the bank in $7F:0808), and the script at $85:8008 shows it, one sprite of 16x16
 * for each letter. It has tiles for 8 of them and no more, so the levels are no sprites of
 * the game: they are laid over the picture among its sprites. Each of their letters goes the
 * way of one of the name. */
#include "terra_sign.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "snes/ppu.h"
#include "terra_places.h"
#include "terra_seed.h"
#include "terra_story.h"

#define SIGN_TEXT 0x95F010u     /* unused bytes ($FF) up to $95:F2BC */
#define SIGN_ROOM 16
#define NAME_END  0xD4
#define POINTER   0x10806u      /* in g_ram: offset, then the bank */
#define FONT      0xB68000u     /* 16x16 in 2 bits, 64 bytes each */
#define FIRST     0x34B0        /* the first letter's sprite: tile $0B0, palette 2, in front */
#define SLOTS     8             /* then the tiles begin again */
#define PALETTE   (0x80 + 2 * 16)
#define MIDDLE    128
#define STEP      12            /* from one letter to the next */
#define TOP       48            /* where the name comes to rest */
#define BELOW     18
#define LETTER    16

static bool s_on = true;

void TerraSignInstall(void)
{
    /* Before, the levels came after the name as a text of their own, and a save state may
     * still point there. */
    memset(RomPtr(SIGN_TEXT), NAME_END, SIGN_ROOM);
}

void TerraSignSetLevels(bool on)
{
    s_on = on;
}

typedef struct Letter {
    uint8 code;
    int x;                      /* at rest */
} Letter;

static int Spread(const uint8 *text, Letter *out)
{
    int chars = 0, n = 0;
    while (chars < SIGN_ROOM && text[chars] < 0x80)
        chars++;
    for (int i = 0; i < chars; i++)
        if (text[i] != ' ')
            out[n++] = (Letter){text[i], MIDDLE - chars * STEP / 2 + i * STEP};
    return n;
}

/* A line of one of the four tiles of a letter: bit 0 of the colors, then bit 1. Color 3 is none. */
static uint16 Line(uint8 code, int tile, int y)
{
    const uint8 *p = RomPtr(FONT + code * 64u) + tile * 16 + y * 2;
    return (uint16)((p[0] & ~p[1]) | (p[1] & ~p[0]) << 8);
}

/* Is it this letter that the game has put there? */
static bool Shows(int tile, uint8 code)
{
    const uint16 *v = g_ppu->vram + ((g_ppu->obsel & 7) << 13) + tile * 16;
    for (int t = 0; t < 4; t++)
        for (int y = 0; y < 8; y++) {
            const uint16 *at = v + ((t & 1) + (t >> 1) * 16) * 16 + y;
            if (at[0] != Line(code, t, y) || at[8])
                return false;
        }
    return true;
}

static void Draw(uint8 code, uint16 *out)
{
    for (int y = 0; y < LETTER; y++)
        for (int x = 0; x < LETTER; x++) {
            const uint16 line = Line(code, (y >> 3) * 2 + (x >> 3), y & 7);
            const int bit = 7 - (x & 7), color = (line >> bit & 1) | (line >> (bit + 8) & 1) << 1;
            out[y * LETTER + x] = color ? g_ppu->cgram[PALETTE + color] | 0x8000 : 0;
        }
}

void TerraSignBeginDraw(void)
{
    static uint16 pixels[SIGN_ROOM][LETTER * LETTER];
    static PpuExtraObject objects[SIGN_ROOM];
    const uint8 *p = g_ram + POINTER;
    int from, to, count = 0;
    Letter name[SIGN_ROOM], level[SIGN_ROOM];

    PpuSetExtraObjects(g_ppu, NULL, 0);
    if (!s_on || !p[2] || p[1] < 0x80)
        return;
    int slot_of[SIGN_ROOM];
    memset(slot_of, -1, sizeof slot_of);
    int names = -1;
    for (int slot = 0; slot < 128; slot++) {
        const int k = g_ppu->oam[slot * 2 + 1] - FIRST;
        if (k < 0 || k >= SLOTS * 2 || k & 1)
            continue;
        if (names < 0)
            names = Spread(RomPtr(p[0] | p[1] << 8 | (uint32)p[2] << 16), name);
        for (int i = k / 2; i < names; i += SLOTS)
            if (Shows(0xB0 + k, name[i].code)) {
                slot_of[i] = slot;
                break;
            }
    }
    if (names < 1 || !TerraSeedLevels(TerraPlaceAreaOf(g_ram[0x47E] | g_ram[0x47F] << 8), &from, &to))
        return;
    char text[16];
    uint8 code[SIGN_ROOM + 1];
    memset(code, NAME_END, sizeof code);
    snprintf(text, sizeof text, "Lv %d-%d", from, to);
    const int len = TerraStoryEncode(text, code, SIGN_ROOM);
    if (len < 1 || len > SIGN_ROOM)
        return;
    code[len - 1] = NAME_END;
    const int levels = Spread(code, level);
    /* A wide picture at the edge of a room is not centered on the game's; its own letters
     * are moved by the PPU (terra_wide.c). */
    const int wide = g_ppu->wsHudOamSlots ? (int)g_ppu->extraLeftRight - g_ppu->extraFrameLeft : 0;
    for (int i = 0; i < levels; i++) {
        const int like = i * names / levels, slot = slot_of[like];
        if (slot < 0)
            continue;
        int x = g_ppu->oam[slot * 2] & 0xFF, y = g_ppu->oam[slot * 2] >> 8;
        if (g_ppu->highOam[slot >> 2] >> ((slot & 3) * 2) & 1)
            x -= x < LETTER * 8 ? -256 : 256;
        if (y >= 240)
            y -= 256;
        /* They come from the same place above and part on the way down. */
        const int apart = (y + LETTER) * BELOW / (TOP + LETTER);
        Draw(level[i].code, pixels[i]);
        objects[count++] = (PpuExtraObject){
            .x = x - name[like].x + level[i].x + wide,
            .y = y + (apart > 0 ? apart : 0),
            .width = LETTER, .height = LETTER, .stride = LETTER,
            .priority = 3, .oamSlot = (uint8)slot, .order = (uint32)i + 1,
            .pixels = pixels[i],
        };
    }
    PpuSetExtraObjects(g_ppu, objects, (size_t)count);
}

void TerraSignEndDraw(void)
{
    PpuSetExtraObjects(g_ppu, NULL, 0);
}
