/* GPL-3.0-or-later. Fighter input phase, private register contract:
 * slot16/Y actor are fixed; normal button14 and style8 are returned.
 * Identity/style stay fixed during a fighter update (foreground roster owner).
 * Input temporaries are released before allocating physics temporaries. */
#include <avr/io.h>
#include "combat_scratch.h"
#include "loader_runtime.inc"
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
.macro OPP_SLOT_Z base,slot
    ldi r30,lo8(\base+1)
    ldi r31,hi8(\base+1)
    sub r30,\slot
    sbc r31,r1
.endm
.macro INPUT_Z
    ldi r30,lo8(walk_cache+160)
    ldi r31,hi8(walk_cache+160)
    sbrc r16,0
    adiw r30,2
.endm
FUNC StepFighter
    push r8
    push r14
    push r16
    push r28
    push r29
    mov r16,r24
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    sbrc r16,0
    adiw r28,10
    call FighterInputPhase
    call CustomNormalInvulnerable
    /* Input temporaries have been released. Allocate only physics locals. */
    push r10
    push r12
    push r13
    push r15
    push r17
    clr r10
    ldd r18,Y+2
    cpi r18,7
    breq .Lfighter_far_52
    jmp .Lfighter_fall
.Lfighter_far_52:
    call FighterReactionPointer
    ldd r18,Z+11
    cpi r18,2
    brsh .Lfighter_ko_bounce
    call CombatShared11
    brne .Lfighter_ko_animation
    call CombatZ16_game_sfx
    ldi r18,SFX_LAND
    st Z,r18
    call FighterReactionPointer
    ldd r18,Z+11
    ldi r19,3
    ldi r20,4
    tst r18
    breq 1f
    ldi r19,5
    ldi r20,5
1:  std Z+13,r19
    std Z+11,r20
    ldi r18,4
    std Y+3,r18
    jmp .Lfighter_super
.Lfighter_ko_animation:
    movw r24,r30
    clr r22
    call ReactionAnimation
    tst r24
    brne .Lfighter_far_89
    jmp .Lfighter_super
.Lfighter_far_89:
    ldd r18,Y+3
    cpi r18,255
    brne .Lfighter_far_92
    jmp .Lfighter_super
.Lfighter_far_92:
    inc r18
    std Y+3,r18
    jmp .Lfighter_super
.Lfighter_ko_bounce:
    cpi r18,4
    breq .Lfighter_far_98
    jmp .Lfighter_super
.Lfighter_far_98:
    ldd r18,Y+3
    tst r18
    brne .Lfighter_far_101
    jmp .Lfighter_super
.Lfighter_far_101:
    dec r18
    std Y+3,r18
    breq .Lfighter_far_104
    jmp .Lfighter_super
.Lfighter_far_104:
    movw r24,r30
    call ReactionBounce
    ldi r18,1
    std Y+3,r18
    jmp .Lfighter_super
.Lfighter_fall:
    cpi r18,14
    breq .Lfighter_far_112
    jmp .Lfighter_downed
.Lfighter_far_112:
    call FighterReactionPointer
    ldd r18,Z+11
    cpi r18,6
    brne .Lfighter_fall_step
    ldd r24,Z+10
    clr r25
    cpi r24,7
    brlo .Lfighter_roll_default
    subi r24,7
    ldi r18,6
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,22
    rjmp .Lfighter_roll_end_age
.Lfighter_roll_default:
    ldi r24,22
.Lfighter_roll_end_age:
    ldd r18,Y+3
    cp r18,r24
    cpc r1,r25
    brne .Lfighter_roll_move
    ldi r18,3
    std Z+11,r18
    jmp .Lfighter_return
.Lfighter_roll_move:
    movw r24,r30
    call ReactionAdvance
    clr r25
    sbrc r24,7
    com r25
    ld r18,Y
    call CombatShared7
    ldd r18,Y+3
    inc r18
    std Y+3,r18
    jmp .Lfighter_return
.Lfighter_fall_step:
    call CombatShared11
    breq .Lfighter_far_180
    jmp .Lfighter_fall_animation
.Lfighter_far_180:
    ldd r18,Z+11
    tst r18
    brne .Lfighter_fall_profile
    mov r24,r16
    call BeginRecoveryRoll
    tst r24
    breq .Lfighter_far_173
    jmp .Lfighter_return
.Lfighter_far_173:
    call FighterReactionPointer
