#ifndef TERRA_REVIVE_H
#define TERRA_REVIVE_H

#include <stdbool.h>

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The life that chapter 2 brings back, as items.
 *
 * Vanilla: five deeds revive something, each sets one story flag at its end:
 *
 *   1 Plants   $15E  Parasite dead (Ra Tree, map 320), then scene map 7
 *   2 Birds    $15F  Dark Twins dead (Grecliff, map 333), then map 7
 *   3 Wind     $040  Windvale, wind room (map 81)
 *   4 Animals  $160  Stormkeeper dead (Zue, map 368), then map 7
 *   5 Humans   $161  Dark Morph dead (Eklemata, map 395)
 *
 * With "event <n> <item>" lines in the seed the deed gives an item instead,
 * and the flag is set by the item $4030 + n, wherever that lies. The scene in
 * map 7 is left out: Ark comes out at the entrance of the area. That a deed
 * is done is kept in flags of our own (FLAG_DONE + n), which the bosses' own
 * scripts then ask for instead of the story flag.
 *
 * "gate <map> <n>" closes every entrance of the overworld to that map until
 * n is revived: no jungle without plants, no town without humans.
 *
 * Lumina turns into the revived meadow, which has no way into the Ra Tree,
 * only once everything in the tree is found.
 */
#define TERRA_REVIVALS 5

/* After TerraTowerInit, and again whenever the seed changes. */
void TerraReviveInit(void);
/* The same for the towns. */
void TerraReviveStateLoaded(void);
/* Has the scripts that ask for room ask for the right item. */
void TerraReviveGifts(void);
/* Once per frame, after TerraTowerPoll. */
void TerraRevivePoll(void);

/* Deed n (1-5) is done. */
bool TerraReviveDone(int n);
/* n: 1-5. "Plants", ... */
const char *TerraReviveName(int n);
/* What the player reads when the item is found. */
const char *TerraReviveMessage(int n);
/* A script gift was handed out (terra_gift.c). */
void TerraReviveGift(uint32 site);

#ifdef __cplusplus
}
#endif

#endif
