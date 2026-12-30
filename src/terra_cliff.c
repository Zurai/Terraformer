/* Where Ark would be locked in without claws, see terra_cliff.h. */

#include "terra_cliff.h"

#include <stdbool.h>
#include <string.h>

#include "common_rtl.h"
#include "snes/ppu.h"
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
 * climb out. That hole is only there once the avalanche came down ($297). Nothing leads
 * back out of 380 either, so a wall of ice stands below its entrance on map 375, with the
 * holds of Grecliff: only claws get up there.
 * A saved state can still put him behind it, or stand in the door before the first poll
 * shuts it: he is led to the foot of the wall before he can set off anything, for the
 * avalanche opens the slope to the boss for good. */
#define MAP_ASCENT  375
#define WALL_X      3
#define WALL_Y      30        /* up to the ledge before the cave */
#define FOOT_X      64        /* pixels, below the wall */
#define FOOT_Y      560
#define MAP_CAVERN  380
#define MAP_SLOPE   373
#define MAP_SNOW    376       /* where the avalanche comes down */
#define MAP_BURIED  391       /* and where Ark is then */
#define MAP_PIT     392
#define DOOR        0x81D47Du
#define HOLE        0x81F20Eu
#define FLAG_FALLEN    0x297  /* the avalanche */
#define FLAG_CAVE_OPEN 0x29C

/* terra_room.cpp: an 8x8 tile, 32 bytes, as that map loads it. */
bool TerraRoomChar(int map, int n, uint8_t *out);

static bool Waits(void)
{
    return TerraSeedActive() && TerraSeedAvalancheWaits();
}

/* 8x8 tiles of Grecliff's walls for claws, and where they go: the room leaves those empty
 * and no tile of its own shows them. Rock has the same order of colors in both places. */
#define MAP_CLAWS   325
#define CHARS       10
static const uint16 kFrom[CHARS] = {0x110, 0x111, 0x120, 0x121, 0x130, 0x131, 0x140, 0x141, 0x142, 0x143};
static const uint16 kTo[CHARS] = {0x12A, 0x12B, 0x12C, 0x12D, 0x12E, 0x12F, 0x13A, 0x13B, 0x13C, 0x13D};

/* The wall as tiles that the room does not have: two rows in turn, and the lowest. */
#define TILE_DEFS   0x2000    /* $7E, four words each */
#define NEW_TILE    0x0F2
static const uint16 kNew[3][4] = {
    {0x0D2A, 0x0D2B, 0x0D2C, 0x0D2D}, {0x0D2E, 0x0D2F, 0x0D3A, 0x0D3B}, {0x0D2E, 0x0D2F, 0x0D3C, 0x0D3D},
};
/* The rock to the right of the cave ended level with its floor. It goes down as far as the
 * wall now, and its shadow with it. Before the cave is a ledge of snow. 0x3Exx: kind $0F,
 * what claws hold on, as in the nest and the cave 392. (A vine is $0D, and anyone climbs it.) */
#define SHAPE_Y     27
static const uint16 kShape[8][8] = {
    {0, 0, 0x1C38, 0x1C39, 0x1C3C, 0x1C75, 0, 0},
    {0x0001, 0x0002, 0x1C70, 0x1C39, 0x1C3C, 0x1C75, 0, 0},
    {0x01B8, 0x01B9, 0x1C38, 0x1C39, 0x1C3C, 0x1C75, 0x0004, 0x0003},
    {0x3EF3, 0x3EF3, 0x1C70, 0x1C39, 0x1C3C, 0x1C75, 0x0003, 0x0004},
    {0x3EF2, 0x3EF2, 0x1C38, 0x1C39, 0x1C3C, 0x1C75, 0x0004, 0x0003},
    {0x3EF4, 0x3EF4, 0x1C40, 0x1C41, 0x1C44, 0x1C7D, 0x0003, 0x0004},
    {0, 0, 0x0FB5, 0x1DB6, 0x184C, 0x0C4D, 0x0004, 0x0003},
    {0, 0, 0x0003, 0x0004, 0x0003, 0x0004, 0x00B8, 0x00B9},
};

static uint8 *Place(int x, int y)
{
    return &g_ram[0xA000 + (y * 32 + x) * 2];
}

static void Put(uint8 *p, uint16 word)
{
    p[0] = (uint8)word;
    p[1] = (uint8)(word >> 8);
}

void TerraCliffTiles(int map)
{
    /* The cave under the avalanche: the door is open as soon as the room is drawn. The scene
     * there is cut short, and with it the goat that opens the door. */
    if (map == MAP_BURIED && TerraSeedActive() && !TerraFlag(FLAG_CAVE_OPEN)) {
        TerraSetFlag(FLAG_CAVE_OPEN, true);
        for (int y = 0; y < 3; y++)     /* as $99:D5EF has it, but that was read already */
            memcpy(&g_ram[0xA000 + ((18 + y) * 16 + 7) * 2], &g_ram[0xA000 + (48 + y) * 16 * 2], 2);
    }
    if (map != MAP_ASCENT || !Waits())
        return;
    for (int n = 0; n < 3; n++)
        for (int i = 0; i < 4; i++)
            Put(&g_ram[TILE_DEFS + (NEW_TILE + n) * 8 + i * 2], kNew[n][i]);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            if (kShape[y][x])
                Put(Place(WALL_X + x, SHAPE_Y + y), kShape[y][x]);
}

/* The wall's picture, whenever the room has loaded its own over it. */
static void WallPicture(int map)
{
    static uint8 chars[CHARS][32];
    static int have;        /* 1: read, -1: not to be had */
    if (map != MAP_ASCENT || Place(WALL_X, WALL_Y)[0] != 0xF3 || Place(WALL_X, WALL_Y)[1] != 0x3E)
        return;
    if (!have) {
        have = 1;
        for (int i = 0; i < CHARS; i++)
            if (!TerraRoomChar(MAP_CLAWS, kFrom[i], chars[i]))
                have = -1;
    }
    for (int i = 0; have > 0 && i < CHARS; i++)
        for (int w = 0; w < 16; w++)
            g_ppu->vram[kTo[i] * 16 + w] = (uint16)(chars[i][w * 2] | chars[i][w * 2 + 1] << 8);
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
    const bool there = map == MAP_SLOPE && TerraFlag(FLAG_FALLEN) && x >= 51 && x <= 56 && y >= 38 && y <= 45;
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
        TerraBoxSay("No way out of that hole without the Sharp Claws.");
    }
}

void TerraCliffPoll(void)
{
    static int last_map = -1, held, x, y;
    static bool tell;
    const int map = TerraMapsCurrent();
    Avalanche(map);
    WallPicture(map);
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
