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
 *   tower <n> <item>        what the top of tower n (1-5) gives instead of
 *                           reviving its continent (terra_tower.h)
 *
 * Items as the chest lists hold them: $00-$BF inventory items, $8000 + BCD
 * gems ($8500 = 500 gems). Randomizer-only: $4001-$4005 is the continent
 * tower n revives in the vanilla game (1 Eurasia, 2 South America,
 * 3 Africa, 4 North America, 5 Australia); $4010 is the portal between the
 * Underworld and the overworld (terra_tower.h).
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

#define TERRA_ITEM_CONTINENT 0x4000u   /* | 1-5 */
#define TERRA_ITEM_PORTAL    0x4010u
/* Randomizer-only items: the game never sees them. */
#define TERRA_ITEM_IS_OURS(i) (((i) & 0xC000u) == 0x4000u)
#define TERRA_ITEM_GEMS      0x8000u   /* | BCD amount */

bool TerraSeedChest(uint16 flag, uint16 *item);
/* Tower n = 1-5. */
bool TerraSeedTower(int n, uint16 *item);
int TerraSeedTowerCount(void);
/* Where the seed puts item: *chest_flag (chest flag) or *tower (1-5), the
 * other -1. False if the seed does not place it. */
bool TerraSeedPlacedAt(uint16 item, int *chest_flag, int *tower);
bool TerraSeedGift(uint32 site, uint16 *item);
int TerraSeedChestCount(void);
int TerraSeedGiftCount(void);

/* Shared item log (chest_log.txt): on with TERRA_CHEST_LOG or from the menu. */
FILE *TerraItemLog(void);
void TerraItemLogSetEnabled(bool on);

#endif
