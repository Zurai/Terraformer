#ifndef TERRA_STAR_H
#define TERRA_STAR_H

/*
 * The goal of a seed ("stars <n>"): the five Starstones lie anywhere, and the
 * five places that give them in the game are places of the seed. Ark holds
 * them up in Dryvale, as in the game; after n of them the last switch in the
 * Labtower works, and behind its shutter waits the airship. Beruga's end leads
 * straight to Crysta, where the game's own finale begins.
 *
 * Without the line the airship stays shut (terra_revive.h).
 */

/* Puts the script patches in or takes them out, for the seed that is loaded. */
void TerraStarInit(void);
/* Once per frame. */
void TerraStarPoll(void);

#endif
