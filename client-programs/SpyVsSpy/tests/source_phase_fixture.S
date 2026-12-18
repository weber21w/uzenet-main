#include <avr/io.h>
#include "../src/source_phase.h"
.section .bss
.global spy_source_phase_context,phase_guard,phase_count,phase_input,phase_output
spy_source_phase_context: .skip SPY_SOURCE_PHASE_BYTES
phase_guard: .skip 16
phase_count: .skip 1
phase_input: .skip 32*32
phase_output: .skip 32*30
.section .text.main,"ax",@progbits
.global main,phase_ready,phase_run,phase_done
main:
    cli
phase_ready:
    nop
phase_run:
    lds r4,phase_count
    ldi r18,lo8(phase_input)
    mov r8,r18
    ldi r18,hi8(phase_input)
    mov r9,r18
    ldi r18,lo8(phase_output)
    mov r6,r18
    ldi r18,hi8(phase_output)
    mov r7,r18
.Lphase_case:
    movw r30,r8
    ldi r26,lo8(spy_source_phase_context)
    ldi r27,hi8(spy_source_phase_context)
    ldi r18,27
.Lphase_seed:
    ld r19,Z+
    st X+,r19
    dec r18
    brne .Lphase_seed
    ld r22,Z+
    ld r23,Z+
    ld r20,Z+
    ld r18,Z+
    adiw r30,1
    movw r8,r30
    cpi r20,4
    breq .Lphase_accept_case
    call spy_source_phase_advance
    rjmp .Lphase_record
.Lphase_accept_case:
    call spy_source_phase_accept
    tst r24
    brne .Lphase_record
    ldi r22,7
    clr r23
    clr r20
    call spy_source_phase_advance
.Lphase_record:
    movw r30,r6
    st Z+,r24
    ldi r26,lo8(spy_source_phase_context)
    ldi r27,hi8(spy_source_phase_context)
    ldi r18,27
.Lphase_copy:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lphase_copy
    lds r18,spy_source_phase_context+SPY_PHASE_PREV_NEED
    st Z+,r18
    lds r18,spy_source_phase_context+SPY_PHASE_STATUS
    st Z+,r18
    movw r6,r30
    dec r4
    breq phase_done
    rjmp .Lphase_case
phase_done:
    rjmp phase_run
