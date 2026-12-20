/* Native output-control bridge for source-clocked tone state.
 * r25:r24=tone context, r23:r22=nonoverlapping 14-byte output; r24=0.
 * Preserve r2-r17/Y/r1=0. Other call-used registers/flags may change.
 * This does not advance time or oscillator phase, mutate the tone state,
 * write PWM, or touch SPI. A closed triangle gate means hold the sequencer
 * and last DAC level, not substitute zero. Noise rates retain all raw codes.
 */
#include "source_abi.h"
#include "apu_tone_bus.h"
#include "apu_tone_controls.h"
.macro CONTROL_POINTER offset
    movw r24,r14
    subi r24,lo8(-(\offset))
    sbci r25,hi8(-(\offset))
.endm
SPUBLIC spy_tone_bus_controls,.Lcontrols
.section .text.spy_tone_controls,"ax",@progbits
.Lcontrols:
    movw r16,r22
    movw r28,r14
    clr r12
    call .Lcontrols_pulse
    inc r12
    call .Lcontrols_pulse
    movw r30,r16
    ldd r18,Y+10
    st Z+,r18
    ldd r18,Y+11
    andi r18,7
    st Z+,r18
    movw r16,r30
    CONTROL_POINTER SPY_TONE_TRIANGLE
    ldd r20,Y+SPY_APU_LENGTHS+2
    call spy_triangle_gate
    movw r30,r16
    st Z+,r24
    ldd r18,Y+14
    mov r19,r18
    andi r18,15
    st Z+,r18
    clr r18
    sbrc r19,7
    inc r18
    st Z+,r18
    movw r16,r30
    CONTROL_POINTER SPY_TONE_ENV_NOISE
    ldd r20,Y+SPY_APU_LENGTHS+3
    ldd r22,Y+12
    call spy_envelope_volume
    movw r30,r16
    st Z,r24
    clr r24
    ret
.Lcontrols_pulse:
    tst r12
    brne .Lcontrols_env2
    CONTROL_POINTER SPY_TONE_ENV1
    ldd r20,Y+SPY_APU_LENGTHS
    ld r22,Y
    rjmp .Lcontrols_volume
.Lcontrols_env2:
    CONTROL_POINTER SPY_TONE_ENV2
    ldd r20,Y+SPY_APU_LENGTHS+1
    ldd r22,Y+4
.Lcontrols_volume:
    call spy_envelope_volume
    mov r13,r24
    tst r12
    brne .Lcontrols_probe2
    CONTROL_POINTER SPY_TONE_SWEEP1
    ldd r22,Y+1
    ldi r20,1
    rjmp .Lcontrols_probe
.Lcontrols_probe2:
    CONTROL_POINTER SPY_TONE_SWEEP2
    ldd r22,Y+5
    clr r20
.Lcontrols_probe:
    call spy_sweep_probe
    tst r24
    breq .Lcontrols_timer
    clr r13
.Lcontrols_timer:
    tst r12
    brne .Lcontrols_timer2
    CONTROL_POINTER SPY_TONE_SWEEP1
    ld r21,Y
    rjmp .Lcontrols_store
.Lcontrols_timer2:
    CONTROL_POINTER SPY_TONE_SWEEP2
    ldd r21,Y+4
.Lcontrols_store:
    movw r26,r24
    ld r18,X+
    ld r19,X
    movw r30,r16
    st Z+,r18
    st Z+,r19
    swap r21
    lsr r21
    lsr r21
    andi r21,3
    st Z+,r21
    st Z+,r13
    movw r16,r30
    ret
