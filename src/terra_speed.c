/* A faster S-CPU against slowdown, see terra_speed.h. */

#include "terra_speed.h"

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "cpu_state.h"
#include "snes/snes.h"

#define FAST_CLOCKS 2

/* The game hands songs to the sound chip with pauses of a few instructions,
 * which the chip needs: after each access to the ports $2140/$2141 so many
 * accesses take their original time. $2142 is written in every frame. */
#define SOUND_ACCESSES 4096

static bool s_on;
static int s_sound;

void TerraSpeedSetEnabled(bool on)
{
    s_on = on;
}

#ifndef _MSC_VER
uint32_t __real_cpu_region_speed(uint32_t addr);
uint32_t __wrap_cpu_region_speed(uint32_t addr);

uint32_t __wrap_cpu_region_speed(uint32_t addr)
{
    if (s_on) {
        const uint32_t bank = addr >> 16 & 0xFF, offset = addr & 0xFFFF;
        const bool full = bank & 0x40;      /* no I/O in these banks */
        if (g_snes && g_snes->aluCtr)
            g_snes->aluEpoch = 0;           /* started long ago: it is done */
        if (full || offset < 0x2000 || offset >= 0x8000)
            return s_sound > 0 ? (s_sound--, __real_cpu_region_speed(addr)) : FAST_CLOCKS;
        if (offset == 0x2140 || offset == 0x2141)
            s_sound = SOUND_ACCESSES;
    }
    return __real_cpu_region_speed(addr);
}
#endif
