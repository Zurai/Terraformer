/* The full pack, see terra_pack.h. */

#include "terra_pack.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_box.h"
#include "terra_msg.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_story.h"
#include "types.h"

/* + item - FIRST. In the save like those of terra_shop.c, behind terra_run.c's. */
#define FLAG_KEPT  0x7F0
#define FIRST      0x10
#define POTIONS    0x1B     /* one past the last he can have nine of */
#define END        0x60     /* what shares the 27 slots; $60-$79 do not exist */
#define ITEM_BOMB  0x48
#define ITEM_STAR  0x4C
#define ASIDE      0x7C8u   /* + potion - FIRST: how many are set aside; right behind the
                             * flags, before the number of the seed (terra_newgame.c) */
#define IN_HAND    0x648u
#define WAIT       60       /* frames: a save is all there by then */

/* Which potion goes first, and comes back last: those for good, Stardew, H.Water; the
 * bulbs and P. Cures a fight asks for. $15 is no item of the game. */
static const uint8 kOrder[POTIONS - FIRST] = {0x15, 0x17, 0x18, 0x19, 0x1A, 0x14, 0x16, 0x10, 0x11, 0x13, 0x12};
#define KINDS (int)(sizeof kOrder)

/* To be told: not at once, what gave it has a text of its own to come. */
enum { NOTHING, FOLLOWS, SET_ASIDE, BACK };
static uint8 s_tell[END - FIRST];
static int s_tell_wait;

/* The slot that was made free is for the item to come: a chest gives it only behind its text, and
 * asks again and again if a potion was faster. So long, in frames Ark can move, none comes back. */
#define HOLD 180
static int s_hold;

static void Tell(int item, int what)
{
    s_tell[item - FIRST] = (uint8)what;
    s_tell_wait = 0;
}

static uint8 *Aside(int potion) { return &g_ram[ASIDE + (unsigned)(potion - FIRST)]; }

static bool Shares(int item) { return item >= FIRST && item < END; }

static bool Room(int item)
{
    int used, total;
    const int have = TerraInvCount(item);
    if (have > 0)
        return have < 9;
    TerraInvSlots(item, &used, &total);
    return used < total;
}

/* The first in kOrder that is in the pack and not in his hand: its place there, else KINDS. */
static int First(void)
{
    int i = 0;
    while (i < KINDS && (TerraInvCount(kOrder[i]) == 0 || g_ram[IN_HAND] == kOrder[i]))
        i++;
    return i;
}

static void SetAside(int potion)
{
    *Aside(potion) = (uint8)(*Aside(potion) + TerraInvCount(potion));
    TerraInvSet(potion, 0);
    Tell(potion, SET_ASIDE);
}

bool TerraPackMakeRoom(uint16_t item)
{
    if (Room(item))
        return true;
    if (!TerraSeedActive() || !Shares(item) || TerraInvCount(item) > 0)
        return false;
    const int i = First();
    if (i == KINDS)
        return false;
    SetAside(kOrder[i]);
    s_hold = HOLD;
    return true;
}

bool TerraPackMakeRoomForGift(uint16_t item)
{
    if (TerraPackMakeRoom(item))
        return true;
    if (!TerraSeedActive() || item < FIRST || item >= POTIONS || TerraInvCount(item) < 9)
        return false;
    *Aside(item) = (uint8)(*Aside(item) + 1);
    TerraInvSet(item, 8);
    s_hold = HOLD;
    return true;
}

static int s_aside;         /* that potion */

const char *TerraPackAside(void)
{
    s_aside = 0;
    for (int i = 0; i < POTIONS - FIRST && !s_aside; i++)
        if (s_tell[i] == SET_ASIDE)
            s_aside = FIRST + i;
    return s_aside ? TerraItemName(s_aside) : NULL;
}

void TerraPackTold(void)
{
    if (s_aside)
        s_tell[s_aside - FIRST] = NOTHING;
    s_aside = 0;
}

const char *TerraPackWould(uint16_t item)
{
    if (!TerraSeedActive() || !Shares(item) || TerraInvCount(item) > 0 || Room(item))
        return NULL;
    const int i = First();
    return i == KINDS ? NULL : TerraItemName(kOrder[i]);
}

/* ---- the end of a gift's text --------------------------------------------- */

static const uint8 kTheirs[] = {0x02, 0x1C, 0x88, 0xE1, 0xDE};
static const uint8 kOurs[] = {0x02, 0x1C, (uint8)(TERRA_PACK_TAIL >> 16), (uint8)TERRA_PACK_TAIL,
                              (uint8)(TERRA_PACK_TAIL >> 8)};
#define TAIL_ROOM 64