.Lfighter_fall_profile:
    ldd r18,Z+10
    cpi r18,6
    brne .Lfighter_fall_forced
    ldi r18,6
    std Z+11,r18
    ldi r18,20
    std Z+13,r18
    std Z+4,r1
    std Z+5,r1
    ldd r18,Z+7
    ldi r24,lo8(875)
    ldi r25,hi8(875)
    sbrs r18,7
    rjmp 1f
    ldi r24,lo8(-875)
    ldi r25,hi8(-875)
1:  std Z+6,r24
    std Z+7,r25
    ldi r18,1
    std Y+3,r18
    jmp .Lfighter_super
.Lfighter_fall_forced:
    ldd r18,Z+12
    tst r18
    brne .Lfighter_fall_land
    ldi r18,3
    std Z+11,r18
    clr r10
    jmp .Lfighter_super
.Lfighter_fall_land:
    call CombatZ16_game_sfx
    ldi r18,SFX_LAND
    st Z,r18
    movw r24,r28
    ldi r22,15
    call State
    call FighterReactionPointer
    ldd r18,Z+11
    ldi r19,4
    ldi r20,3
    cpi r18,1
    brne 1f
    ldi r19,8
    ldi r20,5
1:  std Y+3,r19
    std Z+13,r20
    jmp .Lfighter_super
.Lfighter_fall_animation:
    movw r24,r30
    clr r22
    call ReactionAnimation
    cpi r24,2
    brne .Lfighter_fall_age
    call FighterReactionPointer
    ldi r18,2
    std Z+11,r18
    ldi r18,7
    std Z+13,r18
    ldi r18,1
    std Y+3,r18
    jmp .Lfighter_super
.Lfighter_fall_age:
    tst r24
    breq .Lfighter_super
    ldd r18,Y+3
    cpi r18,255
    breq .Lfighter_super
    inc r18
    std Y+3,r18
    jmp .Lfighter_super
.Lfighter_downed:
    cpi r18,15
    brne .Lfighter_super
    call FighterReactionPointer
    ldd r18,Z+11
    tst r18
    brne .Lfighter_downed_age
    mov r24,r16
    call BeginRecoveryRoll
    tst r24
    breq .Lfighter_far_256
    jmp .Lfighter_return
.Lfighter_far_256:
.Lfighter_downed_age:
    ldd r18,Y+3
    tst r18
    breq .Lfighter_super
    dec r18
    std Y+3,r18
    brne .Lfighter_super
    call FighterReactionPointer
    ldd r18,Z+11
    tst r18
    brne .Lfighter_rise
    movw r24,r30
    call ReactionBounce
    movw r24,r28
    ldi r22,14
    call State
    ldi r18,1
    std Y+3,r18
    rjmp .Lfighter_super
.Lfighter_rise:
    movw r24,r28
    ldi r22,16
    call State
    ldi r18,29
    std Y+3,r18
.Lfighter_super:
    ldd r18,Y+2
    cpi r18,19
    breq .Lfighter_far_285
    jmp .Lfighter_ken_roll
.Lfighter_far_285:
    mov r24,r16
    call TryCommandGrab
    tst r24
    breq .Lfighter_far_289
    jmp .Lfighter_return
.Lfighter_far_289:
    mov r24,r16
    call CustomAirSelected
    brcc .Lfighter_super_age
    tst r18
    brne .Lfighter_super_age
    rjmp .Lfighter_super_advance
.Lfighter_super_age:
    mov r24,r16
    call SequenceAge
    movw r12,r24
    mov r24,r16
    call Sequenced
    tst r24
    breq .Lfighter_super_legacy_count
    call CombatZ16_sequence_move
    ld r22,Z
    mov r24,r16
    call SequenceProfileAt
    rjmp .Lfighter_super_count
.Lfighter_super_legacy_count:
    call CombatZ16_game_61
    ld r22,Z
    mov r24,r8
    call SuperProfileAt
    clr r25
.Lfighter_super_count:
    cp r12,r24
    cpc r13,r25
    brlo .Lfighter_super_advance
    mov r24,r16
    call SequenceFinish
    rjmp .Lfighter_ken_roll
.Lfighter_super_advance:
    call CombatShared32
    ldd r10,Z+2
    ldd r18,Y+4
    tst r18
    breq 1f
    neg r10
1:  mov r24,r16
    call FighterIdentity
    cpi r24,2
    brlo .Lfighter_ken_roll
    call CombatZ16_sequence_move
    ld r18,Z
    cpi r18,5
    brne .Lfighter_ken_roll
    call CombatZ16_game_49
    ld r18,Z
    sbrc r18,7
    neg r10
