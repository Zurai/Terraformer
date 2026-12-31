/*
 * Terranigma — script item gifts.
 *
 * Event scripts hand out items with two COP commands (handlers in bank $80):
 *
 *   COP $54 <item> <jump>   silent give; inventory full -> script jumps
 *     80:99EC  LDA [$36] / INC $36 / AND #$00FF
 *     80:99F3  STA $09C7         <- mod_hook TerraGiftSilent
 *     80:99F6  JSL $8D9653       ; add to inventory
 *
 *   COP $60 <item> <word>   give with the "received" text box
 *     80:9A05  LDA [$36] / INC $36 / AND #$00FF
 *     80:9A0C  STA $09C7         <- mod_hook TerraGiftText
 *     80:9A0F  JSL $8D9653
 *
 * The dispatcher at $80:8378 points the long pointer $36/$38 at the command
 * byte and the handler has stepped past the item byte, so the COP opcode
 * sits at $38:$36 - 3. That ROM address is the key in the seed file
 * ("gift <site> <item>"), in $C0-$FF bank form.
 *
 * An item of our own (bit 14, terra_seed.h) is not for the inventory: Ark holds
 * up its picture, and it goes past JSL $8D9653. That he has it is told by the
 * flag of the gift (terra_run.c). Money (bit 15) is ignored, no seed has it here.
 * The next better weapon or armor (terra_gear.h) is an inventory item by then.
 *
 *   COP $56 <item> <jump>   room for the item? no -> script jumps
 *     80:9A84  AND #$00FF
 *     80:9A87  JSL $8D96ED       <- mod_hook TerraGiftAsks: 0 always has room, and so
 *                                   has in a seed what Ark has nine of
 *
 *   TERRA_GIFT_ITEM=<hex>   test override: every gift gives this item
 *   TERRA_CHEST_LOG=1       gifts are logged to chest_log.txt as well
 */

#include "terra_gift.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "mod_hook.h"
#include "terra_gear.h"
#include "terra_pack.h"
#include "terra_revive.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_state.h"
#include "terra_tower.h"
#include "terra_town.h"

#define TERRA_GIFT_SILENT_PC  0x8099F3u
#define TERRA_GIFT_TEXT_PC    0x809A0Cu
#define HELD_UP               0x09C7      /* the item whose picture Ark holds up */
#define TERRA_GIFT_ASKS_PC    0x809A87u
#define SILENT_GIVEN          0x8099FCu   /* behind the inventory */
#define TEXT_GIVEN            0x809A13u
#define ASKS_ROOM             0x809A8Du

static int s_override = -1;

static uint32 GiftSite(const CpuState *cpu)
{
    uint16 dp = cpu->D;
    uint16 ptr = (uint16)(cpu->ram[(uint16)(dp + 0x36)] |
                          (cpu->ram[(uint16)(dp + 0x37)] << 8));
    uint8 bank = cpu->ram[(uint16)(dp + 0x38)];
    uint16 site = (uint16)(ptr - 3);
    /* HiROM: fold $00-$3F/$80-$BF upper halves and $40-$7D onto $C0-$FF. */
    return 0xC00000u | ((uint32)(bank & 0x3F) << 16) | site;
}

const char *TerraGiftName(uint16 item)
{
    return TERRA_ITEM_IS_OURS(item) ? TerraOurItemTextName(item) : TerraItemName(item);
}

uint8 TerraGiftRoom(uint16 item)
{
    return TERRA_ITEM_IS_OURS(item) ? 0 : (uint8)item;
}

/* past: where the handler goes on if nothing is for the inventory. */
static uint32 GiftHook(CpuState *cpu, const char *kind, uint32 past)
{
    uint16 original = cpu->A;
    uint32 site = TerraTownGiftSite(GiftSite(cpu));
    uint16 given = original;
    uint16 seeded;
    const char *source = "vanilla";

    if (s_override >= 0) {
        given = (uint16)s_override;
        source = "override";
    } else if (TerraSeedGift(site, &seeded) && !((seeded = TerraGearNext(seeded)) & TERRA_ITEM_GEMS)) {
        given = seeded;
        source = "seed";
    }
    /* COP $54 turns him away with a full pack, and he may ask again; COP $60 gives
     * all the same, and the game would lose it. */
    const bool room = TERRA_ITEM_IS_OURS(given) || TerraPackMakeRoomForGift(given);
    if (room || past == TEXT_GIVEN) {
        TerraReviveGift(site);
        TerraRunGift(site);
    }
    if (!room && past == TEXT_GIVEN && source[0] == 's')
        TerraPackKeep(given);

    if (past == TEXT_GIVEN)
        TerraPackGift(GiftSite(cpu));

    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "gift %s site=$%02X:%04X item=%04X given=%04X (%s)\n",
                kind, (unsigned)(site >> 16), (unsigned)(site & 0xFFFF),
                original, given, source);
        fflush(log);
    }
    if (TERRA_ITEM_IS_OURS(given)) {
        const int picture = TerraShopPicture(given);
        TerraOurItemFromChest(given);
        cpu->ram[HELD_UP] = (uint8)picture;
        cpu->ram[HELD_UP + 1] = (uint8)(picture >> 8);
        return past;
    }
    cpu->A = given;
    cpu->_flag_N = 0;
    cpu->_flag_Z = (given == 0) ? 1 : 0;
    return 0; /* run STA $09C7 with the (possibly replaced) A */
}

uint32 TerraGiftSilent(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    return GiftHook(cpu, "cop54", SILENT_GIVEN);
}

uint32 TerraGiftText(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    return GiftHook(cpu, "cop60", TEXT_GIVEN);
}

uint32 TerraGiftAsks(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (!cpu->A)
        return ASKS_ROOM;
    if (!TerraPackMakeRoomForGift(cpu->A) && TerraSeedActive() && TerraInvCount(cpu->A) >= TerraInvMaxCount(cpu->A))
        return ASKS_ROOM;       /* nothing is lost that he does not have, as with a chest */
    return 0;
}

void TerraGiftInstall(void)
{
    const char *item = getenv("TERRA_GIFT_ITEM");
    if (item && item[0])
        s_override = (int)(strtol(item, NULL, 16) & 0x7FFF);
    TerraSeedLoad();
    /* Always armed, like the chest hook. */
    snes_mod_hook_arm(TERRA_GIFT_SILENT_PC, true);
    snes_mod_hook_arm(TERRA_GIFT_TEXT_PC, true);
    snes_mod_hook_arm(TERRA_GIFT_ASKS_PC, true);
}
