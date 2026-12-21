/* SFA2 event scheduling, normal AVR ABI, fully interruptible.
 * Separate from the producer and the scanline decoder. Two saved bytes in
 * event collection, one in playback scheduling; only the voice lookup needs
 * one transient stack byte. No persistent main-loop workspace or masks.
 */
#include <avr/io.h>
#include "audio_runtime.inc"
#include "voice_event_ids.h"
.macro VAR name,n
.global \name
.type \name,@object
\name: .space \n
.size \name,\n
.endm
.section .bss.sfa_audio_events,"aw",@nobits
VAR voice_priority,2
VAR voice_ttl,2
/* This six-byte reset range excludes priority/TTL, as in the C oracle. */
VAR effect_request,2
VAR level_pending,1
VAR announcer_playing,1
VAR last_banner,1
VAR announcer_delay,1
.section .data.sfa_audio_events,"aw",@progbits
.global voice_request,announcer_queue
voice_request: .byte 255,255
announcer_queue: .byte 255,255,255,255

.macro PTR name
    ldi r30,lo8(\name)
    ldi r31,hi8(\name)
    add r30,r16
    adc r31,r1
.endm

/* Return the shared busy condition as bit 1, with no stack workspace. */
.section .text.AudioAnnouncerBusy,"ax",@progbits
.type AudioAnnouncerBusy,@function
AudioAnnouncerBusy:
    ldi r24,2
    lds r18,announcer_queue
    cpi r18,255
    brne 1f
    lds r18,spiram_adpcm_sfx_active
    tst r18
    brne 1f
    lds r18,spiram_adpcm_sfx_active+1
    tst r18
    brne 1f
    clr r24
1:  ret
.size AudioAnnouncerBusy,.-AudioAnnouncerBusy
#if SFA2_NET
.section .text.AudioNetHold,"ax",@progbits
.global AudioNetHold
.type AudioNetHold,@function
AudioNetHold:
    rcall AudioAnnouncerBusy
    lds r18,game_fight_voice
    tst r18
    breq 1f
    ori r24,1
1:  ret
.size AudioNetHold,.-AudioNetHold
#endif

.section .text.Announce,"ax",@progbits
.type Announce,@function
Announce:
    ldi r30,lo8(announcer_queue)
    ldi r31,hi8(announcer_queue)
    ldi r19,4
1:  ld r18,Z+
    cpi r18,255
    breq 2f
    dec r19
    brne 1b
    ret
2:  st -Z,r24
    ret
.size Announce,.-Announce

.section .text.AudioStop,"ax",@progbits
.global AudioStop
.type AudioStop,@function
AudioStop:
    call HapticStop
    call AudioStreamsStop
    sts game_fight_voice,r1
    ldi r30,lo8(effect_request)
    ldi r31,hi8(effect_request)
    ldi r18,6
1:  st Z+,r1
    dec r18
    brne 1b
    ldi r30,lo8(voice_request)
    ldi r31,hi8(voice_request)
    ldi r18,6
    ldi r19,255
1:  st Z+,r19
    dec r18
    brne 1b
    ret
.size AudioStop,.-AudioStop

.section .text.AudioGameEvents,"ax",@progbits
.global AudioGameEvents
.type AudioGameEvents,@function
AudioGameEvents:
    lds r24,game_gui_sound
    tst r24
    breq 1f
    clr r24
    call AudioCancel
    lds r24,game_gui_sound
    subi r24,1-ASM_MISC_GUI_MOVE
    sts audio_sfx_request,r24
    sts game_gui_sound,r1
1:  lds r24,game_pause
    tst r24
    breq 1f
    ret
1:  push r16
    push r17
    clr r17
    lds r24,game_menu
    tst r24
    brne .Lcue_ready
    ldi r17,5
    lds r24,game+5
    tst r24
    breq .Lcue_ready
    lds r24,game+15
    tst r24
    breq .Lcue_ready
    inc r17
    lds r24,game_seconds
    tst r24
    breq .Lcue_ready
    call GameRoundBanner
    mov r17,r24
