#ifndef TERRA_MENU_H
#define TERRA_MENU_H

#include <stddef.h>
#include <stdint.h>

/* Host hooks for the in-game randomizer menu (SnesDesktopHostGame). */
union SDL_Event;
struct SnesHiresField;

int TerraMenuHandleEvent(const union SDL_Event *event);
int TerraMenuPollPause(int paused);
int TerraMenuDrawFrame(uint8_t *dst, size_t pitch, const uint8_t *field,
                       int frame_w, int frame_h, double alpha);
int TerraMenuDrawHiresFrame(uint8_t *dst, size_t pitch,
                            const struct SnesHiresField *field,
                            int frame_w, int frame_h, double alpha);
/* After the machine is ready: build the menu and show the seed on screen. */
void TerraMenuMachineReady(void);

#endif