.Lfighter_ken_roll:
    ldd r18,Y+2
    cpi r18,23
    brne .Lfighter_air_tatsu
    call CombatZ16_game_61
    ld r18,Z
    ldi r19,12
    mul r18,r19
    mov r17,r0
    clr r1
    subi r17,-21
    ldd r18,Y+3
    tst r18
    breq .Lfighter_ken_age
    cp r17,r18
    brlo .Lfighter_ken_age
    ldi r24,2
    andi r18,7
    cpi r18,4
    brne 1f
    inc r24
1:  clr r25
    ldd r18,Y+4
    tst r18
    breq 1f
    neg r25
    neg r24
    sbci r25,0
1:  ld r18,Y
    call CombatShared7
.Lfighter_ken_age:
    ldd r18,Y+3
    inc r18
    std Y+3,r18
    mov r24,r17
    clr r25
    adiw r24,8
    cp r24,r18
    cpc r25,r1
    brsh .Lfighter_air_tatsu
    movw r24,r28
    clr r22
    call State
.Lfighter_air_tatsu:
    ldd r18,Y+2
    cpi r18,18
    breq .Lfighter_far_394
    jmp .Lfighter_recoiling
.Lfighter_far_394:
    call FighterAirPointer
    adiw r26,8
    ld r18,X
    tst r18
    breq .Lfighter_air_advance
    dec r18
    st X,r18
    breq .Lfighter_far_402
    jmp .Lfighter_recoiling
.Lfighter_far_402:
    movw r24,r28
    clr r22
    call State
    jmp .Lfighter_recoiling
.Lfighter_air_advance:
    ldd r18,Y+3
    tst r18
    breq .Lfighter_air_age
    call FighterAirPointer
    movw r24,r26
    call AirAdvance
    mov r10,r24
    call FighterAirPointer
    adiw r26,8
    ld r18,X
    tst r18
    breq .Lfighter_air_age
    call CombatZ16_game_61
    ld r18,Z
    ldi r19,12
    tst r8
    breq 1f
    ldi r19,7
1:  mul r18,r19
    mov r17,r0
    clr r1
    ldi r18,18
    tst r8
    breq 1f
    ldi r18,20
1:  add r17,r18
    ldd r18,Y+3
    ldi r24,5
    cp r17,r18
    brsh .Lfighter_air_landing
    mov r22,r17
    clr r23
    ldi r19,15
    tst r8
    breq 1f
    ldi r19,17
1:  add r22,r19
    adc r23,r1
    ldi r24,4
    cp r22,r18
    cpc r23,r1
    brsh .Lfighter_air_landing
    ldi r24,3
.Lfighter_air_landing:
    call FighterAirPointer
    adiw r26,8
    st X,r24
.Lfighter_air_age:
    ldd r18,Y+3
    inc r18
    std Y+3,r18
    call FighterLiftFromAir
.Lfighter_recoiling:
    mov r24,r16
    call Recoiling
    tst r24
    brne .Lfighter_far_464
    jmp .Lfighter_profiled
.Lfighter_far_464:
    call FighterReactionPointer
    ldd r18,Z+11
    tst r18
    brne .Lfighter_recoil_hold
    ldi r18,3
    std Z+11,r18
    jmp .Lfighter_movement
.Lfighter_recoil_hold:
    cpi r18,3
    brne .Lfighter_recoil_step
    ldi r18,2
    std Z+11,r18
    jmp .Lfighter_movement
.Lfighter_recoil_step:
    call CombatShared11
    brne .Lfighter_recoil_attack
    std Z+10,r1
    call CombatZ16_game_131
    st Z,r1
    std Y+7,r1
    mov r24,r16
    call ProfileId
    mov r22,r24
    mov r24,r8
    call MotionProfileAt
    subi r24,3
    std Y+3,r24
    jmp .Lfighter_movement
.Lfighter_recoil_attack:
    call CombatZ16_game_131
    ld r18,Z
    tst r18
    breq .Lfighter_far_506
    jmp .Lfighter_movement
.Lfighter_far_506:
    call FighterAttackAdvance
    ldd r18,Y+7
    tst r18
    breq .Lfighter_far_510
    jmp .Lfighter_movement
.Lfighter_far_510:
    mov r18,r14
    cpi r18,255
    brne .Lfighter_far_513
    jmp .Lfighter_movement
