#include "joust_asm_offsets.h"

/* Prefer an empty channel 1, then an empty channel 0. If both are busy,
 * replace the first in that order whose priority permits interruption. */
.macro LOAD_GROUP dst,index
    ldi r30,lo8(SFXInterruptGroups)
    ldi r31,hi8(SFXInterruptGroups)
    add r30,\index
    adc r31,r1
    lpm \dst,Z
.endm

.macro LOAD_CURRENT_GROUP reg
    andi \reg,127
    cpi \reg,JO_SFX_COUNT
    brlo .Lgroup_valid\@
    clr \reg
.Lgroup_valid\@:
    LOAD_GROUP \reg,\reg
.endm

.section .text.ScheduleSFX,"ax",@progbits
.global ScheduleSFX
.type ScheduleSFX,@function
ScheduleSFX:
    mov r22,r24
    cpi r24,JO_SFX_PterryArrival
    brne .Lstore_request
    /* Arrival borrows the charging voice's lifetime and priority. */
    ldi r24,JO_SFX_PterryCharging
    ldi r22,19
.Lstore_request:
    sts ram+JO_Temp6ASFXIndex,r24
    lds r18,ram+JO_GameActiveFlag
    lds r19,ram+JO_DemoMode
    or r18,r19
    brne .Lschedule_done
    cpi r24,JO_SFX_COUNT
    brsh .Lschedule_done

    lds r19,ram+JO_SFXChannel1Index
    cpi r19,JO_SFX_ChannelAvailable
    breq .Lschedule_1
    lds r18,ram+JO_SFXChannel0Index
    cpi r18,JO_SFX_ChannelAvailable
    breq .Lschedule_0
    LOAD_GROUP r20,r24
    LOAD_CURRENT_GROUP r19
    cp r20,r19
    brsh .Lschedule_1
    LOAD_CURRENT_GROUP r18
    cp r20,r18
    brlo .Lschedule_done
.Lschedule_0:
    ori r24,128
    sts ram+JO_SFXChannel0Index,r24
    clr r24
#if JOUST_SAMPLE_AUDIO
    jmp JoustAudio_Play
#else
    ret
#endif
.Lschedule_1:
    ori r24,128
    sts ram+JO_SFXChannel1Index,r24
    ldi r24,1
#if JOUST_SAMPLE_AUDIO
    jmp JoustAudio_Play
#endif
.Lschedule_done:
    ret
.size ScheduleSFX,.-ScheduleSFX

.section .text.SilenceSFXIfPlaying,"ax",@progbits
.global SilenceSFXIfPlaying
.type SilenceSFXIfPlaying,@function
SilenceSFXIfPlaying:
    lds r18,ram+JO_SFXChannel0Index
    cpi r18,JO_SFX_ChannelAvailable
    breq .Lsilence_1
    andi r18,127
    cp r18,r24
    brne .Lsilence_1
#if JOUST_SAMPLE_AUDIO
    push r24
    mov r18,r24
    clr r24
    rcall .Lstop_or_end_skid
#endif
    ldi r18,JO_SFX_ChannelAvailable
    sts ram+JO_SFXChannel0Index,r18
#if JOUST_SAMPLE_AUDIO
    pop r24
#endif
.Lsilence_1:
    lds r18,ram+JO_SFXChannel1Index
    cpi r18,JO_SFX_ChannelAvailable
    breq .Lsilence_done
    andi r18,127
    cp r18,r24
    brne .Lsilence_done
#if JOUST_SAMPLE_AUDIO
    mov r18,r24
    ldi r24,1
    rcall .Lstop_or_end_skid
#endif
    ldi r18,JO_SFX_ChannelAvailable
    sts ram+JO_SFXChannel1Index,r18
.Lsilence_done:
    ret
#if JOUST_SAMPLE_AUDIO
.Lstop_or_end_skid:
    cpi r18,JO_SFX_Skid
    breq .Lend_skid
    jmp JoustAudio_Stop
.Lend_skid:
    jmp JoustAudio_EndSkid
#endif
.size SilenceSFXIfPlaying,.-SilenceSFXIfPlaying

.section .text.MuteAudio,"ax",@progbits
.global MuteAudio
.type MuteAudio,@function
MuteAudio:
#if JOUST_SAMPLE_AUDIO
    clr r24
    call JoustAudio_Stop
    ldi r24,1
    call JoustAudio_Stop
#endif
    ldi r18,JO_SFX_ChannelAvailable
    sts ram+JO_SFXChannel0Index,r18
    sts ram+JO_SFXChannel1Index,r18
    sts ram+JO_SFXVoiceTimerBase,r1
    sts ram+JO_SFXVoiceTimerBase+1,r1
    sts ram+JO_SFXPitchCursorBase,r1
    sts ram+JO_SFXPitchCursorBase+1,r1
    ret
.size MuteAudio,.-MuteAudio
