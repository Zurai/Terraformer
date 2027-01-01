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
 * remembers a taken one in flag $900 + n. No map has more than one.
 *
 * Instead of the crystal the item itself lies there, drawn in the colors of
 * the map's sprites. Its picture goes where the game puts that of an item
 * that Ark holds up, so it hides while he holds up another.
 *
 * Magirocks themselves are the randomizer item $4020 (terra_seed.h), counted
 * in $07ED (BCD) as the game does.
 */
void TerraRockInstall(void);
/* Once per frame. */
void TerraRockPoll(void);
/* n more Magirocks, 999 at most. */
void TerraRockAdd(int n);
/* Crystal n has been taken. */
bool TerraRockTaken(int n);
/* Sets its flag; gives nothing. */
void TerraRockTake(int n);
void TerraRockReturn(int n);     /* for tests */
/* mod_hooks at $84:DD67, $84:DD8A and $84:DE53 (recomp/bankc4.cfg). */
uint32 TerraRockAppears(CpuState *cpu, uint32 pc24);
/* Ark touches it: what the text will call it, and room in the pack. */
uint32 TerraRockTouch(CpuState *cpu, uint32 pc24);
/* He gets it. */
uint32 TerraRockGive(CpuState *cpu, uint32 pc24);

#ifdef __cplusplus
}
#endif

#endif
