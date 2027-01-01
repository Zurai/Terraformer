/* The rich man's grave in Louran, see terra_grave.h. */

#include "terra_grave.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_box.h"
#include "terra_gear.h"
#include "terra_gift.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_state.h"
#include "terra_story.h"
#include "types.h"

#define FLAG_ADVICE   0x22C     /* he takes it to his grave */
#define FLAG_TAKEN    0x22E     /* the grave is empty */
#define ITEM_BULB     0x11

/* In a part of bank $98 that nothing uses. */
#define CODE          0x98F120u
#define CODE_SIZE     0x180
#define LOW(a)        (uint8)(a), (uint8)((a) >> 8)

/* "Something gleamed in the grave", the 500 Gems and $22E. */
#define FOUND         0x89C99Au
/* From here on the stone waits for Ark; after a pause of ours it would not any more. */
#define LISTENS       0x89C98Du
static const uint8 kFound[4] = {0x02, 0x1B, 0xB1, 0xC9}, kToCode[4] = {0x5C, LOW(CODE), (uint8)(CODE >> 16)};

static bool s_on;

/* A text behind the code -> its address in the bank, 0 if there is no room. */
static uint16 Text(uint8 *code, int *size, const char *text, bool stays)
{
    const int at = *size, len = TerraStoryEncode(text, code + at, CODE_SIZE - at);
    if (len < 1 || at + len > CODE_SIZE)
        return 0;
    if (stays)
        code[at + len - 1] = 0xD4;      /* the window stays until the jingle is over */
    *size += len;
    return (uint16)((CODE & 0xFFFF) + (unsigned)at);
}

/* Writes the script of the grave: room in the pack, the text, the COP 54 that is the place of
 * the seed, Ark holds the item up. False: a text has no room. */
static bool Build(uint16 item)
{
    enum { SITE = 11, HOLD = 20, FULL = 65, TEXTS = 72, BASE = CODE & 0xFFFF };
    uint8 code[CODE_SIZE];
    char line[160];
    int size = TEXTS;
    item = TerraGearNext(item);
    const uint16 gleam = Text(code, &size, "{C4 01 C1}It says {C6 04}Temjin's/Grave{C6 00} on the/stone...|"
                              "Something gleamed/in the grave.|", true);
    snprintf(line, sizeof line, "{C0}{ark} obtained/{C6 04}%s{C6 00}!", TerraGiftName(item));
    const uint16 got = Text(code, &size, line, false);      /* in the same window */
    const uint16 full = Text(code, &size, "{C4 01 C1}Something gleams/in the grave, but/your pack is full.", false);
    if (!gleam || !got || !full) {
        fprintf(stderr, "[terra] grave: no room for a text\n");
        fflush(stderr);
        return false;
    }
    /* As with the flower girl: he holds it up as long as the text is there. The COP 54
     * is the place of the seed and puts it into the pack. */
    uint8 script[TEXTS] = {
        0x02, 0x56, TerraGiftRoom(item), LOW(BASE + FULL),
        0x02, 0x1B, LOW(gleam), 0x02, 0x1F,
        0x02, 0x54, ITEM_BULB, LOW(BASE + FULL),                        /* SITE */
        0x02, 0x07, LOW(FLAG_TAKEN | 0x8000),
    };
    const uint8 rest[] = {
        0x02, 0xC1, 0x01, 0x00,
        0x02, 0x1B, LOW(got), 0x02, 0x1F,
        0xDA, 0xAE, 0xEA, 0x0D, 0xA9, 0x01, 0x00, 0x9F, 0x20, 0x10, 0x7F, 0xFA,     /* the pose ends */
        0x02, 0xC1, 0x0A, 0x00, 0x02, 0x29, 0x50, 0xFF,
        0x5C, LOW(LISTENS), (uint8)(LISTENS >> 16),
    };
    const uint8 no_room[] = {0x02, 0x1B, LOW(full), 0x02, 0x1F, 0x6B};
    _Static_assert(((CODE + SITE) & 0x3FFFFF) == (TERRA_GRAVE_SITE & 0x3FFFFF), "the seed names the COP 54");
    _Static_assert(HOLD + TERRA_BOX_HOLD_SIZE + sizeof rest == FULL && FULL + sizeof no_room <= TEXTS, "the parts follow");
    const int picture = TerraShopPicture(item);
    TerraBoxHoldCode(picture ? picture : TERRA_ITEM_GEMS, script + HOLD);
    memcpy(script + HOLD + TERRA_BOX_HOLD_SIZE, rest, sizeof rest);
    memcpy(script + FULL, no_room, sizeof no_room);
    memcpy(code, script, sizeof script);
    memcpy(RomPtr(CODE), code, (size_t)size);
    return true;
}

void TerraGraveInit(void)
{
    uint16 item;
    if (s_on)
        memcpy(RomPtr(FOUND), kFound, sizeof kFound);
    s_on = false;
    if (!TerraSeedGift(TERRA_GRAVE_SITE, &item))
        return;
    if (memcmp(RomPtr(FOUND), kFound, sizeof kFound) != 0) {
        fprintf(stderr, "[terra] grave: unexpected bytes, left alone\n");
        fflush(stderr);
        return;
    }
    if (!Build(item))
        return;
    memcpy(RomPtr(FOUND), kToCode, sizeof kToCode);
    s_on = true;
}

void TerraGravePoll(void)
{
    if (TerraSeedActive() && !TerraFlag(FLAG_ADVICE))
        TerraSetFlag(FLAG_ADVICE, true);
}
