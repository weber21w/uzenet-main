/* Original register results are OUTPUTS, not an execution/input timing feed. */
#include "source_phase_live_fixture.S"
#include "../src/timed_players.h"
.section .bss
.global spy_timed_players_context,players_target,players_inputs,players_results,players_work_count,players_work_packet
spy_timed_players_context: .skip SPY_TIMED_PLAYERS_BYTES
players_target: .skip 2
players_inputs: .skip 4
players_results: .skip 5
players_work_count: .skip 2
players_work_packet: .skip 8
.section .text.test_timed_players,"ax",@progbits
.global test_timed_players
test_timed_players:
    SENTER
    lds r30,players_target
    lds r31,players_target+1
    lds r20,players_inputs
    lds r22,players_inputs+1
    lds r18,players_inputs+2
    lds r19,players_inputs+3
    movw r24,r14
    icall
    sts players_results,r22
    sts players_results+1,r23
    sts players_results+2,r20
    sts players_results+3,r18
    sts players_results+4,r19
    SLEAVE
.section .text.__wrap_spy_work_instruction,"ax",@progbits
.global __wrap_spy_work_instruction
__wrap_spy_work_instruction:
    sts players_work_packet,r22
    sts players_work_packet+1,r23
    sts players_work_packet+2,r20
    sts players_work_packet+3,r24
    push r20
    push r22
    push r23
    push r24
    push r30
    push r31
    SENTER
    lds r18,SPY_SOURCE_CLOCK_CONTEXT
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r24,SPY_SOURCE_CLOCK_CONTEXT+3
    add r18,r20
    adc r19,r1
    adc r21,r1
    adc r24,r1
    sts players_work_packet+4,r18
    sts players_work_packet+5,r19
    sts players_work_packet+6,r21
    sts players_work_packet+7,r24
    lds r22,players_work_count
    lds r23,players_work_count+1
    cpi r23,8
    brsh .Lplayers_trace_overflow
    movw r18,r22
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    sts players_work_count,r18
    sts players_work_count+1,r19
    .rept 3
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-0x800)
    sbci r23,hi8(-0x800)
    ldi r24,1
    ldi r20,lo8(players_work_packet)
    ldi r21,hi8(players_work_packet)
    ldi r18,8
    clr r19
    call SpiRamWriteFrom
    clr r24
    rjmp .Lplayers_trace_done
.Lplayers_trace_overflow:
    ldi r24,5
.Lplayers_trace_done:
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
    pop r18
    pop r23
    pop r22
    pop r20
    tst r24
    brne .Lplayers_trace_failed
    mov r24,r18
    jmp __real_spy_work_instruction
.Lplayers_trace_failed:
    ret
