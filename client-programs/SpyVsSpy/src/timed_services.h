#pragma once
/* Source $80A6 pads, $8F37 all graphics services, $E663 input edge.
 * Same source-register entry/result ABI as timed_players.h. Entire source
 * graph is resident AVR. Calls every completed instruction through the phase
 * work bridge; foreground I/O prepays its clocks at the actual source bus.
 * Three-byte caller-owned entry SP/active context. Quiescent bytes all zero.
 * Required spy_source_pad_bus: r18=kind0read/1write, addressr23:r22,
 * writebyter20, current source timestamp in SOURCE_CLOCK_CONTEXT.
 * Return r24=full raw bus byte, r25=status. Preserve r2-r17/Y/Z/r20/r22:r23.
 * This is an explicit deterministic input-device binding, not a fake sample
 * at function return. The platform must bind local/rollback input history.
 */
#include "source_clock.h"
#include "source_phase.h"
#include "timed_nmi.h"
#ifndef SPY_TIMED_SERVICES_CONTEXT
#define SPY_TIMED_SERVICES_CONTEXT spy_timed_services_context
#endif
#define SPY_TIMED_SERVICES_BYTES 3
