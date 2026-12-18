/* Native NTSC PPU/NMI phase and CPU end-cycle sampling.
 * Source references: pinned Mesen2 NesPpu Exec/ProcessScanlineImpl/UpdateState,
 * UpdateStatusFlag/SetControlRegister and NesCpu EndCpuCycle/IRQ.
 */
#include "source_abi.h"
#include "source_phase.h"
#define C SPY_SOURCE_PHASE_CONTEXT
.macro PHASE_EQ target
    brne .Lphase_eq_skip\@
    rjmp \target
.Lphase_eq_skip\@:
.endm
.section .text.spy_source_phase_accept,"ax",@progbits
.global spy_source_phase_accept
spy_source_phase_accept:
    lds r18,C+SPY_PHASE_PREV_NEED
    tst r18
    breq .Lphase_accept_bad
    lds r18,C+SPY_PHASE_ACK
    tst r18
    brne .Lphase_accept_bad
    ldi r18,5
    sts C+SPY_PHASE_ACK,r18
    clr r24
    ret
.Lphase_accept_bad:
    ldi r24,4
    ret
.section .text.spy_source_phase_advance,"ax",@progbits
.global spy_source_phase_advance
spy_source_phase_advance:
    cpi r20,4
    brsh .Lphase_bad
    lds r19,C+SPY_PHASE_ALIGNMENT
    cpi r19,4
    brsh .Lphase_bad
    mov r19,r22
    or r19,r23
    brne .Lphase_enter
    tst r20
    brne .Lphase_bad
    rjmp .Lphase_result
.Lphase_bad:
    ldi r24,2
    ret
.Lphase_enter:
    push r30
    push r31
    SENTER
    mov r12,r18
    mov r13,r20
    movw r16,r22
    lds r18,C+0
    lds r19,C+1
    lds r20,C+2
    lds r21,C+3
    add r18,r16
    adc r19,r17
    adc r20,r1
    adc r21,r1
    sts C+0,r18
    sts C+1,r19
    sts C+2,r20
    sts C+3,r21
.Lphase_cpu:
    /* IRQ clears _needNmi before its fifth CPU cycle, not at delivery poll. */
    lds r18,C+SPY_PHASE_ACK
    tst r18
    breq .Lphase_ack_done
    dec r18
    sts C+SPY_PHASE_ACK,r18
    brne .Lphase_ack_done
    sts C+SPY_PHASE_NEED,r1
.Lphase_ack_done:
    tst r17
    brne .Lphase_plain_cpu
    cpi r16,1
    brne .Lphase_plain_cpu
    tst r13
    breq .Lphase_plain_cpu
    ldi r18,1
    mov r14,r18
    lds r18,C+SPY_PHASE_ALIGNMENT
    ldi r19,3
    cp r13,r19
    breq .Lphase_read_position
    tst r18
    breq .Lphase_pre_ready
    rjmp .Lphase_pre_two
.Lphase_read_position:
    cpi r18,3
    brne .Lphase_pre_ready
.Lphase_pre_two:
    ldi r18,2
    mov r14,r18
.Lphase_pre_ready:
    mov r15,r14
.Lphase_pre:
    rcall .Lphase_dot
    dec r15
    brne .Lphase_pre
    rcall .Lphase_operation
    ldi r18,3
    sub r18,r14
    mov r15,r18
.Lphase_post:
    rcall .Lphase_dot
    dec r15
    brne .Lphase_post
    rjmp .Lphase_sample
.Lphase_plain_cpu:
    rcall .Lphase_dot
    rcall .Lphase_dot
    rcall .Lphase_dot
.Lphase_sample:
    lds r18,C+SPY_PHASE_NEED
    sts C+SPY_PHASE_PREV_NEED,r18
    lds r18,C+SPY_PHASE_PREV_LINE
    lds r19,C+SPY_PHASE_LINE
    tst r18
    brne .Lphase_sampled
    tst r19
    breq .Lphase_sampled
    ldi r18,1
    sts C+SPY_PHASE_NEED,r18
.Lphase_sampled:
    sts C+SPY_PHASE_PREV_LINE,r19
    subi r16,1
    sbci r17,0
    mov r18,r16
    or r18,r17
    breq .Lphase_done
    rjmp .Lphase_cpu
.Lphase_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r31
    pop r30
.Lphase_result:
    lds r22,C+SPY_PHASE_PREV_NEED
    lds r23,C+SPY_PHASE_STATUS
    clr r24
    ret

.Lphase_operation:
    ldi r18,3
    cp r13,r18
    breq .Lphase_status
    lds r18,C+SPY_PHASE_ALLOW
    tst r18
    breq .Lphase_op_return
    ldi r18,1
    cp r13,r18
    breq .Lphase_control
    sts C+SPY_PHASE_MASK,r12
    mov r18,r12
    andi r18,0x18
    breq .Lphase_desired_mask
    ldi r18,1
.Lphase_desired_mask:
    lds r19,C+SPY_PHASE_RENDER
    cp r18,r19
    breq .Lphase_op_return
    ldi r18,1
    sts C+SPY_PHASE_DIRTY,r18
.Lphase_op_return:
    ret
