#pragma once
/* Native source-state routines. r25:r24=loaded source zero-page base;
 * r24=status, optional result in r22. Preserve r2-r17/Y and keep r1=0.
 * These macros access source data/state, never original instruction dispatch.
 */
.macro ZGET reg,offset
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    ld \reg,X
.endm
.macro ZSET offset,reg
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    st X,\reg
.endm
.macro DREAD address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    call spy_data_read
.endm
.macro DWRITE address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    call spy_data_write
.endm
.macro SENTER
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
.endm
.macro SLEAVE
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.endm
.macro SCALL name
    movw r24,r14
    call \name
.endm
.macro SPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    call \target
    SLEAVE
.endm
.macro SJNE target
    breq .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro SJMI target
    brpl .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro SJPL target
    brmi .Lskip\@
    rjmp \target
.Lskip\@:
.endm
