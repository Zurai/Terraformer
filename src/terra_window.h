#ifndef TERRA_WINDOW_H
#define TERRA_WINDOW_H

/*
 * A window of its own beside the game, for a tracker: made when it is switched on,
 * closed with its X, and back where it was the next time.
 *
 * It has its own GL and ImGui contexts. Nothing here touches those of the game: what
 * was current before a call is so again after it. Keys pressed in such a window are
 * the game's, they get the number of its window.
 */

#ifdef __cplusplus

#include <SDL3/SDL.h>

#include "imgui.h"

struct TerraWindow {
    const char *title;
    const char *name;               /* of its picture with TERRA_WINDOW_SHOTS */
    int *place;                     /* x, y, width, height in the settings; no width: it never was open */
    int least_w, least_h;
    void (*first)(const SDL_Rect &screen, const SDL_Rect &game, SDL_Rect *at);     /* where it opens then */
    void (*draw)(bool playing);     /* a whole ImGui frame */
    void (*closing)(void);          /* its textures go; may be null */
    void (*drawn)(int w, int h);    /* before the swap; may be null */

    SDL_Window *window;
    SDL_GLContext gl;
    ImGuiContext *ctx;
    float scale;                    /* of the font, 0: none yet */
    Uint64 moved;                   /* when the window last was, 0: saved */
    Uint64 last;                    /* when it was drawn */
    bool closed;                    /* by its X */
    int frames;
};

/* Before each swap of the game's window. Opens, draws and closes the window as *on
 * says. True if a setting was changed: it was moved or closed. */
bool TerraWindowFrame(TerraWindow *w, SDL_Window *game, bool *on, bool playing);
/* With its textures and contexts. It can be opened again. */
void TerraWindowClose(TerraWindow *w);
/* For every window that is open. True: the event was for one of them. */
bool TerraWindowEvent(SDL_Event *event, SDL_Window *game);

#endif

#endif
