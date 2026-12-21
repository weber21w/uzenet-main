/* Smooth title/menu oscillator phase and match the source instrument tuning.
 * C selects the menu stream. Both arguments are pointers, so this code and
 * all its tables remain independent of each arena's SRAM/flash placement.
 */
#ifdef MB_RESIDENT_MIDI
.section .mbresident.midi,"ax",@progbits
#else
.section .progmem.midi_menu_tuning,"ax",@progbits
#endif
.global MidiMenuTuning
.type MidiMenuTuning,@function
MidiMenuTuning:
#include "../data/music/menu_title_tuning.inc"
.size MidiMenuTuning,.-MidiMenuTuning
#ifdef MB_RESIDENT_MIDI
.global patch61
patch61:
#include "../data/music/menu_melody_patch.inc"
#endif
.section .progmem.midi_menu_tone,"ax",@progbits
.global MidiMenuToneTick
.type MidiMenuToneTick,@function
/* base=r24:r25; step table=r22:r23. */
MidiMenuToneTick:
    movw r26,r24
    movw r20,r22
    ldi r22,0
    rjmp .Lmenu_track
.Lmenu_next:
    adiw r26,16
    inc r22
    cpi r22,5
    brlo .Lmenu_track
    ret
.Lmenu_track:
    cpi r22,3
    breq .Lmenu_next
    movw r30,r26
    ld r18,Z
    tst r18
    brne .Lmenu_next
    ldd r18,Z+8
    tst r18
    breq .Lmenu_next
    ldd r18,Z+5
    tst r18
    breq .Lmenu_next
    ldd r18,Z+9
    rcall MidiMenuTuning
    ldd r18,Z+1
    cpi r18,127
    brsh .Lmenu_next
    lsl r18
    movw r30,r20
    add r30,r18
    adc r31,r1
    lpm r24,Z+
    lpm r25,Z
    /* Instrument-specific Q0.8 scale, selected without changing note age. */
    mov r18,r23
    mul r24,r18
    mov r19,r1
    mul r25,r18
    add r0,r19
    clr r19
    adc r1,r19
    movw r24,r0
    clr r1
#ifdef MB_RESIDENT_MIDI
    movw r30,r26
    ldd r23,Z+9
#endif
    ldi r18,6
    mul r22,r18
    ldi r30,lo8(mixer+1)
    ldi r31,hi8(mixer+1)
    add r30,r0
    adc r31,r1
    clr r1
    st Z,r24
    std Z+1,r25
#ifdef MB_RESIDENT_MIDI
    call MidiMenuPhaseStep
#else
    movw r18,r24
    lsl r24
    rol r25
    lsl r24
    rol r25
    lsl r24
    rol r25
    add r24,r18
    adc r25,r19
    ldd r18,Z+2
    ldd r19,Z+3
    add r24,r18
    adc r25,r19
    std Z+2,r24
    std Z+3,r25
#endif
    rjmp .Lmenu_next
.size MidiMenuToneTick,.-MidiMenuToneTick

#ifdef MB_RESIDENT_MIDI
/* Z points to mixer.step; r24:r25 is its calibrated step, r23 its program.
 * Preserve X, r20:r21 and r22 for the caller. No pushes or persistent state.
 * Other tones retain the original nine-sample phase correction. For the
 * menu bass (28) and rapid sine melody (55), distribute 9*S over 253 samples:
 * 9*S = 253*q+r, so active step S+q and phase increment r still total 262*S.
 * Steps >=7168 retain the original path, so 9*S and its byte quotient fit.
 * Since 256*h+l = 253*h+(3*h+l), only three subtracts can succeed.
 */
.section .text.MidiMenuPhaseStep,"ax",@progbits
.global MidiMenuPhaseStep
.type MidiMenuPhaseStep,@function
MidiMenuPhaseStep:
    movw r18,r24
    lsl r24
    rol r25
    lsl r24
    rol r25
    lsl r24
    rol r25
    add r24,r18
    adc r25,r19
    cpi r23,28
    breq .Lphase_distribute
    cpi r23,55
    brne .Lphase_add
.Lphase_distribute:
    cpi r19,28
    brsh .Lphase_add
    mov r23,r25
    mov r0,r25
    clr r25
    add r24,r0
    adc r25,r1
    add r24,r0
    adc r25,r1
    add r24,r0
    adc r25,r1
.Lphase_divide:
    subi r24,253
    sbci r25,0
    brcs .Lphase_remainder
    inc r23
    rjmp .Lphase_divide
.Lphase_remainder:
    subi r24,lo8(-253)
    sbci r25,hi8(-253)
    add r18,r23
    adc r19,r1
    st Z,r18
    std Z+1,r19
.Lphase_add:
    ldd r18,Z+2
    ldd r19,Z+3
    add r24,r18
    adc r25,r19
    std Z+2,r24
    std Z+3,r25
    ret
.size MidiMenuPhaseStep,.-MidiMenuPhaseStep
#endif
.section .text
