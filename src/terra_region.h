#ifndef TERRA_REGION_H
#define TERRA_REGION_H

#include "cpu_state.h"

/* mod_hook callback for the boot-time PAL check ($C7:97C9). */
uint32 TerraRegionCheck(CpuState *cpu, uint32 pc24);

/* Arms the region hook. Call once at startup. */
void TerraRegionInstall(void);

#endif
