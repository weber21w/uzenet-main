/* Stamp one encoded 8x8 background into the circular SPI viewport.
 * C ABI: physical tile x r24 (0..31), y r22 (0..24), pattern r20 (0..127).
 * Pattern bit7 reuses the preceding 24-byte template at 0x500; only a
 * contiguous ViewBuild/ViewMove batch may request this cached entry.
 * The first 31 columns are mirrored at x+32, allowing uninterrupted reads
 * through the horizontal seam. Only page-five scratch is borrowed (24B).
 * The caller owns picture/SPI admission; no LUT page or game state changes.
 */
#include <avr/io.h>
#include "word-layout.h"
.section .text.FullColorWordTileWrite,"ax",@progbits
.global FullColorWordTileWrite
.type FullColorWordTileWrite,@function
FullColorWordTileWrite:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    /* y*(8*189) + x*3 + view base, always in SPI bank zero. */
    ldi r18,lo8(1512)
    mul r22,r18
    movw r14,r0
    ldi r18,hi8(1512)
    mul r22,r18
    add r15,r0
    ldi r18,3
    mul r24,r18
    add r14,r0
    adc r15,r1
    clr r1
    ldi r18,hi8(FC_WORD_VIEW_BASE)
    add r15,r18
    sbrc r20,7
    rjmp .Lword_stamp_ready
    ldi r18,24
    mul r20,r18
    movw r22,r0
    clr r1
    subi r22,lo8(-(FC_WORD_SCENE_BASE+FC_WORD_TILES_OFFSET))
    sbci r23,hi8(-(FC_WORD_SCENE_BASE+FC_WORD_TILES_OFFSET))
    ldi r24,((FC_WORD_SCENE_BASE+FC_WORD_TILES_OFFSET)>>16)
    clr r20
    ldi r21,5
    clr r19
    call SpiRamReadInto
.Lword_stamp_ready:
    clr r28
    ldi r29,5
    ldi r17,8
.Lword_stamp_row:
    movw r22,r14
    rcall .Lword_stamp_write
    cpi r16,31
    breq .Lword_stamp_single
    subi r22,lo8(-96)
    sbci r23,hi8(-96)
    rcall .Lword_stamp_write
.Lword_stamp_single:
    adiw r28,3
    ldi r24,189
    add r14,r24
    adc r15,r1
    dec r17
    brne .Lword_stamp_row
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.Lword_stamp_write:
    /* Fixed three-byte bank-zero packet. Each transmit is at least 17
     * cycles after its predecessor; real HSYNC may only stretch the gaps.
     * Y and the address survive the mirrored copy, no RX byte is consumed. */
    movw r26,r28
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r24,2
    out _SFR_IO_ADDR(SPDR),r24
    rcall .Lword_stamp_wait15
    nop
    out _SFR_IO_ADDR(SPDR),r1
    rcall .Lword_stamp_wait15
    nop
    out _SFR_IO_ADDR(SPDR),r23
    rcall .Lword_stamp_wait15
    nop
    out _SFR_IO_ADDR(SPDR),r22
    .rept 3
    rcall .Lword_stamp_wait13
    ld r24,X+
    nop
    out _SFR_IO_ADDR(SPDR),r24
    .endr
    rcall .Lword_stamp_wait15
    nop
    sbi _SFR_IO_ADDR(PORTA),4
    ret
.Lword_stamp_wait15:
    rjmp .
.Lword_stamp_wait13:
    .rept 3
    rjmp .
    .endr
    ret
.size FullColorWordTileWrite,.-FullColorWordTileWrite
