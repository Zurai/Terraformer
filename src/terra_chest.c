/*
 * Terranigma — chest hook.
 *
 * When a chest opens, the script at $87:939E reads the chest's item from the
 * per-map chest list in bank $99 and stores it at $09C7:
 *
 *   87:93ED  LDA $99D85C,x   ; item id
 *   87:93F1  STA $09C7       ; <- mod_hook TerraChestItem (recomp/bankc7.cfg)
 *   87:93F4  BMI ...         ; negative = money: skip the inventory-space check
 *   ...
 *   87:93FF  LDA $99D85E,x   ; chest flag number; opened flag = +$500
 *
 * X is the entry offset relative to $99:D859 (already advanced past the
 * condition word for type-$80 chests), so item = $99:D85C+X and
 * flag = $99:D85E+X for every chest type. M=0/X=0 at this point.
 *
 * The hook may replace A. The BMI after the store tests the N flag left by
 * the LDA, so N/Z are set again to match the item actually given.
 *
 * Sources for the replacement item, first match wins:
 *   TERRA_CHEST_ITEM=<hex>   test override: every chest gives this item
 *   seed file                "chest <flag> <item>" (see terra_seed.h); a
 *                            randomizer-only item ($4001-$4005, $4010,
 *                            $4011) becomes 0 gems here, and the text box
 *                            of the gems names it (terra_story.h). So does an item
 *                            of which Ark can carry no more: the chest stays open
 *   otherwise the vanilla item
 *
 *   TERRA_CHEST_LOG=1        append every opened chest to chest_log.txt
 */

#include "terra_chest.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "terra_gear.h"
#include "terra_pack.h"
#include "terra_seed.h"
#include "terra_shop.h"
#include "terra_state.h"
#include "terra_story.h"
#include "terra_tower.h"

#define TERRA_CHEST_STORE_PC  0x8793F1u
#define TERRA_CHEST_TABLE     0x99D859u
#define TERRA_MAP_ADDR        0x0480u

static int s_override = -1;
static int s_picture;           /* of our own item from the last chest, else 0 */

static uint8 ChestRomByte(uint32 addr24)
{
    return *RomPtr(addr24);
}

uint32 TerraChestItem(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    uint16 original = cpu->A;
    uint32 entry = TERRA_CHEST_TABLE + cpu->X;
    uint16 flag = (uint16)(ChestRomByte(entry + 5) | (ChestRomByte(entry + 6) << 8));
    uint16 map = (uint16)(cpu->ram[TERRA_MAP_ADDR] | (cpu->ram[TERRA_MAP_ADDR + 1] << 8));

    uint16 given = original;
    const char *source = "vanilla";
    if (s_override >= 0 && !(original & 0x8000)) {
        given = (uint16)s_override;
        source = "override";
    } else if (TerraSeedChest(flag, &given)) {
        given = TerraGearNext(given);
        source = "seed";
    }
    /* What lay here may have been a key item: its chest plays a longer scene
     * (bits 3 and 4 of the type, at $02). */
    if (source[0] != 'v')
        cpu->ram[(uint16)(cpu->D + 2)] &= (uint8)~0x18;

    s_picture = 0;
    TerraStoryChestItem(NULL, NULL);
    if (TERRA_ITEM_IS_OURS(given)) {
        s_picture = TerraShopPicture(given);
        /* A continent or the portal is no item the game knows: the chest
         * gives 0 gems, and its opened flag is what counts (terra_tower.h). */
        TerraOurItemFromChest(given);
        TerraStoryChestText(TerraOurItemTextName(given));
        given = TERRA_ITEM_GEMS;
        source = "seed, randomizer item";
    } else if (source[0] == 's' && !(given & TERRA_ITEM_GEMS) && TerraInvCount(given) > 0 &&
               TerraInvCount(given) >= TerraInvMaxCount(given)) {
        /* The game would shut the chest again. Nothing is lost that Ark does not have. */
        s_picture = given;
        TerraStoryChestFull(TerraItemName(given));
        given = TERRA_ITEM_GEMS;
        source = "seed, no room";
    } else {
        TerraStoryChestText(NULL);
        if (!(given & TERRA_ITEM_GEMS))
            TerraPackMakeRoom(given);
        const char *aside = TerraPackAside();
        if (aside && TerraStoryChestItem(TerraItemName(given), aside))
            TerraPackTold();
    }

    cpu->A = given;
    cpu->_flag_N = (given & 0x8000) ? 1 : 0;
    cpu->_flag_Z = (given == 0) ? 1 : 0;

    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "chest map=%d entry=$99:%04X item=%04X flag=%04X given=%04X (%s)\n",
                map / 2, (unsigned)(0xD859u + cpu->X), original, flag, given, source);
        fflush(log);
    }
    return 0; /* run STA $09C7 with the (possibly replaced) A */
}

uint32 TerraChestPicture(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (cpu->A == TERRA_ITEM_GEMS && s_picture) {
        cpu->A = (uint16)s_picture;
        cpu->_flag_N = 0;
        cpu->_flag_Z = 0;
    }
    return 0;
}

void TerraChestInstall(void)
{
    const char *item = getenv("TERRA_CHEST_ITEM");
    if (item && item[0])
        s_override = (int)(strtol(item, NULL, 16) & 0x7FFF);
    TerraSeedLoad();
    /* Always armed: the hook is cheap (one call per opened chest) and the
     * seed and the log can change at any time. */
    snes_mod_hook_arm(TERRA_CHEST_STORE_PC, true);
    snes_mod_hook_arm(0x84D61Fu, true);
    snes_mod_hook_arm(0x84C04Cu, true);
    snes_mod_hook_arm(0x84C0D0u, true);
    snes_mod_hook_arm(0x84C0DFu, true);
    snes_mod_hook_arm(0x84C12Bu, true);
}
