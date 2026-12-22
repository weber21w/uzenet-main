/* frame r25:r24, flash triplet (platforms/cells/base) r23:r22.
 * Presence is snapshotted once; shake routines remain live per platform.
 * No persistent scratch. Generated platform records are five bytes each.
 */
#include "joust_asm_offsets.h"
.section .text.JoustView_StaticTiles,"ax",@progbits
.global JoustView_StaticTiles
.type JoustView_StaticTiles,@function
JoustView_StaticTiles:
    .irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\reg
    .endr
    movw r10,r24
    movw r30,r22
    lpm r12,Z+
    lpm r13,Z+
    lpm r14,Z+
    lpm r15,Z+
    lpm r8,Z+
    lpm r9,Z
    lds r7,ram+JO_PlatformPresentBitmask
    ldi r18,64
    mov r6,r18
    clr r16
.Lst_platform:
    mov r18,r7
    and r18,r6
    brne .Lst_present
    tst r16
    breq .Lst_shake0
    cpi r16,4
    breq .Lst_shake4
    brlo .Lst_next_platform
    lds r18,ram+JO_ESRoutineIndex+15
    ldi r19,0x2d
    rjmp .Lst_shake
.Lst_shake0:
    lds r18,ram+JO_ESRoutineIndex+16
    ldi r19,0x3e
    rjmp .Lst_shake
.Lst_shake4:
    lds r18,ram+JO_ESRoutineIndex+14
    ldi r19,0x1c
.Lst_shake:
    andi r18,127
    sub r18,r19
    cpi r18,8
    brsh .Lst_next_platform
.Lst_present:
    ldi r18,5
    mul r16,r18
    movw r30,r12
    add r30,r0
    adc r31,r1
    clr r1
    lpm r3,Z+
    lpm r5,Z+
    lpm r17,Z+
    lpm r2,Z+
    lpm r18,Z
    tst r17
    breq .Lst_next_platform
    tst r2
    breq .Lst_next_platform
    add r17,r3
    add r2,r5
    movw r28,r14
    add r28,r18
    adc r29,r1
    mov r4,r3
.Lst_platform_cell:
    movw r30,r28
    lpm r18,Z
    adiw r28,1
    tst r18
    breq 1f
    movw r24,r10
    mov r22,r4
    mov r20,r5
    rcall .Lst_put
1:  inc r4
    cp r4,r17
    brne .Lst_platform_cell
    mov r4,r3
    inc r5
    cp r5,r2
    brne .Lst_platform_cell
.Lst_next_platform:
    lsr r6
    inc r16
    cpi r16,7
    breq .Lst_base
    rjmp .Lst_platform
.Lst_base:
    movw r28,r8
    clr r4
    ldi r18,20
    mov r5,r18
.Lst_base_cell:
    movw r30,r28
    lpm r18,Z
    adiw r28,1
    movw r24,r10
    mov r22,r4
    mov r20,r5
    rcall .Lst_put
    inc r4
    ldi r18,20
    cp r4,r18
    brne .Lst_base_cell
    clr r4
    inc r5
    ldi r18,23
    cp r5,r18
    brne .Lst_base_cell
    ldi r24,lo8(pm(.Lst_put))
    ldi r25,hi8(pm(.Lst_put))
    movw r22,r10
    call JoustView_VisitBackgroundPatches
    movw r24,r10
    call JoustView_MessageGlyphs
    .irp reg,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\reg
    .endr
    ret
.size JoustView_StaticTiles,.-JoustView_StaticTiles
/* Tile callback ABI: frame r25:r24, X r22, Y r20, tile r18.
 * Tail-call the current sink with its current context, or return if clipped.
 */
.Lst_put:
    cpi r22,20
    brsh .Lst_put_done
    cpi r20,24
    brsh .Lst_put_done
    movw r30,r24
    ldd r24,Z+4
    ldd r25,Z+5
    ld r26,Z+
    ld r27,Z
    movw r30,r26
    or r26,r27
    breq .Lst_put_done
    ijmp
.Lst_put_done:
    ret
