/* The 16:9 picture (Settings > Graphics), see terra_wide.h.
 *
 * The PPU draws 342 columns instead of 256, or as many as fill the window. A sprite's place
 * has nine bits: with much more than 448 the two sides could not be told apart.
 * What the game itself has for them:
 *  - Rooms: the tile maps in the video memory are only 32 columns wide, but the whole room
 *    lies in the RAM ($7E:A000 and $7E:E000, tiles of 16x16, what they look like in
 *    $7E:2000 and $7E:3000). The margins are read from there.
 *  - The picture never shows more than the camera may see ($0874-$0878): at the edge of a
 *    room it slides instead, and what is no wider than the console's picture stays in the
 *    middle with black sides.
 *  - The world maps (mode 7) go on by themselves, only their window is cut at 8 and 247.
 *  - The third layer has the text and a black strip of 8 pixels at either side. It stays in
 *    the middle, without the strips.
 *  - The game leaves out what is not in its picture; its limits are moved (hooks below).
 * All other screens (title, menus, pictures of the story) keep their 256 columns.
 */

#include "terra_wide.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "cpu_state.h"
#include "desktop/config.h"
#include "desktop/display_aspect.h"
#include "mod_hook.h"
#include "snes/ppu.h"
#include "snes/snes.h"
#include "snes/ws_shadow.h"
#include "terra_tracker.h"
#include "types.h"

enum { NATIVE = 256, STRIP = 8 };
enum { BLACK_STRIP = 0x2820 };      /* the tile at the sides of the third layer */

static bool s_on;
static bool s_armed;
static int s_side = (TERRA_WIDE_WIDTH - NATIVE) / 2;     /* columns at either side of the console's */
static enum { PLAIN, ROOM, WORLD } s_scene;     /* of the last picture */

static bool On(void)
{
    static int forced = -2;
    if (forced == -2) {
        const char *env = getenv("TERRA_WIDE");     /* for tests: 0 or 1 */
        forced = env ? atoi(env) : -1;
    }
    return forced >= 0 ? forced != 0 : s_on;
}

void TerraWideSetEnabled(bool on) { s_on = on; }
bool TerraWideEnabled(void) { return On(); }

void TerraWidePrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h)
{
    if (!On()) {
        *frame_w = NATIVE;
        return;
    }
    int width = TERRA_WIDE_WIDTH;
    if (drawable_w > 0 && drawable_h > 0 && !g_config.ignore_aspect_ratio)
        width = SnesDisplayAspect_ComputeAdaptiveFrame(NATIVE, *frame_h, TERRA_WIDE_MOST,
                    (double)TerraTrackerRoom(drawable_w, drawable_h) / drawable_h,
                    SnesDisplayAspect_Clamp(g_config.display_aspect)).width;
    if (width < TERRA_WIDE_WIDTH)
        width = TERRA_WIDE_WIDTH;
    s_side = (width - NATIVE) / 2;
    *frame_w = width;
}

static int Word(uint32 at)
{
    return g_ram[at] | g_ram[at + 1] << 8;
}

/* ---- the room in the RAM ------------------------------------------------- */

typedef struct Plane {
    uint32 map, tiles;          /* in the RAM */
    int w, h;                   /* of the map, in tiles of 8x8 */
    int x, y;                   /* the left upper corner of the console's picture */
    int same, seen;             /* tiles in the picture that are as in the RAM */
    bool round;                 /* it begins again where it ends (a sky, water) */
    int missing;                /* tiles of the margins that the map does not have */
} Plane;

static Plane s_plane[2];        /* by layer of the PPU */

static uint16 Tile(const Plane *p, int tx, int ty)
{
    const uint32 at = p->map + 2u * (uint32)(ty / 2 * (p->w / 2) + tx / 2);
    const int tile = Word(at) & 0x1FF;
    return (uint16)Word(p->tiles + (uint32)tile * 8 + (ty & 1) * 4 + (tx & 1) * 2);
}

static WsShadowSource Source(void *context, uint32_t tx, uint32_t ty, uint16_t *entry)
{
    Plane *p = context;
    const int at = (int)tx * 8;
    if (p->round) {
        tx %= (uint32)p->w;
        ty %= (uint32)p->h;
    }
    if ((int)tx >= p->w || (int)ty >= p->h) {
        p->missing++;
        return kWsShadowMiss;
    }
    const int x = at - p->x;
    if (x >= STRIP && x + 8 <= NATIVE - STRIP)
        return kWsShadowMiss;           /* the game's own, it may have changed it */
    *entry = Tile(p, (int)tx, (int)ty);
    return kWsShadowOverride;
}

