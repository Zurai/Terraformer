/*
 * Terranigma — chest hook (first randomizer hook).
 *
 * When a chest opens, the script at $87:939E reads the chest's item from the
 * per-map chest list in bank $99 and stores it at $09C7:
 *
 *   87:93ED  LDA $99D85C,x   ; item id (plain chests; other paths load it
 *                            ; from $99D85A,x / $99D85C,x and branch here)
 *   87:93F1  STA $09C7       ; <- mod_hook TerraChestItem (recomp/bankc7.cfg)
 *   87:93F4  BMI ...         ; negative = special content (not an item)
 *   ...
 *   87:93FF  LDA $99D85E,x   ; chest flag number; opened flag = +$500
 *
 * X is the entry offset relative to $99:D859 (see vault note
 * "Terranigma Truhen und Inventar"). The hook sees A = item before it is
 * stored and may replace it. M=0/X=0 at this point.
 *
 * Environment (temporary, until the seed file exists):
 *   TERRA_CHEST_LOG=1        append every opened chest to chest_log.txt
 *   TERRA_CHEST_ITEM=<hex>   every chest with a normal item gives this item
 */

#include "terra_chest.h"

#include <stdio.h>
#include <stdlib.h>

#include "common_rtl.h"
#include "mod_hook.h"

#define TERRA_CHEST_STORE_PC  0x8793F1u
#define TERRA_CHEST_TABLE     0x99D859u   /* entry base: +0 x, +1 y, +2 type, +3 item, +5 flag */
#define TERRA_MAP_ADDR        0x0480u

static FILE *s_log;
static int s_override = -1;

static uint8 ChestRomByte(uint32 addr24)
{
    return *RomPtr(addr24);
}

uint32 TerraChestItem(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    uint16 original = cpu->A;
    uint16 x = cpu->X;
    uint32 entry = TERRA_CHEST_TABLE + x;
    uint16 flag = (uint16)(ChestRomByte(entry + 5) | (ChestRomByte(entry + 6) << 8));
    uint16 map = (uint16)(cpu->ram[TERRA_MAP_ADDR] | (cpu->ram[TERRA_MAP_ADDR + 1] << 8));

    uint16 given = original;
    if (s_override >= 0 && !(original & 0x8000))
        given = (uint16)s_override;
    cpu->A = given;

    if (s_log) {
        fprintf(s_log, "map=%04X entry=$99:%04X raw=", map, (unsigned)(0xD859u + x));
        for (int i = 0; i < 7; i++)
            fprintf(s_log, "%02X", ChestRomByte(entry + i));
        fprintf(s_log, " item=%04X flag=%04X given=%04X\n", original, flag, given);
        fflush(s_log);
    }
    return 0; /* run STA $09C7 with the (possibly replaced) A */
}

void TerraChestInstall(void)
{
    const char *item = getenv("TERRA_CHEST_ITEM");
    const char *log = getenv("TERRA_CHEST_LOG");
    if (item && item[0])
        s_override = (int)(strtol(item, NULL, 16) & 0x7FFF);
    if (log && log[0] && !s_log)
        s_log = fopen("chest_log.txt", "a");
    if (s_override >= 0 || s_log)
        snes_mod_hook_arm(TERRA_CHEST_STORE_PC, true);
}
