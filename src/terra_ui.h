#ifndef TERRA_UI_H
#define TERRA_UI_H

/*
 * In-game overlay (src/terra_ui.cpp): a Dear ImGui menu bar over the running
 * game, styled after Ship of Harkinian. The first four functions are host
 * hooks (SnesDesktopHostGame in src/main.c); TerraUiRenderGl is called from
 * the SDL_GL_SwapWindow wrapper (src/terra_gl_swap.c).
 */

#ifdef __cplusplus
extern "C" {
#endif

struct SDL_Window;
union SDL_Event;

void TerraUiAttachWindow(struct SDL_Window *window);
int TerraUiHandleEvent(const union SDL_Event *event);
int TerraUiPollPause(int paused);
/* After the machine is ready: load randomizer.ini and announce the menu. */
void TerraUiMachineReady(void);
void TerraUiShutdown(void);

/* Draws the overlay into the current back buffer. Called with the window's GL
 * context current, after the host has drawn the game and right before the
 * buffer swap. Does nothing for any other window or while the menu is closed. */
void TerraUiRenderGl(struct SDL_Window *window);

#ifdef __cplusplus
}
#endif

#endif
