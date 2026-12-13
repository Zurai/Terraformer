#ifndef TERRA_SEED_H
#define TERRA_SEED_H

#include <stdbool.h>
#include <stdio.h>

#include "types.h"

/*
 * Randomizer seed file: one entry per line, hex numbers, '#' starts a
 * comment, unknown keywords are ignored.
 *
 *   chest <flag> <item>     chest with that chest flag gives <item>
 *   gift  <site> <item>     script item give (COP 54 / COP 60) at ROM
 *                           address <site> (the COP byte, $C0-$FF bank form)
 *
 * Path from TERRA_SEED, default seed.txt in the working directory.
 */

void TerraSeedLoad(void);

bool TerraSeedChest(uint16 flag, uint16 *item);
bool TerraSeedGift(uint32 site, uint16 *item);
int TerraSeedChestCount(void);
int TerraSeedGiftCount(void);

/* Shared item log (chest_log.txt) when TERRA_CHEST_LOG is set, else NULL. */
FILE *TerraItemLog(void);

#endif
