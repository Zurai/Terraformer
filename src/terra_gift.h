#ifndef TERRA_GIFT_H
#define TERRA_GIFT_H

#include <stdbool.h>

#include "cpu_state.h"

/* mod_hooks before STA $09C7 in the COP $54 / COP $60 item handlers. */
uint32 TerraGiftSilent(CpuState *cpu, uint32 pc24);
uint32 TerraGiftText(CpuState *cpu, uint32 pc24);

/* Reads TERRA_GIFT_ITEM and arms both hooks. */
void TerraGiftInstall(void);

#endif
