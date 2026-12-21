/* GPL-3.0-or-later. Hand-written sequence frame/flight/projectile advancement.
 * 10=pose,11=lift,12=dx,13=flags,14=combat,15=head/shot bit,
 * 16=slot,17=identity,Y=actor. Lookups cannot invalidate these live bytes. */
#include <avr/io.h>
#include "voice_event_ids.h"
.macro PTRINDEX lo,hi,address,index
    ldi \lo,lo8(\address)
    ldi \hi,hi8(\address)
    add \lo,\index
    adc \hi,r1
.endm
.macro SAVE_FRAME
    mov r10,r18
    mov r11,r19
    mov r12,r20
    mov r13,r21
    mov r14,r22
.endm
.section .text.SuperAdvance,"ax",@progbits
.global SuperAdvance
.type SuperAdvance,@function
SuperAdvance:
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    call GameActor
    movw r28,r26
    mov r24,r16
    call FighterIdentity
    mov r17,r24
    clr r15
    cpi r17,8
    brne .Ladvance_age
    call CombatZ16_sequence_move
    ld r24,Z
    subi r24,36
    cpi r24,3
    brsh .Ladvance_age
    inc r15
    ldd r24,Y+3
    cpi r24,4
    brlo .Ladvance_age
    call AdvanceAirPointer
    ldd r24,Z+8
    tst r24
    brne .Ladvance_age
    ldd r24,Y+8
    tst r24
    breq .Lhead_hold
    ldi r24,1
    std Z+8,r24
    ldi r24,29
    std Y+3,r24
    ldd r24,Y+6
    subi r24,42
    call CombatZ16_sequence_air_bias
    st Z,r24
    rjmp .Ladvance_age
.Lhead_hold:
    ldd r24,Y+3
    cpi r24,28
    brlo .Ladvance_age
    ldi r24,28
    std Y+3,r24
.Ladvance_age:
    ldd r24,Y+3
    inc r24
    std Y+3,r24
    brne .Ladvance_read
    PTRINDEX r30,r31,sequence_age_high,r16
    ld r24,Z
    inc r24
    st Z,r24
.Ladvance_read:
    mov r24,r16
    call CustomAirFrame
    brcc .Ladvance_standard_read
    rjmp .Ladvance_frame
.Ladvance_standard_read:
    call Sequenced
    tst r24
    breq .Ladvance_legacy
    mov r24,r16
    call SequenceAge
    movw r20,r24
    call CombatZ16_sequence_move
    ld r22,Z
    mov r24,r16
    call SequenceFrameAt
    rjmp .Ladvance_frame
.Ladvance_legacy:
    ldi r24,0
    tst r17
    breq 1f
    inc r24
1:    call CombatZ16_game_61
    ld r22,Z
    ldd r20,Y+3
    call SuperFrameAt
.Ladvance_frame:
    SAVE_FRAME
    ldd r20,Y+7
    tst r20
    breq .Ladvance_snap
    cpi r20,255
    breq .Ladvance_snap
    lds r24,walk_cache+174
    tst r24
    breq .Ladvance_overlay_context
    ldi r24,128
    or r15,r24
.Ladvance_overlay_context:
    mov r24,r20
    inc r24
    std Y+7,r24
    clr r21
    call CombatZ16_game_54
    ld r22,Z
    mov r24,r16
    call SequenceFrameAt
    tst r19
    breq .Ladvance_air_normal_end
    tst r11
    breq .Ladvance_air_normal_end
    mov r10,r18
    mov r13,r21
    mov r14,r22
    rjmp .Ladvance_snap
.Ladvance_air_normal_end:
    sbrc r15,7
    rjmp .Ladvance_overlay_ordinary
    lds r24,walk_cache+174
    tst r24
    breq .Ladvance_overlay_ordinary
    sts walk_cache+174,r1
    /* Combat IDs belong to different banks at this boundary. An equal
     * numeric ID must not keep the previous Custom Combo collision record. */
    call AdvanceFramePointer
    ldi r24,255
    std Z+4,r24
