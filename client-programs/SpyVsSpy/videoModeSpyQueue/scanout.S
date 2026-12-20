/* Queue ownership in the direct repeat/SPI raster. Source/LUT allocation and
 * sync/mixer contracts follow videoModeSpyRepeatRx. Three packet slots are
 * contiguous; the producer workspace aliases their first278 bytes while blank.
 * Generic queue APIs run only while inactive. The field owns r0/r22/r23 between
 * the late pixel peek and next-row commit; HSYNC follows commit and may use r0.
 * A DISPLAY slot must already be acquired before entering this mode.
 * A completed armed receive is published in the last cell, before peek. Z/r21
 * are authoritative until the field exit saves pointer/count to the context.
 * Stream-left bounds active prefix arming. Full-field palette updates and
 * sufficient receive service for every scene remain unfinished.
 */
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
#include "src/apu_inline.h"
#include "src/row_queue.h"
#include "src/row_queue_raster.inc"
.section .noinit,"aw",@nobits
.global spy_packed_source,spy_pair_source,spy_packed_lut,spy_pair_lut,palette
spy_packed_source:
spy_pair_source: .skip 2048
spy_packed_lut:
spy_pair_lut:
palette: .skip 1025
.section .bss
.global spy_packed_rows,spy_pair_workspace,spy_pair_row0,spy_pair_row1,spy_pair_row2
.global spy_packed_palrow,spy_pair_palrow,spy_pair_palpacked,spy_packed_lengths
spy_packed_rows:
spy_pair_workspace:
spy_pair_row0: .skip 128
spy_pair_row1: .skip 128
spy_pair_row2: .skip 128
spy_packed_palrow:
spy_pair_palrow: .skip 16
spy_pair_palpacked: .skip 4
spy_packed_lengths: .skip 2
.global spy_packed_audio
spy_packed_audio: .skip SPY_INLINE_BYTES
.global spy_row_queue_state
spy_row_queue_state: .skip SPY_ROW_QUEUE_BYTES
.global spy_queue_stream_left
spy_queue_stream_left: .skip 1
.global spy_repeat_rx_buffer,spy_repeat_rx_pointer,spy_repeat_rx_remaining
.set spy_repeat_rx_buffer,spy_pair_row2
.set spy_repeat_rx_pointer,spy_row_queue_state+SPY_ROW_QUEUE_POINTER
.set spy_repeat_rx_remaining,spy_row_queue_state+SPY_ROW_QUEUE_REMAINING
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_queue,spy_pair_video_prime
InitializeVideoMode:
    sts render_lines_count,r1
    jmp InitSound
DisplayLogo:
    ret
VideoModeVsync:
    lds r24,render_lines_count
    tst r24
    brne .Lqueue_vsync_done
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
.Lqueue_vsync_done:
    ret
spy_pair_video_prime:
    ldi r26,lo8(spy_pair_palpacked)
    ldi r27,hi8(spy_pair_palpacked)
    ldi r30,lo8(spy_pair_palrow)
    ldi r31,hi8(spy_pair_palrow)
    ldi r20,4
    ldi r22,hi8(spy_pair_lut)
.Lqueue_prime_byte:
    ld r18,X+
    ldi r21,4
.Lqueue_prime_palette:
    mov r19,r18
    andi r19,3
    add r19,r22
    st Z+,r19
    lsr r18
    lsr r18
    dec r21
    brne .Lqueue_prime_palette
    dec r20
    brne .Lqueue_prime_byte
    ret
spy_video_queue:
    /* Ten entry clocks construct the current DISPLAY pointer, and commit's
     * eighteen clocks replace the former eight-clock alternating selector. */
    WAIT r16,1309
    lds r30,spy_repeat_rx_pointer
    lds r31,spy_repeat_rx_pointer+1
    lds r21,spy_repeat_rx_remaining
    lds r24,spy_row_queue_state+SPY_ROW_QUEUE_DISPLAY
    lsr r24
    ldi r22,0
    ror r22
    mov r23,r24
    subi r22,lo8(-(spy_packed_rows))
    sbci r23,hi8(-(spy_packed_rows))
    ldi r24,SPY_ROW_QUEUE_NONE
    mov r0,r24
    ldi r16,240
    mov r3,r16
    clr r2
.Lqueue_video_line:
    SPY_ROW_QUEUE_COMMIT spy_row_queue_state
    movw r24,r22
    call spy_packed_hsync
    call spy_packed_prefix
    /* A53-clock arm plus CALL replaces the30-clock porch and27-clock draw
     * lead. Its common return loads r25 with the publisher's READY cache. */
    call spy_queue_arm
    call spy_packed_draw_line
    dec r3
    breq .Lqueue_video_end
    WAIT r16,16
    rjmp .Lqueue_video_line
.Lqueue_video_end:
    sts spy_repeat_rx_pointer,r30
    sts spy_repeat_rx_pointer+1,r31
    sts spy_repeat_rx_remaining,r21
    WAIT r16,30
    rcall hsync_pulse
    clr r1
    lds r30,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    ori r30,SYNC_FLAG_VSYNC
    eor r30,r20
    sts sync_flags,r30
    ldi r30,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r30
    ret
#include "src/row_queue_arm.inc"
#include "data/sparse/queue-scanline.inc"
