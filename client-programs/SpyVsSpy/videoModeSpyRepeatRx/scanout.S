/* Direct raw/repeat packets with one RGB bank, bounded repeat-cell SPI reception.
 * Source/lookup storage and sync framing follow the other native Spy modes.
 * The video engine saves r1-r29 once around this field call. Internal helpers
 * own their working registers; they are not general C-callable pixel APIs.
 */
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
#include "src/apu_inline.h"
.section .noinit,"aw",@nobits
.global spy_packed_source,spy_pair_source,spy_packed_lut,spy_pair_lut,palette
spy_packed_source:
spy_pair_source: .skip 2048
spy_packed_lut:
spy_pair_lut:
palette: .skip 1025
.section .bss
.global spy_packed_rows,spy_pair_workspace,spy_pair_row0,spy_pair_row1
.global spy_packed_palrow,spy_pair_palrow,spy_pair_palpacked,spy_packed_lengths
spy_packed_rows:
spy_pair_workspace:
spy_pair_row0: .skip 128
spy_pair_row1: .skip 128
spy_packed_palrow:
spy_pair_palrow: .skip 16
spy_pair_palpacked: .skip 4
spy_packed_lengths: .skip 2
.global spy_packed_audio
spy_packed_audio: .skip SPY_INLINE_BYTES
/* Bounded destination, caller initializes pointer and remaining0..128 while
 * inactive. State survives the kernel's blanking/vertical-sync register use. */
.global spy_repeat_rx_buffer,spy_repeat_rx_pointer,spy_repeat_rx_remaining
spy_repeat_rx_buffer: .skip 128
spy_repeat_rx_pointer: .skip 2
spy_repeat_rx_remaining: .skip 1
.section .text
.global InitializeVideoMode,DisplayLogo,VideoModeVsync,spy_video_repeat_rx,spy_pair_video_prime
InitializeVideoMode:
    sts render_lines_count,r1
    jmp InitSound
DisplayLogo:
    ret
VideoModeVsync:
    lds r24,render_lines_count
    tst r24
    brne .Lpacked_vsync_done
    lds r24,sync_flags
    ori r24,SYNC_FLAG_VSYNC
    sts sync_flags,r24
.Lpacked_vsync_done:
    ret
spy_pair_video_prime:
    ldi r26,lo8(spy_pair_palpacked)
    ldi r27,hi8(spy_pair_palpacked)
    ldi r30,lo8(spy_pair_palrow)
    ldi r31,hi8(spy_pair_palrow)
    ldi r20,4
    ldi r22,hi8(spy_pair_lut)
.Lpacked_prime_byte:
    ld r18,X+
    ldi r21,4
.Lpacked_prime_palette:
    mov r19,r18
    andi r19,3
    add r19,r22
    st Z+,r19
    lsr r18
    lsr r18
    dec r21
    brne .Lpacked_prime_palette
    dec r20
    brne .Lpacked_prime_byte
    ret
spy_video_repeat_rx:
    /* Enter on the next complete kernel line. The 42-clock prototype wait
     * created a 527-clock first sample interval and a 261-line field.
     * This aligns both ends with the 1820-clock timer/HSYNC cadence. */
    WAIT r16,1329
    lds r30,spy_repeat_rx_pointer
    lds r31,spy_repeat_rx_pointer+1
    lds r21,spy_repeat_rx_remaining
    ldi r16,240
    mov r3,r16
    clr r2
.Lpacked_video_line:
    sbrc r3,0
    rjmp .Lpacked_row1
    ldi r24,lo8(spy_pair_row0)
    ldi r25,hi8(spy_pair_row0)
    lds r22,spy_packed_lengths
    rjmp .Lpacked_row_ready
.Lpacked_row1:
    ldi r24,lo8(spy_pair_row1)
    ldi r25,hi8(spy_pair_row1)
    lds r22,spy_packed_lengths+1
    nop
.Lpacked_row_ready:
    /* The full resident link can place this helper beyond RCALL range.
     * Its extra CALL clock is removed from the preceding line/start wait. */
    call spy_packed_hsync
    call spy_packed_prefix
    /* Header dispatch and initial colors take 75 clocks. The remaining
     * 30-clock porch keeps the existing first-pixel position. */
    WAIT r24,30
    call spy_packed_draw_line
    dec r3
    breq .Lpacked_video_end
    WAIT r16,26
    rjmp .Lpacked_video_line
.Lpacked_video_end:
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
#include "data/sparse/repeat-rx-scanline.inc"