/* The world position of a layer: its camera, corrected by what the PPU has. */
static int Follow(int camera, int scroll)
{
    int d = (scroll - camera) & 0x3FF;
    if (d >= 0x200)
        d -= 0x400;
    return camera + d;
}

/* Which of the room's two maps the layer shows, false = none. */
static bool Find(int layer, Plane *p)
{
    const int base = PPU_bgTilemapAdr(g_ppu, layer);
    const int i = base == Word(0x836) ? 0 : base == Word(0x838) ? 1 : -1;
    if (i < 0 || PPU_bgTilemapWider(g_ppu, layer) || PPU_bigTiles(g_ppu, layer))
        return false;
    p->map = (uint32)Word(0x832 + i * 2);
    p->tiles = (uint32)Word(0x83A + i * 2);
    p->w = Word(0x826 + i * 2) / 8;
    p->h = Word(0x82A + i * 2) / 8;
    if (p->map < 0x2000 || p->tiles < 0x2000 || p->w < 32 || p->h < 28 || p->w > 512 || p->h > 512 ||
        p->map + (uint32)(p->w * p->h / 2) > 0x20000)
        return false;
    p->x = Follow((int16)Word(0x81E + i * 2), g_ppu->hScroll[layer]);
    p->y = Follow((int16)Word(0x822 + i * 2), g_ppu->vScroll[layer]);
    p->round = i == 1;
    if (p->round) {
        p->x = (p->x % (p->w * 8) + p->w * 8) % (p->w * 8);
        p->y = (p->y % (p->h * 8) + p->h * 8) % (p->h * 8);
    }
    /* Is that what it shows? */
    p->same = p->seen = p->missing = 0;
    if (p->x < 0 || p->y < 0)
        return true;
    for (int ty = p->y / 8 + 2; ty < p->y / 8 + 26 && ty < p->h; ty++)
        for (int tx = p->x / 8 + 2; tx < p->x / 8 + 30 && tx < p->w; tx++) {
            p->seen++;
            p->same += Tile(p, tx, ty) == g_ppu->vram[(base + (ty & 31) * 32 + (tx & 31)) & 0x7FFF];
        }
    return true;
}

/* How much of the room there is to see left and right of the console's picture. */
static void Sides(int x, int *left, int *right)
{
    int from = Word(0x874), to = Word(0x878);
    if (to <= from || x < from - 64 || x + NATIVE > to + 64)
        from = to = 0;
    const int l = x - from, r = to - (x + NATIVE);
    *left = *right = 0;
    if (l < 0 || r < 0)
        return;
    *left = l < s_side ? l : s_side;
    *right = r < s_side ? r : s_side;
    if (*left < s_side)
        *right = r < 2 * s_side - *left ? r : 2 * s_side - *left;
    else if (*right < s_side)
        *left = l < 2 * s_side - *right ? l : 2 * s_side - *right;
}

/* ---- the picture --------------------------------------------------------- */

static bool World(void)
{
    const int map = Word(0x47E);
    return (map == 2 || map == 3) && PPU_mode(g_ppu) == 7 && (g_ram[0x868] & 0x80);
}

static int s_letters;       /* sprites of the picture that stand still on the screen: the name of a town */

