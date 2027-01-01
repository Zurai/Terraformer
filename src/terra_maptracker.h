#ifndef TERRA_MAPTRACKER_H
#define TERRA_MAPTRACKER_H

/*
 * The map tracker, a window of its own beside the game, after EmoTracker: the
 * overworld or the Underworld, and on it a box for every entrance that has
 * checks of the seed behind it (terra_checks.h):
 *   green   all that is left there can be reached
 *   yellow  some of it, or something has to be done first
 *   red     nothing
 *   gray    nothing is left
 * The mouse over a box shows its checks, a click keeps the list open; there a
 * click on a check skips it, as in the location tracker. The wheel zooms, the
 * left button drags the map.
 *
 * Close to the entrance of a dungeon or town the map of that area takes the place of
 * the world (terra_area.h), with a box on every check; the five towers have a button
 * for every floor. Further out than all of it, the world is back.
 *
 * The maps are drawn from the player's ROM, nothing of them is in here:
 *   overworld   tiles as in terra_world.h; their four characters packed at
 *               $F2:CFE0, the characters (Mode 7) packed at $E8:8000, colors
 *               32-127 at $F3:EBA6
 *   Underworld  64 x 64 tiles at $D8:0000, $F2:E4F4, $E6:E278, $F3:ED26
 * Land that is still under water is shown pale.
 *
 * The window: terra_window.h.
 */

#ifdef __cplusplus

/* Before each swap of the game's window. Opens, draws and closes the window as
 * g_tracker.map says. True if a setting was changed: it was moved or closed. */
bool MapTrackerFrame(SDL_Window *game, bool playing);
/* Closes the window and lets go of its textures. Before the GL context of the game goes. */
void MapTrackerClose(void);

extern "C" {
#endif

/* Before the ROM is patched for another seed: waits for the thread that draws a room from
 * it, and has that room drawn again. */
void MapTrackerRomChanges(void);

#ifdef __cplusplus
}
#endif

#endif
