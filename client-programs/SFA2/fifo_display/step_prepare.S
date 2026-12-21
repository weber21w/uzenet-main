/* GPL-3.0-or-later. Input sampling, freeze/countdown and recovery phase.
 * Foreground-only scratch160..171 retains inputs/edges/events for all phases. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "combat_scratch.h"
#include "voice_event_ids.h"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
.macro SLOT_Z base,slot
    ldi r30,lo8(\base)
    ldi r31,hi8(\base)
    add r30,\slot
    adc r31,r1
.endm
.macro ACTOR_Y slot
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    sbrc \slot,0
    adiw r28,10
.endm
.macro OTHER_Z slot
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrs \slot,0
    adiw r30,10
.endm
.macro INPUT_Z
    ldi r30,lo8(walk_cache+160)
    ldi r31,hi8(walk_cache+160)
    sbrc r16,0
    adiw r30,2
.endm
.macro INPUT_ARGS
    INPUT_Z
    ld r22,Z
    ldd r23,Z+1
    ldd r20,Z+4
    ldd r21,Z+5
    mov r24,r16
.endm
.section .progmem.dizzy_duration,"a",@progbits
.balign 2
DizzyDurations:
    .byte 30,60,60,60,120,120,120,120,60,60,60,60,120,120,120,180
FUNC StepPrepare
    push r8
    push r9
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    sts walk_cache+COMBAT_PAUSED_OFFSET,r1
    sts walk_cache+160,r24
    sts walk_cache+161,r25
    sts walk_cache+162,r22
    sts walk_cache+163,r23
    sts game_sfx,r1
    sts game_sfx+1,r1
    sts game_meter_event,r1
    lds r18,game_super_ko
    tst r18
    breq 1f
    dec r18
    sts game_super_ko,r18
1:  lds r18,game_meter_flash
    tst r18
    breq 1f
    dec r18
    sts game_meter_flash,r18
1:  lds r18,game_meter_flash+1
    tst r18
    breq 1f
    dec r18
    sts game_meter_flash+1,r18
1:  ldi r18,VOICE_NONE
    sts game_voice,r18
    sts game_voice+1,r18
    clr r16
.Lprepare_sample:
    INPUT_Z
    ld r18,Z
    ldd r19,Z+1
    ldi r30,lo8(game+22)
    ldi r31,hi8(game+22)
    add r30,r16
    adc r31,r1
    add r30,r16
    adc r31,r1
    ld r20,Z
    ldd r21,Z+1
    st Z,r18
    std Z+1,r19
    eor r20,r18
    eor r21,r19
    INPUT_Z
    std Z+8,r20
    std Z+9,r21
    and r20,r18
    and r21,r19
    std Z+4,r20
    std Z+5,r21
    inc r16
    cpi r16,2
    brlo .Lprepare_sample
    lds r18,game_prefight
    lds r19,game_prefight+1
    or r18,r19
    brne .Lprepare_far_100
    jmp .Lprepare_presentation
.Lprepare_far_100:
    lds r18,presentation_mode
    cpi r18,1
    brne .Lprepare_prefight_idle
    call PresentationStep
    jmp .Lprepare_prefight_tick
.Lprepare_prefight_idle:
    clr r16
.Lprepare_prefight_actor:
    ACTOR_Y r16
    mov r24,r16
    call FighterIdentity
    cpi r24,2
    brsh .Lprepare_prefight_sequence
    ldi r18,30
    mov r12,r18
    rjmp .Lprepare_prefight_age
.Lprepare_prefight_sequence:
    mov r24,r16
    clr r22
    call SequenceProfileAt
    mov r12,r24
.Lprepare_prefight_age:
    ldd r24,Y+3
    clr r25
    adiw r24,1
    mov r22,r12
    clr r23
    call __udivmodhi4
    std Y+3,r24
    inc r16
    cpi r16,2
    brlo .Lprepare_prefight_actor
.Lprepare_prefight_tick:
    lds r24,game_prefight
    lds r25,game_prefight+1
    cpi r24,2
    cpc r25,r1
    brsh .Lprepare_prefight_decrement
    lds r18,game_net_hold
    tst r18
    breq .Lprepare_prefight_voice
    sbrs r18,0
    rjmp .Lprepare_prefight_decrement
    jmp .Lprepare_stop
.Lprepare_prefight_voice:
    lds r18,game_fight_voice
    tst r18
    breq .Lprepare_far_148
    jmp .Lprepare_stop
.Lprepare_far_148:
.Lprepare_prefight_decrement:
    sbiw r24,1
    sts game_prefight,r24
    sts game_prefight+1,r25
    jmp .Lprepare_stop
.Lprepare_presentation:
    lds r18,presentation_mode
    cpi r18,1
    brne .Lprepare_timeout
    call PresentationStep
    jmp .Lprepare_stop
.Lprepare_timeout:
    lds r18,round_timeout
    tst r18
    breq .Lprepare_super_pause
    lds r18,presentation_mask
    tst r18
    breq 1f
    call PresentationStep
1:  ldi r18,2
    sts presentation_mode,r18
    lds r18,game+26
    tst r18
    brne .Lprepare_far_172
    jmp .Lprepare_stop
.Lprepare_far_172:
    dec r18
    sts game+26,r18
    breq .Lprepare_far_175
    jmp .Lprepare_stop
.Lprepare_far_175:
    lds r18,game+27
    tst r18
    breq .Lprepare_far_178
    jmp .Lprepare_stop
.Lprepare_far_178:
    call PrepareRound
    jmp .Lprepare_stop
.Lprepare_super_pause:
    call GameSuperPause
    call CustomClock
    tst r24
    breq .Lprepare_ending
    mov r14,r24
    clr r16
.Lprepare_frozen_charges:
    INPUT_ARGS
    call ChargeSampleOnly
    inc r16
    cpi r16,2
    brlo .Lprepare_frozen_charges
    mov r16,r14
    dec r16
    ACTOR_Y r16
    ldd r18,Y+2
    cpi r18,20
    brne .Lprepare_pause_grab
    mov r24,r16
    call ThrowAdvance
    jmp .Lprepare_stop
.Lprepare_pause_grab:
    mov r24,r16
    call TryCommandGrab
    tst r24
    breq .Lprepare_far_198
    jmp .Lprepare_stop
.Lprepare_far_198:
    call CombatShared32
    ldd r24,Z+2
    clr r25
    sbrc r24,7
    com r25
    ldd r18,Y+4
    tst r18
    breq 1f
    neg r25
    neg r24
    sbci r25,0
1:  ld r18,Y
    call CombatShared7
    jmp .Lprepare_stop
.Lprepare_ending:
    clr r8
    lds r18,game+26
    lds r19,game+27
    or r18,r19
    brne .Lprepare_far_232
    jmp .Lprepare_recovery_inputs
.Lprepare_far_232:
    inc r8
    ldi r30,lo8(walk_cache+160)
    ldi r31,hi8(walk_cache+160)
    ldi r18,12
1:  st Z+,r1
    dec r18
    brne 1b
    sts game+52,r1
    sts game+53,r1
    sts game+59,r1
    sts game+60,r1
    lds r18,ko_slow
    tst r18
    breq .Lprepare_ending_present
    lds r18,ko_divider
    dec r18
    sts ko_divider,r18
    breq .Lprepare_far_250
    jmp .Lprepare_stop
.Lprepare_far_250:
    ldi r18,3
    sts ko_divider,r18
    lds r18,ko_slow
    dec r18
    sts ko_slow,r18
    brne .Lprepare_far_256
    jmp .Lprepare_stop
.Lprepare_far_256:
    jmp .Lprepare_ending_mode
.Lprepare_ending_present:
    lds r18,presentation_mode
    tst r18
    breq .Lprepare_winner_loop_start
    call PresentationStep
    jmp .Lprepare_ending_countdown
.Lprepare_winner_loop_start:
    clr r16
.Lprepare_winner_loop:
    ACTOR_Y r16
    ldd r18,Y+5
    tst r18
    breq .Lprepare_winner_next
    ldd r18,Y+2
    cpi r18,2
    brlo .Lprepare_winner_ready
    cpi r18,10
    brne .Lprepare_winner_next
.Lprepare_winner_ready:
    ldd r18,Y+6
    tst r18
    brne .Lprepare_winner_next
    /* Opposite phase = game+114+(slot^1)*14. */
    ldi r30,lo8(game+128)
    ldi r31,hi8(game+128)
    tst r16
    breq 1f
    subi r30,lo8(14)
    sbci r31,hi8(14)
