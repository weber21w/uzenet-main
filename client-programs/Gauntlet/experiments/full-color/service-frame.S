/* Blank/loading/error/save-menu raster for the kernel's saving ISR.
 * Preserves the existing 32x8 six-bit glyph bitmap at 0x500 and its low-bit
 * red tag. One-line loading reads the last 32-byte row at 0x5e0.
 * Blank mode never touches SRAM display buffers or SPI: safe while a loader
 * owns them. Normal mixer/UART service continues on every HSYNC.
 */
#include <avr/io.h>
#ifndef GAUNTLET_COLOR_WORDS
#define GAUNTLET_COLOR_WORDS 0
#endif
#ifndef FC_SERVICE_ENTRY_WAIT
#define FC_SERVICE_ENTRY_WAIT 1322
#endif
#include "raster-wait.h"
.section .text.FullColorServiceFrame,"ax",@progbits
.global FullColorBlankFrame,FullColorTextFrame,FullColorHudFrame
.type FullColorBlankFrame,@function
FullColorBlankFrame:
    ldi r20,lo8(pm(.Lblank_line))
    ldi r21,hi8(pm(.Lblank_line))
    ldi r28,0
    rjmp .Lservice_start
.size FullColorBlankFrame,.-FullColorBlankFrame
.type FullColorTextFrame,@function
FullColorTextFrame:
    ldi r20,lo8(pm(.Ltext_line))
    ldi r21,hi8(pm(.Ltext_line))
    ldi r28,0
    rjmp .Lservice_start
.size FullColorTextFrame,.-FullColorTextFrame
.type FullColorHudFrame,@function
/* Eight-line join/status display from the gameplay 30-byte-wide bitmap.
 * Uses the same pixel routine as the gameplay HUD, without world lines. */
FullColorHudFrame:
    ldi r20,lo8(pm(.Lhud_line))
    ldi r21,hi8(pm(.Lhud_line))
    ldi r28,1
    rjmp .Lservice_start
.size FullColorHudFrame,.-FullColorHudFrame
.Lservice_start:
    /* The HUD pixel routine consumes r21; keep the callback outside its
     * scratch registers. The kernel saves/restores r4:r5 around the frame. */
    movw r4,r20
    lds r24,fc_render_lines
    mov r1,r24
    ldi r29,5
    cpi r24,1
    brne 1f
    ldi r28,224
    rjmp 2f
1:  nop
    nop
2:  clr r2
    out _SFR_IO_ADDR(PORTC),r2
    ldi r24,lo8(pm(fc_frame_finish))
    push r24
    ldi r24,hi8(pm(fc_frame_finish))
    push r24
    fc_wait FC_SERVICE_ENTRY_WAIT-FC_DISPATCH_CYCLES
.Lservice_loop:
    movw r30,r4
    icall
    dec r1
    brne .Lservice_loop
    nop
    ret
.Lblank_line:
    call fc_hsync_pulse
    fc_wait 1600
    ret
.Ltext_line:
    call fc_hsync_pulse
    fc_wait 96
    call FullColorTextPixels
    fc_wait 86
    ret
.Lhud_line:
    call fc_hsync_pulse
    fc_wait 36+42*GAUNTLET_COLOR_WORDS
    call fc_hud_pixels
    fc_wait 65-42*GAUNTLET_COLOR_WORDS
    ret

.section .text.FullColorTextPixels,"ax",@progbits
.global FullColorTextPixels
.type FullColorTextPixels,@function
/* 32 cells, six visible bits MSB-first; bit0 selects DAC7 instead of255.
 * Same glyph spacing as the existing non-TAS text raster. The 192 pixels
 * start at cycle9, last at1403, black at1409, RET complete at1414.
 * Y advances32. Caller supplies r2=0 and owns register saves.
 */
FullColorTextPixels:
    ldi r17,32
1:  ld r18,Y+
    ldi r19,255
    sbrc r18,0
    ldi r19,7
    .rept 6
    lsl r18
    sbc r16,r16
    and r16,r19
    out _SFR_IO_ADDR(PORTC),r16
    nop
    nop
    .endr
    dec r17
    brne 1b
    nop
    out _SFR_IO_ADDR(PORTC),r2
    ret
.size FullColorTextPixels,.-FullColorTextPixels
