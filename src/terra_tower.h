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
 * The ship ($4012) is the game's own (flag $0F4), only earlier; the seed's
 * "dock" lines give every coast it needs a jetty (terra_world.h).
 *
 * The portal ($4010) connects the Underworld and the overworld directly
 * once collected; details in terra_tower.c.
 *
 * Mu and Polynesia ($4006, $4007) rise the same way. The two rooms off the
 * Underworld where the game raises them once tower 5 is done are places of
 * their own, the seed's "tower" 6 and 7.
 *
 * A continent the seed places (item $4001-$4005, in a chest or at a tower)
 * stays under water until its place is collected: the chest opened, the
 * tower done. Both are flags the game saves anyway, so no state of our own.
 */

/* Patches the tower ends if the seed asks for it. Call after the seed and
 * TerraWorldInit. Again after the seed file is reloaded. */
void TerraTowerInit(void);
/* A save state was loaded: its continents count, also if it is on the overworld. */
void TerraTowerStateLoaded(void);
/* Once per frame, after TerraMapsPoll. */
void TerraTowerPoll(void);
/* Its end was reached and gave its item. */
bool TerraTowerDone(int n);

/* 1: Ark has found this item, 0: not yet, -1: the seed does not place it. */
int TerraItemCollected(uint16_t item);
/* What the script of a tower top or of the wind room shows while Ark holds this up. */
void TerraTowerShow(const char *from, uint16_t item);

/* Continent n (1-5, 6 Mu, 7 Polynesia) is on the map. */
bool TerraContinentPresent(int n);
/* n: 1-7 as above, "" for any other. */
const char *TerraContinentName(int n);
/* Names and pick-up messages of the randomizer-only items ($4001-$4007,
 * $4010-$4012, see terra_seed.h). */
const char *TerraOurItemName(uint16_t item);
/* As it stands after "obtained": "the Box", "Africa". */
const char *TerraOurItemTextName(uint16_t item);
/* A whole sentence. The buffer is reused by the next call. */
const char *TerraOurItemMessage(uint16_t item);
/* Hands out a seed item outside of chests and scripts; from names the place
 * in the message. */
void TerraGiveItem(const char *from, uint16_t item);
/* The same where a text of the game has named it already. */
void TerraGiveItemSilent(const char *from, uint16_t item);
/* A chest just gave such an item. */
void TerraOurItemFromChest(uint16_t item);
/* For the save editor (Dev Tools): the randomizer-only items by hand. What is
 * given this way is kept in story flags of its own, so it is in the save. */
typedef enum TerraDevState {
    TERRA_DEV_OFF,      /* Ark does not have it */
    TERRA_DEV_GIVEN,    /* from the editor, which can take it back */
    TERRA_DEV_FOUND,    /* from the seed or the story */
    TERRA_DEV_NONE      /* nothing to give in this game */
} TerraDevState;
/* What the save editor shows for it. */
TerraDevState TerraDevItemState(uint16_t item);
/* Ticks or unticks one of those. */
void TerraDevItemSet(uint16_t item, bool on);
/* The same without a word on the screen. */
void TerraDevItemGive(uint16_t item);

/* The seed changes the tower ends. */
bool TerraTowerActive(void);

#ifdef __cplusplus
}
#endif

#endif
