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
/* One that found no slot. False: not of that kind, or he has nine of it. */
bool TerraPackKeep(uint16_t item);
/* Once per frame. */
void TerraPackPoll(void);

#ifdef __cplusplus
}
#endif

#endif
