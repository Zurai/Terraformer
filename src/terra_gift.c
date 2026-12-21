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
 * Only inventory items are handed over: a seed value with bit 15 (money) or
 * bit 14 (randomizer-only item) is ignored here, because these commands
 * always add to the inventory. The next better weapon or armor (terra_gear.h)
 * is an inventory item by then.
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
#include "terra_revive.h"
#include "terra_run.h"
#include "terra_seed.h"
#include "terra_town.h"

#define TERRA_GIFT_SILENT_PC  0x8099F3u
#define TERRA_GIFT_TEXT_PC    0x809A0Cu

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

static uint32 GiftHook(CpuState *cpu, const char *kind)
{
    uint16 original = cpu->A;
    uint32 site = TerraTownGiftSite(GiftSite(cpu));
    uint16 given = original;
    uint16 seeded;
    const char *source = "vanilla";

    if (s_override >= 0) {
        given = (uint16)s_override;
        source = "override";
    } else if (TerraSeedGift(site, &seeded) && !((seeded = TerraGearNext(seeded)) & 0xC000)) {
        given = (uint16)(seeded & 0xFF);
        source = "seed";
    }
    TerraReviveGift(site);
    TerraRunGift(site);
    cpu->A = given;
    cpu->_flag_N = 0;
    cpu->_flag_Z = (given == 0) ? 1 : 0;

    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "gift %s site=$%02X:%04X item=%04X given=%04X (%s)\n",
                kind, (unsigned)(site >> 16), (unsigned)(site & 0xFFFF),
                original, given, source);
        fflush(log);
    }
    return 0; /* run STA $09C7 with the (possibly replaced) A */
}

uint32 TerraGiftSilent(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    return GiftHook(cpu, "cop54");
}

uint32 TerraGiftText(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    return GiftHook(cpu, "cop60");
}

void TerraGiftInstall(void)
{
    const char *item = getenv("TERRA_GIFT_ITEM");
    if (item && item[0])
        s_override = (int)(strtol(item, NULL, 16) & 0xFF);
    TerraSeedLoad();
    /* Always armed, like the chest hook. */
    snes_mod_hook_arm(TERRA_GIFT_SILENT_PC, true);
    snes_mod_hook_arm(TERRA_GIFT_TEXT_PC, true);
}