.Lfighter_far_513:
    ldi r18,1
    std Y+7,r18
    mov r18,r14
    subi r18,-18
    call CombatZ16_game_54
    st Z,r18
    mov r22,r14
    cpi r22,3
    brlo 1f
    subi r22,3
1:  mov r24,r16
    call GainSuper
    jmp .Lfighter_movement
.Lfighter_profiled:
    movw r24,r28
    call Profiled
    tst r24
    brne .Lfighter_far_531
    jmp .Lfighter_movement
.Lfighter_far_531:
    mov r24,r16
    call ProfileId
    mov r17,r24
    mov r22,r24
    mov r24,r8
    call MotionProfileAt
    ldd r18,Y+3
    cp r18,r24
    brlo .Lfighter_profile_frame
    std Y+6,r1
    movw r24,r28
    clr r22
    call State
    jmp .Lfighter_movement
.Lfighter_profile_frame:
    inc r18
    std Y+3,r18
    mov r20,r18
    mov r22,r17
    mov r24,r8
    call MotionFrameAt
    std Y+6,r19
    mov r10,r20
    mov r12,r22
    ldd r18,Y+4
    tst r18
    breq 1f
    neg r10
1:  sbrs r12,1
    rjmp .Lfighter_profile_attack
    call FighterProjectilePointer
    ldd r18,Z+2
    tst r18
    breq .Lfighter_far_565
    jmp .Lfighter_profile_attack
.Lfighter_far_565:
    ldi r18,1
    std Z+2,r18
    ldd r18,Y+4
    std Z+3,r18
    ldi r18,255
    std Z+4,r18
    call CombatZ16_game_67
    st Z,r1
    call CombatZ16_shot_wait
    st Z,r1
    call CombatZ16_game_61
    ld r18,Z
    call CombatZ16_game_69
    st Z,r18
    ldi r18,1
    sbrc r16,0
    lsl r18
    mov r24,r18
    swap r24
    or r18,r24
    com r18
    lds r19,shot_super
    and r19,r18
    sts shot_super,r19
    com r18
    andi r18,3
    lds r19,shot_released
    or r19,r18
    sts shot_released,r19
    call CombatZ16_game_69
    ld r22,Z
    mov r24,r8
    call ShotProfile
    /* ProjectileProfile is three bytes: first22,count23,offset24. */
    ldi r18,50
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,32
    mov r18,r24
    andi r18,63
    call CombatZ16_game_67
    st Z,r18
    /* Offset is the byte cast of origin>>6, not a signed byte. */
    lsl r25
    lsl r25
    swap r24
    lsr r24
    lsr r24
    andi r24,3
    or r24,r25
    clr r25
    ldd r18,Y+4
    tst r18
    breq 1f
    neg r25
    neg r24
    sbci r25,0
1:  ld r18,Y
    ldd r19,Y+1
    add r24,r18
    adc r25,r19
    adiw r24,16
    call FighterProjectilePointer
    st Z,r24
    std Z+1,r25
.Lfighter_profile_attack:
    ldd r18,Y+2
    cpi r18,4
    brne .Lfighter_movement
    call FighterAttackAdvance
    sbrc r12,0
    rjmp .Lfighter_profile_attack_gate
    std Y+7,r1
    jmp .Lfighter_movement
.Lfighter_profile_attack_gate:
    ldd r18,Y+7
    tst r18
    brne .Lfighter_movement
    call CombatZ16_game_131
    ld r18,Z
    tst r18
    brne .Lfighter_movement
    INPUT_Z
    ldd r24,Z+4
    ldd r25,Z+5
    call AttackButton
    cpi r24,255
    breq .Lfighter_movement
    mov r13,r24
    OPP_SLOT_Z game+71,r16
    st Z,r1
    mov r22,r13
    cpi r22,3
    brlo 1f
    subi r22,3
1:  mov r24,r16
    call GainSuper
    ldi r18,1
    std Y+7,r18
    mov r18,r13
    subi r18,-12
    call CombatZ16_game_49
    ld r19,Z
    tst r19
    breq 1f
    subi r18,-6
1:    call CombatZ16_game_54
    st Z,r18
.Lfighter_movement:
    ldd r18,Y+2
    cpi r18,1
    breq .Lfighter_walk_dx
    cpi r18,4
    breq .Lfighter_motion_dx
    cpi r18,8
    breq .Lfighter_motion_dx
    cpi r18,9
    breq .Lfighter_motion_dx
    cpi r18,17
    breq .Lfighter_motion_dx
    cpi r18,18
    breq .Lfighter_motion_dx
    cpi r18,19
    breq .Lfighter_far_687
    jmp .Lfighter_guard_cleanup
