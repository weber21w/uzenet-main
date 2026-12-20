#pragma once
#include "source_clock.h"
#include "source_devices.h"
/* Direct native compilation of the original NMI graph. No opcode interpreter.
 * apply: r25:r24=loaded source ZP; r24=status; saved r2-r17/Y, r1=0.
 * Adds the source seven-cycle NMI entry, instruction work, actual DMA stalls
 * and all bus timestamps to the source clock. Caller supplies eligible entry,
 * never a bus timestamp feed or elapsed duration. Own SPI across this call.
 * State is banked with coherent live ZP/page4/page7; page2 DMA reads SPI.
 * Context scratch: saved native SP(2), active(1), last source bus PC(2).
 * SP/active clear on normal/error return; no reentrant entry (status4).
 * Pending source cycles flush at32768 as well as each I/O/return; the native
 * APU bus synchronizes at those service points without a supplied duration.
 * PPU phase, interrupt recognition, waveform output and raster coexistence
 * still need separate integration. Quiescent snapshots include the clock,
 * device/PPU state, and source RAM; no live native stack may be replayed.
 */
#ifndef SPY_TIMED_NMI_CONTEXT
#define SPY_TIMED_NMI_CONTEXT spy_timed_nmi_context
#endif
#define SPY_TIMED_NMI_BYTES 5
#ifndef SPY_TIMED_PPU_HIGH
#define SPY_TIMED_PPU_HIGH spy_timed_ppu_high
#endif
