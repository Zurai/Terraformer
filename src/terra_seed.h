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

/* First call reads the seed file (and TERRA_CHEST_LOG); later calls do nothing. */
void TerraSeedLoad(void);
/* Reads the seed file again, e.g. after a new seed was generated. */
void TerraSeedReload(void);
bool TerraSeedFileExists(void);
const char *TerraSeedPath(void);
/* Name from the "# seed <name>" header line, "" if there is none. */
const char *TerraSeedName(void);

bool TerraSeedChest(uint16 flag, uint16 *item);
bool TerraSeedGift(uint32 site, uint16 *item);
int TerraSeedChestCount(void);
int TerraSeedGiftCount(void);

/* Shared item log (chest_log.txt): on with TERRA_CHEST_LOG or from the menu. */
FILE *TerraItemLog(void);
void TerraItemLogSetEnabled(bool on);

#endif
