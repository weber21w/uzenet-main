/* Exact quiet-span acceleration for the existing NTSC phase model.
 * All event/delayed-render/edge/ack states use the original per-cycle code.
 * Stable spans strictly before dot339 change only dot and timestamp. Long
 * deltas use bounded chunks and the same event path at line boundaries.
 */
#define spy_source_phase_advance spy_source_phase_advance_slow
#include "source_phase.S"
#undef spy_source_phase_advance
.section .text.spy_source_phase_advance,"ax",@progbits
.global spy_source_phase_advance
spy_source_phase_advance:
    tst r20
    breq .Lfast_no_operation
    jmp spy_source_phase_advance_slow
.Lfast_no_operation:
    lds r19,C+SPY_PHASE_ALIGNMENT
    cpi r19,4
    brlo .Lfast_alignment
    jmp spy_source_phase_advance_slow
.Lfast_alignment:
    mov r19,r22
    or r19,r23
    brne .Lfast_skip_0_0
    jmp .Lfast_result
.Lfast_skip_0_0:
    tst r23
    breq .Lfast_skip_1_0
    jmp .Lfast_long
.Lfast_skip_1_0:
    cpi r22,113
    brlo .Lfast_skip_2_0
    jmp .Lfast_long
.Lfast_skip_2_0:
    lds r19,C+SPY_PHASE_DIRTY
    lds r18,C+SPY_PHASE_ACK
    or r19,r18
    breq .Lfast_skip_3_0
    jmp .Lfast_slow
.Lfast_skip_3_0:
    lds r18,C+SPY_PHASE_LINE
    lds r19,C+SPY_PHASE_PREV_LINE
    cp r18,r19
    breq .Lfast_skip_3_1
    jmp .Lfast_slow
.Lfast_skip_3_1:
    lds r18,C+SPY_PHASE_NEED
    lds r19,C+SPY_PHASE_PREV_NEED
    cp r18,r19
    breq .Lfast_skip_3_2
    jmp .Lfast_slow
.Lfast_skip_3_2:
    lds r26,C+SPY_PHASE_DOT
    lds r27,C+SPY_PHASE_DOT+1
    mov r19,r26
    or r19,r27
    brne .Lfast_dot_ready
    lds r18,C+SPY_PHASE_SCANLINE
    lds r19,C+SPY_PHASE_SCANLINE+1
    cpi r18,255
    brne .Lfast_check_vblank
    cpi r19,255
    brne .Lfast_skip_4_0
    jmp .Lfast_slow
.Lfast_skip_4_0:
.Lfast_check_vblank:
    cpi r18,241
    brne .Lfast_dot_ready
    tst r19
    brne .Lfast_skip_4_1
    jmp .Lfast_slow
.Lfast_skip_4_1:
.Lfast_dot_ready:
    movw r24,r22
    lsl r24
    rol r25
    add r24,r22
    adc r25,r23
    add r24,r26
    adc r25,r27
    cpi r24,lo8(339)
    ldi r19,hi8(339)
    cpc r25,r19
    brlo .Lfast_skip_5_0
    cpi r22,2
    brlo .Lfast_cross_single
    jmp .Lfast_long
.Lfast_cross_single:
    jmp .Lfast_slow
.Lfast_skip_5_0:
    sts C+SPY_PHASE_DOT,r24
    sts C+SPY_PHASE_DOT+1,r25
    lds r18,C+0
    lds r19,C+1
    lds r20,C+2
    lds r21,C+3
    add r18,r22
    adc r19,r23
    adc r20,r1
    adc r21,r1
    sts C+0,r18
    sts C+1,r19
    sts C+2,r20
    sts C+3,r21
.Lfast_result:
    lds r22,C+SPY_PHASE_PREV_NEED
    lds r23,C+SPY_PHASE_STATUS
    clr r24
    ret
.Lfast_slow:
    jmp spy_source_phase_advance_slow
.Lfast_long:
    push r12
    push r16
    push r17
    movw r16,r22
.Lfast_chunk:
    /* floor((338-dot)/3)=(distance*171)>>9 for distance0..338. */
    ldi r24,lo8(338)
    ldi r25,hi8(338)
    lds r18,C+SPY_PHASE_DOT
    lds r19,C+SPY_PHASE_DOT+1
    sub r24,r18
    sbc r25,r19
    brcs .Lfast_one
    ldi r18,171
    mul r24,r18
    mov r19,r1
    mul r25,r18
    add r19,r0
    clr r1
    lsr r19
    breq .Lfast_one
    tst r17
    brne .Lfast_have_chunk
    cp r16,r19
    brsh .Lfast_have_chunk
    mov r19,r16
    rjmp .Lfast_have_chunk
.Lfast_one:
    ldi r19,1
.Lfast_have_chunk:
    mov r12,r19
    mov r22,r19
    clr r23
    clr r20
    call spy_source_phase_advance
    tst r24
    brne .Lfast_long_return
    sub r16,r12
    sbc r17,r1
    mov r18,r16
    or r18,r17
    brne .Lfast_chunk
.Lfast_long_return:
    pop r17
    pop r16
    pop r12
    ret
