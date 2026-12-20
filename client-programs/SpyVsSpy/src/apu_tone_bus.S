/* Source-timestamped status/length/envelope/sweep/triangle-control bus.
 * Same call ABI/error contract as apu_bus.S, with a 73-byte context.
 * Real source time remains a caller input. No waveform output or SPI access.
 *
 * Advance at every native frame-event or pending $4017 reset boundary. Keep
 * the pre-clock applied halt when deferred writes commit on the same clock.
 * Envelopes/triangle clock on quarters; sweeps on halves. Half-frame length
 * updates in the existing core commute with these controls because envelope
 * ticking does not consult length, and uses that saved halt value.
 */
#include "source_abi.h"
#include "apu_tone_bus.h"
.macro TONE_POINTER offset
    movw r24,r14
    subi r24,lo8(-(\offset))
    sbci r25,hi8(-(\offset))
.endm
SPUBLIC spy_tone_bus_reset,.Ltone_reset
SPUBLIC spy_tone_bus_sync,.Ltone_sync
.macro TONE_PUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r12,r26
    mov r16,r22
    mov r17,r23
    call \target
    SLEAVE
.endm
TONE_PUBLIC spy_tone_bus_read,.Ltone_read
TONE_PUBLIC spy_tone_bus_write,.Ltone_write
.section .progmem.spy_tone_events,"a",@progbits
/* Same pinned NTSC boundaries as apu_model.S; include IRQ-only boundaries. */
.Ltone_events:
    .word 7457,14913,22371,29828,29829,29830
    .word 7457,14913,22371,29829,37281,37282
.section .text.spy_tone_bus,"ax",@progbits
.Ltone_reset:
    movw r24,r14
    call spy_apu_reset
    movw r28,r14
    std Y+SPY_APU_BUS_CLOCK,r1
    std Y+SPY_APU_BUS_CLOCK+1,r1
    std Y+SPY_APU_BUS_CLOCK+2,r1
    std Y+SPY_APU_BUS_CLOCK+3,r1
    TONE_POINTER SPY_TONE_ENV1
    call spy_envelope_reset
    TONE_POINTER SPY_TONE_ENV2
    call spy_envelope_reset
    TONE_POINTER SPY_TONE_ENV_NOISE
    call spy_envelope_reset
    TONE_POINTER SPY_TONE_SWEEP1
    call spy_sweep_reset
    TONE_POINTER SPY_TONE_SWEEP2
    call spy_sweep_reset
    TONE_POINTER SPY_TONE_TRIANGLE
    jmp spy_triangle_reset
.Ltone_sync:
    movw r28,r14
    movw r22,r18
    movw r30,r20
    ldd r0,Y+SPY_APU_BUS_CLOCK
    sub r22,r0
    ldd r0,Y+SPY_APU_BUS_CLOCK+1
    sbc r23,r0
    ldd r0,Y+SPY_APU_BUS_CLOCK+2
    sbc r30,r0
    ldd r0,Y+SPY_APU_BUS_CLOCK+3
    sbc r31,r0
    or r30,r31
    breq .Ltone_time_valid
    ldi r24,3
    ret
.Ltone_time_valid:
    std Y+SPY_APU_BUS_CLOCK,r18
    std Y+SPY_APU_BUS_CLOCK+1,r19
    std Y+SPY_APU_BUS_CLOCK+2,r20
    std Y+SPY_APU_BUS_CLOCK+3,r21
    jmp .Ltone_advance
.Ltone_read:
    cpi r17,0x40
    brne .Ltone_unsupported
    cpi r16,0x15
    brne .Ltone_unsupported
    call .Ltone_sync
    tst r24
    brne .Ltone_return
    movw r24,r14
    mov r20,r12
    jmp spy_apu_status
.Ltone_write:
    cpi r17,0x40
    brne .Ltone_unsupported
    cpi r16,0x14
    brlo .Ltone_write_valid
    cpi r16,0x17
    breq .Ltone_write_valid
    cpi r16,0x15
    brne .Ltone_unsupported
    sbrc r12,4
    rjmp .Ltone_unsupported
.Ltone_write_valid:
    call .Ltone_sync
    tst r24
    brne .Ltone_return
    movw r24,r14
    mov r22,r16
    mov r23,r17
    mov r20,r12
    call spy_apu_write
    tst r24
    brne .Ltone_return
    cpi r16,1
    breq .Ltone_control1
    cpi r16,5
    breq .Ltone_control2
    cpi r16,2
    breq .Ltone_low1
    cpi r16,6
    breq .Ltone_low2
    cpi r16,3
    breq .Ltone_high1
    cpi r16,7
    breq .Ltone_high2
    cpi r16,11
    breq .Ltone_tri_restart
    cpi r16,15
    breq .Ltone_noise_restart