.Lfighter_far_687:
.Lfighter_motion_dx:
    mov r17,r10
    rjmp .Lfighter_next_position
.Lfighter_walk_dx:
    INPUT_Z
    ld r18,Z
    clr r17
    sbrc r18,7
    subi r17,-2
    sbrc r18,6
    subi r17,2
.Lfighter_next_position:
    mov r24,r17
    clr r25
    sbrc r24,7
    com r25
    ld r18,Y
    ldd r19,Y+1
    add r24,r18
    adc r25,r19
    call Clamp
    call CombatShared22
    ldd r18,Y+2
    cpi r18,17
    brne .Lfighter_distance_guard
    ldd r18,Z+6
    tst r18
    brne .Lfighter_distance_guard
    movw r24,r14
    adiw r24,15
    cpi r24,31
    cpc r25,r1
    brsh .Lfighter_distance_guard
    ld r24,Z
    ldd r25,Z+1
    ldd r18,Y+4
    tst r18
    breq 1f
    adiw r24,16
    rjmp 2f
1:  sbiw r24,16
2:  call Clamp
    call CombatShared22
.Lfighter_distance_guard:
    tst r17
    breq .Lfighter_ground_guard
    brmi .Lfighter_distance_negative
    ldi r18,112
    cp r18,r14
    cpc r1,r15
    brlt .Lfighter_guard_cleanup
    rjmp .Lfighter_ground_guard
.Lfighter_distance_negative:
    ldi r18,lo8(-112)
    ldi r19,hi8(-112)
    cp r14,r18
    cpc r15,r19
    brlt .Lfighter_guard_cleanup
.Lfighter_ground_guard:
    ldd r18,Y+6
    tst r18
    brne .Lfighter_move_store
    call FighterOtherPointer
    ldd r18,Z+6
    tst r18
    brne .Lfighter_move_store
    movw r24,r14
    adiw r24,19
    cpi r24,39
    cpc r25,r1
    brlo .Lfighter_guard_cleanup
.Lfighter_move_store:
    st Y,r12
    std Y+1,r13
.Lfighter_guard_cleanup:
    call CombatZ16_game_131
    ld r18,Z
    tst r18
    breq .Lfighter_guard_grounded
    dec r18
    st Z,r18
    brne .Lfighter_guard_grounded
    std Y+7,r1
.Lfighter_guard_grounded:
    ldd r18,Y+2
    cpi r18,4
    brne .Lfighter_guard_clear
    ldd r18,Y+6
    tst r18
    brne .Lfighter_return
.Lfighter_guard_clear:
    call CombatZ16_game_131
    st Z,r1
.Lfighter_return:
    pop r17
    pop r15
    pop r13
    pop r12
    pop r10
    pop r29
    pop r28
    pop r16
    pop r14
    pop r8
    ret

.type FighterInputPhase,@function
FighterInputPhase:
    push r9
    push r11
    push r12
    push r13
    push r15
    push r17
    mov r9,r22
    clr r12
    movw r24,r28
    call Ready
    mov r13,r24
    call TryCustomContext
    tst r24
    breq .Linput_custom_continue
    jmp .Linput_return
.Linput_custom_continue:
    mov r24,r13
    tst r24
    breq .Linput_normal_button
    call FighterFace
    INPUT_Z
    ldd r18,Z+4
    sbrs r18,2
    rjmp .Linput_normal_button
    ld r18,Z
    andi r18,3
    ldd r19,Z+1
    andi r19,15
    or r18,r19
    brne .Linput_normal_button
    mov r24,r16
    call TryTaunt
    sub r13,r24
.Linput_normal_button:
    ldi r18,255
    mov r14,r18
    INPUT_Z
    ldd r18,Z+1
    sbrc r18,7
    rjmp .Linput_identity
    ldd r24,Z+4
    ldd r25,Z+5
    call AttackButton
    mov r14,r24
.Linput_identity:
    mov r24,r16
    call FighterIdentity
    clr r8
    tst r24
    breq 1f
    inc r8
1:  cpi r24,2
    brsh .Linput_sequence
    call CustomFlags16
    andi r18,17
    ldi r30,lo8(custom_timer)
    ldi r31,hi8(custom_timer)
    add r30,r16
    adc r31,r1
    ld r19,Z
    or r18,r19
    breq .Linput_legacy
