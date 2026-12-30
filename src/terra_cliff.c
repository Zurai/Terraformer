/* Where Ark would be locked in without claws, see terra_cliff.h. */

#include "terra_cliff.h"

#include <stdbool.h>
#include <string.h>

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

/* Eklemata: the avalanche sweeps Ark into a cave (391, 392) from which only a wall leads
 * out. Without claws the door to it ($81:D47D, 380 to 376) leads nowhere, and who falls
 * into the hole above that cave ($81:F20E, from 373) is back at its edge, where he would
 * climb out. Nothing leads back out of 380 either, so a wall of ice stands below its
 * entrance on map 375, of the pieces that the room has elsewhere: only claws get up there.
 * A saved state can still put him behind it, or stand in the door before the first poll
 * shuts it: he is led to the foot of the wall before he can set off anything, for the
 * avalanche opens the slope to the boss for good. */
#define MAP_ASCENT  375
#define WALL_X      3
#define WALL_Y      29        /* up to the cave's floor */
#define FOOT_X      64        /* pixels, below the wall */
#define FOOT_Y      560
#define MAP_CAVERN  380
#define MAP_SLOPE   373
#define MAP_SNOW    376       /* where the avalanche comes down */
#define MAP_BURIED  391       /* and where Ark is then */
#define MAP_PIT     392
#define DOOR        0x81D47Du
#define HOLE        0x81F20Eu
static bool Waits(void)
{
    return TerraSeedActive() && TerraSeedAvalancheWaits();
}

void TerraCliffTiles(int map)
{
    /* The bare ice of (8,56), but of the kind $0F as in the nest and the cave 392: that is
     * what claws hold on. The vine next to it is $0D, and anyone climbs it. */
    static const uint16 kIce[4] = {0x3E32, 0x3E3A, 0x3E42, 0x3E4A};
    if (map != MAP_ASCENT || !Waits())
        return;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 2; x++) {
            uint8 *p = &g_ram[0xA000 + ((WALL_Y + y) * 32 + WALL_X + x) * 2];
            p[0] = (uint8)kIce[y];
            p[1] = (uint8)(kIce[y] >> 8);
        }
}

static void Avalanche(int map)
{
    static const uint8 kDoor[12] = {0x17, 0x04, 0x02, 0x02, 0x78, 0x01, 0x00, 0x66, 0x58, 0x00, 0x10, 0x01};
    static const uint8 kFall[10] = {0x1F, 0x00, 0x88, 0x01, 0x00, 0x00, 0x70, 0x00, 0x80, 0x00};
    static const uint8 kBack[10] = {0x1F, 0x00, 0x75, 0x01, 0x00, 0x06, 0x58, 0x03, 0x78, 0x02};
    static int told = -1;   /* the map where it was said: once a visit */
    uint8 *door = RomPtr(DOOR), *hole = RomPtr(HOLE);
    if (memcmp(door + 3, kDoor + 3, sizeof kDoor - 3) != 0 ||
        (memcmp(hole, kFall, sizeof kFall) != 0 && memcmp(hole, kBack, sizeof kBack) != 0))
        return;
    const bool playing = map > 1;       /* on the title, a state may be loaded any moment */
    const bool shut = !playing || (Waits() && TerraInvCount(ITEM_CLAWS) == 0);
    door[2] = shut ? 0 : kDoor[2];
    memcpy(hole, shut ? kBack : kFall, sizeof kFall);
    const int x = Word(0x0966) / 16, y = Word(0x0968) / 16;
    const bool there = (map == MAP_ASCENT && x >= 2 && x <= 6 && y >= WALL_Y + 4 && y <= WALL_Y + 6) ||
                       (map == MAP_SLOPE && x >= 51 && x <= 56 && y >= 38 && y <= 45);
    if (playing && shut && TerraBoxFreeFrames() > 0 && !TerraMapsWarping()) {
        if (map == MAP_SNOW || map == MAP_CAVERN)
            TerraMapsWarpToAt(MAP_ASCENT, FOOT_X, FOOT_Y, 0, 6);
        else if (map == MAP_BURIED || map == MAP_PIT)
            TerraMapsWarpToAt(MAP_SLOPE, 856, 632, 0, 6);
    }
    if (told != map)
        told = -1;
    if (shut && there && told < 0) {
        told = map;
        TerraBoxSay(map == MAP_ASCENT ? "Too steep and icy. The Sharp Claws would hold here."
                                      : "A pit under the snow! Only claws lead out.");
    }
}

void TerraCliffPoll(void)
{
    static int last_map = -1, held, x, y;
    static bool tell;
    const int map = TerraMapsCurrent();
    Avalanche(map);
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