1:  ld r18,Z
    cpi r18,5
    brne .Lprepare_winner_next
    ldi r18,2
    sts presentation_mode,r18
    mov r24,r16
    ldi r22,1
    call PresentationBegin
    ldi r18,180
    sts game+26,r18
.Lprepare_winner_next:
    inc r16
    cpi r16,2
    brlo .Lprepare_winner_loop
.Lprepare_ending_countdown:
    lds r18,game+26
    tst r18
    breq .Lprepare_ending_mode
    dec r18
    sts game+26,r18
    brne .Lprepare_ending_mode
    lds r18,game+5
    tst r18
    brne .Lprepare_settled_second
    lds r18,game+114
    cpi r18,5
    brne .Lprepare_unsettled
.Lprepare_settled_second:
    lds r18,game+15
    tst r18
    brne .Lprepare_settled
    lds r18,game+128
    cpi r18,5
    breq .Lprepare_settled
.Lprepare_unsettled:
    ldi r18,2
    sts game+26,r18
    rjmp .Lprepare_ending_mode
.Lprepare_settled:
    lds r18,game+27
    tst r18
    brne .Lprepare_ending_mode
    call PrepareRound
    jmp .Lprepare_stop
.Lprepare_ending_mode:
    lds r18,presentation_mode
    cpi r18,2
    brne .Lprepare_recovery_inputs
    call PrepareTick
    jmp .Lprepare_stop
