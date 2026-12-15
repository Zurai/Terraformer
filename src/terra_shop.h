#ifndef TERRA_SHOP_H
#define TERRA_SHOP_H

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
 */

/* Patches the wares as the seed asks. After the seed is (re)loaded. */
void TerraShopInit(void);

#ifdef __cplusplus
}
#endif

#endif