.Lcue_ready:
    tst r17
    breq .Lcue_done
    lds r18,last_banner
#ifdef ASM_PRESENTATION_DIRECT_VOICES
    andi r18,127
#endif
    cp r17,r18
#ifdef ASM_PRESENTATION_DIRECT_VOICES
    breq .Lcue_hold
#else
    breq .Lcue_done
#endif
    cpi r17,4
    brsh .Lcue_late
    ldi r24,ASM_ANNOUNCER_ROUND
    rcall Announce
    mov r24,r17
    subi r24,-ASM_ANNOUNCER_ROUND
    rcall Announce
    rjmp .Lcue_done
.Lcue_late:
    mov r24,r17
    subi r24,4-ASM_ANNOUNCER_FIGHT
    rcall Announce
    cpi r17,4
    brne 1f
    ldi r24,1
    sts game_fight_voice,r24
    rjmp .Lcue_done
1:  lds r18,game+5
    /* KO/time-over drops combat requests before the announcer can stall them. */
    ldi r19,255
    sts voice_request,r19
    sts voice_request+1,r19
    sts voice_priority,r1
    sts voice_priority+1,r1
    sts voice_ttl,r1
    sts voice_ttl+1,r1
    lds r19,game+15
    cp r18,r19
    brne 1f
    ldi r24,ASM_ANNOUNCER_DRAW_GAME
    rcall Announce
1:  clr r24
    cpi r17,5
    brne 1f
    ldi r24,30
1:  sts announcer_delay,r24
.Lcue_done:
    sts last_banner,r17
.Lcue_hold:
    lds r24,game+26
    cpi r24,1
    brne .Lhold_done
#if SFA2_NET
    lds r24,game_net_hold
    tst r24
    breq 1f
    andi r24,2
    rjmp 2f
#endif
1:  rcall AudioAnnouncerBusy
2:  tst r24
    breq .Lhold_done
    ldi r24,2
    sts game+26,r24
.Lhold_done:
    lds r18,game_meter_event
    lds r19,level_pending
    or r18,r19
    sts level_pending,r18
#ifdef ASM_PRESENTATION_DIRECT_VOICES
    /* Announce the actual victory transition once. Pose-specific speech may
     * occur much later, and must not choose a different phrase by win count. */
    lds r18,game_menu
    tst r18
    brne .Lwin_announce_done
    lds r18,presentation_mode
    cpi r18,2
    brne .Lwin_announce_done
    lds r18,last_banner
    sbrc r18,7
    rjmp .Lwin_announce_done
    lds r19,presentation_mask
    andi r19,3
    breq .Lwin_announce_done
    ori r18,128
    sts last_banner,r18
    sbrc r19,0
    rjmp .Lwin_announce_you
    lds r18,game_mode
    tst r18
    brne .Lwin_announce_you
    lds r18,game+27
    cpi r18,2
    brne .Lwin_announce_you
    ldi r24,ASM_ANNOUNCER_GAME_OVER
    rcall Announce
    rjmp .Lwin_announce_done
.Lwin_announce_you:
    ldi r24,ASM_ANNOUNCER_YOU_WIN
    rcall Announce
.Lwin_announce_done:
#endif
    clr r16
.Lfighter_event:
    PTR game_sfx
    ld r17,Z
    PTR hit_spark
    sbrs r17,7
    rjmp .Lno_contact_spark
    ldi r18,13
    cpi r17,SFX_SPARK+SFX_BLOCK_LIGHT
    brlo 1f
    ori r18,16
1:  st Z,r18
    rjmp .Lcontact_spark_done
.Lno_contact_spark:
    ld r18,Z
    mov r19,r18
    andi r19,15
    breq .Lcontact_spark_done
    dec r18
    st Z,r18
.Lcontact_spark_done:
    andi r17,255-SFX_SPARK
    mov r24,r16
    mov r22,r17
    call HapticEvent
    tst r17
    breq 1f
    cpi r17,SFX_SUPER_KO+1
    brsh 1f
    call AudioPtr_effect_request
    st Z,r17
