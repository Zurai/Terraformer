/* Shop wares, see terra_shop.h. */

#include "terra_shop.h"

#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "terra_seed.h"
#include "types.h"

#define WARES_FIRST 0x99D04Du   /* right behind the shop heads */
#define WARES_END   0x99D4E7u   /* one past the last list's $FF */

static uint8 s_vanilla[WARES_END - WARES_FIRST];
static bool s_saved;

void TerraShopInit(void)
{
    uint8 *rom = RomPtr(WARES_FIRST);
    if (!s_saved) {
        memcpy(s_vanilla, rom, sizeof s_vanilla);
        s_saved = true;
    }
    memcpy(rom, s_vanilla, sizeof s_vanilla);
    int done = 0;
    for (int i = 0; i < TerraSeedWareCount(); i++) {
        const TerraWare *w = TerraSeedWare(i);
        const uint32 at = w->addr - WARES_FIRST;
        if (w->addr < WARES_FIRST || w->addr + 4 > WARES_END || s_vanilla[at] == 0xFF ||
            w->item == 0 || w->item >= 0xC0) {
            fprintf(stderr, "[terra] ware at $%06X: no such place or item, left alone\n",
                    (unsigned)w->addr);
            continue;
        }
        rom[at] = (uint8)w->item;
        rom[at + 1] = (uint8)w->price;
        rom[at + 2] = (uint8)(w->price >> 8);
        rom[at + 3] = (uint8)w->limit;
        done++;
    }
    if (TerraSeedWareCount()) {
        fprintf(stderr, "[terra] %d shop wares placed\n", done);
        fflush(stderr);
    }
}
