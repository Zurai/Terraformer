#ifndef TERRA_TRACKER_INTERNAL_H
#define TERRA_TRACKER_INTERNAL_H

/*
 * What the parts of the item and the location tracker share. Nothing else includes this, the way
 * in is terra_tracker.h. What a function does stands where it is defined.
 *
 *   terra_tracker.cpp            the way in: where the trackers are, in the game's window and in their own
 *   terra_tracker_items.cpp      what Ark has, its icons, and the items in rows
 *   terra_tracker_over.cpp       the items over the picture
 *   terra_tracker_arrange.cpp    the player puts each of them where it shall be
 *   terra_tracker_checks.cpp     the list of locations
 *   terra_tracker_settings.cpp   their lines in randomizer.ini
 */

#include "desktop/sdl_compat.h"     /* before SDL.h: the old names */
#include <SDL3/SDL.h>

#include <cstdint>
#include <vector>

#include "terra_tracker.h"

extern "C" {
#include "terra_seed.h"
}

namespace tracker {

const int kLines = 240;             /* of a window at scale 1 (host_main.c) */
const int kOverLeast = 5, kOverMost = 30;       /* an icon over the picture, in lines */

/* ---- terra_tracker.cpp --------------------------------------------------- */

extern ImVec4 g_picture;            /* the game's picture, in pixels of the window */
extern int g_picture_w;             /* so many of its pixels are in a line */
int Units();
bool BeginPanel(const char *name, const ImVec4 &panel, ImGuiWindowFlags more);

/* ---- terra_tracker_items.cpp --------------------------------------------- */

enum { STARSTONE = 0x4C, TIME_BOMB = 0x48, BOX = 0x7A, ROCSPEAR = 0x83, ELLECAPE = 0xBF, BOMBS = 7, LOG = 0x5E, LOGS = 9,
       FLOWER = 0x5A };

/* What opens the way through a seed: always shown. */
const int kKeys[] = {BOX, 0x7C, 0x3F, ROCSPEAR, 0x7D, 0x33, 0x35, 0x36, 0x43, 0x3E, 0x37, 0x38, 0x39, 0x3A,
                     0x4A, 0x7E, 0x49, 0x4B, 0x32, ELLECAPE,
                     STARSTONE, TIME_BOMB, LOG, FLOWER};

/* Items of the randomizer stand behind the game's as if they were $60 on, which
 * do not exist. */
enum { OURS_FIRST = 0x60, MAGIROCK = 0x60 + 3 };
const struct { int item, row; } kOurs[] = {
    {TERRA_ITEM_PORTAL, 0}, {TERRA_ITEM_SHIP, 0}, {TERRA_ITEM_PLANE, 0}, {TERRA_ITEM_MAGIROCK, 0},
    {TERRA_ITEM_CONTINENT | 1, 1}, {TERRA_ITEM_CONTINENT | 2, 1}, {TERRA_ITEM_CONTINENT | 3, 1},
    {TERRA_ITEM_CONTINENT | 4, 1}, {TERRA_ITEM_CONTINENT | 5, 1},
    {TERRA_ITEM_REVIVAL | 1, 2}, {TERRA_ITEM_REVIVAL | 2, 2}, {TERRA_ITEM_REVIVAL | 3, 2},
    {TERRA_ITEM_REVIVAL | 4, 2}, {TERRA_ITEM_REVIVAL | 5, 2},
    /* at the end: the settings count them */
    {TERRA_ITEM_CONTINENT | 6, 1}, {TERRA_ITEM_CONTINENT | 7, 1},
};

extern const uint8_t kIcon[0xC0];      /* of every item, 0 = none */

bool IsKeyItem(int item);
std::vector<int> GroupItems(int group);
const char *NameOf(int item);
void Look(bool playing);

void MakeTexture();
void DropTexture();
void Icon(ImDrawList *draw, ImVec2 at, float size, int item, bool lit);
void Number(ImDrawList *draw, ImVec2 at, float size, const char *text);
void Paint(ImDrawList *draw, ImVec2 at, float size, int item);

/* Where the player puts the items: whatever is the best of what is in the pack. */
enum { BEST_WEAPON = 0xC0, BEST_ARMOR = 0xC1 };

struct Grid {
    int across = 0, down = 0;
    std::vector<int> items;         /* 0: nothing there */
};

int Now(int item);
int Square(int count);
Grid MakeGrid(int across);
float GapOf(float icon);
ImVec2 SizeOf(const Grid &grid, float icon);
void PaintGrid(ImDrawList *draw, const Grid &grid, ImVec2 at, float icon, bool tell = true);
void DrawItems(const ImVec4 &panel, bool beside);

/* ---- terra_tracker_over.cpp, terra_tracker_arrange.cpp -------------------- */

extern ImVec4 g_over;               /* where they are, in ImGui's units; no width: nowhere */
extern bool g_drag;                 /* the mouse moves them */
extern bool g_preview;
extern bool g_arranging;            /* the player moves them now, that draws them too */
bool Over();
int Black();
ImVec4 Picture();
float IconOver(const ImVec4 &picture, int lines);
ImVec4 SpotAt(const ImVec4 &picture, const TrackerSpot &spot);
void PaintSpots(ImDrawList *draw);
bool DrawOver(bool menu);
void Arrange(const ImVec4 &picture);

/* ---- terra_tracker_checks.cpp -------------------------------------------- */

void FindLast(int count);
bool DrawChecks(bool playing, const ImVec4 &panel);

} // namespace tracker

#endif