1:  PTR game_sfx
    st Z,r1
    PTR game_voice
    ld r17,Z
    ldi r18,VOICE_NONE
    st Z,r18
#ifdef ASM_PRESENTATION_DIRECT_VOICES
    cpi r17,31
    brlo .Lsemantic_voice
    cpi r17,255
    brne .Lpresentation_voice
    rjmp .Lnext_fighter_event
.Lpresentation_voice:
    call FrontendShared6
    cpi r17,31
    brne 1f
    rjmp .Lnext_fighter_event
1:  mov r24,r17
    subi r24,32
    cpi r24,ASM_AUDIO_SFX_COUNT
    brlo 1f
    rjmp .Lnext_fighter_event
1:  ldi r17,VOICE_VICTORY2
    ldi r19,1
    rjmp .Lpriority_ready
.Lsemantic_voice:
#endif
    cpi r17,VOICE_COUNT
    brlo 1f
    rjmp .Lnext_fighter_event
1:  cpi r17,VOICE_DEFEAT
    breq .Lvoice_terminal
    cpi r17,VOICE_VICTORY
    breq .Lvoice_terminal
    cpi r17,VOICE_VICTORY2
    breq .Lvoice_terminal
    lds r18,last_banner
    cpi r18,5
    brlo .Lvoice_live
    rjmp .Lnext_fighter_event
.Lvoice_terminal:
    /* A silent terminal pose still invalidates a queued attack. Otherwise
     * the announcer can hold Hadouken until after Ryu starts his victory. */
    call FrontendShared6
.Lvoice_live:
    cpi r17,VOICE_SUPER
    breq 1f
    cpi r17,VOICE_SUPER_ALT
    breq 1f
    cpi r17,VOICE_THROW
    brne 2f
1:  mov r24,r16
    call AudioCancel
2:  cpi r17,VOICE_VICTORY
    brne .Lvoice_lookup
    tst r16
    breq .Lannounce_win
    lds r24,game_mode
    tst r24
    brne .Lannounce_win
    lds r24,game+27
    cpi r24,2
    brne .Lvictory_wins
    ldi r24,ASM_ANNOUNCER_GAME_OVER
    rcall Announce
    rjmp .Lvictory_wins
.Lannounce_win:
    ldi r24,ASM_ANNOUNCER_YOU_WIN
    rcall Announce
.Lvictory_wins:
    lds r24,game+9
    tst r16
    breq 1f
    lds r24,game+19
1:  cpi r24,2
    brne .Lvoice_lookup
    ldi r17,VOICE_VICTORY2
.Lvoice_lookup:
    mov r24,r16
    call FighterIdentity
    ldi r18,VOICE_COUNT
    mul r24,r18
    movw r22,r0
    clr r1
    add r22,r17
    adc r23,r1
    clr r24
    clr r25
    subi r22,lo8(-ASM_AUDIO_VOICE_OFFSET)
    sbci r23,hi8(-ASM_AUDIO_VOICE_OFFSET)
    sbci r24,hh8(-ASM_AUDIO_VOICE_OFFSET)
    sbci r25,hhi8(-ASM_AUDIO_VOICE_OFFSET)
    /* AudioRead receives the one-byte caller frame at SP+1. Interrupt
     * entry may use lower addresses without touching this reserved byte. */
    push r1
    in r20,_SFR_IO_ADDR(SPL)
    in r21,_SFR_IO_ADDR(SPH)
    subi r20,lo8(-1)
    sbci r21,hi8(-1)
    ldi r18,1
    clr r19
    call AudioRead
    pop r24
    cpi r24,255
    breq .Lnext_fighter_event
    ldi r19,1
    cpi r17,VOICE_DEFEAT
    brne 1f
    ldi r19,3
    rjmp .Lpriority_ready
