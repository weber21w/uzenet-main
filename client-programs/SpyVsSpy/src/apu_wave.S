/* Source-clocked native 2A03 timer/sequencer operations.
 * Matches the pinned Mesen timer/channel operations archived under
 * data/reference-apu{,-control,-wave}/. No SPI, PWM, sync or flash writes.
 * The caller splits advances at control/register changes; these operations
 * return endpoint state/DAC, not a filtered audio buffer or transition log.
 *
 * pulse/triangle/noise: r25:r24=channel context, r23:r22=elapsed CPU clocks,
 * r20=effective volume (pulse/noise 0..15) or triangle advancement gate,
 * r18=pulse duty 0..3 or noise mode (0=tap1, nonzero=tap6).
 * pulse_refresh: same controls, no elapsed-time input; updates DAC only.
 * Return DAC r24, r25=0. Preserve r2-r17/Y; r1 must remain zero.
 * reset: r25:r24=entire 25-byte aggregate, return r24=0.
 * timer: r19:r18=elapsed, r21:r20=reload, r23:r22=remaining;
 * return r25:r24=expiry count and r23:r22=new remaining.
 * All entries preserve r2-r17/Y, clobber call-used registers and flags.
 */
#include "source_abi.h"
#include "apu_wave.h"
.section .text.spy_wave_timer,"ax",@progbits
.global spy_wave_timer
spy_wave_timer:
    cp r22,r18
    cpc r23,r19
    brlo .Lwave_expired
    sub r22,r18
    sbc r23,r19
    clr r24
    clr r25
    ret
.Lwave_expired:
    sub r18,r22
    sbc r19,r23
    subi r18,1
    sbci r19,0
    subi r20,255
    sbci r21,255
    /* Reload $FFFF has a 65536-clock interval, beyond any remaining delta. */
    brne .Lwave_nonzero
    rjmp .Lwave_one
.Lwave_nonzero:
    cp r18,r20
    cpc r19,r21
    brsh .Lwave_multiple
    rjmp .Lwave_one
.Lwave_multiple:
    /* Two expiries are common at scanline-sized sample intervals. Avoid
     * division entirely when one extra subtraction resolves the interval. */
    sub r18,r20
    sbc r19,r21
    ldi r24,2
    clr r25
    cp r18,r20
    cpc r19,r21
    brlo .Lwave_remainder
    /* Power-of-two periods include all fast NTSC noise rates. The remaining
     * quotient is a shift and the remaining timer is (~dividend)&(period-1).
     * Two expiries have already been accounted for above. */
    movw r22,r20
    subi r22,1
    sbci r23,0
    movw r24,r22
    and r24,r20
    and r25,r21
    or r24,r25
    brne .Lwave_small_start
    movw r24,r18
    com r18
    com r19
    and r22,r18
    and r23,r19
.Lwave_shift:
    cpi r20,1
    cpc r21,r1
    breq .Lwave_shift_done
    lsr r21
    ror r20
    lsr r25
    ror r24
    rjmp .Lwave_shift
.Lwave_shift_done:
    adiw r24,2
    ret
.Lwave_small_start:
    ldi r24,2
    clr r25
.Lwave_small:
    sub r18,r20
    sbc r19,r21
    adiw r24,1
    cp r18,r20
    cpc r19,r21
    brlo .Lwave_remainder
    cpi r24,9
    brne .Lwave_small
    /* Restoring unsigned division; quotient replaces the dividend. */
    mov r27,r24
    clr r22
    clr r23
    ldi r26,16
.Lwave_divide:
    lsl r18
    rol r19
    rol r22
    rol r23
    cp r22,r20
    cpc r23,r21
    brlo .Lwave_divide_next
    sub r22,r20
    sbc r23,r21
    ori r18,1
.Lwave_divide_next:
    dec r26
    brne .Lwave_divide
    movw r24,r18
    add r24,r27
    adc r25,r1
    movw r18,r20
    subi r18,1
    sbci r19,0
    sub r18,r22
    sbc r19,r23
    movw r22,r18
    ret
.Lwave_one:
    ldi r24,1
    clr r25
.Lwave_remainder:
    movw r22,r20
    subi r22,1
    sbci r23,0
    sub r22,r18
    sbc r23,r19
    ret

/* Shared time input and updated timer store; Y addresses channel context. */
.macro WAVE_ADVANCE
    movw r28,r14
    movw r18,r22
    ldd r20,Y+SPY_WAVE_PERIOD
    ldd r21,Y+SPY_WAVE_PERIOD+1
    ld r22,Y
    ldd r23,Y+1
    call spy_wave_timer
    st Y,r22
    std Y+1,r23
