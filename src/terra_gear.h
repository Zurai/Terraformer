#ifndef TERRA_GEAR_H
#define TERRA_GEAR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Progressive weapons and armor, and what breaks the rocks of Grecliff.
 *
 * $4021 and $4022 of a seed are "the next better weapon" and "the next better
 * armor": the weakest one that is better than everything Ark has. Better means
 * the first number of the game's table $8D:BB5B (attack or defense, four bytes
 * for every item from $80 on). What can be bought counts as well. Once he has
 * the best, it is an L.Bulb. Never the CrySpear and the RocSpear, which a seed has
 * as themselves. The ElleCape is no armor here: its place is at the top of tower 5.
 *
 * The lists of the pack hold twelve weapons and twelve pieces of armor. In a
 * seed with the progressive ones the weakest goes when a list is full, but not
 * what Ark wears and neither the CrySpear nor the RocSpear.
 *
 * "rocks all": once Ark has the RocSpear, every weapon breaks the rocks of Grecliff
 * that the vanilla game wants just that one for, those he had before as well.
 * Without it none does, however strong. Always so with progressive weapons.
 *
 * "rocks strong", in seeds from before: every weapon from the RocSpear's attack on
 * breaks them, and the RocSpear is one of the progressive weapons.
 *
 * Auto equip (Enhancements menu, with and without a seed): a weapon or armor
 * that is new in the pack and better than what Ark wears is put on at once.
 * The player can still change it; the ElleCape stays on, it is worn for the
 * cold. His colors follow by themselves (terra_look.h).
 */

/* The item that stands for $4021 or $4022 now; every other one as it is. */
uint16_t TerraGearNext(uint16_t item);

/* The best that is in the pack, 0: none. The ElleCape does not count. */
int TerraGearBest(bool armor);

/* Ark can break the rocks, with something in his pack. */
bool TerraGearBreaksRocks(void);

/* The setting "auto equip", see above. */
void TerraGearSetAutoEquip(bool on);

/* Patches the ROM image. After the seed is (re)loaded. */
void TerraGearInit(void);
/* Once per frame, before TerraRevivePoll. */
void TerraGearPoll(void);

#ifdef __cplusplus
}
#endif

#endif
