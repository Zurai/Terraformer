#ifndef TERRA_RUN_H
#define TERRA_RUN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * What happened in a game with a seed: time, deaths, jumps and so on.
 *
 * The numbers stand beside the seed (seeds/<id>.run), not in the save: a save
 * or a save state that is loaded again does not take back a death. A new game
 * with the seed starts them again. Only the checks are read from the game
 * itself, they belong to the save.
 *
 * They are shown at the end: the rolling credits get a page for the randomizer
 * and one with the numbers, and instead of "THE END" they stay on the screen until a
 * button is pressed, which leads to the title.
 */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TerraRunStats {
    uint32_t frames;        /* fields of 1/60 s while the game ran, menus included */
    uint32_t deaths, jumps, enemies, hits, rooms;
} TerraRunStats;

/* Another seed was chosen: reads its numbers, patches the credits. */
void TerraRunInit(void);
/* A save state was loaded or the game was rewound: Ark's life, experience and room are not
 * compared with those of a frame ago, or the jump would count as a hit, a death or a room. */
void TerraRunStateLoaded(void);
/* Writes what is not in the file yet. Call it before the seed or its folder changes and
 * before the program ends, or the last seconds are lost. */
void TerraRunFlush(void);
/* A new game begins. */
void TerraRunReset(void);
/* Once per frame. */
void TerraRunPoll(void);
/* Paints the last screen over the frame that was just drawn. */
void TerraRunDraw(void);

/* The numbers of the running game, never NULL. */
const TerraRunStats *TerraRunGet(void);
/* Places of the seed that gave their item, and all of them. */
void TerraRunChecks(int *done, int *all);
/* Those of them that gave this item, e.g. a Time Bomb; -1: any. */
int TerraRunFound(int item);
/* The same for every item below count at once. */
void TerraRunFoundItems(int *found, int count);
/* The same for one place: kind and key as in terra_places.h. */
bool TerraRunDone(char kind, int key);
/* "12:34:56" */
void TerraRunTime(char *out, size_t size);
/* Ark got the gift at this address of a script (terra_gift.c). */
void TerraRunGift(uint32_t site);
/* The flag that says so, -1: no gift of the seed. */
int TerraRunGiftFlag(uint32_t site);
/* A seed is on and Ark is somewhere in the world. */
bool TerraRunPlaying(void);

#ifdef __cplusplus
}
#endif

#endif
