#include <avr/io.h>
#include "../src/apu_model.h"
.section .bss
.global model_state,model_guard,command_count,command_buffer,output_buffer
model_state: .skip SPY_APU_STATE_BYTES
model_guard: .skip 16
command_count: .skip 1
command_buffer: .skip 64*6
output_buffer: .skip 64*(4+SPY_APU_STATE_BYTES)
.section .text.main,"ax",@progbits
.global main,call_ready,call_run,call_done,call_failed
main:
    cli
call_ready:
    nop
call_run:
    lds r5,command_count
    ldi r18,lo8(command_buffer)
    mov r8,r18
    ldi r18,hi8(command_buffer)
    mov r9,r18
    ldi r18,lo8(output_buffer)
    mov r6,r18
    ldi r18,hi8(output_buffer)
    mov r7,r18
.Lcommand:
    movw r26,r8
    ld r4,X+
    ld r22,X+
    ld r23,X+
    ld r20,X+
    ld r18,X+
    ld r19,X+
    movw r8,r26
    ldi r24,lo8(model_state)
    ldi r25,hi8(model_state)
    mov r21,r4
    cpi r21,0
    breq .Lreset
    cpi r21,1
    breq .Lwrite
    cpi r21,2
    breq .Lread
    cpi r21,3
    brne call_failed
    movw r22,r18
    call spy_apu_advance
    rjmp .Lrecord
.Lreset:
    call spy_apu_reset
    rjmp .Lrecord
.Lwrite:
    call spy_apu_write
    rjmp .Lrecord
.Lread:
    call spy_apu_status
.Lrecord:
    movw r30,r6
    st Z+,r24
    mov r18,r4
    clr r19
    cpi r18,2
    brne .Lvalue_done
    mov r19,r22
.Lvalue_done:
    st Z+,r19
    clr r19
    cpi r18,3
    brne .Lquarter_done
    mov r19,r22
.Lquarter_done:
    st Z+,r19
    clr r19
    cpi r18,3
    brne .Lhalf_done
    mov r19,r23
.Lhalf_done:
    st Z+,r19
    ldi r26,lo8(model_state)
    ldi r27,hi8(model_state)
    ldi r18,SPY_APU_STATE_BYTES
.Lcopy:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lcopy
    movw r6,r30
    dec r5
    breq call_done
    rjmp .Lcommand
call_done:
    rjmp call_run
call_failed:
    rjmp call_failed
