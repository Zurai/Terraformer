/*
 * Terranigma — entry point for the GPU overlay.
 *
 * The framework's OpenGL presenter (snesrecomp/runner/src/desktop/opengl.c)
 * draws the game and swaps the buffers itself; it has no hook in between.
 * The link wraps SDL_GL_SwapWindow (-Wl,--wrap=SDL_GL_SwapWindow in
 * CMakeLists.txt), so every swap of the program passes through here first:
 * the overlay draws into the finished back buffer, then the real swap runs.
 * This keeps the snesrecomp submodule untouched.
 *
 * The launcher's ImGui window swaps through here as well; TerraUiRenderGl
 * ignores every window but the game's.
 */

#include <SDL3/SDL.h>

#include "terra_ui.h"

bool SDLCALL __real_SDL_GL_SwapWindow(SDL_Window *window);

bool SDLCALL __wrap_SDL_GL_SwapWindow(SDL_Window *window)
{
    TerraUiRenderGl(window);
    return __real_SDL_GL_SwapWindow(window);
}
