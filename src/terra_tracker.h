#ifndef TERRA_TRACKER_H
#define TERRA_TRACKER_H

/*
 * The trackers: the locations of the seed that Ark can get to (terra_checks.h) and
 * what he has. Each stands beside the picture, the locations on the left and the
 * items on the right, or in a window of its own (terra_window.h). The items can also
 * lie over the picture with nothing behind them: the mouse moves them there and the
 * wheel changes their size.
 *
 * Over the picture they are one block, or each is where the player put it: beside the
 * life, the gems, anywhere (TrackerArrange).
 *
 * The window is as wide as the picture, so with a panel it grows
 * (TerraTrackerBaseWidth), and the host asks here where the picture goes
 * (TerraTrackerViewport). In a window of a fixed size, or in fullscreen, the
 * panels take the black bars first and make the picture smaller only if
 * those are too narrow.
 *
 * The locations are for the mouse, also while the menu is closed: a click
 * marks one as skipped or folds an area, the wheel scrolls.
 *
 * The icons are the game's own, read from the player's ROM:
 *   $E4:8000  $4000 bytes, raw 4bpp tiles, 16 to a row; an icon is 2 x 2
 *   $F3:DFB2  palette (1-6) of every item, one byte each
 *   $F2:FF15  these six palettes, 16 words each; the box replaces the first
 *             two colors by black
 * Which icon an item has is in kIcon; the game's table was not found, so it was
 * read off the box with every item in it.
 *
 * Lit is what Ark has or once had: a key that was used up still counts. Of
 * consumables only those in the pack do.
 */

#include <stdbool.h>

#ifdef __cplusplus

#include <vector>

#include "imgui.h"

/* TRACK_OURS: what only the randomizer has as items. Their pictures are those of the
 * game, terra_icon.c. */
enum TrackerGroup { TRACK_RINGS, TRACK_CONSUMABLES, TRACK_WEAPONS, TRACK_ARMOR, TRACK_OTHER, TRACK_OURS, TRACK_GROUPS };

enum { TRACK_AREAS = 64 };

/* Where a tracker is. Only the items can be over the picture. */
enum TrackerPlace { TRACK_BESIDE, TRACK_WINDOW, TRACK_OVER, TRACK_PLACES };

/* An item over the picture, put there by the player. It keeps its distance to the middle
 * of the picture, as the game's display does in 16:9. */
struct TrackerSpot {
    int item;
    int x, y;                       /* its upper left corner, from the middle and from the top, 1/1000 of the height */
    int size;                       /* in lines of 240, 0: as all of them */
};

/* The items over the picture. There are two: one for 16:9 and one for the picture as the
 * console has it, in whatever shape it is shown. */
struct TrackerLayout {
    bool used = false;              /* else it begins as the other one is */
    int columns = 0;                /* icons in a row, 0: a square */
    int size = 10;                  /* of an icon, in lines of 240 */
    int back = 0;                   /* how dark it is behind them, percent */
    int at[2] = {1000, 400};        /* where the block is, 1/1000 of the room there is */
    bool own = false;               /* no block: each is where the player put it */
    std::vector<TrackerSpot> spots;
};

