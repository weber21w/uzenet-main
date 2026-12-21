/* GPL-3.0-or-later. Public pose selection and original idle script.
 * All coordinates and precedence match the C game. Selected-bank bases are
 * used for throws and sequenced fighters; legacy fallback poses retain their
 * historical raw style*32+step numbering. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "pose_counts.h"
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
.section .progmem.roll_poses,"a",@progbits
.balign 2
RecoveryRollPoses:
    .byte 129,132,101,104,103,102,101
.balign 2
FUNC IdlePose
    push r14
    push r15
    push r16
    push r17
    mov r16,r22
    clr r17
    clr r25
    call CombatShared0
    lsl r24
    rol r25
    subi r24,lo8(-(L_FT_idle_frames))
    sbci r25,hi8(-(L_FT_idle_frames))
    movw r14,r24
.Lidle_pose_loop:
    movw r22,r14
    ldi r24,lo8(walk_cache+176)
    ldi r25,hi8(walk_cache+176)
    ldi r20,2
    call FighterTableRead
    cpi r17,3
    breq .Lidle_pose_done
    lds r18,walk_cache+176
    cp r16,r18
    brlo .Lidle_pose_done
    sub r16,r18
    inc r17
    ldi r18,2
    add r14,r18
    adc r15,r1
    rjmp .Lidle_pose_loop
.Lidle_pose_done:
    lds r24,walk_cache+177
    pop r17
    jmp CombatRestore5
FUNC GamePose
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    lds r18,presentation_mode
    cpi r18,1
    breq .Lpose_presentation
    cpi r18,2
    brne .Lpose_actor
    ldi r18,1
    tst r16
    breq 1f
    lsl r18
1:  lds r19,presentation_mask
    and r18,r19
    breq .Lpose_actor
.Lpose_presentation:
    mov r26,r16
    lsl r26
    ldi r30,lo8(presentation_pose)
    ldi r31,hi8(presentation_pose)
    add r30,r26
    adc r31,r1
    ld r24,Z
    ldd r25,Z+1
    jmp .Lpose_return
.Lpose_actor:
    mov r24,r16
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    sbrc r16,0
    adiw r28,10
    ldd r18,Y+2
    cpi r18,20
    breq .Lpose_throw
    cpi r18,21
    breq .Lpose_throw
    cpi r18,22
    brne .Lpose_identity
.Lpose_throw:
    cpi r18,21
    brne .Lpose_throw_age
    ldd r24,Y+3
    cpi r24,255
    brne .Lpose_throw_age
    lds r24,command_victim_pose
    lds r25,command_victim_pose+1
    jmp .Lpose_return
.Lpose_throw_age:
    cpi r18,20
    brne 1f
    mov r24,r16
    call SequenceAge
    rjmp 2f
1:  ldd r24,Y+3
    clr r25
2:  ldd r18,Y+2
    cpi r18,22
    brne .Lpose_thrown
    mov r22,r24
    mov r24,r16
    call DizzyPose
    rjmp .Lpose_selected
.Lpose_thrown:
    cpi r18,21
    brne .Lpose_throw_frame
    mov r22,r24
    mov r24,r16
    call ThrownPose
    rjmp .Lpose_selected
.Lpose_throw_frame:
    lds r18,game+144
    sbrs r18,6
    rjmp .Lpose_ground_throw_frame
    call CombatShared1
    ld r24,Z
    rjmp .Lpose_selected
.Lpose_ground_throw_frame:
    mov r18,r24
    or r18,r25
    breq 1f
    sbiw r24,1
1:  movw r22,r24
    mov r24,r16
    call ThrowAt
    mov r24,r18
    rjmp .Lpose_selected
.Lpose_identity:
    mov r24,r16
    call FighterIdentity
    cpi r24,2
    brsh .Lpose_sequence
    call CustomFlags16
    sbrs r18,2
    rjmp .Lpose_legacy
.Lpose_sequence:
    mov r24,r16
    call SequenceCurrent
    mov r24,r18
.Lpose_selected:
    call PoseSelectedBase
    jmp .Lpose_add_base
.Lpose_legacy:
    mov r17,r24
    call PoseSelectedBase
    call CombatZ16_game_131
    ld r18,Z
    tst r18
    breq .Lpose_recoiling
    ldi r22,19
    ldi r20,1
    jmp .Lpose_reaction
.Lpose_recoiling:
    ldd r18,Y+2
    cpi r18,4
    brne .Lpose_hit
    call PoseReactionPointer
    ldd r18,Z+10
    cpi r18,4
    brne .Lpose_roll
    ldd r18,Y+7
    tst r18
    breq .Lpose_air_recoil
    cpi r18,255
    brne .Lpose_roll
.Lpose_air_recoil:
    ldi r22,19
    rjmp .Lpose_hit_age
.Lpose_hit:
    cpi r18,5
    brne .Lpose_roll
    call PoseReactionPointer
    ldd r22,Z+13
.Lpose_hit_age:
    call CombatZ16_game_133
    ld r20,Z
    jmp .Lpose_reaction
.Lpose_roll:
    ldd r18,Y+2
    cpi r18,23
    brne .Lpose_super
    ldd r18,Y+3
    tst r18
    breq 1f
    dec r18
1:    call CombatZ16_game_61
    ld r19,Z
    ldi r20,12
    mul r19,r20
    mov r20,r0
    clr r1
    subi r20,-21
    cp r18,r20
    brsh .Lpose_roll_recovery
    clr r24
    cpi r18,8
    brlo .Lpose_roll_lookup
    inc r24
    cpi r18,14
    brlo .Lpose_roll_lookup
    inc r24
    cpi r18,18
    brlo .Lpose_roll_lookup
    mov r24,r18
    subi r24,18
    ldi r19,171
    mul r24,r19
    mov r24,r1
    clr r1
    lsr r24
    andi r24,3
    subi r24,-3
.Lpose_roll_lookup:
    ldi r30,lo8(RecoveryRollPoses)
    ldi r31,hi8(RecoveryRollPoses)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    jmp .Lpose_add_base
.Lpose_roll_recovery:
    mov r22,r20
    clr r23
    subi r22,lo8(-5)
    sbci r23,hi8(-5)
    clr r19
    cp r18,r22
    cpc r19,r23
    ldi r24,116
    brlo .Lpose_roll_recovery_ready
    ldi r24,134
.Lpose_roll_recovery_ready:
    jmp .Lpose_add_base
.Lpose_super:
    cpi r18,19
    brne .Lpose_air_tatsu
    ldi r26,5
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_frame))
    sbci r31,hi8(-(super_frame))
    ld r24,Z
    jmp .Lpose_add_base
.Lpose_air_tatsu:
    cpi r18,18
    brne .Lpose_normals
    call CombatZ16_game_61
    ld r22,Z
    ldd r20,Y+3
    ldi r26,9
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+91))
    sbci r31,hi8(-(game+91))
    ld r18,Z
    mov r24,r17
    call AirFrameAt
    mov r24,r19
    jmp .Lpose_add_base
.Lpose_normals:
    movw r24,r28
    call IsNormal
    tst r24
    brne .Lpose_normal_frame
    movw r24,r28
    call AirAttack
    tst r24
    breq .Lpose_guard_fall
.Lpose_normal_frame:
    mov r24,r16
    call FighterFrame
    jmp .Lpose_add_base
.Lpose_guard_fall:
    ldd r18,Y+2
    ldi r22,0
    cpi r18,6
    breq .Lpose_fixed_reaction
    inc r22
    cpi r18,13
    breq .Lpose_fixed_reaction
    ldi r22,8
    cpi r18,16
    breq .Lpose_rise
    cpi r18,14
    breq .Lpose_fall
    cpi r18,15
    breq .Lpose_downed
    cpi r18,10
    brne .Lpose_ko
    ldi r24,5
    jmp .Lpose_add_base
.Lpose_fixed_reaction:
    ldi r20,1
    rjmp .Lpose_reaction
.Lpose_rise:
    ldd r18,Y+3
    ldi r20,30
    sub r20,r18
    rjmp .Lpose_reaction
.Lpose_fall:
    ldd r20,Y+3
    call PoseReactionPointer
    ldd r22,Z+13
    rjmp .Lpose_reaction
.Lpose_downed:
    ldi r20,1
    call PoseReactionPointer
    ldd r22,Z+13
    rjmp .Lpose_reaction
.Lpose_ko:
    cpi r18,7
    brne .Lpose_profiled
    call PoseReactionPointer
    ldd r22,Z+13
    ldd r18,Z+11
    ldi r20,1
    cpi r18,2
    brsh .Lpose_reaction
    ldd r20,Y+3
.Lpose_reaction:
    mov r24,r17
    call ReactionFrameAt
    mov r24,r23
    rjmp .Lpose_add_base
.Lpose_profiled:
    movw r24,r28
    call Profiled
    tst r24
    breq .Lpose_idle
    mov r24,r16
    call ProfileId
    mov r22,r24
    mov r24,r17
    ldd r20,Y+3
    call MotionFrameAt
    mov r24,r18
    rjmp .Lpose_add_base
.Lpose_idle:
    ldd r18,Y+2
    tst r18
    brne .Lpose_fallback
    mov r24,r17
    ldd r22,Y+3
    call IdlePose
    rjmp .Lpose_add_base
.Lpose_fallback:
    ldi r24,30
    cpi r18,1
    brne .Lpose_fallback_style
    lds r24,game+20
    lds r25,game+21
    ldi r22,5
    clr r23
    call __udivmodhi4
    mov r24,r22
    andi r24,3
.Lpose_fallback_style:
    tst r17
    breq 1f
    subi r24,-32
1:  clr r25
    rjmp .Lpose_return
.Lpose_add_base:
    clr r25
    add r24,r14
    adc r25,r15
.Lpose_return:
    jmp CombatRestore0
.type PoseSelectedBase,@function
PoseSelectedBase:
    ldi r26,18
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(walk_cache+200))
    sbci r31,hi8(-(walk_cache+200))
    ld r14,Z
    ldd r15,Z+1
    ret
.type PoseReactionPointer,@function
PoseReactionPointer:
    ldi r26,14
    mul r16,r26
    call CombatShared2
    ret
