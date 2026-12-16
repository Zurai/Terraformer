#ifndef TERRA_SPEED_H
#define TERRA_SPEED_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Less slowdown (Enhancements menu): a faster S-CPU.
 *
 * The game drops frames when its CPU is not done with one in time; the last
 * form of Dark Gaia runs at half speed most of the time. As a PAL game it
 * counts on fields of 312 lines, while this port runs it with 262, and it never
 * asks for the fast access to its ROM that the console offers.
 *
 * With the switch on, an access to ROM or WRAM takes 2 master clocks instead of
 * 8. Nothing else changes: the picture, the sound and DMA keep their time. The
 * multiplier and divider have their result at once, because the game waits for
 * them by counting its own instructions.
 *
 * The framework prices every access with cpu_region_speed(); the link wraps
 * that call (CMakeLists.txt) instead of patching the snesrecomp submodule.
 */
void TerraSpeedSetEnabled(bool on);

#ifdef __cplusplus
}
#endif

#endif
