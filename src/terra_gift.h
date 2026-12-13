#ifndef TERRA_GIFT_H
#define TERRA_GIFT_H

#include <stdbool.h>

#include "cpu_state.h"

/* mod_hooks before STA $09C7 in the COP $54 / COP $60 item handlers. */
uint32 TerraGiftSilent(CpuState *cpu, uint32 pc24);
uint32 TerraGiftText(CpuState *cpu, uint32 pc24);

/* Reads TERRA_GIFT_ITEM and the seed file, arms both hooks if needed. */
void TerraGiftInstall(void);

/* Menu switch: apply the seed (on) or hand out vanilla items (off). */
void TerraGiftSetEnabled(bool on);
bool TerraGiftEnabled(void);

#endif