.Linput_sequence:
    tst r9
    breq .Linput_far_100
    jmp .Linput_return
.Linput_far_100:
    INPUT_Z
    ld r22,Z
    ldd r23,Z+1
    ldd r20,Z+4
    ldd r21,Z+5
    ldd r18,Z+8
    ldd r19,Z+9
    mov r24,r16
    call SequenceControl
    jmp .Linput_return
.Linput_legacy:
    tst r9
    brne .Linput_pending_special
    INPUT_Z
    call CombatShared33
    mov r12,r24
.Linput_pending_special:
    call CombatZ16_game_52
    ld r18,Z
    tst r18
    breq .Linput_air_command
    mov r12,r18
    st Z,r1
.Linput_air_command:
    ldd r18,Y+2
    cpi r18,4
    breq .Linput_far_132
    jmp .Linput_queued
.Linput_far_132:
    call CombatZ16_game_131
    ld r18,Z
    tst r18
    breq .Linput_far_136
    jmp .Linput_queued
.Linput_far_136:
    ldd r18,Y+7
    tst r18
    breq .Linput_far_139
    jmp .Linput_queued
.Linput_far_139:
    mov r24,r16
    call Recoiling
    tst r24
    brne .Linput_air_kind
    mov r24,r16
    call ProfileId
    mov r22,r24
    mov r24,r8
    ldd r20,Y+3
    call MotionFrameAt
    sbrs r22,0
    jmp .Linput_queued
.Linput_air_kind:
    mov r18,r12
    andi r18,31
    cpi r18,17
    breq .Linput_far_156
    jmp .Linput_queued
.Linput_far_156:
    mov r24,r16
    call ProfileId
    subi r24,6
    mov r17,r24
    call FighterAirPointer
    movw r24,r26
    ldd r22,Y+3
    mov r20,r17
    ldd r18,Y+4
    mov r17,r12
    lsr r17
    lsr r17
    lsr r17
    lsr r17
    lsr r17
    push r16
    mov r16,r17
    call AirInit
    pop r16
    mov r24,r16
    call Recoiling
    tst r24
    breq .Linput_air_state
    call FighterReactionPointer
    ldd r24,Z+6
    ldd r25,Z+7
    ldi r22,lo8(170)
    ldi r23,hi8(170)
    tst r17
    breq .Linput_air_boost
    ldi r22,lo8(256)
    ldi r23,hi8(256)
    cpi r17,1
    breq .Linput_air_boost
    ldi r22,lo8(341)
    ldi r23,hi8(341)
.Linput_air_boost:
    sbrs r25,7
    rjmp 1f
    neg r23
    neg r22
    sbci r23,0
1:  add r24,r22
    adc r25,r23
    call FighterAirPointer
    ld r18,Z
    st X+,r18
    ldd r18,Z+1
    st X+,r18
    ldd r18,Z+4
    st X+,r18
    ldd r18,Z+5
    st X+,r18
    st X+,r24
    st X+,r25
    ldd r18,Z+8
    st X+,r18
    ldd r18,Z+9
    st X+,r18
    st X,r1
.Linput_air_state:
    call CombatShared16
    OPP_SLOT_Z game+71,r16
    st Z,r1
    movw r24,r28
    ldi r22,18
    call State
    mov r24,r16
    ldi r22,6
    call GainSuper
    mov r24,r16
    ldi r22,VOICE_TATSU
    call Voice
.Linput_queued:
    clr r15
    movw r24,r28
    call IsNormal
    tst r24
    breq 1f
    call CombatZ16_game_59
    ld r15,Z
1:    call CombatZ16_game_59
    st Z,r1
    clr r11
    movw r24,r28
    call IsNormal
    tst r24
    breq .Linput_eligible
    mov r24,r16
    call NormalId
    mov r22,r24
    mov r24,r8
    ldd r20,Y+3
    mov r18,r14
    call NormalChainCancelable
    mov r11,r24
.Linput_eligible:
    tst r13
    brne .Linput_cancel_gate
    mov r24,r16
    call Cancelable
    tst r24
    brne .Linput_cancel_gate
    mov r18,r11
    or r18,r15
    brne .Linput_far_269
    jmp .Linput_return
.Linput_far_269:
.Linput_cancel_gate:
    tst r13
    brne .Linput_projectile_cancel
    mov r24,r16
    call Cancelable
    tst r24
    brne .Linput_projectile_cancel
    clr r12
