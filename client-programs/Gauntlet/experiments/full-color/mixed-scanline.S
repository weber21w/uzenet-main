/* Experimental pixel-loop ONLY, not a kernel entry point or C ABI function.
 * Six cycles/pixel, 64 striped RAM tiles + 64 direct-color flash tiles.
 * Flash row: first four pixels at rowbase + tile*4; last four at +256.
 * Each row occupies 512 bytes, aligned to 512. RAM row is 256-byte aligned.
 * Descriptor: RAM 0..63, flash 64..127. No runtime image palette for flash.
 * Entry at fc_dispatch: r17 = preceding pixel, C = descriptor >= 64,
 * Z = selected row/first-half address, Y = next descriptor, XH = LUT page.
 * r23 = RAM row high byte, r22 = flash first-half row high byte.
 * LUT is the existing 257-byte pair encoding, aligned to 256.
 * Clobbers r16:r19, X, Y, Z, flags. No stack or SRAM writes.
 * Integration still needs fine-scroll heads, bounded tail, HUD and sync.
 */
#include <avr/io.h>
#include "cache-layout.h"
#define VIDEO _SFR_IO_ADDR(PORTC)
.section .text,"ax",@progbits
.global fc_flash, fc_dispatch, fc_ram
fc_flash:
    lpm r16,Z+
    out VIDEO,r16
    ld r18,Y+
    lpm r16,Z+
    out VIDEO,r16
    nop
    nop
    lpm r16,Z+
    out VIDEO,r16
    mov r19,r22
    nop
    lpm r16,Z
    out VIDEO,r16
    subi r30,3
    inc r31
    lpm r16,Z+
    out VIDEO,r16
    sbrs r18,6
    mov r19,r23
    lpm r16,Z+
    out VIDEO,r16
    lsl r18
    lsl r18
    lpm r16,Z+
    out VIDEO,r16
    lpm r17,Z
    movw r30,r18
    ldi r27,hi8(FC_PAIR_BASE)
fc_dispatch:
    out VIDEO,r17
    brcs fc_flash
fc_ram:
    ld r26,Z+
    ld r16,X+
    out VIDEO,r16
    ld r16,X
    ldi r27,hi8(FC_PAIR_BASE)
    ld r26,Z+
    out VIDEO,r16
    ld r16,X+
    ld r18,Y+
    nop
    out VIDEO,r16
    ld r16,X
    ldi r27,hi8(FC_PAIR_BASE)
    ld r26,Z+
    out VIDEO,r16
    ld r16,X+
    lsl r18
    lsl r18
    mov r19,r22
    out VIDEO,r16
    ld r16,X
    ldi r27,hi8(FC_PAIR_BASE)
    ld r26,Z+
    out VIDEO,r16
    ld r16,X+
    ld r17,X
    ldi r27,hi8(FC_PAIR_BASE)
    out VIDEO,r16
    brcs 1f
    mov r19,r23
1:  movw r30,r18
    rjmp fc_dispatch