1:  cpi r17,VOICE_SUPER
    breq .Lpriority_two
    cpi r17,VOICE_SUPER_ALT
    breq .Lpriority_two
    cpi r17,VOICE_HIT1
    brlo .Lpriority_ready
    cpi r17,VOICE_HIT3+1
    brsh .Lpriority_ready
.Lpriority_two:
    ldi r19,2
.Lpriority_ready:
    call AudioPtr_voice_request
    ld r18,Z
    cpi r18,255
    breq .Laccept_voice
    call AudioPtr_voice_priority
    ld r18,Z
    cp r19,r18
    brlo .Lnext_fighter_event
.Laccept_voice:
    call AudioPtr_voice_request
    st Z,r24
    call AudioPtr_voice_priority
    st Z,r19
    ldi r19,180
    cpi r17,VOICE_VICTORY
    breq .Lttl_ready
    cpi r17,VOICE_VICTORY2
    breq .Lttl_ready
    cpi r17,VOICE_DEFEAT
    breq .Lttl_ready
    call AudioPtr_effect_request
    ld r18,Z
    tst r18
    brne .Lttl_ready
    ldi r19,8
.Lttl_ready:
    call AudioPtr_voice_ttl
    st Z,r19
.Lnext_fighter_event:
    inc r16
    cpi r16,2
    breq 1f
    rjmp .Lfighter_event
1:  sts game_meter_event,r1
    pop r17
    pop r16
    ret
.size AudioGameEvents,.-AudioGameEvents

.section .text.AudioTick,"ax",@progbits
#ifdef ASM_PRESENTATION_DIRECT_VOICES
.type VictoryAnnouncerLane,@function
VictoryAnnouncerLane:
    lds r24,game_menu
    tst r24
    brne 1f
    lds r24,presentation_mode
    cpi r24,2
    brne 1f
    lds r24,presentation_mask
    andi r24,3
    cpi r24,1
    brne 1f
    ldi r24,1
    ret
1:  clr r24
    ret
#endif
.global AudioTick
.type AudioTick,@function
AudioTick:
    call MbAdpcmVsyncService
#ifdef ASM_PRESENTATION_DIRECT_VOICES
    lds r24,announcer_playing
    tst r24
    brne 1f
    ldi r24,1
1:  dec r24
    ldi r30,lo8(spiram_adpcm_sfx_active)
    ldi r31,hi8(spiram_adpcm_sfx_active)
    add r30,r24
    adc r31,r1
    ld r24,Z
#else
    lds r24,spiram_adpcm_sfx_active
#endif
    tst r24
    brne 1f
    sts announcer_playing,r1
    lds r24,game_fight_voice
    cpi r24,2
    brne 1f
    sts game_fight_voice,r1
1:  lds r24,announcer_delay
    tst r24
    breq 1f
    dec r24
    sts announcer_delay,r24
1:  lds r24,announcer_queue
    cpi r24,255
    breq .Ltick_lanes
    lds r18,announcer_delay
    tst r18
    brne .Ltick_lanes
#ifdef ASM_PRESENTATION_DIRECT_VOICES
    mov r22,r24
    rcall VictoryAnnouncerLane
    push r24
    call AudioEffectOn
    pop r18
#else
    call AudioEffect
#endif
    tst r24
    breq .Ltick_lanes
#ifdef ASM_PRESENTATION_DIRECT_VOICES
    mov r24,r18
    inc r24
#else
    ldi r24,1
#endif
    sts announcer_playing,r24
    lds r24,announcer_queue
    cpi r24,ASM_ANNOUNCER_FIGHT
    brne 1f
    ldi r24,2
    sts game_fight_voice,r24
1:  ldi r30,lo8(announcer_queue)
    ldi r31,hi8(announcer_queue)
    ldd r18,Z+1
    st Z+,r18
    ldd r18,Z+1
    st Z+,r18
    ldd r18,Z+1
    st Z+,r18
    ldi r18,255
    st Z,r18
.Ltick_lanes:
    push r16
    clr r16
.Ltick_lane:
#ifdef ASM_PRESENTATION_DIRECT_VOICES
    lds r24,announcer_playing
    mov r18,r16
    inc r18
    cp r24,r18
    brne 1f
    rjmp .Ltick_next
