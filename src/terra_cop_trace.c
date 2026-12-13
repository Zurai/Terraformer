/*
 * Terranigma — COP script tracer (reverse-engineering aid).
 *
 * Quintet's engine drives actors and events with `COP #nn` followed by
 * inline arguments. The COP vector lands at $80:8378 (see
 * vault note "Terranigma COP-Skriptsystem"). A mod_hook on that first
 * instruction (recomp/bank80.cfg) sees every script command before the
 * dispatcher runs, with the interrupt frame still on the stack:
 *
 *   S+1 = P, S+2/S+3 = return PC (byte after the command byte), S+4 = PB
 *
 * Enabled from the in-game menu (Debug > COP tracer, "new" mode; a new
 * cop_trace.log each time) or at startup with TERRA_COP_TRACE:
 *   TERRA_COP_TRACE=new  log each COP call site the first time it runs
 *                        (default for any other value; per-frame loops
 *                        show up once, new events stand out)
 *   TERRA_COP_TRACE=all  log every COP call (large!)
 *
 * Output: cop_trace.log in the working directory, one line per entry:
 *   <ms> <n> COP <cmd> @ <bank:addr of COP> X=<actor> Y=<y> args <8 bytes>
 */

#include "terra_cop_trace.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "common_rtl.h"
#include "mod_hook.h"

#define TERRA_COP_DISPATCH_PC 0x808378u
#define TERRA_COP_ARG_BYTES   8

static FILE *s_log;
static int s_log_all;
static unsigned long s_calls;
static clock_t s_start;
static uint8 s_seen[1u << 21]; /* one bit per 24-bit PC */

static uint8 TraceReadByte(const CpuState *cpu, uint32 addr24)
{
    uint8 bank = (uint8)(addr24 >> 16);
    uint16 addr = (uint16)addr24;
    if (bank == 0x7E || bank == 0x7F)
        return cpu->ram[((uint32)(bank - 0x7E) << 16) | addr];
    if ((bank & 0x40) == 0 && addr < 0x2000)
        return cpu->ram[addr]; /* low WRAM mirror */
    if ((bank & 0x40) == 0 && addr < 0x8000)
        return 0; /* I/O, not traced */
    return *RomPtr(addr24);
}

uint32 TerraCopTrace(CpuState *cpu, uint32 pc24)
{
    (void)pc24;
    if (!s_log)
        return 0;

    uint16 s = cpu->S;
    uint16 ret = (uint16)(cpu->ram[(uint16)(s + 2)] | (cpu->ram[(uint16)(s + 3)] << 8));
    uint8 pb = cpu->ram[(uint16)(s + 4)];
    uint32 cmd_addr = ((uint32)pb << 16) | (uint16)(ret - 1);
    uint32 cop_addr = ((uint32)pb << 16) | (uint16)(ret - 2);
    s_calls++;

    if (!s_log_all) {
        uint32 bit = cop_addr & 0xFFFFFFu;
        if (s_seen[bit >> 3] & (1u << (bit & 7)))
            return 0;
        s_seen[bit >> 3] |= (uint8)(1u << (bit & 7));
    }

    uint8 cmd = TraceReadByte(cpu, cmd_addr);
    unsigned long ms = (unsigned long)((clock() - s_start) * 1000 / CLOCKS_PER_SEC);
    fprintf(s_log, "%8lu %8lu COP %02X @ %02X:%04X X=%04X Y=%04X args",
            ms, s_calls, cmd, pb, (unsigned)(uint16)(ret - 2), cpu->X, cpu->Y);
    for (int i = 0; i < TERRA_COP_ARG_BYTES; i++)
        fprintf(s_log, " %02X", TraceReadByte(cpu, ((uint32)pb << 16) | (uint16)(ret + i)));
    fputc('\n', s_log);
    fflush(s_log);
    return 0; /* always run the real dispatcher */
}

static void TraceOpen(int log_all)
{
    if (s_log)
        return;
    s_log_all = log_all;
    memset(s_seen, 0, sizeof s_seen);
    s_calls = 0;
    s_log = fopen("cop_trace.log", "w");
    if (!s_log)
        return;
    s_start = clock();
    fprintf(s_log, "# Terranigma COP trace, mode=%s\n", s_log_all ? "all" : "new");
    fprintf(s_log, "#       ms    calls     cmd   COP at    actor  Y      args (bytes after the command)\n");
    fflush(s_log);
    snes_mod_hook_arm(TERRA_COP_DISPATCH_PC, true);
}

void TerraCopTraceInstall(void)
{
    const char *mode = getenv("TERRA_COP_TRACE");
    if (mode && mode[0])
        TraceOpen(strcmp(mode, "all") == 0);
}

void TerraCopTraceSetEnabled(bool on)
{
    if (on) {
        TraceOpen(0);
    } else if (s_log) {
        snes_mod_hook_arm(TERRA_COP_DISPATCH_PC, false);
        fclose(s_log);
        s_log = NULL;
    }
}

bool TerraCopTraceEnabled(void)
{
    return s_log != NULL;
}
