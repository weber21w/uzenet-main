#include "joust_asm_offsets.h"
#if JOUST_NATIVE_VIDEO
/* Service the original voice lifetimes for both native profiles. The
 * playback backend reads these cursors when audio is enabled; the legacy
 * TIA writes have no consumer or mapped registers in native Mode 13. */
.section .text.JoustServiceSFXVoice,"ax",@progbits
.global JoustServiceSFXVoice
.type JoustServiceSFXVoice,@function
.macro SFX_TIMER_POINTER
    ldi r30,lo8(ram+JO_SFXVoiceTimerBase)
    ldi r31,hi8(ram+JO_SFXVoiceTimerBase)
    add r30,r18
    adc r31,r1
.endm
JoustServiceSFXVoice:
    mov r18,r24
    ldi r26,lo8(ram+JO_SFXChannel0Index)
    ldi r27,hi8(ram+JO_SFXChannel0Index)
    add r26,r24
    adc r27,r1
    ld r19,X
    cpi r19,255
    breq .Lsfx_done
    sbrs r19,7
    rjmp .Lsfx_existing
    andi r19,127
    cpi r19,19
    brsh .Lsfx_invalid
    st X,r19
    SFX_TIMER_POINTER
    ldi r20,1
    st Z,r20
    adiw r30,JO_SFXPitchCursorBase-JO_SFXVoiceTimerBase
    ser r20
    st Z,r20
    sbiw r30,JO_SFXPitchCursorBase-JO_SFXVoiceTimerBase
    rjmp .Lsfx_tick
.Lsfx_existing:
    cpi r19,19
    brlo .Lsfx_valid
    clr r19
.Lsfx_valid:
    SFX_TIMER_POINTER
.Lsfx_tick:
    ld r20,Z
    dec r20
    st Z,r20
    brne .Lsfx_done
    movw r22,r30
    ldi r30,lo8(SFXSampleDurationLUT)
    ldi r31,hi8(SFXSampleDurationLUT)
    add r30,r19
    adc r31,r1
    lpm r20,Z
    movw r30,r22
    st Z,r20
    adiw r30,JO_SFXPitchCursorBase-JO_SFXVoiceTimerBase
    ld r20,Z
    inc r20
    movw r22,r30
    ldi r30,lo8(SFXStepCountLUT)
    ldi r31,hi8(SFXStepCountLUT)
    add r30,r19
    adc r31,r1
    lpm r21,Z
    cp r20,r21
    brsh .Lsfx_expired
    movw r30,r22
    st Z,r20
.Lsfx_done:
    ret
.Lsfx_invalid:
    ser r19
    st X,r19
    ret
.Lsfx_expired:
    ser r19
    st X,r19
#if !JOUST_PACKED_BIRD_FLAGS
    ldi r30,lo8(ram+JO_AUDV0)
    ldi r31,hi8(ram+JO_AUDV0)
    add r30,r18
    adc r31,r1
    st Z,r1
#endif
    ret
.size JoustServiceSFXVoice,.-JoustServiceSFXVoice

/* Input image first, voices 1 then 0, fire debounce, then timer carry.
 * This is the foreground 30/60-Hz service, not a hardware interrupt ISR. */
.section .text.NmiProcessNormalGame,"ax",@progbits
.global NmiProcessNormalGame
.type NmiProcessNormalGame,@function
.macro NMI_FIRE raw,last,current
    lds r24,ram+\raw
    andi r24,128
    lds r18,ram+\last
    sts ram+\last,r24
    tst r24
    breq .Lfire_update\@
    cp r24,r18
    brne .Lfire_done\@
.Lfire_update\@:
    sts ram+\current,r24
.Lfire_done\@:
.endm
NmiProcessNormalGame:
    lds r24,joust_native_input
    sts ram+JO_SWCHA,r24
    lds r24,joust_native_input+3
    sts ram+JO_SWCHB,r24
    lds r24,joust_native_input+1
    andi r24,128
    sts ram+JO_INPT4,r24
    lds r24,joust_native_input+2
    andi r24,128
    sts ram+JO_INPT5,r24
    lds r24,ram+JO_DemoMode
    tst r24
    brne .Lnmi_fire
    ldi r24,1
    call JoustServiceSFXVoice
    clr r24
    call JoustServiceSFXVoice
.Lnmi_fire:
    NMI_FIRE JO_INPT4,JO_P0LastFire,JO_P0CurrentFire
    NMI_FIRE JO_INPT5,JO_P1LastFire,JO_P1CurrentFire
    lds r24,ram+JO_TimerLo
    inc r24
    lds r25,ram+JO_TimerHi
    brne .Lnmi_timer
    inc r25
.Lnmi_timer:
    sts ram+JO_TimerHi,r25
    sts ram+JO_TimerLo,r24
    ret
.size NmiProcessNormalGame,.-NmiProcessNormalGame
#endif
