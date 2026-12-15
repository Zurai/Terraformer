#ifndef TERRA_SELECT_H
#define TERRA_SELECT_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The picture of the "Select Game" screen: the game's save screen with the
 * list, the title and the quill taken out and the title logo, two arrows and
 * a few lines of text put in. The emulated PPU draws it like any other
 * screen. Nothing of it reaches the game's own memory: the changes are made
 * for the drawing of one picture and undone after it.
 *
 * Logo, its colours and the letters are read from the player's ROM.
 */

typedef struct TerraSelectView {
    bool randomizer;        /* the line under the cursor */
    int slide;              /* pixels the logo is off its place, + = right */
    unsigned frame;         /* moves the arrows */
    const char *seed;       /* typed in for the next game, "" = random */
} TerraSelectView;

/* Draws this frame's picture in place of the frame driver. */
void TerraSelectDraw(const TerraSelectView *view);

#ifdef __cplusplus
}
#endif

#endif
