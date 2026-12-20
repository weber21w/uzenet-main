/* Sync-slot SPI receive qualification, not a complete field streamer.
 * Reuses the verified sparse pixel kernel and receives seventeen real bytes
 * per active line to an independent shadow buffer (9 sync, 6 front, 2 tail).
 * Exact old sync-edge and
 * routine timing are retained; the received bytes do not yet feed pixels.
 */
#define SPY_SPARSE_CUSTOM_PORCH 1
.macro SPARSE_FRONT_WORK
    /* The ninth sync receive occurs after SYNC rises. Give that pending
     * transfer eighteen clocks before the first porch read. */
    .rept 5
    nop
    .endr
    .irp offset,9,10,11,12,13,14
    in r0,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    sts spy_sparse_rx_bytes+\offset,r0
    .rept 9
    nop
    .endr
    .if \offset != 14
    .rept 5
    nop
    .endr
    .endif
    .endr
    nop
.endm
.macro SPARSE_TAIL_WORK last
    in r0,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    sts spy_sparse_rx_bytes+15,r0
    .rept 14
    nop
    .endr
    in r0,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    sts spy_sparse_rx_bytes+16,r0
    .rept 9+\last
    nop
    .endr
.endm
#define hsync_pulse spy_sparse_prefetch_hsync
#define VideoModeVsync spy_sparse_prefetch_vsync_base
#define spy_sparse_video_prime spy_sparse_prefetch_prime_base
#define spy_video_sparse spy_video_prefetch
#include "videoModeSpySparse/scanout.S"
#undef hsync_pulse
#undef VideoModeVsync
#undef spy_sparse_video_prime
#undef spy_video_sparse
#ifndef SPY_PREFETCH_SPACING
#define SPY_PREFETCH_SPACING 18
#endif
.section .bss
.global spy_sparse_rx_bytes,spy_sparse_rx_bank,spy_sparse_rx_address
spy_sparse_rx_bytes: .skip 17
spy_sparse_rx_bank: .skip 1
spy_sparse_rx_address: .skip 2
.section .text
.global VideoModeVsync,spy_sparse_video_prime,spy_sparse_prefetch_hsync
VideoModeVsync:
    rcall spy_sparse_prefetch_vsync_base
    lds r24,render_lines_count
    tst r24
    breq .Lprefetch_vsync_done
    rcall .Lprefetch_restart
.Lprefetch_vsync_done:
    ret
spy_sparse_video_prime:
    rcall spy_sparse_prefetch_prime_base
    rjmp .Lprefetch_restart
.Lprefetch_restart:
    lds r24,spy_sparse_rx_bank
    lds r22,spy_sparse_rx_address
    lds r23,spy_sparse_rx_address+1
    jmp spy_sparse_prefetch_begin
/* 159 cycles, matching the kernel's current null-mixer hsync_pulse.
 * SYNC low at cycle2, high at144. Eight low-sync SPDR reads use the
 * selected spacing; the ninth read is at146, after the rising edge.
 * Clobbers r0/ZL/flags, preserves all other GPRs. r1/r2 must be zero.
 */
spy_sparse_prefetch_hsync:
    cbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    .irp offset,0,1,2,3,4,5,6,7
    in r0,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    sts spy_sparse_rx_bytes+\offset,r0
    .if \offset != 7
    .rept SPY_PREFETCH_SPACING-4
    nop
    .endr
    .endif
    .endr
    .rept 136-7*SPY_PREFETCH_SPACING
    nop
    .endr
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    .rept 2
    nop
    .endr
    in r0,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    sts spy_sparse_rx_bytes+8,r0
    lds r30,sync_pulse
    dec r30
    sts sync_pulse,r30
    ret
