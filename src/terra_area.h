#ifndef TERRA_AREA_H
#define TERRA_AREA_H

#include <vector>

#include "terra_room.h"

/*
 * All rooms of an area on one picture: a dungeon with its caves, a town with its
 * houses. The exits of the game ($81:8000) say which door leads where; every room
 * lies as near as it fits to the door it is entered by, beginning with the first,
 * and what it shows of nothing but wall around it is cut off. Of a town that grows
 * the rooms are those it has now (the flags of the running game).
 */

struct TerraAreaRoom : TerraRoom {
    int map = 0;
    int x = 0, y = 0;               /* where it lies on the picture, tiles */
};

struct TerraAreaLine { float x0, y0, x1, y1; };     /* from door to door, tiles of the picture */

struct TerraAreaPicture {
    int w = 0, h = 0;               /* tiles; 0: nothing of it can be drawn */
    std::vector<TerraAreaRoom> rooms;
    std::vector<TerraAreaLine> lines;
    std::vector<int> plots;         /* flags of the houses that are not built yet */
};

/* first: the map one gets to. alone: only this one, and all the ROM has of it. here: a
 * map of the area that has to be on it although no door leads there, as after a scene or
 * a lift, or 0; in a town, which has other maps when it grows, the picture begins there,
 * and houses that are not built yet are left out.
 * Reads the ROM and the flags, so another thread can do it. */
TerraAreaPicture TerraAreaDraw(int first, bool alone, int here);

/* One of those houses is there now: to be drawn again. */
bool TerraAreaGrown(const TerraAreaPicture &picture);

/* Where the door at this exit leads now. */
struct TerraRandoExit;
/* exits: those of one map, as TerraAreaExits gives them; *i: the first entry of a door. -> the
 * map it leads to by the flags of the running game, and *i is the entry that says so. A door that
 * is shut: where it will lead. */
int TerraAreaDoor(const std::vector<TerraRandoExit> &exits, size_t *i);
/* TerraRandoExits with what the randomizer has changed in the ROM since. */
std::vector<TerraRandoExit> TerraAreaExits(int map);

#endif
