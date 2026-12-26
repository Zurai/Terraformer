/* The full pack, see terra_pack.h. */

#include "terra_pack.h"

#include <stdio.h>

#include "terra_box.h"
#include "terra_msg.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_state.h"

/* + item - FIRST. In the save like those of terra_shop.c, behind terra_run.c's. */
#define FLAG_KEPT  0x7F0
#define FIRST      0x10
#define END        0x60     /* what shares the 27 slots; $60-$79 do not exist */
#define ITEM_BOMB  0x48
#define ITEM_STAR  0x4C
#define POTIONS    0x1A     /* the last he can have more than one of */
#define WAIT       60       /* frames: a save is all there by then */

/* To be told: not at once, what gave it has a text of its own to come. */
static bool s_tell[END - FIRST];
static int s_tell_wait;

bool TerraPackRoom(uint16_t item)
{
    int used, total;
    const int have = TerraInvCount(item);
    if (have > 0)
        return have < 9;
    TerraInvSlots(item, &used, &total);
    return used < total;
}

bool TerraPackKeep(uint16_t item)
{
    if (item < FIRST || item >= END || TerraInvCount(item) > 0)
        return false;
    if (item != ITEM_STAR && !(item == ITEM_BOMB && TerraSeedBombs()))      /* those terra_star.c brings back */
        TerraSetFlag(FLAG_KEPT + item - FIRST, true);
    s_tell[item - FIRST] = true;
    s_tell_wait = 0;
    return true;
}

static void Tell(void)
{
    if (++s_tell_wait < 90 || TerraBoxFreeFrames() < 12)
        return;
    for (int i = 0; i < END - FIRST; i++) {
        char msg[96];
        if (!s_tell[i])
            continue;
        s_tell[i] = false;
        s_tell_wait = 0;
        snprintf(msg, sizeof msg, "Pack full: %s follows later", TerraItemName(FIRST + i));
        TerraMsgItem(msg, 5000);
        return;
    }
}

void TerraPackPoll(void)
{
    static int frames;
    if (!TerraRunPlaying()) {
        frames = 0;
        return;
    }
    Tell();
    if (++frames < WAIT)
        return;
    frames = 0;
    for (int item = FIRST; item < END; item++) {
        if (!TerraFlag(FLAG_KEPT + item - FIRST))
            continue;
        if (item > POTIONS && TerraInvCount(item) > 0) {    /* it came another way */
            TerraSetFlag(FLAG_KEPT + item - FIRST, false);
            continue;
        }
        if (!TerraPackRoom((uint16_t)item) || !TerraInvSet(item, TerraInvCount(item) + 1))
            continue;
        TerraSetFlag(FLAG_KEPT + item - FIRST, false);
        s_tell[item - FIRST] = false;
        char msg[96];
        snprintf(msg, sizeof msg, "Now in the pack: %s", TerraItemName(item));
        TerraMsgItem(msg, 5000);
        return;     /* the next one a second later */
    }
}
