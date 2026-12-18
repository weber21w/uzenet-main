/* Foreground only; enter with interrupts ENABLED. No C runs masked.
 * Observe a fresh completed HSYNC, then accept only TCNT1=256..511 in
 * normal CTC/HSYNC phase. The IRQ has returned before foreground can run.
 * Even the last accepted tick leaves >1280 cycles before the next compare.
 * Both transactions restore interrupts in <=18 cycles after CLI (<1440).
 * r18/r19/Z are call-clobbered; argument registers stay intact.
 */
#include <avr/io.h>
.section .text.VideoSyncSetRendering
.global VideoSyncSetRendering
VideoSyncSetRendering:
    rcall video_sync_window
    sts render_lines_count, r22
    sts first_render_line, r24
    sei
    ret
.section .text.VideoSyncSetCallback
.global VideoSyncSetCallback
VideoSyncSetCallback:
    rcall video_sync_window
    call SetUserPostVsyncCallback
    sei
    ret
/* The kernel's pre-vsync hook (unused by the kernel itself): the stack
 * monitor's per-frame check. Same synchronized two-byte update. */
.section .text.VideoSyncSetPreCallback
.global VideoSyncSetPreCallback
VideoSyncSetPreCallback:
    rcall video_sync_window
    call SetUserPreVsyncCallback
    sei
    ret
.section .text.video_sync_window
video_sync_window:
    lds r18, sync_pulse
1:
    lds r19, sync_pulse
    cp r18, r19
    breq 1b
    lds r19, sync_phase
    cpi r19, 1
    brne video_sync_window
    lds r19, _SFR_MEM_ADDR(TCNT1L)
    lds r19, _SFR_MEM_ADDR(TCNT1H)
    cpi r19, 1
    brne video_sync_window
    cli
    ret

/* Bootloader takes ownership of vectors and reinitializes its video timer.
 * Synchronize the handoff too; never mask at an arbitrary application cycle.
 */
.section .text.VideoSyncBoot
.global VideoSyncBoot
VideoSyncBoot:
    rcall video_sync_window
    jmp 0xF030

/* Preserve every register and SREG across an HSYNC gate. Used immediately
 * before compiler-generated CLI (including stack-pointer updates).
 * Startup/already-masked callers return untouched; no new masking occurs.
 * Runtime callers resume with their original flags and interrupts enabled.
 */
.section .text.VideoSyncFence
.global VideoSyncFence
VideoSyncFence:
    push r0
    in r0, _SFR_IO_ADDR(SREG)
    sbrs r0, 7
    rjmp 2f
    push r0
    push r18
    push r19
    rcall video_sync_window
    pop r19
    pop r18
    pop r0
    out _SFR_IO_ADDR(SREG), r0
2:
    pop r0
    ret
