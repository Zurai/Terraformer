#ifndef TERRA_ENEMY_H
#define TERRA_ENEMY_H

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
 * Dev switch TERRA_ENEMY_SWAP: "257:1E,258:05" puts type $1E in map 257 and so
 * on; "all:<number>" gives every enemy of every room a random other type.
 */

/* Once per frame. */
void TerraEnemyPoll(void);
/* The enemies as this spec says instead, "" = the original ones. Counts from the
 * next room on (the tests of terra_testplan.h). */
void TerraEnemySet(const char *spec);

#ifdef __cplusplus
}
#endif

#endif
