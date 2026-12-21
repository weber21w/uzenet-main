/* Unscrolled 240-pixel frontend raster, compatible with the existing menu
 * panorama, four expansion LUT pages, 257-byte pair LUT and 32 cached tiles.
 * All pixels remain six cycles apart. No wrapping, scrolling heads, overflow
 * ISR, static SRAM, or changes to menu artwork/animation are required.
 *
 * Y = next descriptor at 0x0de2, following the first at 0x0de1. Copy 31 menu
 * descriptors there before calling; 0x0de1..0x0dff is unused by the 32 menu
 * cache slots. BST sees bit 5 clear after the final lookahead descriptor.
 * ZL = first descriptor; ZH = current cached tile-row page (6..13).
 * XL = first encoded panorama byte; XH = pair LUT page (5).
 * SPI is already clocking the second panorama byte; allow >=18 cycles
 * before entry. r2/r17=0; C = first descriptor <64 (background).
 * Uses r10,r16:r19,r24,X/Y/Z, flags; frame caller owns register saves.
 * First visible pixel at 48, black at 1488, RET complete at 1493 cycles.
 * A final speculative SPI byte may still be shifting until 1494: leave
 * at least two cycles after RET before deasserting CS.
 */
#include <avr/io.h>
#define FRONT_VIDEO _SFR_IO_ADDR(PORTC)
#define FRONT_SPI _SFR_IO_ADDR(SPDR)
.section .text.FullColorFrontPixels,"ax",@progbits
.global FullColorFrontPixels
.type FullColorFrontPixels,@function
FullColorFrontPixels:
    ldi r24,13
1:  dec r24
    brne 1b
    nop
    rjmp .Lfront_dispatch
.Lfront_bg:
    mov r27,r30
    ld r16,X
    out FRONT_VIDEO,r16
    inc r26
    ld r16,X
    ld r18,Y+
    out FRONT_VIDEO,r16
    inc r26
    ld r16,X
    cpi r18,64
    bst r28,5
    out FRONT_VIDEO,r16
    inc r26
    ld r16,X
    in r10,FRONT_SPI
    out FRONT_SPI,r2
    out FRONT_VIDEO,r16
    mov r26,r10
    ld r16,X
    movw r30,r18
    nop
    out FRONT_VIDEO,r16
    inc r26
    ld r16,X
    brtc .Lfront_bg_tail
    nop
    out FRONT_VIDEO,r16
    inc r26
    ld r16,X
    inc r26
    nop
    out FRONT_VIDEO,r16
    ld r17,X
    in r26,FRONT_SPI
    out FRONT_SPI,r2
    ldi r27,5
.Lfront_dispatch:
    out FRONT_VIDEO,r17
    brcs .Lfront_bg
.Lfront_ram:
    ld r26,Z+
    ld r16,X+
    out FRONT_VIDEO,r16
    ld r16,X
    ldi r27,5
    ld r26,Z+
    out FRONT_VIDEO,r16
    ld r16,X+
    ld r18,Y+
    out FRONT_SPI,r2
    out FRONT_VIDEO,r16
    ld r16,X
    ldi r27,5
    ld r26,Z+
    out FRONT_VIDEO,r16
    ld r16,X+
    cpi r18,64
    bst r28,5
    nop
    out FRONT_VIDEO,r16
    ld r16,X
    ldi r27,5
    ld r26,Z+
    out FRONT_VIDEO,r16
    ld r16,X+
    ld r17,X
    movw r30,r18
    out FRONT_VIDEO,r16
    in r26,FRONT_SPI
    out FRONT_SPI,r2
    ldi r27,5
    brts .Lfront_dispatch
    nop
.Lfront_last_pixel:
    out FRONT_VIDEO,r17
    nop
    nop
    nop
    nop
    nop
    out FRONT_VIDEO,r2
    ret
.Lfront_bg_tail:
    out FRONT_VIDEO,r16
    inc r26
    ld r16,X
    inc r26
    nop
    out FRONT_VIDEO,r16
    ld r17,X
    nop
    rjmp .Lfront_last_pixel
.size FullColorFrontPixels,.-FullColorFrontPixels
