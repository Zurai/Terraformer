/* The "Select Game" screen, see terra_select.h. */

#include "terra_select.h"

#include <stdio.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "snes/ppu.h"
#include "snes/snes.h"

/* In the ROM */
#define LOGO_TILES   0xF80000u  /* packed, $2000 bytes: 4bpp tiles, 16 to a row */
#define LOGO_COLORS  0xFD0EC5u  /* 16 words, the first one unused */
#define LETTERS      0xF68000u  /* see Letter() */

/* The save screen's layout in video memory: parchment on BG1 (tiles below
 * $80), text on BG3, scroll rods, title and quill as sprites. BG2 is on
 * nowhere and empty; its map is at word $3C00 and its tiles start at 0. */
#define MAP_WORD     0x3C00
#define FIRST_TILE   0x80
#define PAL_ROD      6          /* sprites that stay */

enum { W = 256, H = 224, COLS = W / 8, ROWS = H / 8 };
/* BG palettes 4 and 5; BG1 uses 0, 2 and 3. */
enum { PAL_TEXT = 4, PAL_LOGO = 5 };
enum { INK_WHITE = 1, INK_DARK, INK_GOLD, INK_BROWN, INK_YELLOW, INK_LIGHT };

#define RGB(r, g, b) (uint16)((r) >> 3 | (g) >> 3 << 5 | (b) >> 3 << 10)
static const uint16 kInks[16] = {
    [INK_WHITE] = RGB(255, 255, 255), [INK_DARK] = RGB(48, 48, 32),
    [INK_GOLD] = RGB(214, 189, 123),  [INK_BROWN] = RGB(90, 74, 33),
    [INK_YELLOW] = RGB(255, 222, 49), [INK_LIGHT] = RGB(214, 198, 156),
};

enum { LOGO_W = 160, LOGO_H = 72, LOGO_INK_W = 140, LOGO_INK_H = 52 };
static uint8 s_logo[LOGO_H][LOGO_W];
static uint8 s_canvas[H][W];    /* palette << 4 | colour, 0 = see through */
static uint16 s_vram[0x8000];

static uint8 Rom(uint32 addr)
{
    return *RomPtr(addr);
}

/* ── Title logo ────────────────────────────────────────────────────────── */

/* The game's packing ($86:83BE): flag bits from the top of a byte, mixed with
 * the data. 1 = a byte as it is, 00 = short copy, 01 = long copy. */
size_t TerraUnpack(uint32_t src, uint8_t *out, size_t size)
{
    size_t n = 0;
    int bits = 0, left = 0;
#define BIT() (left ? 0 : (bits = Rom(src++), left = 8), bits >> --left & 1)
    src += 3;   /* a flag and the unpacked size */
    out[n++] = Rom(src++);
    while (n < size) {
        int count, back;
        if (BIT()) {
            out[n++] = Rom(src++);
            continue;
        }
        if (BIT()) {
            const int word = Rom(src) << 8 | Rom(src + 1);
            src += 2;
            back = 0x2000 - (word >> 3);
            count = word & 7;
            if (count) {
                count += 2;
            } else {
                count = Rom(src++);
                if (!count)
                    break;
                count++;
            }
        } else {
            count = BIT() << 1;
            count |= BIT();
            count += 2;
            back = 0x100 - Rom(src++);
        }
        if ((size_t)back > n)
            break;
        for (; count && n < size; count--, n++)
            out[n] = out[n - back];
    }
#undef BIT
    return n;
}

/* On the title screen the logo is ten sprites of 32x32. */
static void LoadLogo(void)
{
    static bool done;
    static uint8 tiles[0x2000];
    static const struct { uint8 x, y, tile; } kSprites[] = {
        {128, 40, 0xC0}, {128, 8, 0x80}, {96, 32, 0x4C}, {96, 0, 0x0C}, {64, 32, 0x48},
        {64, 0, 0x08},   {32, 32, 0x44}, {32, 0, 0x04},  {0, 32, 0x40}, {0, 0, 0x00},
    };
    if (done)
        return;
    done = true;
    TerraUnpack(LOGO_TILES, tiles, sizeof tiles);
    for (int i = (int)(sizeof kSprites / sizeof *kSprites) - 1; i >= 0; i--) {
        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 32; x++) {
                const uint8 *t = tiles + (kSprites[i].tile + (y >> 3) * 16 + (x >> 3)) * 32 + (y & 7) * 2;
                const int bit = 7 - (x & 7);
                const int c = (t[0] >> bit & 1) | (t[1] >> bit & 1) << 1 | (t[16] >> bit & 1) << 2 |
                              (t[17] >> bit & 1) << 3;
                if (c)
                    s_logo[kSprites[i].y + y][kSprites[i].x + x] = (uint8)c;
            }
        }
    }
}

