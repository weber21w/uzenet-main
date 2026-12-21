/* Fixed monochrome 240-pixel HUD row. Y addresses 30 bytes, MSB first.
 * White is DAC 255, background zero. One harmless lookahead byte is read;
 * Y returns advanced by exactly 30 bytes. No SRAM writes or tile allocation.
 * r2 must be zero. Clobbers r16,r18,r19,r21,r24,Y,flags.
 * First pixel at cycle 48, trailing black at 1488; 1495 cycles through RET.
 */
#include <avr/io.h>
#ifndef FC_WORD_SCROLL
#define FC_WORD_SCROLL 0
#endif
.section .text
.global fc_hud_pixels,fc_hud_timed_line
fc_hud_pixels:
    out _SFR_IO_ADDR(PORTC),r2
    ldi r24,30
    ld r18,Y+
    ldi r21,14
1:  dec r21
    brne 1b
2:
    lsl r18
    sbc r16,r16
    out _SFR_IO_ADDR(PORTC),r16
    .rept 5
    nop
    nop
    nop
    lsl r18
    sbc r16,r16
    out _SFR_IO_ADDR(PORTC),r16
    .endr
    ld r19,Y+
    nop
    lsl r18
    sbc r16,r16
    out _SFR_IO_ADDR(PORTC),r16
    nop
    nop
    lsl r18
    sbc r16,r16
    dec r24
    out _SFR_IO_ADDR(PORTC),r16
    mov r18,r19
    brne 2b
    nop
    nop
    nop
    out _SFR_IO_ADDR(PORTC),r2
    sbiw r28,1
    ret

/* Frame-level caller owns the register saves, as with the world wrapper.
 * r14:r15 points into the 240-byte HUD bitmap and advances by 30.
 * Uses the actual HSYNC/mixer via fc_hsync_pulse. 1820 cycles with CALL.
 */
#ifndef FC_HUD_PIXELS_ONLY
fc_hud_timed_line:
    call fc_hsync_pulse
    movw r28,r14
    clr r2
    ldi r24,11+14*FC_WORD_SCROLL
3:  dec r24
    brne 3b
    nop
    call fc_hud_pixels
    movw r14,r28
    ldi r24,22-14*FC_WORD_SCROLL
4:  dec r24
    brne 4b
    nop
    ret
#endif