.Lprepare_recovery_inputs:
    call CustomPauseTick
    clr r16
.Lprepare_recovery_input_loop:
    INPUT_ARGS
    call RecoveryInput
    mov r24,r16
    call CustomPaused
    breq .Lprepare_charge_sampled
    INPUT_ARGS
    call ChargeSampleOnly
.Lprepare_charge_sampled:
    inc r16
    cpi r16,2
    brlo .Lprepare_recovery_input_loop
    lds r18,game+51
    tst r18
    breq .Lprepare_clock
    clr r16
.Lprepare_hitstop_commands:
    mov r24,r16
    call FighterIdentity
    cpi r24,2
    brsh .Lprepare_hitstop_next
    call CombatZ16_game_52
    ld r18,Z
    tst r18
    brne .Lprepare_hitstop_next
    /* The cancel parser consumes changed bits, not just press edges. */
    INPUT_Z
    call CombatShared33
    mov r13,r24
    tst r24
    breq .Lprepare_hitstop_next
    mov r24,r16
    call Cancelable
    tst r24
    breq .Lprepare_hitstop_next
    mov r18,r13
    andi r18,31
    cpi r18,8
    brne .Lprepare_queue_command
    ldi r30,lo8(game+31)
    ldi r31,hi8(game+31)
    tst r16
    breq 1f
    adiw r30,5
1:  ld r18,Z
    tst r18
    brne .Lprepare_hitstop_next
.Lprepare_queue_command:
    call CombatZ16_game_52
    st Z,r13
.Lprepare_hitstop_next:
    inc r16
    cpi r16,2
    brlo .Lprepare_hitstop_commands
    lds r18,game+51
    dec r18
    sts game+51,r18
    jmp .Lprepare_stop
.Lprepare_clock:
    tst r8
    brne .Lprepare_tick
    lds r18,round_subsecond
    dec r18
    sts round_subsecond,r18
    brne .Lprepare_tick
    ldi r18,60
    sts round_subsecond,r18
    lds r18,game_seconds
    tst r18
    breq .Lprepare_tick
    dec r18
    sts game_seconds,r18
    brne .Lprepare_tick
    call TimeDecision
    jmp .Lprepare_stop
.Lprepare_tick:
    call PrepareTick
    tst r8
    brne .Lprepare_recovering
    clr r16
.Lprepare_throws:
    mov r24,r16
    call CustomPaused
    brne .Lprepare_throw_next
    call CustomInvulnerableTick
    INPUT_ARGS
    call TryThrow
    INPUT_ARGS
    call TryAirThrow
.Lprepare_throw_next:
    inc r16
    cpi r16,2
    brlo .Lprepare_throws
    clr r16
.Lprepare_escapes:
    INPUT_ARGS
    call ThrowEscape
    inc r16
    cpi r16,2
    brlo .Lprepare_escapes
.Lprepare_recovering:
    clr r9
    lds r18,game+2
    cpi r18,16
    brne 1f
    inc r9
