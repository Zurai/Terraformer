/* "Save and quit" in the pause, see terra_pause.h. */

#include "terra_pause.h"

#include <stdio.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "mod_hook.h"
#include "snes/ppu.h"
#include "snes_osd.h"
#include "terra_box.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_select.h"
#include "terra_state.h"
#include "terra_story.h"

#define PC_PAUSED       0x808275u   /* each frame of the pause, A = buttons; Start ends it */

#define PAD_DOWN        0x0454u     /* buttons held and not yet dealt with */
#define PAD_HELD        0x0456u     /* both pads, as $4218 has them */
#define PAD_DONE        0x045Au     /* left out of PAD_DOWN until let go */
enum { PAD_A = 0x0080, PAD_DOWNWARD = 0x0400, PAD_UPWARD = 0x0800, PAD_START = 0x1000, PAD_SELECT = 0x2000 };

#define MAP_NEXT        0x047Cu
#define HP              0x065Du
#define SHIP_AND_BIRD   0x0F2       /* + 1: Ark is on board, Ark flies */
#define FLAG_BOX_SHUT   0x0FF       /* no menu: a fight or a scene */
#define FLAG_BERUGA     0x196       /* the finale: no way back to it */

static bool s_enabled = true, s_stay;

/* ---- the save, as $8D:A6FB writes it ------------------------------------- */

#define SLOT            0x0496u     /* of this game, 0-2 */
#define SLOTS           3
#define SLOT_AT(n)      (0x100 + (n) * 0x500)
#define SLOT_LAST       0x1FFE      /* the slot saved to last */
#define COPY            0x1000      /* every save is there twice */
#define PART_1          0x200       /* $0600 */
#define PART_2          0x2FA       /* $7F:8000 */
#define SUMMED          (PART_1 + PART_2)
#define SAVE_SIZE       (SUMMED + 4)
#define SEED_NUMBER     0x1D3       /* $07D3, terra_newgame.c */

static int Word(const uint8 *p)
{
    return p[0] | p[1] << 8;
}

static void PutWord(uint8 *p, int v)
{
    p[0] = (uint8)v;
    p[1] = (uint8)(v >> 8);
}

static void Sums(const uint8 *save, uint16 *sum, uint16 *mix)
{
    *sum = *mix = 0x5236;
    for (int i = 0; i < SUMMED; i += 2) {
        *sum = (uint16)(*sum + Word(save + i));
        *mix = (uint16)(*mix ^ Word(save + i));
    }
}

/* 0: nothing there, 1: a save of this seed, -1: of another game. */
static int Holds(int slot)
{
    uint16 sum, mix;
    const uint8 *save = g_sram + SLOT_AT(slot);
    Sums(save, &sum, &mix);
    if (sum != Word(save + SUMMED) || mix != Word(save + SUMMED + 2))
        return 0;
    return memcmp(save + SEED_NUMBER, g_ram + 0x600 + SEED_NUMBER, 4) == 0 ? 1 : -1;
}

/* A save state may come from another game than the one now in its slot. That
 * one stays: another slot of this seed, else an empty one, else -1. */
static int FindSlot(void)
{
    const int own = Word(g_ram + SLOT);
    if (!g_sram || g_sram_size < 0x2000)
        return -1;
    if (own < SLOTS && Holds(own) >= 0)
        return own;
    for (int want = 1; want >= 0; want--)
        for (int i = 0; i < SLOTS; i++)
            if (Holds(i) == want)
                return i;
    return -1;
}

static bool Save(void)
{
    uint16 sum, mix;
    const int slot = FindSlot();
    if (slot < 0)
        return false;
    uint8 *save = g_sram + SLOT_AT(slot);
    PutWord(g_ram + SLOT, slot);
    PutWord(g_sram + SLOT_LAST, slot);
    memcpy(save, g_ram + 0x600, PART_1);
    memcpy(save + PART_1, g_ram + 0x18000, PART_2);
    Sums(save, &sum, &mix);
    PutWord(save + SUMMED, sum);
    PutWord(save + SUMMED + 2, mix);
    memcpy(save + COPY, save, SAVE_SIZE);
    return RtlWriteSram() != 0;     /* now, not only when the program ends */
}

/* ---- the way back -------------------------------------------------------- */

#define ARRIVED_FRAMES  20
#define GIVE_UP_FRAMES  1800

static enum { IDLE, ASKED, LEAVING } s_state;
static TerraStart s_start;
static int s_frames, s_there;
static int s_busy;          /* frames since Ark could last walk */

/* The game darkens the picture a few frames before its pause asks for buttons,
 * and nobody walks in the dark. */
#define DARKENING       6

static bool Allowed(void)
{
    const int map = TerraMapsCurrent();
    const bool world = map == 2 || map == 3 || map == 5;
    return s_state == IDLE && TerraStoryCanWarp() && !Word(g_ram + MAP_NEXT) && Word(g_ram + HP) &&
           !TerraFlag(FLAG_BOX_SHUT) && !TerraFlag(FLAG_BERUGA) && (world || s_busy <= DARKENING);
}

static void Leave(void)
{
    s_state = IDLE;
    if (FindSlot() < 0) {
        snes_osd_push("Not saved: all three saves belong to other games", 6000);
        return;
    }
    if (!TerraStoryStart(&s_start))
        return;
    TerraSetFlag(SHIP_AND_BIRD, false);
    TerraSetFlag(SHIP_AND_BIRD + 1, false);
    TerraMapsWarpToAt(s_start.map, s_start.x, s_start.y, s_start.dir, s_start.b490);
    s_state = LEAVING;
    s_frames = s_there = 0;
}

