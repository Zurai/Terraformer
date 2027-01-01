#ifndef TERRA_SELECT_H
#define TERRA_SELECT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

enum { TERRA_SELECT_NEW, TERRA_SELECT_CODE, TERRA_SELECT_NORMAL, TERRA_SELECTS };

typedef struct TerraSelectView {
    int choice;             /* TERRA_SELECT_...: the line under the cursor */
    int slide;              /* pixels the logo is off its place, + = right */
    unsigned frame;         /* moves the arrows */
    const char *seed;       /* typed in for the next game, "" = random */
} TerraSelectView;

/* A line in the game's big letters, 16 pixels high: A-Z a-z 0-9 - . : ! and /.
 * Calls plot for every pixel of them and their shadow; returns the width. NULL
 * only measures. */
typedef void (*TerraPlot)(int x, int y, int color);
/* x, y: its upper left corner. color and shade are handed to plot. */
int TerraText(int x, int y, const char *text, int color, int shade, TerraPlot plot);

/* What the game has packed at src, up to size bytes; returns how many. */
size_t TerraUnpack(uint32_t src, uint8_t *out, size_t size);

/* Draws this frame's picture in place of the frame driver. */
void TerraSelectDraw(const TerraSelectView *view);

#ifdef __cplusplus
}
#endif

#endif
