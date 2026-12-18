/* Build the unchanged four-page pixel LUT from a published field's cache.
 * r25:r24=1025-byte destination; r23:r22=246-byte schedule cache.
 * Return r24=status0/1, r22=0. Preserve r2-r17/Y/r1=0. No SPI/I/O writes,
 * source writes or static scratch. Uses48 stack bytes for converted colors.
 * Emphasis is rejected before changing LUT.
 * Cache must be stable/disjoint from LUT. Source palette bytes remain intact.
 */
#include "sparse_config.h"
#include "sparse_schedule.h"
#include <avr/io.h>
.section .progmem.spy_palette_cache,"a",@progbits
.Lcache_vertices: .incbin "../data/sparse/pair-vertices.bin"
.Lcache_indices: .incbin "../data/sparse/palette-indices.bin"
.Lcache_dac: .incbin "../data/stream/nes-dac.bin"
.section .text.spy_sparse_palette_cache,"ax",@progbits
.global spy_sparse_palette_cache
spy_sparse_palette_cache:
    movw r30,r22
    subi r30,lo8(-(SPY_SCHEDULE_MASK))
    sbci r31,hi8(-(SPY_SCHEDULE_MASK))
    ld r20,Z
    mov r18,r20
    andi r18,224
    breq .Lcache_palette_supported
    ldi r24,1
    clr r22
    ret
.Lcache_palette_supported:
    SPARSE_ENTER
    mov r16,r20
    movw r12,r22
    ldi r18,lo8(SPY_SCHEDULE_COLORS)
    ldi r19,hi8(SPY_SCHEDULE_COLORS)
    add r12,r18
    adc r13,r19
    .rept 48
    push r1
    .endr
    in r10,_SFR_IO_ADDR(SPL)
    in r11,_SFR_IO_ADDR(SPH)
    ldi r18,1
    add r10,r18
    adc r11,r1
    movw r26,r12
    movw r28,r10
    ldi r17,32
.Lcache_convert_colors:
    ld r18,X+
    rcall .Lcache_color
    st Y+,r24
    dec r17
    brne .Lcache_convert_colors
    movw r4,r28 /* sixteen identity colors follow the thirty-two DAC codes */
    movw r12,r10
    clr r8
.Lcache_page:
    ldi r30,lo8(.Lcache_indices)
    ldi r31,hi8(.Lcache_indices)
    mov r18,r8
    swap r18
    add r30,r18
    adc r31,r1
    movw r28,r4
    ldi r17,16
.Lcache_identity_colors:
    lpm r18,Z+
    movw r26,r12
    add r26,r18
    adc r27,r1
    ld r24,X
    st Y+,r24
    dec r17
    brne .Lcache_identity_colors
    movw r28,r14
    ldi r30,lo8(.Lcache_vertices)
    ldi r31,hi8(.Lcache_vertices)
    clr r17
.Lcache_vertex:
    lpm r18,Z+
    movw r26,r4
    add r26,r18
    adc r27,r1
    ld r24,X
    st Y+,r24
    dec r17
    brne .Lcache_vertex
    movw r14,r28
    inc r8
    ldi r18,4
    cp r8,r18
    brne .Lcache_page
    movw r26,r12
    ld r24,X
    st Y,r24
    .rept 48
    pop r0
    .endr
    clr r24
    clr r22
    SPARSE_LEAVE
.Lcache_color:
    andi r18,63
    sbrc r16,0
    andi r18,48
    ldi r30,lo8(.Lcache_dac)
    ldi r31,hi8(.Lcache_dac)
    add r30,r18
    adc r31,r1
    lpm r24,Z
    ret