static void Arrive(void)
{
    /* Before a reset nobody has to see the place: still dark is fine. */
    const bool there = !TerraMapsWarping() && !Word(g_ram + MAP_NEXT) && TerraMapsCurrent() == s_start.map &&
                       (!s_stay || (g_ppu->inidisp & 0x8F) == 0x0F);
    s_there = there ? s_there + 1 : 0;
    if (s_there >= (s_stay ? ARRIVED_FRAMES : 1)) {
        s_state = IDLE;
        TerraStoryPlaceStart(&s_start);
        if (!Save()) {
            snes_osd_push("The game could not be saved!", 6000);     /* and no reset */
            return;
        }
        snes_osd_push(s_stay ? "Saved. Back at the start." : "Saved", 4000);
        if (!s_stay)
            RtlReset(1);
    } else if (++s_frames > GIVE_UP_FRAMES) {
        s_state = IDLE;
        snes_osd_push("The game could not be saved!", 6000);
    }
}

/* ---- the menu ------------------------------------------------------------ */

static int s_shown;         /* > 0: the game is paused */
static bool s_can, s_quit;  /* the second line is there to choose, is chosen */
static bool s_select;       /* Select is held, and nothing else was with it */
static int s_held;

uint32 TerraPauseFrame(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (!s_enabled || !TerraSeedActive())
        return 0;
    const int held = Word(g_ram + PAD_HELD);
    if (!s_shown) {
        s_can = Allowed();
        s_quit = s_select = false;
        s_held = held;
    }
    s_shown = 2;
    /* Select + R and Select + R3 are for save states: only Select by itself,
     * and once it is let go. */
    const int fresh = held & ~s_held;
    bool leave = s_select && !held;
    s_select = held == PAD_SELECT && (s_select || fresh == PAD_SELECT);
    s_held = held;

    const int pad = Word(g_ram + PAD_DOWN) & (PAD_A | PAD_UPWARD | PAD_DOWNWARD | PAD_SELECT);
    PutWord(g_ram + PAD_DONE, Word(g_ram + PAD_DONE) | pad);
    if (pad & (PAD_UPWARD | PAD_DOWNWARD))
        s_quit = s_can && !s_quit;
    if (pad & PAD_A) {
        leave = leave || s_quit;
        cpu->A |= PAD_START;        /* on it goes, either way */
    }
    if (leave && s_can) {
        cpu->A |= PAD_START;
        s_state = ASKED;
    }
    return 0;
}

static void Plot(int x, int y, int color)
{
    Ppu *ppu = g_ppu;
    x += ppu->extraLeftRight;       /* the middle of the screen, also where a wide picture slides */
    if (y < 0 || y >= 224 || x < 0 || (size_t)(x + 1) * 4 > ppu->renderPitch)
        return;
    uint8 *p = ppu->renderBuffer + (size_t)y * ppu->renderPitch + (size_t)x * 4;
    p[0] = (uint8)color;
    p[1] = (uint8)(color >> 8);
    p[2] = (uint8)(color >> 16);
    p[3] = 0xFF;
}

enum { GOLD = 0xFFDE31, WHITE = 0xFFFFFF, LIGHT = 0xD6C69C, GREY = 0x707078, SHADE = 0x302810, PANEL = 0x181820 };
enum { LEFT = 56, RIGHT = 200, TOP = 72, BOTTOM = 146 };

void TerraPauseDraw(void)
{
    if (!s_shown || !PpuPixelsRequested() || !g_ppu->renderBuffer)
        return;
    for (int y = TOP; y < BOTTOM; y++)
        for (int x = LEFT; x < RIGHT; x++)
            Plot(x, y, x == LEFT || x == RIGHT - 1 || y == TOP || y == BOTTOM - 1 ? LIGHT : PANEL);
    TerraText((256 - TerraText(0, 0, "Pause", 0, 0, NULL)) / 2, TOP + 6, "Pause", GOLD, SHADE, Plot);
    TerraText(LEFT + 24, TOP + 30, "Continue", WHITE, SHADE, Plot);
    TerraText(LEFT + 24, TOP + 50, "Save and quit", s_can ? WHITE : GREY, SHADE, Plot);
    for (int i = 0; i < 6; i++)
        for (int k = -i; k <= i; k++)
            Plot(LEFT + 16 - i, TOP + (s_quit ? 58 : 38) + k, GOLD);
}

/* ---- host ---------------------------------------------------------------- */

void TerraPausePoll(void)
{
    if (s_shown)
        s_shown--;
    s_busy = TerraBoxFreeFrames() > 0 ? 0 : s_busy < 1000 ? s_busy + 1 : s_busy;
    if (s_state == ASKED && !s_shown)
        Leave();
    else if (s_state == LEAVING)
        Arrive();
}

void TerraPauseStateLoaded(void)
{
    s_state = IDLE;
    s_shown = 0;
    s_busy = 1000;
}

void TerraPauseSetEnabled(bool on)
{
    s_enabled = on;
}

void TerraPauseSetStay(bool on)
{
    s_stay = on;
}

void TerraPauseInstall(void)
{
    snes_mod_hook_arm(PC_PAUSED, true);
}
