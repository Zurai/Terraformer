/*
 * Terranigma — region handling.
 *
 * The EU release (our target ROM) refuses to boot unless STAT78 ($213F)
 * reports a PAL console. The snesrecomp runtime emulates NTSC only, so the
 * boot-time check at $C7:97C9 would always jump to the "not designed for
 * your Super Famicom or Super NES" screen.
 *
 * TerraRegionCheck is a mod_hook (declared in recomp/bankc7.cfg) that skips
 * the check and continues at $C7:97D3, the instruction after the failure
 * jump. The game then runs at NTSC timing (60 Hz) instead of PAL (50 Hz).
 */

#include "terra_region.h"

#include "mod_hook.h"

#define TERRA_REGION_CHECK_PC    0xC797C9u
#define TERRA_REGION_CONTINUE_PC 0x97D3u

uint32 TerraRegionCheck(CpuState *cpu, uint32 pc24)
{
    (void)cpu;
    /* Same bank the hook was entered through, continue past the JMP. */
    return (pc24 & 0xFF0000u) | TERRA_REGION_CONTINUE_PC;
}

void TerraRegionInstall(void)
{
    snes_mod_hook_arm(TERRA_REGION_CHECK_PC, true);
}