1:  lds r24,announcer_queue
    cpi r24,255
    breq .Ltick_effect
    lds r24,announcer_delay
    tst r24
    brne .Ltick_effect
    rcall VictoryAnnouncerLane
    cp r24,r16
    brne .Ltick_effect
    rjmp .Ltick_next
#else
    tst r16
    brne .Ltick_effect
    lds r24,announcer_playing
    tst r24
    breq 1f
    rjmp .Ltick_next
1:
    lds r24,announcer_queue
    cpi r24,255
    breq .Ltick_effect
    lds r24,announcer_delay
    tst r24
    brne .Ltick_effect
    rjmp .Ltick_next
#endif
.Ltick_effect:
    call AudioPtr_effect_request
    ld r22,Z
    tst r22
    breq .Ltick_level
    mov r24,r16
    call AudioCancel
    call AudioPtr_effect_request
    ld r22,Z
    subi r22,1-ASM_MISC_HIT_LIGHT
    mov r24,r16
    call AudioEffectOn
    call AudioPtr_effect_request
    st Z,r1
    rjmp .Ltick_next
.Ltick_level:
    ldi r18,1
    add r18,r16
    lds r19,level_pending
    and r19,r18
    breq .Ltick_voice
    PTR spiram_adpcm_sfx_active
    ld r24,Z
    tst r24
    brne .Ltick_voice
    mov r24,r16
    ldi r22,ASM_MISC_SUPER_LEVEL
    call AudioEffectOn
    ldi r18,1
    add r18,r16
    com r18
    lds r19,level_pending
    and r19,r18
    sts level_pending,r19
    rjmp .Ltick_next
.Ltick_voice:
    call AudioPtr_voice_request
    ld r24,Z
    cpi r24,255
    breq .Ltick_next
    PTR audio_sfx_current
    ld r24,Z
    cpi r24,ASM_MISC_SUPER_CHARGE
    brne 2f
    call AudioPtr_voice_priority
    ld r24,Z
    cpi r24,2
    brsh .Lcharge_voice_takeover
    call GameSuperPause
    ldi r18,1
    add r18,r16
    cp r24,r18
    breq 2f
.Lcharge_voice_takeover:
    mov r24,r16
    call AudioCancel
2:  PTR voice_request
    ld r22,Z
    mov r24,r16
    call AudioEffectOn
    tst r24
    brne .Lvoice_consumed
    call AudioPtr_voice_ttl
    ld r18,Z
    dec r18
    st Z,r18
    brne .Ltick_next
.Lvoice_consumed:
    call AudioPtr_voice_request
    ldi r18,255
    st Z,r18
.Ltick_next:
    inc r16
    cpi r16,2
    breq 1f
    rjmp .Ltick_lane
1:  pop r16
    lds r24,audio_sfx_request
    cpi r24,255
    breq 1f
    call AudioEffect
    tst r24
    breq 1f
    ldi r24,255
    sts audio_sfx_request,r24
1:  ret
.size AudioTick,.-AudioTick

/* Foreground pointer sharing; decoder ISR does not call these helpers. */
.section .text.AudioPtr_voice_request,"ax",@progbits
.global AudioPtr_voice_request
.type AudioPtr_voice_request,@function
AudioPtr_voice_request:
    PTR voice_request
    ret

.section .text.AudioPtr_voice_priority,"ax",@progbits
.global AudioPtr_voice_priority
.type AudioPtr_voice_priority,@function
AudioPtr_voice_priority:
    PTR voice_priority
    ret

.section .text.AudioPtr_effect_request,"ax",@progbits
.type AudioPtr_effect_request,@function
AudioPtr_effect_request:
    PTR effect_request
    ret

.section .text.AudioPtr_voice_ttl,"ax",@progbits
.global AudioPtr_voice_ttl
.type AudioPtr_voice_ttl,@function
AudioPtr_voice_ttl:
    PTR voice_ttl
    ret
