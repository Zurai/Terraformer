/* Windows beside the game, see terra_window.h. */

#include "desktop/sdl_compat.h"     /* before SDL.h: the old names */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"
#include "terra_window.h"

extern "C" {
#include "terra_ui.h"
}

namespace {

std::vector<TerraWindow *> s_open;

/* The contexts of a window, and those from before when it is done. */
struct Scope {
    SDL_Window *window = SDL_GL_GetCurrentWindow();
    SDL_GLContext gl = SDL_GL_GetCurrentContext();
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    const bool ok;
    explicit Scope(const TerraWindow *w) : ok(SDL_GL_MakeCurrent(w->window, w->gl)) { ImGui::SetCurrentContext(w->ctx); }
    ~Scope()
    {
        ImGui::SetCurrentContext(ctx);
        SDL_GL_MakeCurrent(window, gl);
    }
};

/* Where it was, if there still is a screen; else beside the game. */
void Place(TerraWindow *w, SDL_Window *game)
{
    const int *r = w->place;
    const SDL_Rect want = {r[0], r[1], std::clamp(r[2], w->least_w, 8000), std::clamp(r[3], w->least_h, 8000)};
    SDL_Rect screen, both, of, at;
    const SDL_DisplayID display = r[2] > 0 ? SDL_GetDisplayForRect(&want) : 0;
    if (display && SDL_GetDisplayUsableBounds(display, &screen) && SDL_GetRectIntersection(&want, &screen, &both) &&
        both.w > 80 && both.h > 40 && want.y >= screen.y) {
        at = want;
    } else {
        if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(game), &screen) ||
            !SDL_GetWindowPosition(game, &of.x, &of.y) || !SDL_GetWindowSize(game, &of.w, &of.h))
            return;
        w->first(screen, of, &at);
    }
    SDL_SetWindowSize(w->window, at.w, at.h);
    SDL_SetWindowPosition(w->window, at.x, at.y);
}

bool Open(TerraWindow *w, SDL_Window *game)
{
    SDL_Window *window = SDL_GL_GetCurrentWindow();
    SDL_GLContext gl = SDL_GL_GetCurrentContext();
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    w->window = SDL_CreateWindow(w->title, 800, 800, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
    w->gl = w->window ? SDL_GL_CreateContext(w->window) : nullptr;
    if (w->gl) {
        SDL_GL_SetSwapInterval(0);              /* the game waits for the screen, not this */
        SDL_SetWindowMinimumSize(w->window, w->least_w, w->least_h);
        Place(w, game);
        w->ctx = ImGui::CreateContext();
        ImGui::SetCurrentContext(w->ctx);
        ImGuiIO &io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        ImGui_ImplSDL3_InitForOpenGL(w->window, w->gl);
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual, nullptr, 0);
        ImGui_ImplOpenGL3_Init("#version 150");
        w->scale = 0.0f;
        w->frames = 0;
        s_open.push_back(w);
        if (!(SDL_GetWindowFlags(game) & SDL_WINDOW_HIDDEN)) {
            SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");      /* the game stays in front */
            SDL_ShowWindow(w->window);
            SDL_ResetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN);
        }
    }
    ImGui::SetCurrentContext(ctx);
    SDL_GL_MakeCurrent(window, gl);
    if (!w->gl)
        TerraWindowClose(w);
    return w->gl != nullptr;
}

/* Developer switch TERRA_WINDOW_SHOTS=<folder>: a picture of every such window, a new
 * one each 60 frames. */
void Shot(const TerraWindow *w, int width, int height)
{
    static const char *const folder = std::getenv("TERRA_WINDOW_SHOTS");
    if (!folder || w->frames % 60)
        return;
    typedef void(APIENTRY * ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
    const ReadPixels read = (ReadPixels)SDL_GL_GetProcAddress("glReadPixels");
    SDL_Surface *shot = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ABGR8888);
    if (read && shot) {
        read(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, shot->pixels);
        SDL_FlipSurface(shot, SDL_FLIP_VERTICAL);
        SDL_SaveBMP(shot, (std::string(folder) + "/" + w->name + ".bmp").c_str());
    }
    SDL_DestroySurface(shot);
}