.Ladvance_overlay_ordinary:
    ldi r24,255
    call CustomFlags16
    sbrs r18,4
    rjmp .Ladvance_overlay_store
    call CustomTimerPointer
    ld r18,Z
    tst r18
    breq .Ladvance_overlay_store
    clr r24
.Ladvance_overlay_store:
    std Y+7,r24
    call CustomAirRecoveryBegin
.Ladvance_snap:
    cpi r17,8
    brne .Ladvance_dhalsim
    sbrs r13,7
    rjmp .Ladvance_dhalsim
    call AdvanceOtherActor
    ld r18,X+
    ld r19,X
    mov r24,r12
    clr r25
    sbrc r24,7
    com r25
    ldd r20,Y+4
    tst r20
    breq 1f
    com r24
    com r25
    adiw r24,1
1:  add r24,r18
    adc r25,r19
    call Clamp
    st Y,r24
    std Y+1,r25
    call AdvanceFacing
    clr r12
    rjmp .Ladvance_head_takeoff
.Ladvance_dhalsim:
    cpi r17,12
    breq .Lseq_far_157
    jmp .Ladvance_head_takeoff
.Lseq_far_157:
    call CombatZ16_sequence_move
    ld r24,Z
    subi r24,78
    cpi r24,4
    brlo .Lseq_far_162
    jmp .Ladvance_head_takeoff
.Lseq_far_162:
    ldd r24,Y+3
    cpi r24,1
    brne .Lteleport_motion
    call AdvanceOtherActor
    ld r22,X+
    ld r23,X
    ld r24,Y
    ldd r25,Y+1
    sub r22,r24
    sbc r23,r25
    ldd r24,Y+4
    tst r24
    breq 1f
    com r22
    com r23
    subi r22,255
    sbci r23,255
1:  mov r24,r12
    clr r25
    sbrc r24,7
    com r25
    add r22,r24
    adc r23,r25
    call AdvanceTeleportPointer
    st Z,r22
    std Z+1,r23
    call CombatZ16_sequence_air_bias
    st Z,r1
.Lteleport_motion:
    clr r12
    sbrs r13,6
    rjmp .Lteleport_facing
    ldd r24,Y+3
    cpi r24,24
    breq .Lteleport_facing
    call AdvanceTeleportPointer
    ld r24,Z
    ldd r25,Z+1
    call CombatZ16_sequence_air_bias
    ld r18,Z
    clr r19
    sbrc r18,7
    com r19
    add r24,r18
    adc r25,r19
    mov r18,r24
    andi r18,15
    st Z,r18
    asr r25
    ror r24
    asr r25
    ror r24
    asr r25
    ror r24
    asr r25
    ror r24
    mov r12,r24
.Lteleport_facing:
    sbrs r13,7
    rjmp .Ladvance_head_takeoff
    call AdvanceFacing
    call CombatZ16_sequence_air_bias
    st Z,r1
.Ladvance_head_takeoff:
    call CustomMotion
    sbrs r15,0
    rjmp .Ladvance_bias
.Lseq_far_228:
    ldd r24,Y+3
    cpi r24,4
    brne .Ladvance_head_flight
    call AdvanceOtherActor
    ld r24,X+
    ld r25,X
    call SourceX
    push r24
    push r25
    ld r24,Y
    ldd r25,Y+1
    call SourceX
    pop r23
    pop r22
    sub r22,r24
    sbc r23,r25
    clr r18
    sbrs r23,7
    rjmp 1f
    inc r18
    com r22
    com r23
    subi r22,255
    sbci r23,255
1:  mov r24,r22
    clr r25
    adiw r24,12
    call CombatShared0
    lsl r24
    rol r25
    ldd r19,Y+4
    cp r18,r19
    breq 1f
    com r24
    com r25
    adiw r24,1
1:  call AdvanceAirPointer
    st Z,r1
    std Z+1,r1
    ldi r18,lo8(1922)
    ldi r19,hi8(1922)
    std Z+2,r18
    std Z+3,r19
    std Z+4,r24
    std Z+5,r25
    std Z+6,r1
    std Z+7,r1
    std Z+8,r1
