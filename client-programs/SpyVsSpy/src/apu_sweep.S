/* Native pulse sweep/control semantics from pinned Mesen SquareChannel.h.
 * Source game uses enabled pulse-2 sweeps $D2/$D3/$EE at $4005.
 * No oscillator phase, duty/envelope restart or source clock is supplied here.
 *
 * All: r25:r24=5-byte context, preserve r2-r17/Y/r1=0; other call-used GPRs
 * and flags may change. reset/control/low/high/tick return r24=0.
 * control: r22=current raw $4001/$4005 (after the register mirror write).
 * timer_low/high: r20=CPU byte written to $4002/3 or $4006/7.
 * tick/probe: r22=raw sweep control, r20=nonzero for pulse 1, zero for pulse 2.
 * probe: r23:r22=target modulo 65536, r25=target fits $000..$7FF,
 *        r24=hardware muted flag. A negative pulse-1 shift-zero target is
 *        invalid even though negate-mode overflow does not itself mute.
 */
#include "apu_sweep.h"
.section .text.spy_sweep_reset,"ax",@progbits
.global spy_sweep_reset
spy_sweep_reset:
    movw r30,r24
    ldi r18,SPY_SWEEP_BYTES
.Lsweep_zero:
    st Z+,r1
    dec r18
    brne .Lsweep_zero
    clr r24
    ret
.section .text.spy_sweep_control,"ax",@progbits
.global spy_sweep_control
spy_sweep_control:
    movw r30,r24
    mov r18,r22
    swap r18
    andi r18,7
    inc r18
    std Z+SPY_SWEEP_PERIOD,r18
    ldi r18,1
    std Z+SPY_SWEEP_RELOAD,r18
    clr r24
    ret
.section .text.spy_sweep_low,"ax",@progbits
.global spy_sweep_timer_low
spy_sweep_timer_low:
    movw r30,r24
    st Z,r20
    clr r24
    ret
.section .text.spy_sweep_high,"ax",@progbits
.global spy_sweep_timer_high
spy_sweep_timer_high:
    movw r30,r24
    mov r18,r20
    andi r18,7
    std Z+1,r18
    clr r24
    ret
.section .text.spy_sweep_target,"ax",@progbits
/* Z=context; target r19:r18. Inputs r20/r22 retained. */
.Lsweep_target:
    ld r18,Z
    ldd r19,Z+1
    movw r26,r18
    mov r21,r22
    andi r21,7
.Lsweep_shift:
    tst r21
    breq .Lsweep_shift_done
    lsr r27
    ror r26
    dec r21
    rjmp .Lsweep_shift
.Lsweep_shift_done:
    sbrc r22,3
    rjmp .Lsweep_negative
    add r18,r26
    adc r19,r27
    ret
.Lsweep_negative:
    sub r18,r26
    sbc r19,r27
    tst r20
    breq .Lsweep_target_done
    subi r18,1
    sbci r19,0
.Lsweep_target_done:
    ret
.section .text.spy_sweep_probe,"ax",@progbits
.global spy_sweep_probe
spy_sweep_probe:
    movw r30,r24
    mov r0,r22
    call .Lsweep_target
    movw r22,r18
    ldi r25,1
    andi r19,0xf8
    breq .Lsweep_probe_period
    clr r25
.Lsweep_probe_period:
    clr r24
    ldd r19,Z+1
    tst r19
    brne .Lsweep_probe_target
    ld r18,Z
    cpi r18,8
    brlo .Lsweep_muted
.Lsweep_probe_target:
    sbrc r0,3
    ret
    tst r25
    brne .Lsweep_probe_done
.Lsweep_muted:
    ldi r24,1
.Lsweep_probe_done:
    ret
.section .text.spy_sweep_tick,"ax",@progbits
.global spy_sweep_tick
spy_sweep_tick:
    movw r30,r24
    ldd r18,Z+SPY_SWEEP_DIVIDER
    dec r18
    std Z+SPY_SWEEP_DIVIDER,r18
    brne .Lsweep_check_reload
    mov r18,r22
    andi r18,7
    breq .Lsweep_reload_divider
    sbrs r22,7
    rjmp .Lsweep_reload_divider
    ldd r19,Z+1
    tst r19
    brne .Lsweep_apply
    ld r18,Z
    cpi r18,8
    brlo .Lsweep_reload_divider
.Lsweep_apply:
    call .Lsweep_target
    mov r21,r19
    andi r21,0xf8
    brne .Lsweep_reload_divider
    st Z,r18
    std Z+1,r19
.Lsweep_reload_divider:
    ldd r18,Z+SPY_SWEEP_PERIOD
    std Z+SPY_SWEEP_DIVIDER,r18
.Lsweep_check_reload:
    ldd r18,Z+SPY_SWEEP_RELOAD
    tst r18
    breq .Lsweep_tick_done
    ldd r18,Z+SPY_SWEEP_PERIOD
    std Z+SPY_SWEEP_DIVIDER,r18
    std Z+SPY_SWEEP_RELOAD,r1
.Lsweep_tick_done:
    clr r24
    ret
