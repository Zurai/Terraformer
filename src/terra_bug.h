#ifndef TERRA_BUG_H
#define TERRA_BUG_H

/*
 * Bug reports (the text field is in src/terra_ui.cpp): each one is a folder
 * bugs/<date>_<time>/ next to the program with
 *
 *   report.md       the text, then where and with what it happened
 *   screenshot.png  the picture of the game, without the overlay
 *   state.sav       a save state of that moment
 *   wram.bin        the 128 KiB of work RAM
 *   seed.txt        the seed, if one is loaded
 *   randomizer.ini  the settings
 *
 * and a line in bugs/index.md, the list of all of them.
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Keeps the picture at this place of the current back buffer (pixels, from
 * the top left of a window of win_w x win_h) for the next TerraBugWrite. */
void TerraBugPicture(int x, int y, int w, int h, int win_w, int win_h);
/* Writes the report; msg gets what to tell the player. Between two frames. */
void TerraBugWrite(const char *text, char *msg, size_t size);
/* Once per frame: remembers the maps passed. */
void TerraBugPoll(void);

#ifdef __cplusplus
}
#endif

#endif