.Ladvance_head_flight:
    ldd r24,Y+3
    cpi r24,5
    brlo .Ladvance_bias
    call AdvanceAirPointer
    ldd r24,Z+8
    tst r24
    brne .Ladvance_bias
    movw r24,r30
    call AirAdvance
    mov r12,r24
    call AdvanceAirPointer
    ldd r18,Z+2
    ldd r19,Z+3
    subi r18,60
    sbci r19,0
    std Z+2,r18
    std Z+3,r19
    ld r24,Z
    ldd r25,Z+1
    subi r24,lo8(-255)
    sbci r25,hi8(-255)
    ldi r18,5
    mul r25,r18
    movw r24,r0
    clr r1
    ldi r22,7
    clr r23
    call __udivmodhi4
    mov r11,r22
    call AdvanceAirPointer
    ldd r24,Z+8
    tst r24
    breq .Ladvance_bias
    ldi r24,108
    std Y+3,r24
.Ladvance_bias:
    call CombatZ16_sequence_air_bias
    ld r18,Z
    tst r18
    breq .Ladvance_combat
    sbrc r13,6
    rjmp .Ladvance_combat
    mov r24,r11
    clr r25
    clr r19
    sbrc r18,7
    com r19
    add r24,r18
    adc r25,r19
    sbrc r25,7
    rjmp .Ladvance_bias_zero
    tst r25
    brne .Ladvance_bias_max
    cpi r24,128
    brlo .Ladvance_bias_store
.Ladvance_bias_max:
    ldi r24,127
    rjmp .Ladvance_bias_store
.Ladvance_bias_zero:
    clr r24
.Ladvance_bias_store:
    mov r11,r24
.Ladvance_combat:
    ldd r24,Y+3
    cpi r24,1
    breq .Ladvance_reload_combat
    call AdvanceFramePointer
    ldd r24,Z+4
    cp r24,r14
    breq .Ladvance_commit
.Ladvance_reload_combat:
    mov r24,r16
    call Sequenced
    tst r24
    breq .Ladvance_legacy_combat
    call AdvanceCombatDestination
    mov r24,r16
    mov r22,r14
    ldi r18,31
    call SequenceCombatRead
    rjmp .Ladvance_commit
.Ladvance_legacy_combat:
    call AdvanceCombatDestination
    mov r24,r14
    clr r22
    ldi r18,31
    call SuperCombatRead
.Ladvance_commit:
    call AdvanceFramePointer
    st Z+,r10
    st Z+,r11
    st Z+,r12
    st Z+,r13
    st Z,r14
    call CombatZ16_sequence_move
    ld r24,Z
    cpi r24,99
    brne .Ladvance_not_custom_init
    sbrs r13,5
    rjmp .Ladvance_not_custom_init
    call AdvanceFramePointer
    std Z+3,r1
    call CustomInitialize
    rjmp SuperAdvanceReturn
.Ladvance_not_custom_init:
    call AdvanceActionPointer
    ld r24,Z
    sbrs r24,4
    rjmp .Ladvance_clear_shot
    mov r24,r16
    call SequenceVoice
.Ladvance_clear_shot:
    sbrs r13,5
    rjmp .Ladvance_release
    call AdvanceProjectilePointer
    std Z+2,r1
.Ladvance_release:
    sbrs r13,1
    rjmp SuperAdvanceReturn
    cpi r17,2
    brsh 1f
    mov r24,r16
    ldi r22,VOICE_FIREBALL
    call Voice
1:  cpi r17,2
    brlo .Ladvance_legacy_shot
    call AdvanceActionPointer
    ldd r24,Z+2
    rjmp .Ladvance_active
.Ladvance_legacy_shot:
    call CombatZ16_game_61
    ld r24,Z
    subi r24,-3
.Ladvance_active:
    call AdvanceProjectilePointer
    std Z+2,r24
    ldi r24,1
    tst r16
    breq 1f
    lsl r24
