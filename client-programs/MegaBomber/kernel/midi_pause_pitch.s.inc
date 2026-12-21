#include "midi_pause_pitch.h"
/* Use spare immutable-prefix space. The track base is supplied by C because
 * each arena owns its overlay SRAM; mixer alone has a fixed resident address.
 */
#ifdef MB_RESIDENT_MIDI
.section .mbresident.midi,"ax",@progbits
#else
.section .progmem.midi_pause_pitch,"ax",@progbits
#endif
.global MidiPauseTick
.type MidiPauseTick,@function
MidiPauseTick:
    movw r26,r24
    ldi r23,0
    rjmp .Lpause_track
.Lpause_next:
    adiw r26,MB_BELL_TRACK_SIZE
    inc r23
    cpi r23,5
    brlo .Lpause_track
    ret
.Lpause_track:
    cpi r23,3
    breq .Lpause_next
    movw r30,r26
    ld r18,Z
    tst r18
    breq .Lpause_music
    ldd r18,Z+MB_PAUSE_FX
    rjmp .Lpause_select
.Lpause_music:
    ldd r18,Z+MB_BELL_PROGRAM
.Lpause_select:
    cpi r18,16
    breq .Lpause_lower
    cpi r18,39
    brne .Lpause_next
    ldi r20,lo8(MidiPauseUpper)
    ldi r21,hi8(MidiPauseUpper)
    rjmp .Lpause_active
.Lpause_lower:
    ldi r20,lo8(MidiPauseLower)
    ldi r21,hi8(MidiPauseLower)
.Lpause_active:
    ldd r18,Z+MB_BELL_PLAYING
    tst r18
    breq .Lpause_next
    ldd r18,Z+MB_BELL_NOTE_VOL
    tst r18
    breq .Lpause_next
    ldd r22,Z+MB_BELL_AGE
    cpi r22,255
    breq .Lpause_next
    movw r30,r20
.Lpause_find:
    lpm r18,Z+
    lpm r24,Z+
    lpm r25,Z+
    cp r22,r18
    brsh .Lpause_find
    ldi r18,6
    mul r23,r18
    ldi r30,lo8(mixer+1)
    ldi r31,hi8(mixer+1)
    add r30,r0
    adc r31,r1
    clr r1
    st Z,r24
    std Z+1,r25
    /* Advance the same nine missing phase steps as the approved audition. */
    ldi r18,9
    mul r24,r18
    movw r20,r0
    mul r25,r18
    add r21,r0
    clr r1
    ldd r18,Z+2
    ldd r19,Z+3
    add r20,r18
    adc r21,r19
    std Z+2,r20
    std Z+3,r21
    rjmp .Lpause_next
.size MidiPauseTick,.-MidiPauseTick
#include "../data/music/pause_pitch_steps.inc"
.balign 2
.section .text
