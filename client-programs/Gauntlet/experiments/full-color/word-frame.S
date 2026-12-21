/* Full-width streamed color frame: existing 8-line HUD +184 world lines.
 * A circular 32x25-tile SPI viewport duplicates its first 31 columns, so
 * horizontal wrap never needs a mid-line SPI command. No new BSS.
 * fc_word_address uses existing big-endian s240_address[3]; row is 0..199.
 * Entry/exit wrapper is C ABI for the timing fixture. FC_WORD_KERNEL_FRAME
 * adds the tested IRQ entry/exit. Fine-X mode shifts HUD and world together
 * by seven output pixels to fit the clipped head in the existing porch;
 * width/resolution and all 1820-cycle line periods remain unchanged.
 */
#include <avr/io.h>
#include "raster-wait.h"
#ifndef FC_WORD_SCROLL
#define FC_WORD_SCROLL 0
#endif
#ifndef FC_WORD_LEFT_PAD
#if FC_WORD_SCROLL
#define FC_WORD_LEFT_PAD 2
#else
#define FC_WORD_LEFT_PAD 19
#endif
#endif
#ifndef FC_WORD_TAIL_PAD
#if FC_WORD_SCROLL
#define FC_WORD_TAIL_PAD 4
#else
#define FC_WORD_TAIL_PAD 46
#endif
#endif
.section .text.FullColorWordFrame,"ax",@progbits
#if FC_WORD_KERNEL_FRAME
.global fc_frame_entry,fc_frame_exit
fc_frame_entry:
    fc_wait 1327-FC_DISPATCH_CYCLES
    rcall FullColorWordFrameBody
    lds r30,fc_sync_flags
    ori r30,5 /* bit2: a complete color picture was actually displayed */
    ldi r20,2
    eor r30,r20
    sts fc_sync_flags,r30
    ldi r16,(1<<OCF1B)|(1<<OCF1A)|(1<<TOV1)
    sts _SFR_MEM_ADDR(TIFR1),r16
    clr r1
fc_frame_exit:
    ret
#endif
.global FullColorWordFrame,FullColorWordFrameBody,FullColorWordTimedLine,fc_word_line_end
FullColorWordFrame:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    rcall FullColorWordFrameBody
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret
FullColorWordFrameBody:
    lds r4,fc_word_address+2
    lds r5,fc_word_address+1
    lds r13,fc_word_row
    clr r12
    ldi r16,3
    mov r11,r16
    ldi r16,184
    mov r10,r16
    ldi r16,1
    mov r14,r16
    ldi r16,5
    mov r15,r16
    .rept 7
    call fc_hud_timed_line
    .endr
    call .Lword_hud_last
.Lword_frame_loop:
    call FullColorWordTimedLine
    dec r10
    brne .Lword_frame_loop
    nop
    /* SPI HSYNC starts three cycles after entry. Balance the last one
     * before returning to the ordinary mixer/HSYNC entry. */
    nop
    nop
    nop
    .rept 6
    nop
    .endr
    call fc_hsync_pulse
    ret
.Lword_hud_last:
    call fc_hsync_pulse
    movw r28,r14
    clr r2
    fc_wait 34+42*FC_WORD_SCROLL
    call fc_hud_pixels
    movw r14,r4
    fc_wait 62-42*FC_WORD_SCROLL
    ret
FullColorWordTimedLine:
    mov r6,r14
    mov r7,r15
    call fc_word_hsync_spi
    fc_wait FC_WORD_LEFT_PAD
    call FullColorWordStreamLine
    ldi r24,189
    add r14,r24
    adc r15,r1
    inc r13
    ldi r24,200
    cp r13,r24
    brne .Lword_row_normal
    clr r13
    ldi r24,lo8(37800)
    sub r14,r24
    ldi r24,hi8(37800)
    sbc r15,r24
    rjmp .Lword_row_done
.Lword_row_normal:
    .rept 6
    nop
    .endr
.Lword_row_done:
    fc_wait FC_WORD_TAIL_PAD
fc_word_line_end:
    ret
