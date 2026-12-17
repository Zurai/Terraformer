/* Magirock crystals, see terra_rock.h. */

#include "terra_rock.h"

#include <stdio.h>

#include "common_rtl.h"
#include "mod_hook.h"
#include "terra_gear.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "terra_story.h"
#include "terra_tower.h"

#define MAGIROCKS  0x07EDu
#define TAKEN      0x07E0u   /* bits, flags $900 + n; past what TerraFlag knows */

/* Number of the crystal whose script runs (X = its object). */
static int RockNumber(const CpuState *cpu)
{
    return cpu->ram[(uint16)(cpu->X + 0x26)];
}

static bool RockItem(const CpuState *cpu, uint16 *item)
{
    return TerraSeedRock(RockNumber(cpu), item);
}

void TerraRockAdd(int n)
{
    int v = (g_ram[MAGIROCKS] & 15) + (g_ram[MAGIROCKS] >> 4) * 10 +
            (g_ram[MAGIROCKS + 1] & 15) * 100 + n;
    if (v > 999)
        v = 999;
    g_ram[MAGIROCKS] = (uint8)(v % 10 | (v / 10 % 10) << 4);
    g_ram[MAGIROCKS + 1] = (uint8)(v / 100);
}

bool TerraRockTaken(int n)
{
    return (g_ram[TAKEN + (unsigned)(n >> 3)] >> (n & 7)) & 1;
}

uint32 TerraRockTouch(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    uint16 item;
    char name[40];
    if (!RockItem(cpu, &item) || item == TERRA_ITEM_MAGIROCK) {
        TerraStoryRockText(NULL);
        return 0;
    }
    item = TerraGearNext(item);
    if (TERRA_ITEM_IS_OURS(item))
        snprintf(name, sizeof name, "%s", TerraOurItemTextName(item));
    else if (item & TERRA_ITEM_GEMS)
        snprintf(name, sizeof name, "%X Gems", item & 0x7FFFu);
    else
        snprintf(name, sizeof name, "%s", TerraItemName(item));
    TerraStoryRockText(name);
    return 0;
}

uint32 TerraRockGive(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    uint16 item;
    const int n = RockNumber(cpu);
    const bool ours = RockItem(cpu, &item);
    FILE *log = TerraItemLog();
    if (log) {
        fprintf(log, "rock map=%d n=%02X %s%04X\n", cpu->ram[0x47E] | cpu->ram[0x47F] << 8, n,
                ours ? "item=" : "vanilla ", ours ? item : TERRA_ITEM_MAGIROCK);
        fflush(log);
    }
    if (!ours || item == TERRA_ITEM_MAGIROCK)
        return 0;   /* the game's own STA $07ED counts one more */
    TerraGiveItem("Crystal", item);
    cpu->A = (uint16)(cpu->ram[MAGIROCKS] | cpu->ram[MAGIROCKS + 1] << 8);
    return 0;
}

void TerraRockInstall(void)
{
    snes_mod_hook_arm(0x84DD8Au, true);
    snes_mod_hook_arm(0x84DE53u, true);
}
