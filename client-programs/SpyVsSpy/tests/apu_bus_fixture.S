#include <avr/io.h>
#include "../src/apu_bus.h"
.section .bss
.global bus_state,bus_guard,command_count,command_buffer,output_buffer
bus_state: .skip SPY_APU_BUS_BYTES
bus_guard: .skip 16
command_count: .skip 1
command_buffer: .skip 32*8
output_buffer: .skip 32*(4+SPY_APU_BUS_BYTES)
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
    movw r30,r8
    ld r4,Z+
    ld r22,Z+
    ld r23,Z+
    ld r26,Z+
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z+
    movw r8,r30
    ldi r24,lo8(bus_state)
    ldi r25,hi8(bus_state)
    mov r27,r4
    cpi r27,0
    breq .Lreset
    cpi r27,1
    breq .Lwrite
    cpi r27,2
    breq .Lread
    cpi r27,3
    brne call_failed
    call spy_apu_bus_sync
    rjmp .Lrecord
.Lreset:
    call spy_apu_bus_reset
    rjmp .Lrecord
.Lwrite:
    call spy_apu_bus_write
    rjmp .Lrecord
.Lread:
    call spy_apu_bus_read
.Lrecord:
    movw r30,r6
    st Z+,r24
    mov r18,r4
    clr r19
    cpi r18,2
    brne .Lvalue
    tst r24
    brne .Lvalue
    mov r19,r22
.Lvalue:
    st Z+,r19
    clr r19
    cpi r18,3
    brne .Lquarter
    tst r24
    brne .Lquarter
    mov r19,r22
.Lquarter:
    st Z+,r19
    clr r19
    cpi r18,3
    brne .Lhalf
    tst r24
    brne .Lhalf
    mov r19,r23
.Lhalf:
    st Z+,r19
    ldi r26,lo8(bus_state)
    ldi r27,hi8(bus_state)
    ldi r18,SPY_APU_BUS_BYTES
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
