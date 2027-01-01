/* The full pack.
 *
 * Bulbs, potions and all key items share 27 slots, and a seed has more of them than
 * that. When a slot is needed a kind of potion is set aside, with all he has of it: in
 * the save, not in the pack. It comes back once a slot is free. So a key item always
 * goes into the pack, where Ark can take it into his hand.
 *
 * Only with 27 kinds of key items and no potion left is there no room. Chests, shops
 * and most people then turn him away; what would be lost (crystals, towers, revivals,
 * gifts with COP $60) is kept in the save as well until a slot is free. */
#ifndef TERRA_PACK_H
#define TERRA_PACK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The game will take one more of it; if need be a potion makes room. For what does
 * not share the 27 slots it only looks. */
bool TerraPackMakeRoom(uint16_t item);
/* The same for what somebody gives him: of nine potions one is set aside, for his is one more.
 * Not for shops, he could buy without end. */
bool TerraPackMakeRoomForGift(uint16_t item);
/* One that found no slot. False: not of that kind, or he has nine of it and it is no potion. */
bool TerraPackKeep(uint16_t item);
/* The potion that was set aside and of which nothing has been said, else NULL; and it has. */
const char *TerraPackAside(void);
/* The player knows of the potion that TerraPackAside gave. */
void TerraPackTold(void);
/* The potion that would go for this item, else NULL. */
const char *TerraPackWould(uint16_t item);
/* Behind "... obtained <item>!" of a gift (COP 1C) stands the text that closes the window, for
 * all of them $88:DEE1. Ours can say more. Seen from the COP 60 on that the gift is given with. */
#define TERRA_PACK_TAIL 0x98E420u
/* Patches the ends of the gifts' texts. After the seed is (re)loaded. */
void TerraPackInit(void);
/* A gift with the COP 60 at site is being given: its end says which potion was set aside, if
 * one was. */
void TerraPackGift(uint32_t site);
/* Once per frame. */
void TerraPackPoll(void);

#ifdef __cplusplus
}
#endif

#endif
