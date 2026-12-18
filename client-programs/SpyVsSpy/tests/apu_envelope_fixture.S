#include <avr/io.h>
#include "../src/apu_envelope.h"
.section .bss
.global envelope_state,envelope_guard,envelope_count,envelope_input,envelope_output
envelope_state: .skip SPY_ENVELOPE_BYTES
envelope_guard: .skip 16
envelope_count: .skip 1
envelope_input: .skip 128*7
envelope_output: .skip 128*4
.section .text.main,"ax",@progbits
.global main,envelope_run,envelope_done
main:
    cli
envelope_run:
    lds r4,envelope_count
    ldi r24,lo8(envelope_input)
    mov r8,r24
    ldi r24,hi8(envelope_input)
    mov r9,r24
    ldi r24,lo8(envelope_output)
    mov r6,r24
    ldi r24,hi8(envelope_output)
    mov r7,r24
.Lenvelope_case:
    movw r30,r8
    ld r5,Z+
    ld r18,Z+
    sts envelope_state,r18
    ld r18,Z+
    sts envelope_state+1,r18
    ld r18,Z+
    sts envelope_state+2,r18
    ld r22,Z+
    ld r20,Z+
    ld r21,Z+
    movw r8,r30
    ldi r24,lo8(envelope_state)
    ldi r25,hi8(envelope_state)
    mov r18,r5
    cpi r18,0
    breq .Lenvelope_reset
    cpi r18,1
    breq .Lenvelope_restart
    cpi r18,2
    breq .Lenvelope_tick
    mov r20,r21
    call spy_envelope_volume
    rjmp .Lenvelope_record
.Lenvelope_reset:
    call spy_envelope_reset
    rjmp .Lenvelope_record
.Lenvelope_restart:
    call spy_envelope_restart
    rjmp .Lenvelope_record
.Lenvelope_tick:
    call spy_envelope_tick
.Lenvelope_record:
    movw r30,r6
    lds r18,envelope_state
    st Z+,r18
    lds r18,envelope_state+1
    st Z+,r18
    lds r18,envelope_state+2
    st Z+,r18
    st Z+,r24
    movw r6,r30
    dec r4
    breq envelope_done
    rjmp .Lenvelope_case
envelope_done:
    rjmp envelope_run