static void Tail(const char *text)
{
    static const uint8 kClose[] = {0xD7, 0xD3};     /* as $88:DEE1 */
    uint8 code[TAIL_ROOM];
    const int len = text ? TerraStoryEncode(text, code, TAIL_ROOM) : 0;
    if (len > 0 && len <= TAIL_ROOM)
        memcpy(RomPtr(TERRA_PACK_TAIL), code, (size_t)len);
    else
        memcpy(RomPtr(TERRA_PACK_TAIL), kClose, sizeof kClose);
}

void TerraPackInit(void)
{
    static const uint32 kEnd[] = {      /* behind a COP 60 */
        0x89D42D, 0x8AD4BD, 0x8AF3E4, 0x8B806D, 0x8BD057, 0x8BE285, 0x8C8079, 0x8CA317, 0x8CCB05, 0x8CE03A,
        0x8CF8C0, 0x94AF37, 0x968330, 0x89ED9E, 0x8AB635, 0x8AC902, 0x8ADE25, 0x8AE88D, 0x8B87F1,
    };
    const bool on = TerraSeedActive();
    Tail(NULL);
    for (unsigned i = 0; i < sizeof kEnd / sizeof kEnd[0]; i++) {
        uint8 *at = RomPtr(kEnd[i]);
        if (!memcmp(at, kTheirs, sizeof kTheirs) || !memcmp(at, kOurs, sizeof kOurs))
            memcpy(at, on ? kOurs : kTheirs, sizeof kOurs);
        else
            fprintf(stderr, "[terra] pack: unexpected bytes at $%06X, left alone\n", (unsigned)kEnd[i]);
    }
}

void TerraPackGift(uint32_t site)
{
    Tail(NULL);
    const char *aside = TerraPackAside();
    const uint8 *at = RomPtr(site);
    if (!aside)
        return;
    for (int i = 6; i < 24; i++)
        if (!memcmp(at + i, kOurs, sizeof kOurs)) {
            char line[64];
            snprintf(line, sizeof line, "|%s/set aside for now.", aside);
            Tail(line);
            TerraPackTold();
            return;
        }
}

bool TerraPackKeep(uint16_t item)
{
    if (!Shares(item) || (TerraInvCount(item) > 0 && item >= POTIONS))
        return false;
    if (item < POTIONS)
        *Aside(item) = (uint8)(*Aside(item) + 1);
    else if (item != ITEM_STAR && !(item == ITEM_BOMB && TerraSeedBombs()))     /* those terra_star.c brings back */
        TerraSetFlag(FLAG_KEPT + item - FIRST, true);
    Tell(item, FOLLOWS);
    return true;
}

static void TellNext(void)
{
    static const char *const kText[] = {"", "Pack full: %s follows later", "Pack full: %s set aside for now",
                                        "Now in the pack: %s"};
    if (++s_tell_wait < 90)
        return;
    for (int i = 0; i < END - FIRST; i++) {
        char msg[96];
        if (!s_tell[i])
            continue;
        snprintf(msg, sizeof msg, kText[s_tell[i]], TerraItemName(FIRST + i));
        s_tell[i] = NOTHING;
        s_tell_wait = 0;
        TerraMsgItem(msg, 5000);
        return;
    }
}

/* One key item that waits. */
static bool KeyItem(void)
{
    for (int item = FIRST; item < END; item++) {
        if (!TerraFlag(FLAG_KEPT + item - FIRST))
            continue;
        if (item < POTIONS)                         /* a build before this one kept it so */
            *Aside(item) = (uint8)(*Aside(item) + 1);
        else if (TerraInvCount(item) == 0) {        /* else it came another way */
            if (!TerraPackMakeRoom((uint16_t)item) || !TerraInvSet(item, 1))
                continue;
            Tell(item, BACK);
        }
        TerraSetFlag(FLAG_KEPT + item - FIRST, false);
        return true;
    }
    return false;
}

/* One kind of potion back into the pack, the most wanted first: to its like, into a
 * free slot, or for one that is wanted less. */
static void Potion(void)
{
    for (int i = KINDS - 1; i >= 0; i--) {
        const int potion = kOrder[i], have = TerraInvCount(potion);
        int n = *Aside(potion);
        if (!n || have >= 9)
            continue;
        if (!Room(potion)) {
            const int less = First();
            if (less >= i)
                continue;
            SetAside(kOrder[less]);
        }
        if (n > 9 - have)
            n = 9 - have;
        if (!TerraInvSet(potion, have + n))
            continue;
        *Aside(potion) = (uint8)(*Aside(potion) - n);
        if (!have)
            Tell(potion, BACK);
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
    /* Not under an open menu or shop, they show the pack. */
    if (TerraBoxFreeFrames() < 12)
        return;
    TellNext();
    if (s_hold) {
        s_hold--;
        return;
    }
    if (++frames < WAIT)
        return;
    frames = 0;
    if (!KeyItem())
        Potion();
}