.Lphase_control:
    sts C+SPY_PHASE_CONTROL,r12
    sbrc r12,7
    rjmp .Lphase_control_on
    sts C+SPY_PHASE_LINE,r1
    ret
.Lphase_control_on:
    lds r18,C+SPY_PHASE_VBLANK
    tst r18
    breq .Lphase_op_return
    sts C+SPY_PHASE_LINE,r18
    ret
.Lphase_status:
    lds r18,C+SPY_PHASE_VBLANK
    tst r18
    breq .Lphase_read_value
    ldi r18,0x80
.Lphase_read_value:
    sts C+SPY_PHASE_STATUS,r18
    sts C+SPY_PHASE_VBLANK,r1
    sts C+SPY_PHASE_LINE,r1
    lds r18,C+SPY_PHASE_SCANLINE
    lds r19,C+SPY_PHASE_SCANLINE+1
    tst r19
    brne .Lphase_op_return
    cpi r18,241
    brne .Lphase_op_return
    lds r18,C+SPY_PHASE_DOT
    lds r19,C+SPY_PHASE_DOT+1
    or r18,r19
    brne .Lphase_op_return
    ldi r18,1
    sts C+SPY_PHASE_PREVENT,r18
    ret

.Lphase_dot:
    lds r24,C+SPY_PHASE_DOT
    lds r25,C+SPY_PHASE_DOT+1
    lds r22,C+SPY_PHASE_SCANLINE
    lds r23,C+SPY_PHASE_SCANLINE+1
    cpi r24,lo8(340)
    ldi r18,hi8(340)
    cpc r25,r18
    PHASE_EQ .Lphase_new_line
    adiw r24,1
    cpi r24,1
    cpc r25,r1
    breq .Lphase_dot_one
    cpi r24,lo8(339)
    ldi r18,hi8(339)
    cpc r25,r18
    SJNE .Lphase_dot_store
    cpi r22,255
    SJNE .Lphase_dot_store
    cpi r23,255
    SJNE .Lphase_dot_store
    lds r18,C+SPY_PHASE_FRAME
    sbrs r18,0
    rjmp .Lphase_dot_store
    lds r18,C+SPY_PHASE_RENDER
    tst r18
    PHASE_EQ .Lphase_dot_store
    adiw r24,1
    rjmp .Lphase_dot_store
.Lphase_dot_one:
    cpi r22,255
    brne .Lphase_vblank_one
    cpi r23,255
    brne .Lphase_vblank_one
    sts C+SPY_PHASE_VBLANK,r1
    sts C+SPY_PHASE_LINE,r1
    rjmp .Lphase_dot_store
.Lphase_vblank_one:
    tst r23
    brne .Lphase_dot_store
    cpi r22,241
    brne .Lphase_dot_store
    lds r18,C+SPY_PHASE_PREVENT
    tst r18
    brne .Lphase_vblank_done
    ldi r18,1
    sts C+SPY_PHASE_VBLANK,r18
    lds r19,C+SPY_PHASE_CONTROL
    sbrc r19,7
    sts C+SPY_PHASE_LINE,r18
.Lphase_vblank_done:
    sts C+SPY_PHASE_PREVENT,r1
    rjmp .Lphase_dot_store
.Lphase_new_line:
    clr r24
    clr r25
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    cpi r22,lo8(261)
    ldi r18,hi8(261)
    cpc r23,r18
    brne .Lphase_not_new_frame
    ldi r22,255
    ldi r23,255
    ldi r18,1
    sts C+SPY_PHASE_ALLOW,r18
.Lphase_not_new_frame:
    tst r23
    brne .Lphase_dot_store
    cpi r22,240
    brne .Lphase_dot_store
    lds r18,C+SPY_PHASE_FRAME+0
    lds r19,C+SPY_PHASE_FRAME+1
    lds r20,C+SPY_PHASE_FRAME+2
    lds r21,C+SPY_PHASE_FRAME+3
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    sbci r20,0xff
    sbci r21,0xff
    sts C+SPY_PHASE_FRAME+0,r18
    sts C+SPY_PHASE_FRAME+1,r19
    sts C+SPY_PHASE_FRAME+2,r20
    sts C+SPY_PHASE_FRAME+3,r21
.Lphase_dot_store:
    sts C+SPY_PHASE_DOT,r24
    sts C+SPY_PHASE_DOT+1,r25
    sts C+SPY_PHASE_SCANLINE,r22
    sts C+SPY_PHASE_SCANLINE+1,r23
    lds r18,C+SPY_PHASE_DIRTY
    tst r18
    breq .Lphase_dot_return
    sts C+SPY_PHASE_DIRTY,r1
    lds r18,C+SPY_PHASE_RENDER
    sts C+SPY_PHASE_PREV_RENDER,r18
    lds r19,C+SPY_PHASE_MASK
    andi r19,0x18
    breq .Lphase_next_render
    ldi r19,1
.Lphase_next_render:
    cp r18,r19
    breq .Lphase_dot_return
    sts C+SPY_PHASE_RENDER,r19
    ldi r18,1
    sts C+SPY_PHASE_DIRTY,r18
.Lphase_dot_return:
    ret