1:  lds r18,game+12
    cpi r18,16
    brne 1f
    ldi r18,2
    or r9,r18
1:  lds r18,walk_cache+COMBAT_PAUSED_OFFSET
    com r18
    and r9,r18
    clr r16
.Lprepare_recover_actor:
    mov r24,r16
    call CustomPaused
    breq .Lprepare_actor_runs
    jmp .Lprepare_actor_next
.Lprepare_actor_runs:
    ACTOR_Y r16
    SLOT_Z game+73,r16
    ld r18,Z
    tst r18
    breq 1f
    dec r18
    st Z,r18
1:    call CombatZ16_game_139
    ld r18,Z
    tst r18
    breq .Lprepare_hit_age
    dec r18
    st Z,r18
    brne .Lprepare_hit_age
    call CombatZ16_game_137
    st Z,r1
.Lprepare_hit_age:
    ldd r18,Y+2
    cpi r18,5
    brne .Lprepare_exit_state
    call CombatZ16_game_133
    ld r18,Z
    cpi r18,255
    breq .Lprepare_exit_state
    inc r18
    st Z,r18
.Lprepare_exit_state:
    ldd r18,Y+2
    cpi r18,16
    brne .Lprepare_exit_fall
    ldd r18,Y+3
    tst r18
    breq .Lprepare_exit_idle
    rjmp .Lprepare_dizzy_start
.Lprepare_exit_fall:
    cpi r18,14
    brne .Lprepare_dizzy_start
    call PrepareReactionPointer
    ldd r18,Z+11
    cpi r18,3
    brne .Lprepare_dizzy_start
.Lprepare_exit_idle:
    movw r24,r28
    clr r22
    call State
.Lprepare_dizzy_start:
    ldd r18,Y+2
    cpi r18,2
    brlo .Lprepare_dizzy_ready
    cpi r18,10
    brne .Lprepare_dizzy_recover
.Lprepare_dizzy_ready:
    lds r18,game+143
    ldi r19,1
    sbrc r16,0
    lsl r19
    and r18,r19
    breq .Lprepare_dizzy_recover
    ldd r18,Y+5
    tst r18
    breq .Lprepare_dizzy_recover
    movw r24,r28
    ldi r22,22
    call State
    call CombatZ16_game_sfx
    ldi r18,SFX_DIZZY
    st Z,r18
    ldi r19,1
    sbrc r16,0
    lsl r19
    com r19
    lds r18,game+143
    and r18,r19
    sts game+143,r18
    call CombatZ16_game_139
    st Z,r1
    lds r18,game+58
    andi r18,15
    ldi r30,lo8(DizzyDurations)
    ldi r31,hi8(DizzyDurations)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    call CombatZ16_game_137
    st Z,r18
    SLOT_Z game+141,r16
    ld r18,Z
    cpi r18,250
    brsh .Lprepare_dizzy_recover
    subi r18,-5
    st Z,r18
.Lprepare_dizzy_recover:
    ldd r18,Y+2
    cpi r18,22
    brne .Lprepare_idle_age
    ldi r18,1
    mov r12,r18
    INPUT_Z
    ldd r18,Z+4
    mov r20,r18
    andi r20,240
    breq 1f
    inc r12
1:  andi r18,3
    ldd r19,Z+5
    andi r19,15
    or r18,r19
    breq 1f
    inc r12
1:    call CombatZ16_game_137
    ld r18,Z
    cp r12,r18
    brsh .Lprepare_dizzy_clear
    sub r18,r12
    st Z,r18
    ldd r18,Y+3
    add r18,r12
    std Y+3,r18
    rjmp .Lprepare_idle_age
.Lprepare_dizzy_clear:
    st Z,r1
    movw r24,r28
    clr r22
    call State
    SLOT_Z game+73,r16
    ldi r18,20
    st Z,r18
.Lprepare_idle_age:
    ldd r18,Y+2
    tst r18
    brne .Lprepare_push
    ldd r18,Y+3
    inc r18
    std Y+3,r18
    mov r24,r16
    call FighterIdentity
    cpi r24,2
    brsh .Lprepare_idle_sequence
    ldi r24,30
    clr r25
    rjmp .Lprepare_idle_period
.Lprepare_idle_sequence:
    mov r24,r16
    clr r22
    call SequenceProfileAt
