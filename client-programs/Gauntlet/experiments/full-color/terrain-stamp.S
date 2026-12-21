/* Native reference/palette -> scene descriptor. Stamp-compatible arguments:
 * x r24, y r22, refs r21:r20, attributes r19:r18, mask r16.
 * All selected, in-bounds cells are translated before the first write.
 * Return 0 success, 1 unavailable pattern. Failure leaves the grid unchanged.
 * Caller owns busy. Only the world grid changes; no legacy compositor runs.
 */
#include "spi-layout.h"
.section .text.FullColorTerrainStamp,"ax",@progbits
.global FullColorTerrainStamp
.type FullColorTerrainStamp,@function
FullColorTerrainStamp:
    ldi r26,4
    clr r27
    ldi r30,lo8(pm(.Lterrain_start))
    ldi r31,hi8(pm(.Lterrain_start))
    jmp __prologue_saves__+16
.Lterrain_start:
    movw r10,r20
    movw r14,r18
    mov r12,r16
    mov r16,r24
    mov r17,r22
    clr r13
.Lterrain_translate:
    ldi r24,255
    sbrs r12,0
    rjmp .Lterrain_save
    rcall .Lterrain_cell
    brsh .Lterrain_skip
    movw r30,r10
    add r30,r13
    adc r31,r1
    ld r22,Z
    movw r30,r14
    add r30,r13
    adc r31,r1
    ld r23,Z
    andi r23,7
    subi r22,lo8(-FC_TERRAIN_LOOKUP_BASE)
    sbci r23,hi8(-FC_TERRAIN_LOOKUP_BASE)
    ldi r24,(FC_TERRAIN_LOOKUP_BASE >> 16)
    call SpiRamReadU8
    cpi r24,255
    breq .Lterrain_error
    rjmp .Lterrain_save
.Lterrain_skip:
    ldi r24,255
.Lterrain_save:
    movw r26,r28
    adiw r26,1
    add r26,r13
    adc r27,r1
    st X,r24
    lsr r12
    inc r13
    ldi r24,4
    cp r13,r24
    brlo .Lterrain_translate
    clr r13
.Lterrain_commit:
    movw r26,r28
    adiw r26,1
    add r26,r13
    adc r27,r1
    ld r20,X
    cpi r20,255
    breq .Lterrain_next
    rcall .Lterrain_cell
    ldi r18,64
    mul r24,r18
    add r0,r22
    adc r1,r25
    movw r22,r0
    clr r1
    subi r22,lo8(-FC_WORLD_GRID_BASE)
    sbci r23,hi8(-FC_WORLD_GRID_BASE)
    ldi r24,(FC_WORLD_GRID_BASE >> 16)
    call SpiRamWriteU8
.Lterrain_next:
    inc r13
    ldi r24,4
    cp r13,r24
    brlo .Lterrain_commit
    clr r24
    rjmp .Lterrain_return
.Lterrain_error:
    ldi r24,1
.Lterrain_return:
    adiw r28,4
    ldi r30,10
    jmp __epilogue_restores__+16
/* Carry clear for rows >=60, including y=255 + bottom row. */
.Lterrain_cell:
    mov r22,r13
    andi r22,1
    add r22,r16
    andi r22,63
    mov r24,r13
    lsr r24
    clr r25
    add r24,r17
    adc r25,r1
    cpi r24,60
    cpc r25,r1
    ret
.size FullColorTerrainStamp,.-FullColorTerrainStamp
