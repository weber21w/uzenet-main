#include <avr/io.h>
#include "../src/apu_wave.h"
.section .bss
.global wave_state,wave_guard,wave_reset_state,wave_reset_guard,wave_count,wave_input,wave_output
wave_reset_state: .skip SPY_WAVE_BYTES
wave_reset_guard: .skip 16
wave_state: .skip SPY_WAVE_NOISE_BYTES
wave_guard: .skip 16
wave_count: .skip 1
wave_input: .skip 128*12
wave_output: .skip 128*11
.section .text.main,"ax",@progbits
.global main,wave_ready,wave_run,wave_done,wave_failed
main:
    cli
    in r0,_SFR_IO_ADDR(SPSR)
    in r0,_SFR_IO_ADDR(SPDR)
    ldi r24,1
    sts _SFR_MEM_ADDR(TCCR1B),r24
    ldi r24,lo8(wave_reset_state)
    ldi r25,hi8(wave_reset_state)
    call spy_wave_reset
wave_ready:
    nop
wave_run:
    lds r4,wave_count
    ldi r18,lo8(wave_input)
    mov r8,r18
    ldi r18,hi8(wave_input)
    mov r9,r18
    ldi r18,lo8(wave_output)
    mov r6,r18
    ldi r18,hi8(wave_output)
    mov r7,r18
.Lwave_case:
    movw r30,r8
    ld r5,Z+
    ldi r26,lo8(wave_state)
    ldi r27,hi8(wave_state)
    ldi r18,SPY_WAVE_NOISE_BYTES
.Lwave_seed:
    ld r19,Z+
    st X+,r19
    dec r18
    brne .Lwave_seed
    ld r22,Z+
    ld r23,Z+
    ld r20,Z+
    ld r18,Z+
    movw r8,r30
    ldi r24,lo8(wave_state)
    ldi r25,hi8(wave_state)
    mov r19,r5
    cpi r19,0
    breq .Lwave_call_pulse
    cpi r19,1
    breq .Lwave_call_triangle
    cpi r19,2
    breq .Lwave_call_noise
    cpi r19,3
    breq .Lwave_call_refresh
    cpi r19,4
    breq .Lwave_call_timer
    rjmp wave_failed
.Lwave_call_pulse:
    lds r10,_SFR_MEM_ADDR(TCNT1L)
    lds r11,_SFR_MEM_ADDR(TCNT1H)
    call spy_wave_pulse
    rjmp .Lwave_record
.Lwave_call_triangle:
    lds r10,_SFR_MEM_ADDR(TCNT1L)
    lds r11,_SFR_MEM_ADDR(TCNT1H)
    call spy_wave_triangle
    rjmp .Lwave_record
.Lwave_call_noise:
    lds r10,_SFR_MEM_ADDR(TCNT1L)
    lds r11,_SFR_MEM_ADDR(TCNT1H)
    call spy_wave_noise
    rjmp .Lwave_record
.Lwave_call_refresh:
    lds r10,_SFR_MEM_ADDR(TCNT1L)
    lds r11,_SFR_MEM_ADDR(TCNT1H)
    call spy_wave_pulse_refresh
    rjmp .Lwave_record
.Lwave_call_timer:
    movw r18,r22
    lds r20,wave_state+2
    lds r21,wave_state+3
    lds r22,wave_state
    lds r23,wave_state+1
    lds r10,_SFR_MEM_ADDR(TCNT1L)
    lds r11,_SFR_MEM_ADDR(TCNT1H)
    call spy_wave_timer
    sts wave_state,r22
    sts wave_state+1,r23
.Lwave_record:
    lds r18,_SFR_MEM_ADDR(TCNT1L)
    lds r19,_SFR_MEM_ADDR(TCNT1H)
    sub r18,r10
    sbc r19,r11
    movw r30,r6
    ldi r26,lo8(wave_state)
    ldi r27,hi8(wave_state)
    ldi r20,SPY_WAVE_NOISE_BYTES
.Lwave_copy:
    ld r21,X+
    st Z+,r21
    dec r20
    brne .Lwave_copy
    st Z+,r24
    st Z+,r25
    st Z+,r18
    st Z+,r19
    movw r6,r30
    dec r4
    breq wave_done
    rjmp .Lwave_case
wave_done:
    rjmp wave_run
wave_failed:
    rjmp wave_failed