.Lprepare_idle_period:
    ldd r18,Y+3
    cp r18,r24
    cpc r1,r25
    brlo .Lprepare_push
    std Y+3,r1
.Lprepare_push:
    SLOT_Z game+75,r16
    ld r12,Z
    tst r12
    brne .Lprepare_far_593
    jmp .Lprepare_duration
.Lprepare_far_593:
    ldd r18,Y+2
    cpi r18,5
    breq .Lprepare_push_age
    cpi r18,6
    breq .Lprepare_push_age
    cpi r18,13
    breq .Lprepare_push_age
    st Z,r1
    jmp .Lprepare_duration
.Lprepare_push_age:
    SLOT_Z game+79,r16
    ld r18,Z
    mov r19,r18
    inc r18
    st Z,r18
    tst r19
    brne .Lprepare_far_610
    jmp .Lprepare_duration
.Lprepare_far_610:
    cpi r18,22
    brlo .Lprepare_far_612
    jmp .Lprepare_duration
.Lprepare_far_612:
    mov r13,r18
    mov r24,r12
    andi r24,7
    clr r25
    sbiw r24,1
    call CombatShared0
    movw r18,r24
    call CombatShared0
    add r24,r18
    adc r25,r19
    add r24,r13
    adc r25,r1
    subi r24,lo8(-(L_FT_special_push_steps-2))
    sbci r25,hi8(-(L_FT_special_push_steps-2))
    call ImpactByte
    ldi r18,25
    mul r24,r18
    movw r24,r0
    clr r1
    SLOT_Z game+77,r16
    ld r18,Z
    add r24,r18
    adc r25,r1
    mov r18,r24
    andi r18,31
    st Z,r18
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
    ld r14,Y
    ldd r15,Y+1
    sbrs r12,7
    rjmp .Lprepare_push_positive
    sub r14,r24
    sbc r15,r25
    rjmp .Lprepare_push_clamp
.Lprepare_push_positive:
    add r14,r24
    adc r15,r25
.Lprepare_push_clamp:
    movw r24,r14
    call Clamp
    st Y,r24
    std Y+1,r25
    sbrc r12,6
    rjmp .Lprepare_duration
    sub r14,r24
    sbc r15,r25
    OTHER_Z r16
    ld r24,Z
    ldd r25,Z+1
    sub r24,r14
    sbc r25,r15
    call Clamp
    OTHER_Z r16
    st Z,r24
    std Z+1,r25
.Lprepare_duration:
    ldd r18,Y+2
    cpi r18,5
    breq .Lprepare_duration_age
    cpi r18,6
    breq .Lprepare_duration_age
    cpi r18,13
    brne .Lprepare_contacts
.Lprepare_duration_age:
    ldd r18,Y+3
    tst r18
    breq .Lprepare_contacts
    dec r18
    std Y+3,r18
    brne .Lprepare_contacts
    movw r24,r28
    clr r22
    call State
.Lprepare_contacts:
    ldd r18,Y+2
    cpi r18,2
    brlo .Lprepare_contacts_clear
    cpi r18,10
    breq .Lprepare_contacts_clear
    cpi r18,22
    brne .Lprepare_actor_next
.Lprepare_contacts_clear:
    SLOT_Z game+56,r16
    st Z,r1
    SLOT_Z game+71,r16
    st Z,r1
    SLOT_Z game+101,r16
    st Z,r1
.Lprepare_actor_next:
    inc r16
    cpi r16,2
    brsh .Lprepare_result
    jmp .Lprepare_recover_actor
.Lprepare_result:
    mov r24,r9
    tst r8
    breq .Lprepare_return
    ori r24,4
    rjmp .Lprepare_return
.Lprepare_stop:
    ldi r24,128
.Lprepare_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r9
    pop r8
    ret
.type PrepareReactionPointer,@function
PrepareReactionPointer:
    ldi r18,14
    mul r16,r18
    call CombatShared2
    ret
.type PrepareTick,@function
PrepareTick:
    lds r24,game+20
    lds r25,game+21
    adiw r24,1
    sts game+20,r24
    sts game+21,r25
    ret
.type PrepareRound,@function
PrepareRound:
    call Round
    lds r18,game_campaign
    tst r18
    breq 1f
    ldi r18,174
    sts game_prefight,r18
    sts game_prefight+1,r1
1:  ret
