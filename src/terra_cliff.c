/* The way out of the Periton's nest without claws, see terra_cliff.h. */

#include "terra_cliff.h"

#include <stdbool.h>

#include "common_rtl.h"
#include "terra_box.h"
#include "terra_maps.h"
#include "terra_seed.h"
#include "terra_state.h"
#include "types.h"

#define MAP_NEST    325
#define MAP_CAVE    342
#define MAP_FOOT    327
#define ITEM_CLAWS  0x7D
#define NEST_BOTTOM 35            /* tiles; the way past the nest lies below */
#define NEST_RIGHT  22
#define HOLD_FRAMES 45
#define PAD_HELD    0x0456u       /* both pads, as $4218 has them */
#define PAD_DOWN    0x0400

static int Word(uint32 at)
{
    return g_ram[at] | g_ram[at + 1] << 8;
}

void TerraCliffPoll(void)
{
    static int last_map = -1, held, x, y;
    static bool tell;
    const int map = TerraMapsCurrent();
    if (map != last_map) {
        tell = map == MAP_NEST && last_map == MAP_CAVE;
        last_map = map;
        held = 0;
    }
    if (map != MAP_NEST || !TerraSeedActive() || TerraInvCount(ITEM_CLAWS) > 0)
        return;
    const int ark = Word(0x0DEA);
    const int nx = Word((uint32)ark), ny = Word((uint32)ark + 2);
    if (!ark || ny / 16 >= NEST_BOTTOM || nx / 16 >= NEST_RIGHT)
        return;
    if (tell) {
        tell = false;
        TerraBoxSay("No way back without claws. Hold Down at the edge of the ledge to jump off.");
    }
    const bool down = Word(PAD_HELD) & PAD_DOWN;
    const bool busy = Word(0x0DC2) || Word(0x047C) || (Word(0x097C) & 0x0800);
    held = down && !busy && nx == x && ny == y ? held + 1 : 0;
    x = nx;
    y = ny;
    if (held >= HOLD_FRAMES) {
        held = 0;
        TerraMapsWarpToAt(MAP_FOOT, 32, 416, 0, 0x08);
    }
}
