#ifndef TERRA_NEWGAME_H
#define TERRA_NEWGAME_H

#include <stdbool.h>

#include "cpu_state.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Which seed a game belongs to, and the choice at "New Game".
 *
 * Every save has its own seed. Its number (TerraRandoSeedId) stands in six
 * bytes of the part of RAM that the game saves and never uses ($07D3-$07D8:
 * the number, then a check word), so it goes wherever the save goes: into
 * the slot, through "Copy Data", into save states and the rewind. Zero, as in
 * every save of the vanilla game, means a normal game. Whenever the number in
 * RAM changes, that seed's file (seeds/<number>.txt) is loaded and the ROM
 * patched for it, or back to the vanilla game.
 *
 * On the save screen every new game comes through $87:822F ("New Game" and
 * empty slots). There the game goes on showing the save screen, drawn as
 * "Select Game" (terra_select.h): left and right choose between a new seed
 * with the settings of the menu, the code of a seed that somebody else made
 * (terra_rando.h) and the normal game. A starts it or asks for the code, B
 * goes back to the list. The seed is made when the game is started.
 *
 * Dev switches: with TERRA_SEED set that file counts for every game and
 * nothing is asked. TERRA_NEW_GAME=normal, =<seed name> or =<code> answers the
 * question by itself (automation; see terra_ui_seed.cpp).
 */

/* Arms the hooks below. Once, at the start. */
void TerraNewGameInstall(void);

/* Patches the ROM for the seed that is loaded now, or back to the vanilla game: calls the
 * ...Init() of every module that does so. The one list of them, and their order counts
 * (docs/architecture.md). After TerraSeedLoad, TerraSeedSelect and TerraSeedReload. */
void TerraNewGameApplySeed(void);

/* Once per frame: follows the number. */
void TerraNewGamePoll(void);
/* A save state was loaded, perhaps of a game with another seed. */
void TerraNewGameStateLoaded(void);

/* Draws the picture while "Select Game" is up, else returns false. */
bool TerraNewGameDraw(void);

/* "Select Game" is up and waits for an answer. */
bool TerraNewGameWaiting(void);
void TerraNewGameStart(uint32 seed_id);     /* 0: normal game */

/* Gives the running game a seed, e.g. one that was made elsewhere. */
void TerraNewGameAdopt(uint32 seed_id);

/* mod_hooks in bank $87, see recomp/bankc7.cfg. */
uint32 TerraNewGameIdle(CpuState *cpu, uint32 pc24);
/* At $87:822F: a new game was chosen. Shows "Select Game" first. */
uint32 TerraNewGameAsk(CpuState *cpu, uint32 pc24);
/* At $87:8232: RAM is cleared or a save is loaded. Writes the number of the seed. */
uint32 TerraNewGameReady(CpuState *cpu, uint32 pc24);

#ifdef __cplusplus
}
#endif

#endif
