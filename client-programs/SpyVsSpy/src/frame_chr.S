/* Resident original sprite CHR, decoded4bpp for native RAM blits. The game's
 * normal sprite bank0 needs no SPI fetch or borrowed RAM cache. Bank1 remains
 * lossless through the original payload path, including8x16 bank selection.
 */
#include "mode13_config.h"
#include "../data/stream/config.inc"
#define WORK SPY_M13_ZP
.section .progmem.spy_frame_chr,"a",@progbits
.Lsprite_chr: .incbin "../data/chr-4bpp.bin",0,8192
.section .text.spy_native_chr_row,"ax",@progbits
.global spy_native_chr_begin,spy_native_chr_row
spy_native_chr_begin:
    ret
spy_native_chr_row:
    subi r22,lo8(SPY_STREAM_CHR_OFFSET)
    sbci r23,hi8(SPY_STREAM_CHR_OFFSET)
    cpi r23,0x20
    brsh .Lexternal
    ldi r30,lo8(.Lsprite_chr)
    ldi r31,hi8(.Lsprite_chr)
    add r30,r22
    adc r31,r23
    ldi r26,lo8(WORK+296)
    ldi r27,hi8(WORK+296)
    .rept 4
    lpm r18,Z+
    st X+,r18
    .endr
    ret
.Lexternal:
    subi r22,lo8(-SPY_STREAM_CHR_OFFSET)
    sbci r23,hi8(-SPY_STREAM_CHR_OFFSET)
    clr r24
    ldi r20,lo8(WORK+296)
    ldi r21,hi8(WORK+296)
    ldi r18,4
    clr r19
    jmp SpiRamReadInto
