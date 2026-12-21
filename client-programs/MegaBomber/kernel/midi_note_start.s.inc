/* TriggerNote(channel=r24, patch=r22, note=r20, volume=r18).
 * Leaf implementation: only call-clobbered registers; no pushes or nested
 * calls beneath the music ISR and the interrupted foreground bot planner.
 * The compact ABI is asserted by midi_note_start.h in the C engine.
 */
.section .text.MidiTriggerNote,"ax",@progbits
.global TriggerNote
.type TriggerNote,@function
TriggerNote:
    cpi r24,4
    brne .Lnote_track
    sts music5_patch,r22
    sts music5_note,r20
    sts music5_volume,r18
.Lnote_track:
    ldi r19,16
    mul r24,r19
    ldi r26,lo8(tracks)
    ldi r27,hi8(tracks)
    add r26,r0
    adc r27,r1
    clr r1
    movw r30,r26
    ldd r19,Z+8
    tst r19
    breq .Lnote_allowed
    ld r19,Z
    tst r19
    breq .Lnote_allowed
    ret
.Lnote_allowed:
    tst r18
    brne .Lnote_nonzero
    std Z+5,r1
    ret
.Lnote_nonzero:
    cpi r24,3
    brne .Lnote_tone
    mov r22,r20
    ldi r19,1
    sts mixer+19,r19
    sts mixer+20,r19
    sts mixer+21,r19
    rjmp .Lnote_stream
.Lnote_tone:
    ldi r19,4
    mul r22,r19
    lds r30,patchPointers
    lds r31,patchPointers+1
    add r30,r0
    adc r31,r1
    clr r1
    adiw r30,3
    lpm r19,Z
    ldi r21,hi8(waves)
    add r19,r21
    ldi r21,6
    mul r24,r21
    ldi r30,lo8(mixer)
    ldi r31,hi8(mixer)
    add r30,r0
    adc r31,r1
    clr r1
    std Z+5,r19
    movw r24,r30
    ldi r30,lo8(steptable)
    ldi r31,hi8(steptable)
    mov r19,r20
    lsl r19
    add r30,r19
    adc r31,r1
    lpm r19,Z+
    lpm r21,Z
    movw r30,r24
    std Z+1,r19
    std Z+2,r21
.Lnote_stream:
    ldi r19,4
    mul r22,r19
    lds r30,patchPointers
    lds r31,patchPointers+1
    add r30,r0
    adc r31,r1
    clr r1
    adiw r30,1
    lpm r24,Z+
    lpm r25,Z
    movw r30,r26
    mov r19,r24
    or r19,r25
    breq .Lnote_store_stream
    movw r30,r24
    lpm r19,Z+
    movw r24,r30
    movw r30,r26
    std Z+11,r19
.Lnote_store_stream:
    std Z+14,r24
    std Z+15,r25
    std Z+9,r22
    st Z,r1
    cpi r26,lo8(tracks)
    ldi r19,hi8(tracks)
    cpc r27,r19
    brne .Lnote_envelope
    sts midi_slide_delta,r1
    sts midi_slide_delta+1,r1
.Lnote_envelope:
    std Z+12,r1
    std Z+7,r1
    ldi r19,255
    std Z+6,r19
    std Z+5,r18
    std Z+13,r1
    ldi r19,1
    std Z+8,r19
    std Z+3,r1
    std Z+1,r20
    ret
.size TriggerNote,.-TriggerNote
.section .text