static void ThirdLayer(int shift)
{
    const uint16 *map = g_ppu->vram + PPU_bgTilemapAdr(g_ppu, 2);
    const bool strips = map[14 * 32] == BLACK_STRIP && map[14 * 32 + 31] == BLACK_STRIP;
    const int from = strips ? STRIP : 0, to = NATIVE - from;
    const PpuWsElasticSeg seg = {(int16_t)from, (int16_t)to, (int16_t)(from + shift), (int16_t)(to + shift)};
    PpuSetWidescreenBg3Widen(g_ppu, 1);     /* or the PPU keeps it where it was */
    PpuSetWidescreenLayerElasticBand(g_ppu, 2, 0, 240, &seg, 1);
    /* Its last line belongs to one more row, black in rooms with the strips: a line that
     * would end in the middle of the wide picture. */
    if (strips && !(g_ppu->vScroll[2] & 7) && map[28 * 32 + 16] == BLACK_STRIP) {
        static const PpuWsElasticSeg kNone = {0, 1, TERRA_WIDE_MOST * 2, TERRA_WIDE_MOST * 2 + 1};
        PpuSetWidescreenLayerElasticBand(g_ppu, 2, 0, NATIVE - 32, &seg, 1);
        PpuSetWidescreenLayerElasticBandSlot(g_ppu, 1, 2, NATIVE - 32, 240, &kNone, 1);
    } else {
        PpuSetWidescreenLayerElasticBandSlot(g_ppu, 1, 2, 0, 0, NULL, 0);
    }
    PpuSetWsHudOamBand(g_ppu, 224, 1, 255);
    PpuSetWsHudOamShift(g_ppu, (uint8_t)s_letters);
    PpuSetWsHudOamShiftRange2(g_ppu, 0, 0);     /* or it keeps those of the last picture that had it */
    /* The item in use is an object that goes along with the camera: 2x2 tiles. The curse
     * of death and its two digits come right after it. */
    for (int i = 0; i + 3 < 128; i++) {
        static const uint16 kAt[] = {0x1038, 0x1040, 0x1838, 0x1840};
        static const uint8 kTile[] = {0x6E, 0x6F, 0x7E, 0x7F};
        int k = 0;
        while (k < 4 && g_ppu->oam[(i + k) * 2] == kAt[k] && (g_ppu->oam[(i + k) * 2 + 1] & 0xFF) == kTile[k])
            k++;
        if (k == 4) {
            for (; k < 10 && i + k < 128; k++) {
                const int x = g_ppu->oam[(i + k) * 2] & 0xFF, y = g_ppu->oam[(i + k) * 2] >> 8;
                if (!((x == 32 || x == 40) && (y == 16 || y == 24)) && !((x == 32 || x == 39) && y == 32))
                    break;
            }
            PpuSetWsHudOamShiftRange2(g_ppu, (uint8_t)i, (uint8_t)k);
            break;
        }
    }
}

static void Arm(bool on)
{
    static const uint32 kHooks[] = {0x80E9BF, 0x80EA67, 0x80EB41, 0x80ECBA, 0x80EEA3, 0x80EF2E};
    if (on == s_armed)
        return;
    s_armed = on;
    for (int i = 0; i < (int)(sizeof kHooks / sizeof kHooks[0]); i++)
        snes_mod_hook_arm(kHooks[i], on);
}

void TerraWideBeginDraw(void)
{
    const bool on = On() && g_ppu->extraLeftRight == s_side;
    s_scene = PLAIN;
    if (!on) {
        Arm(false);
        return;
    }
    int left = 0, right = 0;
    bool plane[2] = {false, false};
    if (World()) {
        s_scene = WORLD;
        left = right = s_side;
    } else if (PPU_mode(g_ppu) == 1) {
        plane[0] = Find(0, &s_plane[0]);
        plane[1] = Find(1, &s_plane[1]);
        const int main = plane[0] && s_plane[0].map == (uint32)Word(0x832) ? 0 : 1;
        const Plane *p = &s_plane[main];
        if (plane[main] && p->map == (uint32)Word(0x832) && p->x >= 0 && p->y >= 0) {
            s_scene = ROOM;
            Sides(p->x, &left, &right);
        }
    }
    PpuSetWidescreenViewAnchor(g_ppu, true);
    PpuSetExtraSideSpace(g_ppu, left, right, 0);
    if (s_scene == ROOM && left + right) {
        for (int i = 0; i < 2; i++)
            if (plane[i] && s_plane[i].w > 32 && s_plane[i].x >= 0 && s_plane[i].y >= 0) {
                WsShadowSetWorld(i, (uint32)s_plane[i].x, (uint32)s_plane[i].y);
                WsShadowSetScroll(i, g_ppu->hScroll[i], g_ppu->vScroll[i]);
                WsShadowSetWorldProvider(i, Source, &s_plane[i], true);
            }
        ThirdLayer(s_side - g_ppu->extraFrameLeft);
    }
    WsShadowFrame(g_ppu);
    s_letters = Word(0x10CA0) / 4;      /* the list is of the next picture by now */
    Arm(s_scene != PLAIN);
}

/* The world map, line by line as snes_beam_frame_driver_draw_ppu_frame does it, but without
 * the window that cuts 8 pixels at either side: 0 and 255 are the edges of the wide picture. */
