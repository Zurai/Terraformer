/* The seed of each save and the "Select Game" screen, see terra_newgame.h. */

#include "terra_newgame.h"

#include <stdio.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "snes_osd.h"
#include "terra_maps.h"
#include "terra_maptracker.h"
#include "terra_seed.h"
#include "terra_select.h"
#include "terra_shop.h"
#include "terra_story.h"
#include "terra_revive.h"
#include "terra_run.h"
#include "terra_gear.h"
#include "terra_skip.h"
#include "terra_quest.h"
#include "terra_star.h"
#include "terra_bridge.h"
#include "terra_pack.h"
#include "terra_flower.h"
#include "terra_grave.h"
#include "terra_king.h"
#include "terra_tower.h"
#include "terra_town.h"
#include "terra_ui.h"

#define SEED_NUMBER      0x07D3u    /* 4 bytes, then a check word */
#define MAP_SAVE_SCREEN  4

#define PC_IDLE   0x81C0u   /* each frame while the list of saves is shown */
#define PC_LEAVE  0x81DEu   /* end of that frame */
#define PC_SOUND  0x81ECu   /* plays sound A, then the same */
#define PC_NEW    0x822Fu   /* a new game: clears the saved part of RAM */
#define PC_READY  0x8232u   /* that is done, or a save was loaded */

#define PAD_DOWN  0x0454u   /* buttons held and not yet dealt with */
#define PAD_DONE  0x045Au   /* left out of the above until let go */
enum { PAD_A = 0x0080, PAD_RIGHT = 0x0100, PAD_LEFT = 0x0200, PAD_START = 0x1000, PAD_B = 0x8000 };
enum { SOUND_CURSOR = 0x22, SOUND_BACK = 0x24 };

static enum { IDLE, WAITING, CHOSEN } s_state;
static uint32 s_choice;

/* The "Select Game" screen. The line under the cursor is kept for next time. */
static int s_pick;             /* TERRA_SELECT_... */
static int s_slide;
static unsigned s_frame;

static uint16 CheckWord(uint32 id)
{
    return (uint16)(id ^ (id >> 16) ^ 0x5254u);
}

/* False while the bytes make no sense, e.g. when only half of them are
 * loaded yet. */
static bool ReadNumber(uint32 *id)
{
    const uint8 *p = g_ram + SEED_NUMBER;
    const uint16 check = (uint16)(p[4] | p[5] << 8);
    *id = (uint32)p[0] | (uint32)p[1] << 8 | (uint32)p[2] << 16 | (uint32)p[3] << 24;
    return *id ? check == CheckWord(*id) : check == 0;
}

static void WriteNumber(uint32 id)
{
    uint8 *p = g_ram + SEED_NUMBER;
    const uint16 check = id ? CheckWord(id) : 0;
    for (int i = 0; i < 4; i++)
        p[i] = (uint8)(id >> (8 * i));
    p[4] = (uint8)check;
    p[5] = (uint8)(check >> 8);
}

static void Announce(void)
{
    char msg[160];
    if (TerraSeedActive() && TerraSeedBadLines())
        snprintf(msg, sizeof msg, "%s is damaged: %d lines cannot be read!", TerraSeedPath(), TerraSeedBadLines());
    else if (TerraSeedActive())
        snprintf(msg, sizeof msg, "Randomizer, seed %s", TerraSeedName());
    else if (TerraSeedId())
        snprintf(msg, sizeof msg, "%s is missing: this game is not randomized!", TerraSeedPath());
    else
        snprintf(msg, sizeof msg, "Normal game");
    const bool fine = TerraSeedActive() ? !TerraSeedBadLines() : !TerraSeedId();
    snes_osd_push(msg, fine ? 4000 : 12000);
}

/* The buttons pressed since the last call, as the save screen's own $87:8D2F
 * but without its repeat of a held direction. */
static uint16 TakePresses(void)
{
    const uint8 low = g_ram[PAD_DOWN], high = g_ram[PAD_DOWN + 1];
    g_ram[PAD_DONE] |= low;
    g_ram[PAD_DONE + 1] |= high;
    return (uint16)(low | high << 8);
}