.Linput_projectile_cancel:
    tst r13
    brne .Linput_choose_command
    mov r18,r12
    andi r18,31
    cpi r18,8
    brne .Linput_choose_command
    call FighterProjectilePointer
    ldd r18,Z+2
    tst r18
    breq .Linput_choose_command
    clr r12
.Linput_choose_command:
    tst r12
    brne .Linput_far_292
    jmp .Linput_choose_queued
.Linput_far_292:
    mov r18,r12
    andi r18,31
    cpi r18,8
    brne .Linput_start_command
    call FighterProjectilePointer
    ldd r18,Z+2
    tst r18
    breq .Linput_far_300
    jmp .Linput_choose_queued
.Linput_far_300:
.Linput_start_command:
    OPP_SLOT_Z game+71,r16
    st Z,r1
    call CombatShared16
    call FighterFace
    mov r22,r12
    andi r22,31
    movw r24,r28
    call State
    ldd r18,Y+2
    cpi r18,23
    brne .Linput_far_319
    jmp .Linput_return
.Linput_far_319:
    cpi r18,19
    brne .Linput_command_gain
    call CombatZ16_game_61
    ld r24,Z
    call FighterModulo3
    inc r24
    ldi r18,48
    mul r24,r18
    mov r18,r0
    clr r1
    call CombatZ16_game_135
    ld r19,Z
    sub r19,r18
    st Z,r19
    rjmp .Linput_command_voice
.Linput_command_gain:
    ldi r22,6
    cpi r18,8
    brne 1f
    ldi r22,4
    rjmp 2f
1:  cpi r18,9
    brne 2f
    ldi r22,9
2:  mov r24,r16
    call GainSuper
.Linput_command_voice:
    ldd r18,Y+2
    ldi r22,VOICE_SUPER
    cpi r18,19
    breq 1f
    ldi r22,VOICE_FIREBALL
    cpi r18,8
    breq 1f
    ldi r22,VOICE_UPPERCUT
    cpi r18,9
    breq 1f
    ldi r22,VOICE_TATSU
1:  mov r24,r16
    call Voice
    jmp .Linput_return
.Linput_choose_queued:
    tst r15
    breq .Linput_choose_manual
    OPP_SLOT_Z game+71,r16
    st Z,r1
    dec r15
    call CombatZ16_game_54
    st Z,r15
    mov r24,r15
    call FighterModulo6
    mov r17,r24
    cpi r24,3
    brlo 1f
    subi r24,3
1:  mov r22,r24
    mov r24,r16
    call GainSuper
    ldi r22,2
    mov r18,r15
    cpi r18,6
    brlo 1f
    ldi r22,11
1:  cpi r17,3
    brlo 1f
    inc r22
1:  movw r24,r28
    call State
    jmp .Linput_return
.Linput_choose_manual:
    mov r18,r13
    or r18,r11
    brne .Linput_far_392
    jmp .Linput_return
.Linput_far_392:
    tst r13
    breq .Linput_choose_button
    INPUT_Z
    ld r18,Z
    sbrs r18,4
    rjmp .Linput_choose_button
    movw r24,r28
    ldi r22,4
    call State
    call FighterReactionPointer
    std Z+10,r1
    INPUT_Z
    ld r18,Z
    clr r19
    sbrc r18,7
    subi r19,-2
    sbrc r18,6
    subi r19,2
    call CombatZ16_game_49
    st Z,r19
    jmp .Linput_return
.Linput_choose_button:
    mov r18,r14
    cpi r18,255
    breq .Linput_choose_posture
    INPUT_Z
    ld r18,Z
    clr r17
    sbrc r18,5
    ldi r17,6
    mov r18,r14
    add r18,r17
    tst r11
    breq .Linput_start_normal
    inc r18
    call CombatZ16_game_59
    st Z,r18
    jmp .Linput_return
.Linput_start_normal:
    OPP_SLOT_Z game+71,r16
    st Z,r1
    call CombatZ16_game_54
    st Z,r18
    mov r22,r14
    cpi r22,3
    brlo 1f
    subi r22,3
1:  mov r24,r16
    call GainSuper
    ldi r22,2
    tst r17
    breq 1f
    ldi r22,11
1:  mov r18,r14
    cpi r18,3
    brlo 1f
    inc r22
1:  movw r24,r28
    call State
    jmp .Linput_return
.Linput_choose_posture:
    INPUT_Z
    ld r18,Z
    ldi r22,10
    sbrc r18,5
    rjmp .Linput_posture
    clr r22
    mov r19,r18
    lsl r18
    eor r18,r19
    sbrc r18,7
    inc r22