bool TerraWideDraw(void)
{
    if (s_scene != WORLD || !PpuPixelsRequested() || !ppu_rasterReplayReady())
        return false;
    ppu_rasterRenderBegin(g_ppu);
    for (int line = 1; line <= 224; line++) {
        ppu_rasterApplyLine(g_ppu, line - 1);
        const uint8 left = g_ppu->window2left, right = g_ppu->window2right;
        if (left == STRIP && right == NATIVE - 1 - STRIP) {
            g_ppu->window2left = 0;
            g_ppu->window2right = NATIVE - 1;
        }
        if (!g_snes->disableRender)
            ppu_renderRasterLine(g_ppu, line);
        g_ppu->window2left = left;
        g_ppu->window2right = right;
    }
    ppu_rasterRenderEnd(g_ppu);
    return true;
}

/* ---- what is in the picture (recomp/bank80.cfg) --------------------------- */

static void Margins(int *left, int *right)
{
    if (s_scene == WORLD)
        *left = *right = s_side;
    else
        Sides(Word(0x81E), left, right);
}

/* The three lists of objects: A = left edge in the picture, X = its place, $1C = how far
 * it reaches to the right. Carry clear: it is in the picture. */
uint32 TerraWideObject(CpuState *cpu, uint32 pc24)
{
    int left, right;
    (void)pc24;
    if (!cpu->_flag_C)
        return 0;
    Margins(&left, &right);
    if ((int16)cpu->A < NATIVE + right && (int16)(cpu->X + Word(cpu->D + 0x1Cu)) > -left)
        cpu->_flag_C = 0;
    return 0;
}

/* The parts they are made of: A = 16 + x. Carry clear: it gets a sprite. */
uint32 TerraWidePart(CpuState *cpu, uint32 pc24)
{
    int left, right;
    (void)pc24;
    if (!cpu->_flag_C)
        return 0;
    Margins(&left, &right);
    if ((int16)cpu->A >= -left - 16 && (int16)cpu->A < NATIVE + 16 + right)
        cpu->_flag_C = 0;
    return 0;
}

/* ---- developer ----------------------------------------------------------- */

static void Picture(const char *path)
{
    const uint32 w = (uint32)(g_ppu->renderPitch / 4), h = 224, size = w * h * 4;
    const uint32 v[] = {54 + size, 0, 54, 40, w, 0u - h, 1 | 32 << 16, 0, size, 0, 0, 0, 0};
    uint8 head[54] = {'B', 'M'};
    for (int i = 0; i < 13; i++)
        for (int k = 0; k < 4; k++)
            head[2 + i * 4 + k] = (uint8)(v[i] >> 8 * k);
    FILE *f = fopen(path, "wb");
    if (f) {
        fwrite(head, 1, sizeof head, f);
        fwrite(g_ppu->renderBuffer, 1, size, f);
        fclose(f);
    }
}

/* TERRA_WIDE_SHOTS=<folder>: a picture of every map (with TERRA_WARP_TOUR) once it has been
 * on the screen for a while, and next to it what was found out about the room.
 * TERRA_WIDE_EVERY=<n>: a picture every n frames instead. */
void TerraWideEndDraw(void)
{
    static const char *folder;
    static int map = -1, frames, every, count;
    char path[512];
    if (!folder) {
        folder = getenv("TERRA_WIDE_SHOTS");
        if (!folder)
            folder = "";
        const char *n = getenv("TERRA_WIDE_EVERY");
        every = n ? atoi(n) : 0;
    }
    if (!*folder || !g_ppu->renderBuffer)
        return;
    if (every) {
        if (++count % every == 0) {
            snprintf(path, sizeof path, "%s/%05d.bmp", folder, count);
            Picture(path);
        }
        return;
    }
    const int now = Word(0x47E);
    frames = now == map ? frames + 1 : 0;
    map = now;
    if (frames != 150)
        return;
    snprintf(path, sizeof path, "%s/%d.bmp", folder, map);
    Picture(path);
    snprintf(path, sizeof path, "%s/%d.txt", folder, map);
    FILE *f = fopen(path, "w");
    if (!f)
        return;
    fprintf(f, "scene %d mode %d left %d right %d area %d-%d", (int)s_scene, PPU_mode(g_ppu), g_ppu->extraLeftCur,
            g_ppu->extraRightCur, Word(0x874), Word(0x878));
    for (int i = 0; i < 2; i++)
        fprintf(f, " | plane%d map %X size %dx%d at %d,%d same %d of %d missing %d", i + 1, (unsigned)s_plane[i].map,
                s_plane[i].w, s_plane[i].h, s_plane[i].x, s_plane[i].y, s_plane[i].same, s_plane[i].seen, s_plane[i].missing);
    fprintf(f, "\n");
    fclose(f);
}
