#ifndef TERRA_TRACKER_H
#define TERRA_TRACKER_H

/*
 * The item tracker: a panel beside the picture with what Ark has.
 *
 * The window is as wide as the picture, so with a panel it grows
 * (TerraTrackerBaseWidth), and the host asks here where the picture goes
 * (TerraTrackerViewport). In a window of a fixed size, or in fullscreen, the
 * panel takes the black bars first and makes the picture smaller only if
 * those are too narrow.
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

#include "imgui.h"

enum TrackerGroup { TRACK_RINGS, TRACK_CONSUMABLES, TRACK_WEAPONS, TRACK_ARMOR, TRACK_OTHER, TRACK_GROUPS };

struct TrackerSettings {
    bool items = false;             /* shown */
    int width = 90;                 /* of a panel, in lines of the 240 of the picture */
    bool group[TRACK_GROUPS] = {true, true, true, true, true};
    bool hidden[0xC0] = {};         /* single items */
    bool found_only = false;
};
extern TrackerSettings g_tracker;

extern const char *const kTrackerGroup[TRACK_GROUPS];

/* One line of the settings file, without and with "Tracker" keys; false: not ours. */
bool TrackerSettingSet(const char *key, const char *value);
void TrackerSettingsWrite(FILE *f);

/* Where the picture is in the window, in ImGui's units. */
ImVec4 TrackerPicture(void);        /* x, y, width, height */
bool TrackerShown(void);
/* After g_tracker.items or .width was changed: the window follows. */
void TrackerFitWindow(SDL_Window *window);

/* Inside of a frame of the overlay. */
void TrackerDraw(bool playing);
/* The items that can be hidden, to click on. True if one was. */
bool TrackerPickItems(void);

extern "C" {
#endif

/* For the host (src/main.c). */
struct SnesDisplayViewport;
int TerraTrackerBaseWidth(int frame_w);
void TerraTrackerViewport(int frame_w, int frame_h, int drawable_w, int drawable_h,
                          struct SnesDisplayViewport *viewport);

#ifdef __cplusplus
}
#endif

#endif
