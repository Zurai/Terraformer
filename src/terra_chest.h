#ifndef TERRA_CHEST_H
#define TERRA_CHEST_H

#include <stdbool.h>

#include "cpu_state.h"

/* mod_hook callback at $87:93F1 (STA $09C7): A = chest item, may be replaced. */
uint32 TerraChestItem(CpuState *cpu, uint32 pc24);

/* Reads TERRA_CHEST_ITEM / TERRA_CHEST_LOG and the seed file
 * (TERRA_SEED, default seed.txt), and arms the hook if any is in use. */
void TerraChestInstall(void);

/* Menu switch: apply the seed (on) or hand out vanilla items (off). */
void TerraChestSetEnabled(bool on);
bool TerraChestEnabled(void);

#endif
