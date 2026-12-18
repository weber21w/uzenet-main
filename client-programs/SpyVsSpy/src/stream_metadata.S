/* Refresh only BG palette-cell metadata from original NT attributes.
 * r24=source PPUCTRL, return0. Preserve r2-r17/Y, r1=0.
 * Caller owns SPI, blanks scanout and has committed logic state. Background
 * pixel values remain unchanged. First64 RAM-tile bytes are scratch; sprite
 * composition follows this routine and repopulates affected cache tiles.
 */
#include "ppu_config.h"
.section .progmem.spy_stream_attributes,"a",@progbits
spy_stream_attribute_cells: .incbin "../data/stream/attribute-cells.bin"
.section .text.spy_stream_metadata,"ax",@progbits
.global spy_stream_metadata
spy_stream_metadata:
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    ldi r24,hh8(SPY_PPU_NAMETABLES+960)
    ldi r22,lo8(SPY_PPU_NAMETABLES+960)
    ldi r23,hi8(SPY_PPU_NAMETABLES+960)
    sbrc r16,0
    subi r23,lo8(-4)
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    ldi r18,64
    clr r19
    call SpiRamReadInto
    ldi r28,lo8(spy_stream_cells)
    ldi r29,hi8(spy_stream_cells)
    clr r16
.Lrow:
    clr r17
.Lgroup:
    mov r18,r16
    lsr r18
    lsr r18
    lsl r18
    lsl r18
    lsl r18
    add r18,r17
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    add r26,r18
    adc r27,r1
    ld r18,X
    sbrc r16,1
    swap r18
    andi r18,15
    ldi r19,3
    mul r18,r19
    ldi r30,lo8(spy_stream_attribute_cells)
    ldi r31,hi8(spy_stream_attribute_cells)
    add r30,r0
    adc r31,r1
    clr r1
    lpm r18,Z+
    st Y+,r18
    lpm r18,Z+
    st Y+,r18
    lpm r18,Z
    st Y+,r18
    inc r17
    cpi r17,8
    brne .Lgroup
    inc r16
    cpi r16,30
    brne .Lrow
    clr r24
    pop r29
    pop r28
    pop r17
    pop r16
    ret
