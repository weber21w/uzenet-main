#include "midi_bell_pitch.h"
/* Keep the curve dispatcher in otherwise unused pre-wave alignment padding.
 * Only channel 1 programs 57..60 participate. The existing patch age indexes
 * each field's Q0.8 step ratio; aliases share the accepted envelope and wave.
 */
.section .progmem.midi_bell_pitch,"ax",@progbits
.global MidiBellTick
.type MidiBellTick,@function
MidiBellTick:
    ldi r30,lo8(tracks+MB_BELL_TRACK_SIZE)
    ldi r31,hi8(tracks+MB_BELL_TRACK_SIZE)
    ldd r24,Z+MB_BELL_PROGRAM
    subi r24,57
    cpi r24,4
    brsh .Lbell_done
    ld r18,Z
    tst r18
    brne .Lbell_done
    ldd r18,Z+MB_BELL_PLAYING
    tst r18
    breq .Lbell_done
    ldd r18,Z+MB_BELL_NOTE_VOL
    tst r18
    breq .Lbell_done
    ldd r23,Z+MB_BELL_AGE
    mov r26,r24
    lds r24,mixer+7
    lds r25,mixer+8
    /* Nine Hsync slots have no DAC update during blanking. Advance just this
     * voice through that gap, including its held tail, to avoid split pitch.
     */
    ldi r18,9
    mul r24,r18
    movw r20,r0
    mul r25,r18
    add r21,r0
    clr r1
    lds r18,mixer+9
    lds r19,mixer+10
    add r20,r18
    adc r21,r19
    sts mixer+9,r20
    sts mixer+10,r21
    lsl r26
    ldi r30,lo8(MidiBellModes)
    ldi r31,hi8(MidiBellModes)
    add r30,r26
    adc r31,r1
    lpm r18,Z+
    cp r23,r18
    brsh .Lbell_done
    lpm r26,Z
    ldi r30,lo8(MidiBellRatios)
    ldi r31,hi8(MidiBellRatios)
    add r30,r26
    adc r31,r1
    add r30,r23
    adc r31,r1
    lpm r22,Z
    jmp MidiBellApplyRatio
.Lbell_done:
    ret
.size MidiBellTick,.-MidiBellTick
#include "../data/music/bell_pitch_curves.inc"
.balign 2
/* The multiply tail fits after the aligned wave bank. The jump is absolute:
 * the shared bank puts it beyond a relative branch's reach.
 */
.section .text.MidiBellApplyRatio,"ax",@progbits
.type MidiBellApplyRatio,@function
MidiBellApplyRatio:
    mul r24,r22
    mov r18,r1
    mul r25,r22
    add r0,r18
    clr r18
    adc r1,r18
    sts mixer+7,r0
    sts mixer+8,r1
    clr r1
    ret
.size MidiBellApplyRatio,.-MidiBellApplyRatio
.section .text
