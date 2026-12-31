/* Match the source instrument tuning on title/menu voices.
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
    ldi r18,6
    mul r22,r18
    ldi r30,lo8(mixer+1)
    ldi r31,hi8(mixer+1)
    add r30,r0
    adc r31,r1
    clr r1
    st Z,r24
    std Z+1,r25
    rjmp .Lmenu_next
.size MidiMenuToneTick,.-MidiMenuToneTick

.section .text
