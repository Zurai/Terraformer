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
 *   seed file                "chest <flag> <item>" lines, both hex
 *                            (path from TERRA_SEED, default seed.txt)
 *   otherwise the vanilla item
 *
 *   TERRA_CHEST_LOG=1        append every opened chest to chest_log.txt
 */

#include "terra_chest.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"
#include "mod_hook.h"

#define TERRA_CHEST_STORE_PC  0x8793F1u
#define TERRA_CHEST_TABLE     0x99D859u
#define TERRA_MAP_ADDR        0x0480u
#define TERRA_CHEST_FLAGS     0x1000u    /* chest flags are 12-bit */

static FILE *s_log;
static int s_override = -1;
static uint16 s_seed_item[TERRA_CHEST_FLAGS];
static uint8 s_seed_has[TERRA_CHEST_FLAGS];
static int s_seed_count;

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
    } else if (flag < TERRA_CHEST_FLAGS && s_seed_has[flag]) {
        given = s_seed_item[flag];
        source = "seed";
    }

    cpu->A = given;
    cpu->_flag_N = (given & 0x8000) ? 1 : 0;
    cpu->_flag_Z = (given == 0) ? 1 : 0;

    if (s_log) {
        fprintf(s_log, "map=%d entry=$99:%04X item=%04X flag=%04X given=%04X (%s)\n",
                map / 2, (unsigned)(0xD859u + cpu->X), original, flag, given, source);
        fflush(s_log);
    }
    return 0; /* run STA $09C7 with the (possibly replaced) A */
}

/* Seed format: one "chest <flag> <item>" per line, hex, '#' starts a
 * comment; other keywords are ignored so the file can grow. */
static void LoadSeed(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[256];
    int lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *hash = strchr(line, '#');
        if (hash)
            *hash = 0;
        char *p = line;
        while (isspace((unsigned char)*p))
            p++;
        if (strncmp(p, "chest", 5) != 0 || !isspace((unsigned char)p[5]))
            continue;
        unsigned flag, item;
        if (sscanf(p + 5, "%x %x", &flag, &item) != 2 || flag >= TERRA_CHEST_FLAGS) {
            fprintf(stderr, "terra: %s:%d: bad chest line\n", path, lineno);
            continue;
        }
        if (!s_seed_has[flag])
            s_seed_count++;
        s_seed_has[flag] = 1;
        s_seed_item[flag] = (uint16)item;
    }
    fclose(f);
    fprintf(stderr, "terra: seed %s: %d chests\n", path, s_seed_count);
}

void TerraChestInstall(void)
{
    const char *item = getenv("TERRA_CHEST_ITEM");
    const char *log = getenv("TERRA_CHEST_LOG");
    const char *seed = getenv("TERRA_SEED");
    if (item && item[0])
        s_override = (int)(strtol(item, NULL, 16) & 0x7FFF);
    if (log && log[0] && !s_log)
        s_log = fopen("chest_log.txt", "a");
    LoadSeed(seed && seed[0] ? seed : "seed.txt");
    if (s_override >= 0 || s_log || s_seed_count > 0)
        snes_mod_hook_arm(TERRA_CHEST_STORE_PC, true);
}
