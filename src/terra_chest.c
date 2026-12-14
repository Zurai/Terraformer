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
 *                            continent ($4001-$4005) becomes 1 gem here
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
#include "snes_osd.h"
#include "terra_seed.h"
#include "terra_tower.h"

#define TERRA_CHEST_STORE_PC  0x8793F1u
#define TERRA_CHEST_TABLE     0x99D859u
#define TERRA_MAP_ADDR        0x0480u

static int s_override = -1;
static bool s_enabled = true;   /* menu: Randomizer > on/off */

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
    } else if (s_enabled && TerraSeedChest(flag, &given)) {
        source = "seed";
    }

    if ((given & 0xFFF8u) == TERRA_ITEM_CONTINENT) {
        /* A continent is no item the game knows: the chest gives 1 gem, and
         * its opened flag is what raises the continent (terra_tower.h). */
        char msg[80];
        snprintf(msg, sizeof msg, "%s rose from the sea!", TerraContinentName(given & 7));
        snes_osd_push(msg, 5000);
        given = TERRA_ITEM_GEMS | 0x01;
        source = "seed, continent";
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

void TerraChestInstall(void)
{
    const char *item = getenv("TERRA_CHEST_ITEM");
    if (item && item[0])
        s_override = (int)(strtol(item, NULL, 16) & 0x7FFF);
    TerraSeedLoad();
    /* Always armed: the hook is cheap (one call per opened chest) and the
     * menu can switch the seed and the log on and off at any time. */
    snes_mod_hook_arm(TERRA_CHEST_STORE_PC, true);
}

void TerraChestSetEnabled(bool on)
{
    s_enabled = on;
}

bool TerraChestEnabled(void)
{
    return s_enabled;
}
