#pragma once
/* NTSC 2C02 vblank/NMI phase component. Caller-owned, exclusive state.
 * Tracks PPU dots, delayed rendering enable, status/control NMI line effects
 * and the CPU's two-stage edge latch. No pixel/OAM/scroll/open-bus emulation.
 * Seed a known CPU/PPU alignment/position; power/reset synchronization still
 * belongs to startup. All timestamps wrap modulo2^32.
 */
#ifndef SPY_SOURCE_PHASE_CONTEXT
#define SPY_SOURCE_PHASE_CONTEXT spy_source_phase_context
#endif
#define SPY_PHASE_TIME 0
#define SPY_PHASE_DOT 4
#define SPY_PHASE_SCANLINE 6
#define SPY_PHASE_FRAME 8
#define SPY_PHASE_CONTROL 12
#define SPY_PHASE_MASK 13
#define SPY_PHASE_VBLANK 14
#define SPY_PHASE_PREVENT 15
#define SPY_PHASE_PREV_RENDER 16
#define SPY_PHASE_RENDER 17
#define SPY_PHASE_DIRTY 18
#define SPY_PHASE_LINE 19
#define SPY_PHASE_PREV_LINE 20
#define SPY_PHASE_NEED 21
#define SPY_PHASE_PREV_NEED 22
#define SPY_PHASE_ALIGNMENT 23
#define SPY_PHASE_ACK 24
#define SPY_PHASE_ALLOW 25
#define SPY_PHASE_STATUS 26
#define SPY_SOURCE_PHASE_BYTES 27
/* advance: r23:r22=CPU cycles, r20=last-cycle operation:
 * 0 none,1 $2000 write,2 $2001 write,3 $2002 read; r18=write byte.
 * The operation happens at the source CPU bus phase, before end-cycle NMI
 * sampling. alignment is (CPU master clock - PPU offset) mod4 at cycle end.
 * Return r24=status0/2; r22=eligible pending NMI, r23=last read's vblank bit.
 * Zero cycles allowed only for op0. Invalid op/alignment is atomic.
 * accept: require eligible and ACK=0; schedule latch clear before IRQ cycle5.
 * Return0/4; caller accounts for the actual seven entry cycles separately.
 * Saved r2-r17/Y/Z, r1=0. This API never dispatches an interrupt itself.
 */
