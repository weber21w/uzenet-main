#include <avr/io.h>
.section .bss
.global control_state,control_guard,control_count,control_input,control_output
control_state: .skip 5
control_guard: .skip 16
control_count: .skip 1
control_input: .skip 128*9
control_output: .skip 128*10
.section .text.main,"ax",@progbits
.global main,control_run,control_done
main:
    cli
control_run:
    lds r4,control_count
    ldi r24,lo8(control_input)
    mov r8,r24
    ldi r24,hi8(control_input)
    mov r9,r24
    ldi r24,lo8(control_output)
    mov r6,r24
    ldi r24,hi8(control_output)
    mov r7,r24
.Lcontrol_case:
    movw r30,r8
    ld r16,Z+
    ldi r26,lo8(control_state)
    ldi r27,hi8(control_state)
    ldi r18,5
.Lcontrol_seed:
    ld r19,Z+
    st X+,r19
    dec r18
    brne .Lcontrol_seed
    ld r10,Z+
    ld r11,Z+
    ld r12,Z+
    movw r8,r30
    ldi r24,lo8(control_state)
    ldi r25,hi8(control_state)
    mov r22,r10
    mov r20,r11
    cpi r16,16
    brsh .Lcontrol_triangle
    cpi r16,0
    breq .Lcontrol_reset
    cpi r16,1
    breq .Lcontrol_reg
    cpi r16,2
    breq .Lcontrol_low
    cpi r16,3
    breq .Lcontrol_high
    cpi r16,4
    breq .Lcontrol_tick
    call spy_sweep_probe
    rjmp .Lcontrol_after
.Lcontrol_reset:
    call spy_sweep_reset
    clr r10 /* The authoritative register mirror is reset separately too. */
    rjmp .Lcontrol_after
.Lcontrol_reg:
    call spy_sweep_control
    rjmp .Lcontrol_after
.Lcontrol_low:
    mov r20,r12
    call spy_sweep_timer_low
    rjmp .Lcontrol_after
.Lcontrol_high:
    mov r20,r12
    call spy_sweep_timer_high
    rjmp .Lcontrol_after
.Lcontrol_tick:
    call spy_sweep_tick
    rjmp .Lcontrol_after
.Lcontrol_triangle:
    cpi r16,16
    breq .Lcontrol_tri_reset
    cpi r16,17
    breq .Lcontrol_tri_restart
    cpi r16,18
    breq .Lcontrol_tri_tick
    call spy_triangle_gate
    rjmp .Lcontrol_after
.Lcontrol_tri_reset:
    call spy_triangle_reset
    clr r11 /* Reset length is zero in the primary channel reset. */
    rjmp .Lcontrol_after
.Lcontrol_tri_restart:
    call spy_triangle_restart
    rjmp .Lcontrol_after
.Lcontrol_tri_tick:
    call spy_triangle_tick
.Lcontrol_after:
    mov r17,r24
    ldi r24,lo8(control_state)
    ldi r25,hi8(control_state)
    mov r22,r10
    mov r20,r11
    cpi r16,16
    brsh .Lcontrol_tri_probe
    call spy_sweep_probe
    rjmp .Lcontrol_record
.Lcontrol_tri_probe:
    call spy_triangle_gate
    clr r22
    clr r23
    clr r25
.Lcontrol_record:
    movw r30,r6
    ldi r26,lo8(control_state)
    ldi r27,hi8(control_state)
    ldi r18,5
.Lcontrol_state:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lcontrol_state
    st Z+,r22
    st Z+,r23
    st Z+,r25
    st Z+,r24
    st Z+,r17
    movw r6,r30
    dec r4
    breq control_done
    rjmp .Lcontrol_case
control_done:
    rjmp control_run
