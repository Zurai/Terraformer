/* The full pack.
 *
 * Bulbs, potions and all key items share 27 slots, and a seed has more of them than
 * that. Chests, shops and most people ask for room first. Who does not (crystals,
 * towers, revivals, gifts with COP $60) would lose the item: it is kept in the save
 * instead and goes into the pack as soon as a slot is free. */
#ifndef TERRA_PACK_H
#define TERRA_PACK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The game would take one more: as $8D:96ED. */
bool TerraPackRoom(uint16_t item);
/* One that found no slot. False: not of that kind, or he has nine of it. */
bool TerraPackKeep(uint16_t item);
/* Once per frame. */
void TerraPackPoll(void);

#ifdef __cplusplus
}
#endif

#endif