.endm
SPUBLIC spy_wave_pulse,.Lwave_pulse
SPUBLIC spy_wave_pulse_refresh,.Lwave_pulse_refresh
SPUBLIC spy_wave_triangle,.Lwave_triangle
SPUBLIC spy_wave_noise,.Lwave_noise
.section .text.spy_wave_channels,"ax",@progbits
.Lwave_pulse:
    mov r12,r18
    mov r13,r20
    WAVE_ADVANCE
    mov r18,r24
    or r18,r25
    breq .Lwave_tonal_return
    ldd r18,Y+SPY_WAVE_PHASE
    sub r18,r24
    andi r18,7
    std Y+SPY_WAVE_PHASE,r18
    rjmp .Lwave_pulse_level
.Lwave_pulse_refresh:
    movw r28,r14
    mov r12,r18
    mov r13,r20
.Lwave_pulse_level:
    mov r18,r12
    lsl r18
    lsl r18
    lsl r18
    ldd r19,Y+SPY_WAVE_PHASE
    add r18,r19
    ldi r30,lo8(.Lwave_duties)
    ldi r31,hi8(.Lwave_duties)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    tst r18
    brne .Lwave_pulse_audible
    clr r13
.Lwave_pulse_audible:
    std Y+SPY_WAVE_DAC,r13
.Lwave_tonal_return:
    ldd r24,Y+SPY_WAVE_DAC
    clr r25
    ret
.Lwave_triangle:
    mov r12,r20
    WAVE_ADVANCE
    tst r12
    breq .Lwave_tonal_return
    mov r18,r24
    or r18,r25
    breq .Lwave_tonal_return
    ldd r18,Y+SPY_WAVE_PHASE
    add r18,r24
    andi r18,31
    std Y+SPY_WAVE_PHASE,r18
    sbrc r18,4
    rjmp .Lwave_triangle_up
    ldi r19,15
    sub r19,r18
    rjmp .Lwave_triangle_level
.Lwave_triangle_up:
    mov r19,r18
    subi r19,16
.Lwave_triangle_level:
    std Y+SPY_WAVE_DAC,r19
    rjmp .Lwave_tonal_return
.Lwave_noise:
    mov r12,r18
    mov r13,r20
    WAVE_ADVANCE
    mov r18,r24
    or r18,r25
    breq .Lwave_noise_return
    ldd r18,Y+SPY_WAVE_NOISE_LFSR
    ldd r19,Y+SPY_WAVE_NOISE_LFSR+1
.Lwave_noise_eight:
    cpi r24,8
    cpc r25,r1
    brlo .Lwave_noise_tail
    /* Eight exact shifts at once. Feedback for shift j still depends only
     * on original bits j and j+tap for j=0..7 and either tap 1 or tap 6.
     * new=(old>>8)|(((old^(old>>tap))&255)<<7). */
    mov r20,r18
    tst r12
    brne .Lwave_noise_eight_short
    lsr r20
    bst r19,0
    bld r20,7
    rjmp .Lwave_noise_eight_feedback
.Lwave_noise_eight_short:
    swap r20
    lsr r20
    lsr r20
    andi r20,3
    mov r21,r19
    lsl r21
    lsl r21
    or r20,r21
.Lwave_noise_eight_feedback:
    eor r20,r18
    mov r18,r19
    bst r20,0
    bld r18,7
    lsr r20
    mov r19,r20
    subi r24,8
    sbci r25,0
    rjmp .Lwave_noise_eight
.Lwave_noise_tail:
    tst r24
    breq .Lwave_noise_store
.Lwave_noise_bit:
    mov r20,r18
    tst r12
    breq .Lwave_noise_bit_long
    swap r20
    lsr r20
    lsr r20
    rjmp .Lwave_noise_bit_feedback
.Lwave_noise_bit_long:
    lsr r20
.Lwave_noise_bit_feedback:
    eor r20,r18
    bst r20,0
    lsr r19
    ror r18
    bld r19,6
    dec r24
    brne .Lwave_noise_bit
.Lwave_noise_store:
    std Y+SPY_WAVE_NOISE_LFSR,r18
    std Y+SPY_WAVE_NOISE_LFSR+1,r19
    clr r24
    sbrs r18,0
    mov r24,r13
    std Y+SPY_WAVE_NOISE_DAC,r24
.Lwave_noise_return:
    ldd r24,Y+SPY_WAVE_NOISE_DAC
    clr r25
    ret
.Lwave_duties:
    .byte 0,0,0,0,0,0,0,1
    .byte 0,0,0,0,0,0,1,1
    .byte 0,0,0,0,1,1,1,1
    .byte 1,1,1,1,1,1,0,0
.section .text.spy_wave_reset,"ax",@progbits
.global spy_wave_reset
spy_wave_reset:
    movw r26,r24
    ldi r24,SPY_WAVE_BYTES
.Lwave_reset_clear:
    st X+,r1
    dec r24
    brne .Lwave_reset_clear
    sbiw r26,SPY_WAVE_BYTES-SPY_WAVE_NOISE-SPY_WAVE_PERIOD
    ldi r24,3
    st X,r24
    adiw r26,SPY_WAVE_NOISE_LFSR-SPY_WAVE_PERIOD
    ldi r24,1
    st X,r24
    clr r24
    ret
