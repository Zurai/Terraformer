#ifndef TERRA_ENEMY_H
#define TERRA_ENEMY_H

#include <stdbool.h>

#include "cpu_state.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Enemizer (experimental): the enemies of a room are others. Every enemy in a
 * room's list of objects is an entry with its script (what it does) and a
 * sprite record ($82:E900-$82:F500), whose fifth byte is its type in the table
 * of terra_scale.c. Another enemy is another script and record, taken from a
 * room where that one stands.
 *
 * What each becomes is drawn from the number of the seed: the same seed has the
 * same enemies, and nothing of that is in the seed's file. Bosses stay.
 *
 * Dev switch TERRA_ENEMY_SWAP: "257:1E,258:05" puts type $1E in map 257 and so
 * on; "all:<number>" gives every enemy of every room a random other type.
 */

/* The setting "Random enemies". It counts from the next room on. */
extern bool g_terra_enemies;

/* Once per frame. */
void TerraEnemyPoll(void);
/* The original lists again, until the next frame: before the lists of a room
 * are read or moved. */
void TerraEnemyReset(void);
/* A test of terra_testplan.h brings its own, "" or "-" = the original ones,
 * whatever the setting; "menu" = as the setting says, to test that. NULL = no test. */
void TerraEnemyTest(const char *spec);

/* Hooks at $80:FA65 and $80:FA63. */
uint32 TerraEnemyLoad(CpuState *cpu, uint32 pc24);
/* Behind it: the record is loaded, its tiles part is the original again. */
uint32 TerraEnemyLoaded(CpuState *cpu, uint32 pc24);

#ifdef __cplusplus
}
#endif

#endif
