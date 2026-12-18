/* Bind four full 16-identity LUT pages from original source palette codes.
 * r25:r24=1025-byte destination, r22=PPUMASK; return r24=status, r22=0.
 * Preserve r2-r17/Y/r1=0. 32-byte stack palette scratch, no static allocation.
 * Grayscale is supported. Emphasis requires further RGB calibration and
 * returns1 before any read/write; no palette-reduced fallback is published.
 * Caller owns SPI and publishes the completed LUT at a safe field boundary.
 */
#include <avr/io.h>
#include "sparse_config.h"
#include "owned_config.h"
#include "ppu_config.h"
.section .progmem.spy_owned_stage_palette,"a",@progbits
.global spy_owned_pair_vertices
spy_owned_pair_vertices:
.Lsparse_vertices: .incbin "../data/sparse/pair-vertices.bin"
.Lsparse_palette_indices: .incbin "../data/sparse/palette-indices.bin"
.Lsparse_dac: .incbin "../data/stream/nes-dac.bin"
.section .text.spy_owned_stage_palette,"ax",@progbits
.global spy_owned_stage_palette
spy_owned_stage_palette:
    mov r18,r22
    andi r18,224
    breq .Lsparse_palette_supported
    ldi r24,1
    clr r22
    ret
.Lsparse_palette_supported:
    SPARSE_ENTER
    mov r16,r22
    .rept 32
    push r1
    .endr
    in r12,_SFR_IO_ADDR(SPL)
    in r13,_SFR_IO_ADDR(SPH)
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r24,hh8(SPY_PPU_PALETTE)
    ldi r22,lo8(SPY_PPU_PALETTE)
    ldi r23,hi8(SPY_PPU_PALETTE)
    movw r20,r12
    ldi r18,32
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r28,r29,64
    clr r8
.Lsparse_palette_page:
    clr r9
.Lsparse_palette_vertex:
    ldi r30,lo8(.Lsparse_vertices)
    ldi r31,hi8(.Lsparse_vertices)
    add r30,r9
    adc r31,r1
    lpm r18,Z
    mov r19,r8
    swap r19
    or r18,r19
    ldi r30,lo8(.Lsparse_palette_indices)
    ldi r31,hi8(.Lsparse_palette_indices)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    movw r26,r12
    add r26,r18
    adc r27,r1
    ld r18,X
    rcall .Lsparse_palette_color
    st Y+,r24
    mov r18,r9
    andi r18,31
    cpi r18,31
    brne .Lowned_palette_buffered
    mov r22,r9
    andi r22,0xe0
    mov r23,r8
    subi r22,lo8(-SPY_OWNED_PALETTE_STAGE)
    sbci r23,hi8(-SPY_OWNED_PALETTE_STAGE)
    ldi r24,1
    SPARSE_PTR r20,r21,64
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    SPARSE_PTR r28,r29,64
.Lowned_palette_buffered:
    inc r9
    brne .Lsparse_palette_vertex
    inc r8
    ldi r18,4
    cp r8,r18
    brne .Lsparse_palette_page
    movw r26,r12
    ld r18,X
    rcall .Lsparse_palette_color
    mov r20,r24
    ldi r24,1
    ldi r22,lo8((SPY_OWNED_PALETTE_STAGE+1024))
    ldi r23,hi8((SPY_OWNED_PALETTE_STAGE+1024))
    call SpiRamWriteU8
    .rept 32
    pop r0
    .endr
    clr r24
    clr r22
    SPARSE_LEAVE
.Lsparse_palette_color:
    andi r18,63
    sbrc r16,0
    andi r18,48
    ldi r30,lo8(.Lsparse_dac)
    ldi r31,hi8(.Lsparse_dac)
    add r30,r18
    adc r31,r1
    lpm r24,Z
    ret
