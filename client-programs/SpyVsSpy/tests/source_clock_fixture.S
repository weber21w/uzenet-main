#include <avr/io.h>
#include "../src/source_clock.h"
.section .bss
.global spy_source_clock_context,clock_guard,clock_count,clock_input,clock_output
.global clock_events,clock_event_busy,clock_event_time,clock_event_pc
.global clock_mode,clock_body,clock_next,clock_error
spy_source_clock_context: .skip SPY_SOURCE_CLOCK_BYTES
clock_guard: .skip 16
clock_count: .skip 1
clock_input: .skip 64*23
clock_output: .skip 64*21
clock_events: .skip 1
clock_event_busy: .skip 1
clock_event_time: .skip 4
clock_event_pc: .skip 2
clock_mode: .skip 1
clock_body: .skip 2
clock_next: .skip 2
clock_error: .skip 1
.section .text.main,"ax",@progbits
.global main,clock_ready,clock_run,clock_done
main:
    cli
clock_ready:
    nop
clock_run:
    lds r4,clock_count
    ldi r18,lo8(clock_input)
    mov r8,r18
    ldi r18,hi8(clock_input)
    mov r9,r18
    ldi r18,lo8(clock_output)
    mov r6,r18
    ldi r18,hi8(clock_output)
    mov r7,r18
.Lclock_case:
    movw r30,r8
    ldi r26,lo8(spy_source_clock_context)
    ldi r27,hi8(spy_source_clock_context)
    ldi r18,12
.Lclock_seed:
    ld r19,Z+
    st X+,r19
    dec r18
    brne .Lclock_seed
    ld r5,Z+
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z+
    ld r24,Z+
    sts clock_mode,r24
    ld r24,Z+
    sts clock_body,r24
    ld r24,Z+
    sts clock_body+1,r24
    ld r24,Z+
    sts clock_next,r24
    ld r24,Z+
    sts clock_next+1,r24
    ld r24,Z+
    sts clock_error,r24
    movw r8,r30
    ldi r26,lo8(clock_events)
    ldi r27,hi8(clock_events)
    ldi r24,8
.Lclock_clear:
    st X+,r1
    dec r24
    brne .Lclock_clear
    mov r24,r5
    cpi r24,0
    breq .Lclock_reset
    cpi r24,1
    breq .Lclock_arm
    cpi r24,2
    breq .Lclock_advance
    cpi r24,3
    breq .Lclock_boundary
    movw r22,r18
    mov r24,r21
    call spy_source_clock_work
    rjmp .Lclock_record
.Lclock_reset:
    call spy_source_clock_reset
    rjmp .Lclock_record
.Lclock_arm:
    call spy_source_clock_arm
    rjmp .Lclock_record
.Lclock_advance:
    movw r22,r18
    call spy_source_clock_advance
    rjmp .Lclock_record
.Lclock_boundary:
    call spy_source_clock_boundary
.Lclock_record:
    movw r30,r6
    st Z+,r24
    ldi r26,lo8(spy_source_clock_context)
    ldi r27,hi8(spy_source_clock_context)
    ldi r18,12
.Lclock_copy:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lclock_copy
    ldi r26,lo8(clock_events)
    ldi r27,hi8(clock_events)
    ldi r18,8
.Lclock_event_copy:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lclock_event_copy
    movw r6,r30
    dec r4
    breq clock_done
    rjmp .Lclock_case
clock_done:
    rjmp clock_run
.section .text.spy_source_clock_event,"ax",@progbits
.global spy_source_clock_event
spy_source_clock_event:
    lds r18,clock_events
    inc r18
    sts clock_events,r18
    lds r18,spy_source_clock_context+9
    sts clock_event_busy,r18
    ldi r26,lo8(spy_source_clock_context)
    ldi r27,hi8(spy_source_clock_context)
    ldi r30,lo8(clock_event_time)
    ldi r31,hi8(clock_event_time)
    ldi r18,4
.Lclock_capture:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lclock_capture
    lds r18,spy_source_clock_context+10
    sts clock_event_pc,r18
    lds r18,spy_source_clock_context+11
    sts clock_event_pc+1,r18
    lds r18,clock_mode
    tst r18
    breq .Lclock_event_body
    /* Rearm exactly once, then recurse through boundary while BUSY. */
    sts clock_mode,r1
    lds r18,spy_source_clock_context+0
    lds r19,spy_source_clock_context+1
    lds r20,spy_source_clock_context+2
    lds r21,spy_source_clock_context+3
    lds r22,clock_next
    lds r23,clock_next+1
    add r18,r22
    adc r19,r23
    adc r20,r1
    adc r21,r1
    call spy_source_clock_arm
    tst r24
    brne .Lclock_event_return
.Lclock_event_body:
    lds r22,clock_body
    lds r23,clock_body+1
    call spy_source_clock_advance
    call spy_source_clock_boundary
    lds r24,clock_error
.Lclock_event_return:
    ret