/* ── Canvas ────────────────────────────────────────────────────────────── */

static void Plot(int x, int y, int palette, int ink)
{
    if (x >= 0 && x < W && y >= 0 && y < H)
        s_canvas[y][x] = (uint8)(palette << 4 | ink);
}

/* One of the game's big letters, 16x16 with the shadow in it. Letter n is two
 * 4bpp tiles, one below the other; the planes are shadow and letter of the
 * left half, then of the right half, all inverted. */
static void Letter(int ch, uint16 ink[16], uint16 shadow[16])
{
    int code;
    if (ch >= '0' && ch <= '9')
        code = 0x63 + ch - '0';
    else if (ch == '-')
        code = 0x7C;
    else if (ch == '.')
        code = 0x7F;
    else if (ch == '!')
        code = 0x6D;
    else if (ch == ':')
        code = 0x6F;
    else if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z'))
        code = ch - 32;
    else
        code = 0;
    for (int y = 0; y < 16; y++) {
        const uint32 at = LETTERS + (uint32)code * 64 + (uint32)(y >> 3) * 32 + (uint32)(y & 7) * 2;
        shadow[y] = code ? (uint16)~(Rom(at) << 8 | Rom(at + 16)) : 0;
        ink[y] = code ? (uint16)~(Rom(at + 1) << 8 | Rom(at + 17)) : 0;
    }
    for (int y = 2; ch == '/' && y < 14; y++) {     /* not among them */
        ink[y] = (uint16)(0xC000u >> (13 - y) / 2);
        shadow[y] = (uint16)(ink[y] >> 1);
    }
}

int TerraText(int x, int y, const char *text, int color, int shade, TerraPlot plot)
{
    const int from = x;
    for (; *text; text++) {
        uint16 ink[16], shadow[16], all = 0;
        Letter((unsigned char)*text, ink, shadow);
        for (int i = 0; i < 16; i++)
            all |= ink[i];
        if (!all) {
            x += 6;
            continue;
        }
        int first = 0, last = 15;
        while (!(all & 0x8000u >> first))
            first++;
        while (!(all & 0x8000u >> last))
            last--;
        for (int row = 0; plot && row < 16; row++) {
            for (int col = first; col < 16; col++) {
                if (ink[row] & 0x8000u >> col)
                    plot(x + col - first, y + row, color);
                else if (shadow[row] & 0x8000u >> col)
                    plot(x + col - first, y + row, shade);
            }
        }
        x += last - first + 4;
    }
    return x - from - 3;
}

static void PlotText(int x, int y, int ink)
{
    Plot(x, y, PAL_TEXT, ink);
}

static void Centered(int y, const char *text, int color, int shade)
{
    TerraText((W - TerraText(0, 0, text, 0, 0, NULL)) / 2, y, text, color, shade, PlotText);
}

static void Arrow(int x, int y, int dir)
{
    for (int pass = 0; pass < 2; pass++) {  /* the shadow first */
        for (int i = 0; i < 9; i++) {
            for (int k = -i; k <= i; k++) {
                const int px = dir < 0 ? x + i : x + 8 - i;
                if (pass == 0)
                    Plot(px + 1, y + k + 1, PAL_TEXT, INK_DARK);
                else
                    Plot(px, y + k, PAL_TEXT, i == 8 || k == -i ? INK_YELLOW : INK_GOLD);
            }
        }
    }
}

static void Compose(const TerraSelectView *view)
{
    enum { LEFT = 48, RIGHT = 208, LOGO_Y = 84 };
    LoadLogo();
    memset(s_canvas, 0, sizeof s_canvas);
    Centered(24, "Select Game", INK_GOLD, INK_BROWN);

    const int x0 = (W - LOGO_INK_W) / 2 + view->slide;
    for (int y = 0; y < LOGO_INK_H; y++)   /* a stray dot below it */
        for (int x = 0; x < LOGO_W; x++)
            if (s_logo[y][x] && x0 + x >= LEFT && x0 + x < RIGHT)
                Plot(x0 + x, LOGO_Y + y, PAL_LOGO, s_logo[y][x]);

    const int swing = view->frame / 16 % 2;
    Arrow(34 - swing, LOGO_Y + 24, -1);
    Arrow(212 + swing, LOGO_Y + 24, 1);

    if (view->choice == TERRA_SELECT_NEW) {
        char line[64];
        Centered(140, "New Seed", INK_YELLOW, INK_DARK);
        snprintf(line, sizeof line, "Seed %.20s", view->seed[0] ? view->seed : "random");
        Centered(158, line, INK_LIGHT, INK_DARK);
    } else if (view->choice == TERRA_SELECT_CODE) {
        Centered(140, "Enter Seed", INK_YELLOW, INK_DARK);
        Centered(158, "with a code", INK_LIGHT, INK_DARK);
    } else {
        Centered(140, "Normal Game", INK_WHITE, INK_DARK);
    }
    Centered(182, view->choice == TERRA_SELECT_CODE ? "A Enter      B Back" : "A Start      B Back", INK_LIGHT, INK_DARK);
}

