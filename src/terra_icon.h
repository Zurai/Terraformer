/* Pictures for items that the game does not know: continents, portal, ship,
 * airplane and revivals. A Magirock looks like the game's own crystal. The sheet of item pictures has room that
 * no item uses; what is about to be seen is painted there. */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The frame (offset in bank $AA, + $8000) with the picture of one of our items,
 * and its palette (1-7). 0: it has none of its own. */
int TerraIcon(int item, int *palette);

/* The same picture for our own windows: 16 x 16 colors of that palette, 0 is
 * nothing. False: it has none. */
bool TerraIconPixels(int item, unsigned char out[256], int *palette);

/* The three bars of gold that enemies drop, 16 x 16 colors of the sprites'
 * palette 2. */
void TerraIconGold(unsigned char out[256]);
/* The tiles that the game loads for every map (numbers $00-$FF), as in the ROM. */
const unsigned char *TerraIconSprites(void);

#ifdef __cplusplus
}
#endif
