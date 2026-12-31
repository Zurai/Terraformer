#ifndef TERRA_SIGN_H
#define TERRA_SIGN_H

#include <stdbool.h>

#include "cpu_state.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * After the name that comes up when Ark enters an area, the levels of its enemies
 * in the same letters ("Lv 4-8"), if the seed names some (TERRA_SCALE_SEED).
 */
void TerraSignInstall(void);
void TerraSignSetLevels(bool on);
/* Hook, recomp/bank85.cfg. */
uint32 TerraSignOver(CpuState *cpu, uint32 pc24);

#ifdef __cplusplus
}
#endif

#endif