1:  mov r15,r24
    mov r24,r16
    call Charged
    mov r18,r15
    com r18
    lds r19,shot_super
    and r19,r18
    tst r24
    breq 1f
    or r19,r15
1:  call CustomFlags16
    mov r24,r15
    swap r24
    com r24
    and r19,r24
    com r24
    sbrc r18,0
    or r19,r24
    sts shot_super,r19
    call AdvanceProjectilePointer
    ldd r24,Y+4
    std Z+3,r24
    ldi r24,255
    std Z+4,r24
    cpi r17,2
    brlo .Ladvance_legacy_strength
    call AdvanceActionPointer
    ldd r24,Z+1
    rjmp .Ladvance_strength
.Ladvance_legacy_strength:
    call CombatZ16_game_61
    ld r24,Z
    subi r24,-3
.Ladvance_strength:
    call CombatZ16_game_69
    st Z,r24
    ldi r18,38
    mov r12,r18
    cpi r17,12
    brne .Ladvance_shot_x
    mov r22,r24
    mov r24,r16
    ldi r20,19
    call SequenceShotWord
    mov r12,r24
.Ladvance_shot_x:
    mov r24,r12
    clr r25
    ldd r18,Y+4
    tst r18
    breq 1f
    com r24
    com r25
    adiw r24,1
1:  ld r18,Y
    ldd r19,Y+1
    add r24,r18
    adc r25,r19
    adiw r24,16
    call AdvanceProjectilePointer
    st Z,r24
    std Z+1,r25
    cpi r17,10
    breq .Ladvance_variable_y
    cpi r17,12
    brne .Ladvance_shot_done
.Ladvance_variable_y:
    call CombatZ16_game_69
    ld r22,Z
    mov r24,r16
    ldi r20,21
    call SequenceShotWord
    mov r12,r24
    ldd r24,Y+6
    ldi r18,7
    mul r24,r18
    movw r24,r0
    clr r1
    ldi r22,5
    clr r23
    call __udivmodhi4
    add r22,r12
    ldi r18,2
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(shot_y))
    sbci r31,hi8(-(shot_y))
    st Z,r1
    std Z+1,r22
.Ladvance_shot_done:
    call CombatZ16_game_67
    st Z,r1
    call CombatZ16_shot_wait
    st Z,r1
    lds r24,shot_released
    or r24,r15
    sts shot_released,r24
SuperAdvanceReturn:
    jmp CombatRestore1

/* Private leaves preserve22..25 when only constructing a Z pointer. */
.type AdvanceAirPointer,@function
AdvanceAirPointer:
    ldi r18,9
    mul r16,r18
    call CombatShared12
    ret
.type AdvanceTeleportPointer,@function
AdvanceTeleportPointer:
    ldi r18,2
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(teleport_step))
    sbci r31,hi8(-(teleport_step))
    ret
.type AdvanceFramePointer,@function
AdvanceFramePointer:
    call CombatShared1
    ret
.type AdvanceActionPointer,@function
AdvanceActionPointer:
    call CombatShared9
    ret
.type AdvanceProjectilePointer,@function
AdvanceProjectilePointer:
    ldi r18,5
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+29))
    sbci r31,hi8(-(game+29))
    ret
.type AdvanceCombatDestination,@function
AdvanceCombatDestination:
    ldi r18,31
    mul r16,r18
    movw r20,r0
    clr r1
    subi r20,lo8(-(super_combat))
    sbci r21,hi8(-(super_combat))
    ret
.type AdvanceOtherActor,@function
AdvanceOtherActor:
    mov r24,r16
    ldi r18,1
    eor r24,r18
    jmp GameActor
.type AdvanceFacing,@function
AdvanceFacing:
    call AdvanceOtherActor
    ld r18,X+
    ld r19,X
    ld r24,Y
    ldd r25,Y+1
    ldi r20,0
    cp r18,r24
    cpc r19,r25
    brge 1f
    inc r20
1:  std Y+4,r20
    ret
