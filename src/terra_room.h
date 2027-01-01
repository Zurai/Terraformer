#ifndef TERRA_ROOM_H
#define TERRA_ROOM_H

#include <stdint.h>
#include <vector>

/*
 * The picture of a whole map (a room, a floor, a town), drawn from the player's
 * ROM as the game would load it. Nothing of the running game is touched.
 *
 * Every map has a script, 24-bit pointers at $86:959C, with shared parts at
 * $86:A28C. The highest set bit of its opcode says what comes:
 *   $80 characters    start end flag ptr dst skip   packed, to VRAM (dst & $7E) << 9
 *   $40 colors        start end dst ptr
 *   $20 tiles         start end dst flags ptr       512 of 16 x 16, four words each
 *   $10 the map       flags ptr                     width and height in pages of 256
 *                                                   pixels, then a word per tile, row by row
 *   $08 control       go to, call, return, skip ... on a flag
 *   $04 $02 $01       nothing that is seen; $00 the end
 * flags: 1 = BG1, 2 = BG2. ptr counts from the bank of the script. $99:C57A has the
 * part of the map that the camera shows. Which layer is see-through is in the
 * second byte of the map's head (pointers at $82:8000, else $83:8000), a number of
 * the list at $99:C2AE: main screen, sub screen, $2130, $2131, ..., bit 7: BG1 and
 * BG2 change places.
 *
 * Houses that a town gets later lie below the part that is shown and are copied to
 * their place: $99:D4E7, 8 bytes each, for the flags from $280 on. Word 0 is the map,
 * bit 14: one more for the same flag, bit 13: BG2, bit 15: the end; then from x y, w h
 * and to x y, in tiles; from $FFFF: a word for the tile to put at x y.
 *
 * What the game adds later is missing: animated tiles, open doors, objects.
 */

struct TerraRoom {
    int w = 0, h = 0;               /* in tiles of 16 pixels */
    int left = 0, top = 0;          /* the tile of the map in the corner */
    std::vector<uint32_t> px;       /* R G B A, 16 w x 16 h */
    std::vector<uint32_t> bare;     /* the same without light, to compare tiles */
};

/* Places on this map where a house is still to come. */
struct TerraRoomPlot { int flag, x, y, w, h; };
/* By the flags of the running game. */
std::vector<TerraRoomPlot> TerraRoomPlots(int map);

/* all: also what the camera does not show. False: this map cannot be drawn. */
bool TerraRoomDraw(int map, bool all, TerraRoom *out);

#endif