/* ── Picture ───────────────────────────────────────────────────────────── */

/* The canvas as BG2 tiles in a copy of video memory, and BG3 without text. */
static void BuildVram(const Ppu *ppu)
{
    memcpy(s_vram, ppu->vram, sizeof s_vram);
    int next = FIRST_TILE;
    for (int ty = 0; ty < ROWS; ty++) {
        for (int tx = 0; tx < COLS; tx++) {
            uint16 planes[16] = {0};
            int palette = 0;
            for (int y = 0; y < 8; y++) {
                for (int x = 0; x < 8; x++) {
                    const int c = s_canvas[ty * 8 + y][tx * 8 + x];
                    if (!c)
                        continue;
                    const int bit = 7 - x;
                    palette = c >> 4;
                    planes[y] |= (uint16)((c & 1) << bit | (c >> 1 & 1) << (bit + 8));
                    planes[y + 8] |= (uint16)((c >> 2 & 1) << bit | (c >> 3 & 1) << (bit + 8));
                }
            }
            uint16 entry = FIRST_TILE;  /* the first one stays empty */
            if (palette || next == FIRST_TILE) {
                entry = (uint16)(next | palette << 10 | 0x2000);
                memcpy(&s_vram[next * 16], palette ? planes : (uint16[16]){0}, 32);
                next++;
            }
            s_vram[MAP_WORD + ty * 32 + tx] = entry;
        }
    }
}

void TerraSelectDraw(const TerraSelectView *view)
{
    static uint16 cgram[0x100], oam[0x100];
    static uint8 high_oam[0x20];
    Ppu *ppu = g_ppu;

    if (!PpuPixelsRequested() || !ppu_rasterReplayReady())
        return;
    memcpy(cgram, ppu->cgram, sizeof cgram);
    memcpy(oam, ppu->oam, sizeof oam);
    memcpy(high_oam, ppu->highOam, sizeof high_oam);
    const uint16 *const render_vram = ppu->renderVram;

    Compose(view);
    ppu_rasterRenderBegin(ppu);
    for (int line = 1; line <= H; line++) {
        ppu_rasterApplyLine(ppu, line - 1);
        if (line == 1)
            BuildVram(ppu);

        const uint8 screen = ppu->screenEnabled[0];
        const uint16 scroll_x = ppu->hScroll[1], scroll_y = ppu->vScroll[1];
        ppu->renderVram = s_vram;
        ppu->screenEnabled[0] = (uint8)((screen & ~4) | 2);
        ppu->hScroll[1] = 0;
        ppu->vScroll[1] = 0x3FF;    /* the first visible line is line 1 */
        for (int i = 1; i < 16; i++) {
            ppu->cgram[PAL_TEXT * 16 + i] = kInks[i];
            ppu->cgram[PAL_LOGO * 16 + i] =
                (uint16)(Rom(LOGO_COLORS + 2u * i) | Rom(LOGO_COLORS + 2u * i + 1) << 8);
        }
        for (int i = 0; i < 128; i++)
            if ((ppu->oam[i * 2 + 1] >> 9 & 7) != PAL_ROD)
                ppu->oam[i * 2] = (uint16)((ppu->oam[i * 2] & 0xFF) | 0xF000);  /* below the picture */

        if (!g_snes->disableRender)
            ppu_renderRasterLine(ppu, line);
        ppu->screenEnabled[0] = screen;
        ppu->hScroll[1] = scroll_x;
        ppu->vScroll[1] = scroll_y;
    }
    ppu->renderVram = render_vram;
    ppu_rasterRenderEnd(ppu);
    memcpy(ppu->cgram, cgram, sizeof cgram);
    memcpy(ppu->oam, oam, sizeof oam);
    memcpy(ppu->highOam, high_oam, sizeof high_oam);
}
