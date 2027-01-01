#ifndef TERRA_GIFT_H
#define TERRA_GIFT_H

#include <stdbool.h>

#include "cpu_state.h"

/* mod_hooks before STA $09C7 in the COP $54 / COP $60 item handlers. */
uint32 TerraGiftSilent(CpuState *cpu, uint32 pc24);
/* COP $60: with a text that names the item. */
uint32 TerraGiftText(CpuState *cpu, uint32 pc24);
/* The same before COP $56 looks for room in the pack. */
uint32 TerraGiftAsks(CpuState *cpu, uint32 pc24);

/* What a gift is called in its text, and the item byte of the COP $56 that asks
 * for room for it: 0 for an item of our own, which needs none. */
const char *TerraGiftName(uint16 item);
/* The byte for the COP $56. */
uint8 TerraGiftRoom(uint16 item);

/* Reads TERRA_GIFT_ITEM and arms the hooks. */
void TerraGiftInstall(void);

#endif
