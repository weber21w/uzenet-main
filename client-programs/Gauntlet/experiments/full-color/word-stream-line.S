/* Stream 240 full-color pixels in six cycles/pixel, without a tile cache.
 * SPI row groups: [left/right LUT pages, four-pixel left code, right code].
 * Each lookup page contains arbitrary DAC colors; codes are 0..252.
 * TX starts before RX is consumed, sustaining sixteen-cycle SPI transfers.
 * Probe C ABI: source bank r24,address r23:r22; no interrupts/sync here.
 * FC_WORD_SCROLL selects all eight fine-X heads and a partial final group;
 * it also consumes Z and r24. fc_word_fine must be published in 0..7.
 */
#include <avr/io.h>
#ifndef FC_WORD_SCROLL
#define FC_WORD_SCROLL 0
#endif
.section .text.FullColorWordStreamLine,"ax",@progbits
.global FullColorWordStreamLine,fc_word_pixel0,fc_word_pixel1,fc_word_pixel2,fc_word_pixel3
.global fc_word_pixel4,fc_word_pixel5,fc_word_pixel6,fc_word_pixel7,fc_word_black
.type FullColorWordStreamLine,@function
FullColorWordStreamLine:
#if !FC_WORD_HSYNC
    .irp n,2,3,4,5,6,7,8,9
    push r\n
    .endr
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r18,3
    out _SFR_IO_ADDR(SPDR),r18
    .rept 15
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r24
    .rept 15
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r23
    .rept 15
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r22
    .rept 15
    nop
    .endr
#endif
    out _SFR_IO_ADDR(SPDR),r1
    .rept 15
    nop
    .endr
    /* Prime the first group; every OUT to SPDR remains sixteen apart. */
    out _SFR_IO_ADDR(SPDR),r1
    in r20,_SFR_IO_ADDR(SPDR)
    mov r27,r20
    swap r27
    andi r27,15
    .rept 11
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r1
    in r26,_SFR_IO_ADDR(SPDR)
    .irp n,2,3,4,5
    ld r\n,X+
    .endr
    mov r27,r20
    andi r27,15
    .rept 4
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r1
    in r26,_SFR_IO_ADDR(SPDR)
    .irp n,6,7,8,9
    ld r\n,X+
    .endr
    ldi r25,30-FC_WORD_SCROLL
    .rept 5
    nop
    .endr
#if FC_WORD_SCROLL
    /* Branch once per line. The head hides 0..7 source pixels; its fixed
     * allowance keeps the visible 240 pixels at the same horizontal phase.
     * Z then holds the partial last-group entry throughout the main loop. */
    lds r30,fc_word_fine
    lsl r30
    ldi r31,0
    subi r30,lo8(-(.Lword_heads))
    sbci r31,hi8(-(.Lword_heads))
    lpm r24,Z+
    lpm r31,Z
    mov r30,r24
    ijmp
#endif
.Lword_loop:
    out _SFR_IO_ADDR(SPDR),r1             /* 0 */
fc_word_pixel0:
    out _SFR_IO_ADDR(PORTC),r2           /* 1 */
    in r20,_SFR_IO_ADDR(SPDR)            /* 2 */
    mov r27,r20
    swap r27
    andi r27,15
    nop
fc_word_pixel1:
    out _SFR_IO_ADDR(PORTC),r3           /* 7 */
    nop
    mov r21,r20
    andi r21,15
    dec r25
    nop
fc_word_pixel2:
    out _SFR_IO_ADDR(PORTC),r4           /* 13 */
    nop
    nop
    out _SFR_IO_ADDR(SPDR),r1            /* 16 */
    in r26,_SFR_IO_ADDR(SPDR)
    nop
fc_word_pixel3:
    out _SFR_IO_ADDR(PORTC),r5           /* 19 */
    ld r2,X+
    ld r3,X+
    nop
fc_word_pixel4:
    out _SFR_IO_ADDR(PORTC),r6           /* 25 */
    ld r4,X+
    ld r5,X+
    mov r27,r21
fc_word_pixel5:
    out _SFR_IO_ADDR(PORTC),r7           /* 31 */
    out _SFR_IO_ADDR(SPDR),r1
    in r26,_SFR_IO_ADDR(SPDR)
    ld r6,X+
    nop
fc_word_pixel6:
    out _SFR_IO_ADDR(PORTC),r8           /* 37 */
    ld r7,X+
    ld r8,X+
    nop
fc_word_pixel7:
    out _SFR_IO_ADDR(PORTC),r9           /* 43 */
    ld r9,X+
    brne .Lword_loop
#if FC_WORD_SCROLL
    ijmp
#else
    nop
    nop
#endif
fc_word_black:
    out _SFR_IO_ADDR(PORTC),r1
    sbi _SFR_IO_ADDR(PORTA),4
#if !FC_WORD_HSYNC
    .irp n,9,8,7,6,5,4,3,2
    pop r\n
    .endr
#endif
    ret
.size FullColorWordStreamLine,.-FullColorWordStreamLine
#if FC_WORD_SCROLL
#include "word-scroll-heads.inc"
#endif
