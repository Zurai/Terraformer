#ifndef TERRA_UI_H
#define TERRA_UI_H

/*
 * In-game overlay (src/terra_ui.cpp): a Dear ImGui menu bar over the running
 * game, styled after Ship of Harkinian. The first four functions are host
 * hooks (SnesDesktopHostGame in src/main.c); TerraUiRenderGl is called from
 * the SDL_GL_SwapWindow wrapper (src/terra_gl_swap.c).
 */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

struct SDL_Window;
union SDL_Event;

/* The game has a window, perhaps a new one. */
void TerraUiAttachWindow(struct SDL_Window *window);
/* 1: the event was for the overlay or a tracker, the host leaves it alone. */
int TerraUiHandleEvent(const union SDL_Event *event);
/* paused: the host's own wish. 1: the game stands still. */
int TerraUiPollPause(int paused);
/* After the machine is ready: load randomizer.ini and announce the menu. */
void TerraUiMachineReady(void);
/* randomizer.ini; only the first call reads it. */
void TerraUiLoadSettings(void);
/* The program ends: writes the statistics, closes the windows. */
void TerraUiShutdown(void);

/* Makes a seed with the settings of the Randomizer menu and starts the new
 * game with it (src/terra_newgame.h). False, with a message on the screen, if
 * there is none with these settings. */
bool TerraUiStartRandomizer(void);
/* Opens the window for the code of a seed. Its settings count for that game
 * only, those of the menu stay. */
void TerraUiEnterSeed(void);
/* The seed typed in for the next new game, "" = random. */
const char *TerraUiSeedName(void);

/* Draws the overlay into the current back buffer. Called with the window's GL
 * context current, after the host has drawn the game and right before the
 * buffer swap. Does nothing for any other window or while the menu is closed. */
void TerraUiRenderGl(struct SDL_Window *window);

/* Font and colors of the overlay for the current ImGui context. */
void TerraUiLook(float scale);

#ifdef __cplusplus
}
#endif

#endif
