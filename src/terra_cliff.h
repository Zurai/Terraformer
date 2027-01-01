#ifndef TERRA_CLIFF_H
#define TERRA_CLIFF_H

/* Grecliff, map 325: from the cave of the bridge (342) Ark comes out by the
 * Periton's nest, and only the Sharp Claws lead away from there. In the game
 * they lie in the nest; here anything may. Without them he can jump off the
 * ledge (hold Down at its edge) and is back at the foot of the cliff. */
#ifdef __cplusplus
extern "C" {
#endif
/* Once per frame. */
void TerraCliffPoll(void);
/* The tiles of a map are at $7E:A000 and not drawn yet: puts the wall of ice below the
 * cave of Eklemata that leads to the avalanche, and opens the cave below it. */
void TerraCliffTiles(int map);
#ifdef __cplusplus
}
#endif

#endif