void TerraNewGameApplySeed(void)
{
    MapTrackerRomChanges();     /* its thread reads the ROM */
    TerraStoryInit();
    TerraTowerInit();
    TerraReviveInit();
    TerraStarInit();
    TerraBridgeInit();
    TerraPackInit();
    TerraKingInit();
    TerraFlowerInit();
    TerraGraveInit();
    TerraShopInit();
    TerraGearInit();
    TerraSkipInit();
    TerraQuestInit();
    TerraTownInit();
    TerraRunInit();
}

void TerraNewGamePoll(void)
{
    uint32 id;
    if (s_state != IDLE && TerraMapsCurrent() != MAP_SAVE_SCREEN)
        s_state = IDLE;     /* a save state took the player elsewhere */
    if (TerraSeedFixed() || !ReadNumber(&id) || id == TerraSeedId())
        return;
    TerraRunFlush();        /* still into the file of the seed before */
    TerraSeedSelect(id);
    TerraNewGameApplySeed();
    if (id)
        Announce();
}

bool TerraNewGameWaiting(void)
{
    return s_state == WAITING;
}

void TerraNewGameStart(uint32 seed_id)
{
    if (s_state != WAITING)
        return;
    s_choice = seed_id;
    s_state = CHOSEN;
}

void TerraNewGameStateLoaded(void)
{
    s_state = IDLE;
    TerraNewGamePoll();
}

bool TerraNewGameDraw(void)
{
    if (s_state != WAITING)
        return false;
    const TerraSelectView view = {
        .choice = s_pick, .slide = s_slide, .frame = s_frame, .seed = TerraUiSeedName(),
    };
    TerraSelectDraw(&view);
    return true;
}

void TerraNewGameAdopt(uint32 seed_id)
{
    WriteNumber(seed_id);
    TerraNewGamePoll();
}

uint32 TerraNewGameIdle(CpuState *cpu, uint32 pc24)
{
    const uint32 bank = pc24 & 0xFF0000u;
    if (s_state == IDLE)
        return 0;
    const uint16 pad = TakePresses();
    s_frame++;
    s_slide = s_slide * 3 / 4;
    if (s_state == WAITING) {
        if (pad & (PAD_LEFT | PAD_RIGHT)) {
            s_pick = (s_pick + (pad & PAD_LEFT ? TERRA_SELECTS - 1 : 1)) % TERRA_SELECTS;
            s_slide = pad & PAD_LEFT ? -80 : 80;
            cpu->A = SOUND_CURSOR;
            return bank | PC_SOUND;
        }
        if (pad & PAD_B) {
            s_state = IDLE;
            cpu->A = SOUND_BACK;
            return bank | PC_SOUND;
        }
        if (pad & (PAD_A | PAD_START)) {
            if (s_pick == TERRA_SELECT_NORMAL)
                TerraNewGameStart(0);
            else if (s_pick == TERRA_SELECT_CODE)
                TerraUiEnterSeed();
            else
                TerraUiStartRandomizer();   /* says so itself if it fails */
        }
    }
    return bank | (s_state == CHOSEN ? PC_NEW : PC_LEAVE);
}

uint32 TerraNewGameAsk(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    if (TerraSeedFixed() || s_state == CHOSEN)
        return 0;
    s_state = WAITING;
    s_slide = 0;
    s_frame = 0;
    return (pc24 & 0xFF0000u) | PC_LEAVE;
}

uint32 TerraNewGameReady(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    (void)pc24;
    if (TerraSeedFixed())
        return 0;
    const bool chosen = s_state == CHOSEN;
    if (chosen)
        WriteNumber(s_choice);
    s_state = IDLE;
    const uint32 before = TerraSeedId();
    TerraNewGamePoll();
    if (chosen)
        TerraRunReset();
    if (TerraSeedId() == before || !TerraSeedId())
        Announce();     /* else the poll did */
    return 0;
}

void TerraNewGameInstall(void)
{
    snes_mod_hook_arm(0x870000u | PC_IDLE, true);
    snes_mod_hook_arm(0x870000u | PC_NEW, true);
    snes_mod_hook_arm(0x870000u | PC_READY, true);
}
