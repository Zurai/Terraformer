/* The King of Birds and the black market of Freedom.
 *
 * Once Freedom has grown the King is gone from his nest until Ark buys him free. In a
 * seed he stays until Ark has the item he gives for the wind, so that it never waits
 * for a purchase. He costs 1000 gems instead of 5000. */
#ifndef TERRA_KING_H
#define TERRA_KING_H

#ifdef __cplusplus
extern "C" {
#endif

/* Patches the ROM image. After the seed is (re)loaded. */
void TerraKingInit(void);
/* Once per frame. */
void TerraKingPoll(void);

#ifdef __cplusplus
}
#endif

#endif