/* The window an event is for, 0: none. */
SDL_WindowID WindowOf(const SDL_Event *e)
{
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: return e->key.windowID;
    case SDL_EVENT_TEXT_INPUT: return e->text.windowID;
    case SDL_EVENT_MOUSE_MOTION: return e->motion.windowID;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: return e->button.windowID;
    case SDL_EVENT_MOUSE_WHEEL: return e->wheel.windowID;
    default:
        return e->type >= SDL_EVENT_WINDOW_FIRST && e->type <= SDL_EVENT_WINDOW_LAST ? e->window.windowID : 0;
    }
}

} // namespace

void TerraWindowClose(TerraWindow *w)
{
    s_open.erase(std::remove(s_open.begin(), s_open.end(), w), s_open.end());
    if (w->gl) {
        Scope scope(w);
        if (w->closing)
            w->closing();
    }
    if (w->ctx) {
        Scope scope(w);
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext(w->ctx);
        w->ctx = nullptr;
    }
    if (w->gl)                      /* and with it the textures */
        SDL_GL_DestroyContext(w->gl);
    if (w->window)
        SDL_DestroyWindow(w->window);
    w->gl = nullptr;
    w->window = nullptr;
    w->moved = 0;
}

bool TerraWindowFrame(TerraWindow *w, SDL_Window *game, bool *on, bool playing)
{
    bool changed = false;
    if (w->closed) {
        w->closed = false;
        changed = *on;
        *on = false;
    }
    if (!*on) {
        if (w->window)
            TerraWindowClose(w);
        return changed;
    }
    if (!w->window && !Open(w, game)) {
        std::fprintf(stderr, "[terra] %s: no window: %s\n", w->title, SDL_GetError());
        *on = false;
        return true;
    }
    const Uint64 now = SDL_GetTicks();
    if (w->moved && now - w->moved > 1000) {
        w->moved = 0;
        int r[4];
        if (!(SDL_GetWindowFlags(w->window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED)) &&
            SDL_GetWindowPosition(w->window, &r[0], &r[1]) && SDL_GetWindowSize(w->window, &r[2], &r[3])) {
            changed |= !std::equal(r, r + 4, w->place);
            std::copy(r, r + 4, w->place);
        }
    }
    if (now - w->last < 30 || (SDL_GetWindowFlags(w->window) & SDL_WINDOW_MINIMIZED))
        return changed;
    w->last = now;
    Scope scope(w);
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(w->window, &width, &height);
    if (!scope.ok || width <= 0 || height <= 0)
        return changed;
    const float scale = std::clamp(SDL_GetWindowDisplayScale(w->window), 1.0f, 3.0f) * 0.9f;
    if (std::fabs(scale - w->scale) > 0.01f) {
        TerraUiLook(scale);
        if (w->scale > 0.0f)
            ImGui_ImplOpenGL3_DestroyFontsTexture();
        w->scale = scale;
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    w->draw(playing);
    ImGui::Render();
#define GL(name) const auto name = (decltype(&::name))SDL_GL_GetProcAddress(#name)
    GL(glViewport); GL(glClearColor); GL(glClear);
#undef GL
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    w->frames++;
    Shot(w, width, height);
    if (w->drawn)
        w->drawn(width, height);
    SDL_GL_SwapWindow(w->window);
    return changed;
}

bool TerraWindowEvent(SDL_Event *e, SDL_Window *game)
{
    const SDL_WindowID id = WindowOf(e), games = game ? SDL_GetWindowID(game) : 0;
    if (!id || s_open.empty())
        return false;
    if (e->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && id == games) {
        SDL_Event quit = {};                    /* SDL ends the program only with its last window */
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
        return false;
    }
    TerraWindow *w = nullptr;
    for (TerraWindow *open : s_open)
        if (SDL_GetWindowID(open->window) == id)
            w = open;
    if (!w)
        return false;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        e->key.windowID = games;
        return false;
    case SDL_EVENT_TEXT_INPUT:
        e->text.windowID = games;
        return false;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        w->closed = true;
        return true;
    case SDL_EVENT_WINDOW_MOVED:
    case SDL_EVENT_WINDOW_RESIZED:
        w->moved = SDL_GetTicks();
        break;
    default:
        break;
    }
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(w->ctx);
    ImGui_ImplSDL3_ProcessEvent(e);
    ImGui::SetCurrentContext(ctx);
    return true;
}