.Linput_posture:
    ldd r18,Y+2
    cp r18,r22
    breq .Linput_return
    movw r24,r28
    call State
.Linput_return:
    pop r17
    pop r15
    pop r13
    pop r12
    pop r11
    pop r9
    ret
.type FighterFace,@function
FighterFace:
    call FighterOtherPointer
    ld r22,Z
    ldd r23,Z+1
    ld r24,Y
    ldd r25,Y+1
    clr r18
    cp r22,r24
    cpc r23,r25
    brge 1f
    inc r18
1:  std Y+4,r18
    ret
.type FighterOtherPointer,@function
FighterOtherPointer:
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrs r16,0
    adiw r30,10
    ret
.type FighterReactionPointer,@function
FighterReactionPointer:
    ldi r18,14
    mul r16,r18
    call CombatShared2
    ret
.type FighterAirPointer,@function
FighterAirPointer:
    ldi r18,9
    mul r16,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(game+83))
    sbci r27,hi8(-(game+83))
    ret
.type FighterProjectilePointer,@function
FighterProjectilePointer:
    ldi r18,5
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+29))
    sbci r31,hi8(-(game+29))
    ret
.type FighterModulo3,@function
FighterModulo3:
    ldi r18,171
    mul r24,r18
    mov r18,r1
    lsr r18
    clr r1
    mov r19,r18
    lsl r18
    add r18,r19
    sub r24,r18
    ret
.type FighterModulo6,@function
FighterModulo6:
    ldi r18,171
    mul r24,r18
    mov r18,r1
    lsr r18
    lsr r18
    clr r1
    mov r19,r18
    lsl r18
    add r18,r19
    lsl r18
    sub r24,r18
    ret

/* Called only for G_JUMP. r13 is a private phase temporary. */
.type FighterAttackAdvance,@function
FighterAttackAdvance:
    ldd r18,Y+7
    tst r18
    breq 1f
    cpi r18,255
    breq 1f
    inc r18
    std Y+7,r18
    mov r13,r18
    mov r24,r16
    call NormalId
    mov r22,r24
    mov r24,r8
    call NormalMoveAt
    cpi r25,254
    brsh 1f
    inc r25
    cp r25,r13
    brsh 1f
    ldi r18,255
    std Y+7,r18
1:  ret
/* Preserve the AVR int16 addition and arithmetic shift before dividing;
 * casting the signed quotient to the lift byte happens only at the end. */
.type FighterLiftFromAir,@function
.global FighterLiftFromAir
FighterLiftFromAir:
    call FighterAirPointer
    ld r24,X+
    ld r25,X
    subi r24,lo8(-255)
    sbci r25,hi8(-255)
    mov r24,r25
    clr r25
    sbrc r24,7
    com r25
    movw r22,r24
    call CombatShared0
    add r24,r22
    adc r25,r23
    adiw r24,3
    /* |5*x+3|<=638. floor(n*37/256) differs from n/7 by at
     * most one in this domain; q*7>n supplies the exact correction. */
    clr r19
    sbrs r25,7
    rjmp .Lair_lift_positive
    ldi r19,1
    neg r25
    neg r24
    sbci r25,0
.Lair_lift_positive:
    movw r26,r24
    ldi r18,37
    mul r24,r18
    movw r20,r0
    mul r25,r18
    add r21,r0
    clr r1
    ldi r18,7
    mul r21,r18
    movw r22,r0
    clr r1
    cp r26,r22
    cpc r27,r23
    brsh .Lair_lift_correct
    dec r21
.Lair_lift_correct:
    mov r24,r21
    tst r19
    breq .Lair_lift_store
    neg r24
.Lair_lift_store:
    std Y+6,r24
    ret

FUNC SuperProfileAt
    ldi r18,6
    mul r24,r18
    movw r26,r0
    clr r1
    add r26,r22
    adc r27,r1
    movw r22,r26
    lsl r26
    rol r27
    add r22,r26
    adc r23,r27
    subi r22,lo8(-(L_FT_super_profiles))
    sbci r23,hi8(-(L_FT_super_profiles))
    ldi r24,lo8(walk_cache+176)
    ldi r25,hi8(walk_cache+176)
    ldi r20,3
    call FighterTableRead
    lds r22,walk_cache+176
    lds r23,walk_cache+177
    lds r24,walk_cache+178
    ret


.global FighterOtherPointer

.global FighterReactionPointer
