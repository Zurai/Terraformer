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
 * A ware can also be a place of the seed: "shop <n> <item> <gems> <Magirocks>",
 * n: the nth ware of all lists. It is sold once, in every shop that has this
 * list, and in those that stand there once the town has grown. So the lists are
 * written when Ark is in the shop's map.
 *
 * "gone <n>" takes a ware out of its list for good.
 *
 * What is no item of the game (a continent, the ship) or has too long a name is shown as one of the
 * ids $1B-$2E, which the game has no use for; we give them name and
 * icon (terra_icon.h).
 */

/* Patches the wares as the seed asks. After the seed is (re)loaded. */
void TerraShopInit(void);
/* Arms the hooks in the shops. Once, at the start. */
void TerraShopInstall(void);
/* Once per frame. */
void TerraShopPoll(void);
/* The id of the game whose picture is that of this item of a seed. */
int TerraShopPicture(int item);
/* The wares of the seed have other names now. */
void TerraShopRestock(void);

/* What a shop sells only while Ark has none, besides the places of the seed. */
typedef struct TerraShopOnce {
    int first;              /* number of the first ware in its list */
    int id;                 /* shop head and ware */
    int map, item, price, magirocks;
    bool magic, sold;
} TerraShopOnce;
/* All of them, of the shops as they were when Ark last looked. -> how many. */
int TerraShopOnceWares(TerraShopOnce *out, int max);

/* Place n was bought; Ark has seen that it is for sale. */
bool TerraShopSold(int n);
/* Ark was in a shop that has it. */
bool TerraShopSeen(int n);
/* All places of the list at $99:list were bought, or are excluded. */
bool TerraShopEmpty(int list);

#ifdef __cplusplus
}
#endif

#endif
