#ifndef TERRA_SHOP_H
#define TERRA_SHOP_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Wares of the shops: "ware <address> <item> <price> <limit>" in the seed.
 *
 * ROM: shop heads at $99:CE26, 9 bytes each (map word, flag word: 0 or the
 * flag this version of the shop needs, word address of its wares, x, y,
 * kind; kind 3 = magic shop, paid in gems and Magirocks). Wares: 4 bytes
 * each (item, price word BCD, limit: 1 = only while Ark has none), $FF
 * ends the list. What a ring or pin costs in Magirocks depends on the item
 * ($92:EBEF), so only magic shops can sell those.
 *
 * A shop can also be a place of the seed: "shop <n> <item> <price>", and for
 * every head it has (a town that grows has its shops again in another map)
 * "stall <head> <n> <address>": the ware there is the place's item. It costs
 * gems only, even in a magic shop, and is sold once. Some shops share a list,
 * so the items are put there when Ark is in the shop's map.
 *
 * What is no item of the game (a continent, the ship, money) is shown as one of the
 * ids $1B-$2C, which the game has no use for; we give them name and icon.
 */

/* Patches the wares as the seed asks. After the seed is (re)loaded. */
void TerraShopInit(void);
void TerraShopInstall(void);
/* Once per frame. */
void TerraShopPoll(void);
/* The wares of the seed have other names now. */
void TerraShopRestock(void);

/* Shop n's item was bought; Ark has looked at what it sells. */
bool TerraShopSold(int n);
bool TerraShopSeen(int n);

#ifdef __cplusplus
}
#endif

#endif
