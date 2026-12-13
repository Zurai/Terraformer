#ifndef TERRA_COP_TRACE_H
#define TERRA_COP_TRACE_H

#include "cpu_state.h"

/* mod_hook callback on the COP dispatcher entry ($80:8378). Logs only. */
uint32 TerraCopTrace(CpuState *cpu, uint32 pc24);

/* Opens cop_trace.log and arms the hook if TERRA_COP_TRACE is set. */
void TerraCopTraceInstall(void);

#endif
