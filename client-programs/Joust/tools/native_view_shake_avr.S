/* sink r25:r24, context r23:r22. Four ordered platform spans.
 * All source bytes remain live across callbacks; no cached game state.
 */
#include "joust_asm_offsets.h"
.section .text.JoustView_VisitShakeSpans,"ax",@progbits
.global JoustView_VisitShakeSpans
.type JoustView_VisitShakeSpans,@function
JoustView_VisitShakeSpans:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
    movw r12,r22
    ldi r28,lo8(.Lshake_table)
    ldi r29,hi8(.Lshake_table)
    ldi r17,4
.Lshake_next:
    movw r30,r28
    adiw r28,8
    lpm r26,Z+
    lpm r27,Z+
    ld r21,X
    lpm r18,Z+
    ldi r26,lo8(ram+JO_ESRoutineIndex)
    ldi r27,hi8(ram+JO_ESRoutineIndex)
    add r26,r18
    adc r27,r1
    ld r18,X
    andi r18,127
    lpm r19,Z+
    sub r18,r19
    cpi r18,8
    brsh .Lshake_skip
    lpm r19,Z+
    sub r21,r19
    cpi r21,1
    breq .Lshake_emit
    cpi r21,255
    brne .Lshake_skip
.Lshake_emit:
    mov r16,r21
    lpm r22,Z+
    lpm r20,Z+
    lpm r18,Z
    movw r24,r12
    movw r30,r14
    icall
.Lshake_skip:
    dec r17
    brne .Lshake_next
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size JoustView_VisitShakeSpans,.-JoustView_VisitShakeSpans
.section .progmem.joust_view_shake,"a",@progbits
.Lshake_table:
    .word ram+JO_Platform0XCoordinate
    .byte 16,0x3e,0x37,6,11,14
    .word ram+JO_Platform4XCoordinate
    .byte 14,0x1c,0x2e,5,11,6
    .word ram+JO_Platform5XCoordinate
    .byte 15,0x2d,0,0,2,5
    .word ram+JO_Platform6XCoordinate
    .byte 15,0x2d,0x88,17,19,5
