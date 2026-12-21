/* C ABI: r25:r24 -> sixteen DAC colors in SRAM, disjoint from 0x400..500.
 * Build all 257 overlapping pair entries in the new palette location.
 * The existing pair decoder's high nibbles are the cyclic sequence; its
 * final guard is color zero. Decoder must be page-aligned. No extra flash
 * table, static RAM or SPI.
 */
#include "cache-layout.h"
#ifndef FC_PAIR_DECODE
#define FC_PAIR_DECODE 0x6200
#endif
.section .text.FullColorPaletteBuild,"ax",@progbits
.global FullColorPaletteBuild
.type FullColorPaletteBuild,@function
FullColorPaletteBuild:
    push r28
    push r29
    movw r20,r24
    ldi r30,lo8(FC_PAIR_DECODE)
    ldi r31,hi8(FC_PAIR_DECODE)
    ldi r28,0
    ldi r29,4
    /* The loader's 16-byte-aligned scratch never crosses a page. Keep a
     * generic path for other C callers, including crossing-page sources. */
    mov r24,r20
    andi r24,15
    brne .Lpalette_generic
    mov r27,r21
.Lpalette_aligned:
    lpm r18,Z+
    swap r18
    andi r18,15
    or r18,r20
    mov r26,r18
    ld r19,X
    st Y+,r19
    tst r30
    brne .Lpalette_aligned
    rjmp .Lpalette_guard
.Lpalette_generic:
1:  lpm r18,Z+
    swap r18
    andi r18,15
    movw r26,r20
    add r26,r18
    adc r27,r1
    ld r19,X
    st Y+,r19
    tst r30
    brne 1b
.Lpalette_guard:
    movw r26,r20
    ld r19,X
    st Y,r19
    pop r29
    pop r28
    ret
.size FullColorPaletteBuild,.-FullColorPaletteBuild

/* Palette follows the full 3840-byte world grid in SPI bank3. Scratch uses
 * the last HUD byte and the otherwise unused bytes before the tile cache.
 * Run while display is blank/busy, before HUD construction. Ordinary frame
 * refreshes preserve the resulting LUT; call again after a modal rebuild. */
.section .text.FullColorPaletteLoad,"ax",@progbits
.global FullColorPaletteLoad
.type FullColorPaletteLoad,@function
FullColorPaletteLoad:
    ldi r24,3
    ldi r22,lo8(FC_WORLD_PALETTE_BASE-196608)
    ldi r23,hi8(FC_WORLD_PALETTE_BASE-196608)
    ldi r20,lo8(FC_PALETTE_SCRATCH)
    ldi r21,hi8(FC_PALETTE_SCRATCH)
    ldi r18,16
    clr r19
    call SpiRamReadInto
    ldi r24,lo8(FC_PALETTE_SCRATCH)
    ldi r25,hi8(FC_PALETTE_SCRATCH)
    jmp FullColorPaletteBuild
.size FullColorPaletteLoad,.-FullColorPaletteLoad
