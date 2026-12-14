#ifndef TERRA_TOWER_H
#define TERRA_TOWER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Tower ends, continents and the portal as items.
 *
 * Vanilla: at the top of tower n a script jumps (COP 14) to map 262
 * "Resurrection Scene", which runs map 7 "Revive" (the continent rises),
 * then "Restore souls" (map 59 + n) in Crysta; that scene sets the tower
 * flag and puts Ark back in the Underworld in front of the tower. Nothing
 * else changes, and the overworld is only reached after tower 5.
 *
 * Once the seed has "tower" lines, the five COP 14 jumps lead straight back
 * to the Underworld spot the souls scene uses. On that arrival the tower
 * flag is set and the seed's item for the tower is handed out.
 *
 * The portal ($4010) connects the Underworld and the overworld directly
 * once collected; details in terra_tower.c.
 *
 * A continent the seed places (item $4001-$4005, in a chest or at a tower)
 * stays under water until its place is collected: the chest opened, the
 * tower done. Both are flags the game saves anyway, so no state of our own.
 */

/* Patches the tower ends if the seed asks for it. Call after the seed and
 * TerraWorldInit. Again after the seed file is reloaded. */
void TerraTowerInit(void);
/* Once per frame, after TerraMapsPoll. */
void TerraTowerPoll(void);

/* Continent n (1-5) is on the map. */
bool TerraContinentPresent(int n);
const char *TerraContinentName(int n);
/* Names and pick-up messages of the randomizer-only items ($4001-$4005,
 * $4010, see terra_seed.h). */
const char *TerraOurItemName(uint16_t item);
const char *TerraOurItemMessage(uint16_t item);
/* A chest just gave such an item. */
void TerraOurItemFromChest(uint16_t item);
/* The seed changes the tower ends. */
bool TerraTowerActive(void);

#ifdef __cplusplus
}
#endif

#endif
