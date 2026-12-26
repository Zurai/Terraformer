#ifndef TERRA_STAR_H
#define TERRA_STAR_H

#include <stdbool.h>

/*
 * The goal of a seed ("stars <n>"): the five Starstones lie anywhere, and the
 * five places that give them in the game are places of the seed. Ark holds
 * them up in Dryvale, as in the game; after n of them the last switch in the
 * Labtower works, and behind its shutter waits the airship. With "skip
 * dryvale" it is enough to have them.
 *
 * In the airship seven Time Bombs go onto seven computers. The game hands them
 * out there; with "bombs" they are items of the seed as well, and the switch
 * wants all seven of them, because nothing leads back from the airship. Where
 * the game hands them out there is an item of the seed, once; the generator
 * puts nothing there that a seed needs.
 *
 * Beruga's end leads straight to Dark Gaia. The fight waits until Ark walks up
 * to him, so that there is time to save, and after it the credits roll.
 *
 * Without the line the airship stays shut (terra_revive.h).
 */

/* Puts the script patches in or takes them out, for the seed that is loaded. */
void TerraStarInit(void);
/* Names what gives a Starstone in the vanilla game anew. */
void TerraStarGifts(void);
/* Once per frame. */
void TerraStarPoll(void);
/* Starstones Ark has, with those he held up. */
int TerraStarCount(void);
/* Ark has what the last switch asks for. */
bool TerraStarMayBoard(void);

#endif
