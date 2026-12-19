#ifndef TERRA_CHEST_H
#define TERRA_CHEST_H

#include <stdbool.h>

#include "cpu_state.h"

/* mod_hook callback at $87:93F1 (STA $09C7): A = chest item, may be replaced. */
uint32 TerraChestItem(CpuState *cpu, uint32 pc24);

/* mod_hook at the places in bank $84 that load the picture and the colors of what
 * Ark holds up (recomp/bankc4.cfg). */
uint32 TerraChestPicture(CpuState *cpu, uint32 pc24);

/* Reads TERRA_CHEST_ITEM and arms the hook. */
void TerraChestInstall(void);

#endif
