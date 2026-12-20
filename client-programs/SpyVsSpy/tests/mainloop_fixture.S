#include "menu_call_fixture.S"
#include "ending_io_fixture.S"
/* Test-only F11D/EA82 observer. Only EA82 supplies video-only poll effects. */
.section .bss
.global work_cycles,work_calls,work_digest,work_pc_counts
work_cycles: .skip 4
work_calls: .skip 4
work_digest: .skip 4
work_pc_counts: .skip 80
.section .text.spy_work_instruction,"ax",@progbits
.global spy_work_instruction
spy_work_instruction:
    cpi r23,0xf1
    breq .Lf11d_pc
    cpi r23,0xea
    breq .Lea82_pc
    rjmp .Lwork_bad
.Lf11d_pc:
    cpi r22,0x1d
    brsh .Lf11d_low
    rjmp .Lwork_bad
.Lf11d_low:
    cpi r22,0x3c
    brlo .Lf11d_range
    rjmp .Lwork_bad
.Lf11d_range:
    sbrs r22,0
    rjmp .Lwork_bad
    rjmp .Lwork_valid
.Lea82_pc:
    cpi r22,0x82
    brsh .Lea82_low
    rjmp .Lwork_bad
.Lea82_low:
    cpi r22,0x89
    brlo .Lea82_range
    rjmp .Lwork_bad
.Lea82_range:
    sbrc r22,0
    rjmp .Lwork_bad
.Lwork_valid:
    mov r25,r24
    mov r23,r20
    ldi r26,lo8(work_cycles)
    ldi r27,hi8(work_cycles)
    call .Lwork_add32
    ldi r20,1
    ldi r26,lo8(work_calls)
    ldi r27,hi8(work_calls)
    call .Lwork_add32
    mov r18,r22
    sbrc r22,0
    rjmp .Lf11d_slot
    subi r18,0x82
    lsl r18
    subi r18,lo8(-64)
    rjmp .Lslot_ready
.Lf11d_slot:
    subi r18,0x1d
    lsl r18
.Lslot_ready:
    ldi r26,lo8(work_pc_counts)
    ldi r27,hi8(work_pc_counts)
    add r26,r18
    adc r27,r1
    call .Lwork_add32
    lds r18,work_digest
    lds r19,work_digest+1
    lds r20,work_digest+2
    lds r21,work_digest+3
    lsl r18
    rol r19
    rol r20
    rol r21
    adc r18,r1
    eor r18,r22
    eor r18,r23
    eor r18,r25
    sbrc r22,0
    rjmp .Lf11d_hash
    movw r26,r14
    subi r26,lo8(-0x84)
    sbci r27,hi8(-0x84)
    ld r24,X
    eor r19,r24
    rjmp .Lhash_ready
.Lf11d_hash:
    movw r26,r14
    subi r26,lo8(-0x8c)
    sbci r27,hi8(-0x8c)
    ld r24,X+
    eor r18,r24
    ld r24,X+
    eor r19,r24
    ld r24,X
    eor r20,r24
.Lhash_ready:
    sts work_digest,r18
    sts work_digest+1,r19
    sts work_digest+2,r20
    sts work_digest+3,r21
    sbrc r22,0
    rjmp .Lwork_ok
    cpi r22,0x82
    breq .Lwork_video
    cpi r22,0x86
    brne .Lwork_ok
    cpi r23,3
    brne .Lwork_ok
.Lwork_video:
    movw r26,r14
    subi r26,lo8(-0x84)
    sbci r27,hi8(-0x84)
    ld r24,X
    tst r24
    breq .Lwork_ok
    push r30
    push r31
    ldi r24,4
    call spy_gfx_wait
    pop r31
    pop r30
    ret
.Lwork_ok:
    clr r24
    ret
.Lwork_bad:
    ldi r24,5
    ret
.Lwork_add32:
    ld r18,X+
    ld r19,X+
    ld r21,X+
    ld r24,X
    add r18,r20
    adc r19,r1
    adc r21,r1
    adc r24,r1
    st X,r24
    st -X,r21
    st -X,r19
    st -X,r18
    ret
