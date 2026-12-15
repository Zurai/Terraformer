#ifndef TERRA_ROCK_H
#define TERRA_ROCK_H

#include "cpu_state.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The free-standing Magirock crystals as places for items: "rock <n> <item>"
 * in the seed. n is the crystal's number in the map's object list; the game
 * remembers a taken one in flag $900 + n. The crystal looks as always, only
 * what it gives changes.
 *
 * Magirocks themselves are the randomizer item $4020 (terra_seed.h), counted
 * in $07ED (BCD) as the game does.
 */
void TerraRockInstall(void);
void TerraRockAdd(int n);
/* Crystal n has been taken. */
bool TerraRockTaken(int n);
/* mod_hooks at $84:DD8A and $84:DE53 (recomp/bankc4.cfg). */
uint32 TerraRockTouch(CpuState *cpu, uint32 pc24);
uint32 TerraRockGive(CpuState *cpu, uint32 pc24);

#ifdef __cplusplus
}
#endif

#endif
