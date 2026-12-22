/* Foreground audio runtime. ISR owns phase/predictor while playing samples.
 * Publish descriptor mode (sample) or amplitude (synth) only after its inputs.
 * Voice layout: position[3], left[2], mode, predictor, accumulator. */
#include "joust_asm_offsets.h"
#include "joust_audio_runtime_config.h"
.section .text.JoustAudio_Play,"ax",@progbits
.global JoustAudio_Play
.type JoustAudio_Play,@function
JoustAudio_Play:
    cpi r24,2
    brsh .Lap_ret
    cpi r22,21
    brsh .Lap_ret
    lds r18,joust_audio_enabled
    tst r18
    breq .Lap_ret
    mov r19,r24
    lsl r19
    lsl r19
    lsl r19
    ldi r30,lo8(joust_audio_voices)
    ldi r31,hi8(joust_audio_voices)
    add r30,r19
    adc r31,r1
    cpi r18,2
    brne .Lap_sample
    ldi r18,255
    std Z+3,r18
    ret
.Lap_sample:
    movw r26,r30
    ldi r30,lo8(JoustAudioSoundMap)
    ldi r31,hi8(JoustAudioSoundMap)
    add r30,r22
    adc r31,r1
    lpm r18,Z
    ldi r30,lo8(joust_audio_pending)
    ldi r31,hi8(joust_audio_pending)
    add r30,r24
    adc r31,r1
    st Z,r18
    adiw r26,5
    ldi r18,4
    st X,r18
.Lap_ret:
    ret
.size JoustAudio_Play,.-JoustAudio_Play

.section .text.JoustAudio_Stop,"ax",@progbits
.global JoustAudio_Stop
.type JoustAudio_Stop,@function
JoustAudio_Stop:
    cpi r24,2
    brsh .Las_ret
    mov r19,r24
    lsl r19
    lsl r19
    lsl r19
    ldi r30,lo8(joust_audio_voices)
    ldi r31,hi8(joust_audio_voices)
    add r30,r19
    adc r31,r1
    ldi r19,255
    lds r18,joust_audio_enabled
    cpi r18,2
    brne .Las_sample
    std Z+6,r1
    std Z+3,r19
    ret
.Las_sample:
    ldi r18,4
    /* Preserve the original pending-before-mode publication order. */
    movw r26,r30
    ldi r30,lo8(joust_audio_pending)
    ldi r31,hi8(joust_audio_pending)
    add r30,r24
    adc r31,r1
    st Z,r19
    adiw r26,5
    st X,r18
.Las_ret:
    ret
.size JoustAudio_Stop,.-JoustAudio_Stop

.section .text.JoustAudio_EndSkid,"ax",@progbits
.global JoustAudio_EndSkid
.type JoustAudio_EndSkid,@function
JoustAudio_EndSkid:
#if JOUST_AUDIO_STATE_VARIANTS
    ldi r22,20
    jmp JoustAudio_Play
#else
    jmp JoustAudio_Stop
#endif
.size JoustAudio_EndSkid,.-JoustAudio_EndSkid

.section .text.JoustAudio_Service,"ax",@progbits
.global JoustAudio_Service
.type JoustAudio_Service,@function
JoustAudio_Service:
    lds r24,joust_audio_enabled
    cpi r24,2
    breq .Lservice_begin
    cpi r24,1
    breq .Lservice_begin
    ret
.Lservice_begin:
    push r28
    push r29
    ldi r28,lo8(joust_audio_voices)
    ldi r29,hi8(joust_audio_voices)
    ldi r18,0
    cpi r24,2
    breq .Lsynth_loop
.Lsample_loop:
    ldd r19,Y+5
    tst r19
    brne .Lsample_next
    ldi r30,lo8(joust_audio_pending)
    ldi r31,hi8(joust_audio_pending)
    add r30,r18
    adc r31,r1
    ld r19,Z
    cpi r19,19
    brsh .Lsample_next
    ldi r20,5
    mul r19,r20
    movw r30,r0
    clr r1
    subi r30,lo8(-(JoustAudioClips))
    sbci r31,hi8(-(JoustAudioClips))
    movw r26,r28
.Lcopy_clip:
    lpm r19,Z+
    st X+,r19
    dec r20
    brne .Lcopy_clip
    ldi r30,lo8(joust_audio_pending)
    ldi r31,hi8(joust_audio_pending)
    add r30,r18
    adc r31,r1
    ldi r19,255
    st Z,r19
    ldi r19,2
    std Y+5,r19
.Lsample_next:
    adiw r28,8
    inc r18
    cpi r18,2
    brlo .Lsample_loop
    rjmp .Lservice_done
.Lsynth_loop:
    ldi r30,lo8(ram+JO_SFXChannel0Index)
    ldi r31,hi8(ram+JO_SFXChannel0Index)
    add r30,r18
    adc r31,r1
    ld r19,Z
    clr r20
    sbrc r19,7
    rjmp .Lcursor_ready
    ldi r30,lo8(ram+JO_SFXPitchCursorBase)
    ldi r31,hi8(ram+JO_SFXPitchCursorBase)
    add r30,r18
    adc r31,r1
    ld r20,Z
.Lcursor_ready:
    andi r19,127
    cpi r19,19
    brlo .Lsynth_valid
    std Y+6,r1
    ldi r19,255
    std Y+3,r19
    rjmp .Lsynth_next
.Lsynth_valid:
    ldd r21,Y+3
    cp r21,r19
    brne .Lsynth_changed
    ldd r21,Y+4
    cp r21,r20
    breq .Lsynth_next
.Lsynth_changed:
    std Y+3,r19
    std Y+4,r20
    ldi r30,lo8(JoustSynthLengths)
    ldi r31,hi8(JoustSynthLengths)
    add r30,r19
    adc r31,r1
    lpm r21,Z
    cp r20,r21
    brlo .Lsynth_recipe
    std Y+6,r1
    rjmp .Lsynth_next
.Lsynth_recipe:
    ldi r30,lo8(JoustSynthOffsets)
    ldi r31,hi8(JoustSynthOffsets)
    lsl r19
    add r30,r19
    adc r31,r1
    lpm r21,Z+
    lpm r22,Z
    ldi r30,lo8(JoustSynthRecipes)
    ldi r31,hi8(JoustSynthRecipes)
    add r30,r21
    adc r31,r22
    lsl r20
    adc r31,r1
    add r30,r20
    adc r31,r1
    lpm r21,Z+
    lpm r22,Z
    std Y+1,r21
    mov r21,r22
    rol r21
    clr r21
    rol r21
    std Y+7,r21
    andi r22,63
    std Y+6,r22
.Lsynth_next:
    adiw r28,8
    inc r18
    cpi r18,2
    brsh .Lservice_done
    rjmp .Lsynth_loop
.Lservice_done:
    pop r29
    pop r28
    ret
.size JoustAudio_Service,.-JoustAudio_Service