.Ltone_return:
    ret
.Ltone_unsupported:
    ldi r24,2
    ret
.Ltone_control1:
    TONE_POINTER SPY_TONE_SWEEP1
    mov r22,r12
    jmp spy_sweep_control
.Ltone_control2:
    TONE_POINTER SPY_TONE_SWEEP2
    mov r22,r12
    jmp spy_sweep_control
.Ltone_low1:
    TONE_POINTER SPY_TONE_SWEEP1
    mov r20,r12
    jmp spy_sweep_timer_low
.Ltone_low2:
    TONE_POINTER SPY_TONE_SWEEP2
    mov r20,r12
    jmp spy_sweep_timer_low
.Ltone_high1:
    TONE_POINTER SPY_TONE_SWEEP1
    mov r20,r12
    call spy_sweep_timer_high
    TONE_POINTER SPY_TONE_ENV1
    jmp spy_envelope_restart
.Ltone_high2:
    TONE_POINTER SPY_TONE_SWEEP2
    mov r20,r12
    call spy_sweep_timer_high
    TONE_POINTER SPY_TONE_ENV2
    jmp spy_envelope_restart
.Ltone_tri_restart:
    TONE_POINTER SPY_TONE_TRIANGLE
    jmp spy_triangle_restart
.Ltone_noise_restart:
    TONE_POINTER SPY_TONE_ENV_NOISE
    jmp spy_envelope_restart

/* Private state-preserving advance, input delta r23:r22. */
.Ltone_advance:
    push r6
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r16
    push r17
    movw r16,r22
    clr r10
    clr r11
.Ltone_advance_next:
    mov r18,r16
    or r18,r17
    brne .Ltone_have_time
    rjmp .Ltone_advance_done
.Ltone_have_time:
    ldd r18,Y+SPY_APU_STEP
    lsl r18
    ldd r19,Y+SPY_APU_MODE
    tst r19
    breq .Ltone_event_table
    subi r18,lo8(-12)
.Ltone_event_table:
    ldi r30,lo8(.Ltone_events)
    ldi r31,hi8(.Ltone_events)
    add r30,r18
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    ldd r18,Y+SPY_APU_PHASE
    ldd r19,Y+SPY_APU_PHASE+1
    sub r22,r18
    sbc r23,r19
    movw r12,r22
    ldd r18,Y+SPY_APU_WRITE_DELAY
    tst r18
    breq .Ltone_halt_boundary
    cp r18,r12
    cpc r1,r13
    brsh .Ltone_halt_boundary
    mov r12,r18
    clr r13
.Ltone_halt_boundary:
    ldd r18,Y+SPY_APU_NEW_HALT
    tst r18
    breq .Ltone_remaining
    ldi r18,1
    mov r12,r18
    clr r13
.Ltone_remaining:
    cp r16,r12
    cpc r17,r13
    brsh .Ltone_advance_chunk
    movw r12,r16
.Ltone_advance_chunk:
    ldd r6,Y+SPY_APU_HALT
    sub r16,r12
    sbc r17,r13
    movw r22,r12
    movw r24,r14
    call spy_apu_advance
    mov r8,r22
    mov r9,r23
    add r10,r22
    add r11,r23
    tst r8
    breq .Ltone_clock_sweeps
    TONE_POINTER SPY_TONE_ENV1
    ld r22,Y
    mov r20,r6
    andi r20,1
    call spy_envelope_tick
    TONE_POINTER SPY_TONE_ENV2
    ldd r22,Y+4
    mov r20,r6
    andi r20,2
    call spy_envelope_tick
    TONE_POINTER SPY_TONE_ENV_NOISE
    ldd r22,Y+12
    mov r20,r6
    andi r20,8
    call spy_envelope_tick
    TONE_POINTER SPY_TONE_TRIANGLE
    ldd r22,Y+8
    call spy_triangle_tick
.Ltone_clock_sweeps:
    tst r9
    breq .Ltone_advance_again
    TONE_POINTER SPY_TONE_SWEEP1
    ldd r22,Y+1
    ldi r20,1
    call spy_sweep_tick
    TONE_POINTER SPY_TONE_SWEEP2
    ldd r22,Y+5
    clr r20
    call spy_sweep_tick
.Ltone_advance_again:
    rjmp .Ltone_advance_next
.Ltone_advance_done:
    mov r22,r10
    mov r23,r11
    clr r24
    pop r17
    pop r16
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r6
    ret