struct TrackerSettings {
    bool checks = false;            /* the locations are shown */
    int checks_place = TRACK_BESIDE;
    int checks_width = 110;         /* of a panel, in lines of the 240 of the picture */
    bool checks_quest = true;       /* also those with something to do first */
    bool checks_unsure = true;
    bool checks_shut = false;       /* also those out of reach */
    bool checks_skipped = true;
    bool checks_done = false;       /* places that gave their item stay, in gray */
    bool checks_levels = true;      /* the levels of the enemies stand beside an area */
    bool checks_last = false;       /* the one that gave its item last is struck out in orange */
    bool area_hidden[TRACK_AREAS] = {};     /* in the order of kPlaceName */
    bool area_folded[TRACK_AREAS] = {};     /* only their name stands there */
    bool only_here = false;         /* the area where Ark is stands open, the others are folded */
    bool swap = false;              /* the panels change sides */
    bool items = false;             /* what Ark has is shown */
    int items_place = TRACK_BESIDE;
    int width = 90;
    int columns = 0;                /* icons in a row in its window, 0: as they fit */
    TrackerLayout over[2];          /* [1]: 16:9 */
    bool group[TRACK_GROUPS] = {true, true, true, true, true, true};
    bool hidden[0xC0] = {};         /* single items */
    bool found_only = false;
    bool best_gear = false;         /* of weapons and armor just the best in the pack */
    bool map = false;               /* the map tracker's window is open (terra_maptracker.h) */
    bool map_follow = true;         /* it shows the world Ark gets to */
    bool map_inside = true;         /* ... and the area he goes into */
    bool map_names = true;
    bool map_red = true;            /* boxes with nothing in reach are shown */
    bool map_done = true;           /* boxes with nothing left stay, in gray */
    int map_window[4] = {};         /* x, y, width, height; no width: it never was open */
    int items_window[4] = {}, checks_window[4] = {};
    int game_window[4] = {};        /* the same for the game's window; no width: where the game puts it */
};
extern TrackerSettings g_tracker;

/* The one of the picture that is shown now. */
TrackerLayout &TrackerLayoutNow(void);
/* It becomes as the other one is. */
void TrackerLayoutCopy(void);

extern const char *const kTrackerGroup[TRACK_GROUPS];

/* One line of the settings file, without and with "Tracker" keys; false: not ours. */
bool TrackerSettingSet(const char *key, const char *value);
/* All of them as lines for TrackerSettingSet. */
void TrackerSettingsWrite(FILE *f);

/* Where the picture is in the window, in ImGui's units. */
ImVec4 TrackerPicture(void);        /* x, y, width, height */
/* Something of the trackers is in the game's window. */
bool TrackerShown(void);
/* A mouse event at this place of the window is for the locations or the items. */
bool TrackerWantsMouse(float x, float y);
/* After a panel was switched or its width changed: the window follows. */
void TrackerFitWindow(SDL_Window *window);
/* The game's window: the first time back where it was last, after that true
 * once it was moved or resized and then rested a second (save the settings). */
bool TrackerKeepWindow(SDL_Window *window);

/* Once a frame, before the two below: what Ark has and can get to. */
void TrackerLook(bool playing);
/* The windows of their own. True if a setting was changed. */
bool TrackerWindows(SDL_Window *game, bool playing);
/* Before the program ends. */
void TrackerWindowsClose(void);
/* Inside of a frame of the overlay. menu: something of it is open, and the mouse is for
 * that alone. True if a setting was changed by a click. */
bool TrackerDraw(bool playing, bool menu);
/* The items over the picture are drawn above the menu in this frame: their size changes. */
void TrackerPreview(void);
/* In place of the menu: the player puts the items where they shall be, on the picture
 * itself. *open: false once that is done. True if a setting was changed. */
bool TrackerArrange(bool *open);
/* The items that can be hidden, to click on. True if one was. */
bool TrackerPickItems(void);
/* The same for the areas of the locations. */
bool TrackerPickAreas(void);

extern "C" {
#endif

/* For the host (src/main.c). */
struct SnesDisplayViewport;
/* How wide the window has to be for a picture of frame_w, with the panels. The first call of
 * ours that the host makes: it reads randomizer.ini. */
int TerraTrackerBaseWidth(int frame_w);
/* So much of the width is the picture's when the panels are as wide as they shall be. */
int TerraTrackerRoom(int drawable_w, int drawable_h);
/* Where the picture goes in the window, beside the panels. */
void TerraTrackerViewport(int frame_w, int frame_h, int drawable_w, int drawable_h,
                          struct SnesDisplayViewport *viewport);

#ifdef __cplusplus
}
#endif

#endif
