/* Exact foreground instruction sharing; call/ret preserve SREG.
 * No extra mutable state or interrupt masking. Maximum extra stack:2 bytes. */
.section .text.CombatShared0,"ax",@progbits
.global CombatShared0
.type CombatShared0,@function
CombatShared0:
    lsl r24
    rol r25
    lsl r24
    rol r25
    ret
.size CombatShared0,.-CombatShared0

.section .text.CombatShared1,"ax",@progbits
.global CombatShared1
.type CombatShared1,@function
CombatShared1:
    ldi r18,5
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_frame))
    sbci r31,hi8(-(super_frame))
    ret
.size CombatShared1,.-CombatShared1

.section .text.CombatShared2,"ax",@progbits
.global CombatShared2
.type CombatShared2,@function
CombatShared2:
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+103))
    sbci r31,hi8(-(game+103))
    ret
.size CombatShared2,.-CombatShared2

.section .text.CombatShared3,"ax",@progbits
.global CombatShared3
.type CombatShared3,@function
CombatShared3:
    clr r21
    mul r24,r18
    mov r20,r1
    mul r25,r18
    movw r22,r0
    add r22,r20
    adc r23,r21
    mul r24,r19
    add r22,r0
    adc r23,r1
    mul r25,r19
    add r23,r0
    adc r21,r1
    clr r1
    mov r24,r23
    mov r25,r21
    ret
.size CombatShared3,.-CombatShared3

.section .text.CombatShared4,"ax",@progbits
.global CombatShared4
.type CombatShared4,@function
CombatShared4:
    add r22,r26
    adc r23,r27
    adc r24,r1
    adc r25,r1
    ret
.size CombatShared4,.-CombatShared4

.section .text.CombatShared5,"ax",@progbits
.global CombatShared5
.type CombatShared5,@function
CombatShared5:
    mul r24,r18
    mov r24,r0
    clr r1
    subi r24,-89
    sts game+58,r24
    ret
.size CombatShared5,.-CombatShared5

.section .text.CombatShared6,"ax",@progbits
.global CombatShared6
.type CombatShared6,@function
CombatShared6:
    ld r18,Z
    ldd r19,Z+1
    or r18,r19
    ldd r19,Z+2
    or r18,r19
    ldd r19,Z+3
    or r18,r19
    ret
.size CombatShared6,.-CombatShared6

.section .text.CombatZ16_game_54,"ax",@progbits
.global CombatZ16_game_54
.type CombatZ16_game_54,@function
CombatZ16_game_54:
    ldi r30,lo8(game+54)
    ldi r31,hi8(game+54)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_54,.-CombatZ16_game_54

.section .text.CombatZ16_game_59,"ax",@progbits
.global CombatZ16_game_59
.type CombatZ16_game_59,@function
CombatZ16_game_59:
    ldi r30,lo8(game+59)
    ldi r31,hi8(game+59)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_59,.-CombatZ16_game_59

.section .text.CombatZ16_game_52,"ax",@progbits
.global CombatZ16_game_52
.type CombatZ16_game_52,@function
CombatZ16_game_52:
    ldi r30,lo8(game+52)
    ldi r31,hi8(game+52)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_52,.-CombatZ16_game_52

.section .text.CombatZ16_game_135,"ax",@progbits
.global CombatZ16_game_135
.type CombatZ16_game_135,@function
CombatZ16_game_135:
    ldi r30,lo8(game+135)
    ldi r31,hi8(game+135)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_135,.-CombatZ16_game_135

.section .text.CombatZ16_game_49,"ax",@progbits
.global CombatZ16_game_49
.type CombatZ16_game_49,@function
CombatZ16_game_49:
    ldi r30,lo8(game+49)
    ldi r31,hi8(game+49)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_49,.-CombatZ16_game_49

.section .text.CombatZ16_game_sfx,"ax",@progbits
.global CombatZ16_game_sfx
.type CombatZ16_game_sfx,@function
CombatZ16_game_sfx:
    ldi r30,lo8(game_sfx)
    ldi r31,hi8(game_sfx)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_sfx,.-CombatZ16_game_sfx

.section .text.CombatZ16_sequence_air_bias,"ax",@progbits
.global CombatZ16_sequence_air_bias
.type CombatZ16_sequence_air_bias,@function
CombatZ16_sequence_air_bias:
    ldi r30,lo8(sequence_air_bias)
    ldi r31,hi8(sequence_air_bias)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_sequence_air_bias,.-CombatZ16_sequence_air_bias

.section .text.CombatZ16_sequence_move,"ax",@progbits
.global CombatZ16_sequence_move
.type CombatZ16_sequence_move,@function
CombatZ16_sequence_move:
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_sequence_move,.-CombatZ16_sequence_move

.section .text.CombatZ16_game_61,"ax",@progbits
.global CombatZ16_game_61
.type CombatZ16_game_61,@function
CombatZ16_game_61:
    ldi r30,lo8(game+61)
    ldi r31,hi8(game+61)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_61,.-CombatZ16_game_61

.section .text.CombatZ16_game_69,"ax",@progbits
.global CombatZ16_game_69
.type CombatZ16_game_69,@function
CombatZ16_game_69:
    ldi r30,lo8(game+69)
    ldi r31,hi8(game+69)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_69,.-CombatZ16_game_69

.section .text.CombatZ16_game_67,"ax",@progbits
.global CombatZ16_game_67
.type CombatZ16_game_67,@function
CombatZ16_game_67:
    ldi r30,lo8(game+67)
    ldi r31,hi8(game+67)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_67,.-CombatZ16_game_67

.section .text.CombatZ16_shot_wait,"ax",@progbits
.global CombatZ16_shot_wait
.type CombatZ16_shot_wait,@function
CombatZ16_shot_wait:
    ldi r30,lo8(shot_wait)
    ldi r31,hi8(shot_wait)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_shot_wait,.-CombatZ16_shot_wait

.section .text.CombatZ16_game_133,"ax",@progbits
.global CombatZ16_game_133
.type CombatZ16_game_133,@function
CombatZ16_game_133:
    ldi r30,lo8(game+133)
    ldi r31,hi8(game+133)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_133,.-CombatZ16_game_133

.section .text.CombatZ16_game_131,"ax",@progbits
.global CombatZ16_game_131
.type CombatZ16_game_131,@function
CombatZ16_game_131:
    ldi r30,lo8(game+131)
    ldi r31,hi8(game+131)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_131,.-CombatZ16_game_131

.section .text.CombatZ16_game_137,"ax",@progbits
.global CombatZ16_game_137
.type CombatZ16_game_137,@function
CombatZ16_game_137:
    ldi r30,lo8(game+137)
    ldi r31,hi8(game+137)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_137,.-CombatZ16_game_137

.section .text.CombatZ16_game_139,"ax",@progbits
.global CombatZ16_game_139
.type CombatZ16_game_139,@function
CombatZ16_game_139:
    ldi r30,lo8(game+139)
    ldi r31,hi8(game+139)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_game_139,.-CombatZ16_game_139

.section .text.CombatZ16_walk_cache_35,"ax",@progbits
.global CombatZ16_walk_cache_35
.type CombatZ16_walk_cache_35,@function
CombatZ16_walk_cache_35:
    ldi r30,lo8(walk_cache+35)
    ldi r31,hi8(walk_cache+35)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_walk_cache_35,.-CombatZ16_walk_cache_35

.section .text.CombatZ16_walk_cache_41,"ax",@progbits
.global CombatZ16_walk_cache_41
.type CombatZ16_walk_cache_41,@function
CombatZ16_walk_cache_41:
    ldi r30,lo8(walk_cache+41)
    ldi r31,hi8(walk_cache+41)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_walk_cache_41,.-CombatZ16_walk_cache_41

.section .text.CombatZ16_roll_buffer,"ax",@progbits
.global CombatZ16_roll_buffer
.type CombatZ16_roll_buffer,@function
CombatZ16_roll_buffer:
    ldi r30,lo8(roll_buffer)
    ldi r31,hi8(roll_buffer)
    add r30,r16
    adc r31,r1
    ret
.size CombatZ16_roll_buffer,.-CombatZ16_roll_buffer

.section .text.CombatRestore0,"ax",@progbits
.global CombatRestore0
.type CombatRestore0,@function
CombatRestore0:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size CombatRestore0,.-CombatRestore0

.section .text.CombatRestore1,"ax",@progbits
.global CombatRestore1
.type CombatRestore1,@function
CombatRestore1:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    ret
.size CombatRestore1,.-CombatRestore1

.section .text.CombatRestore2,"ax",@progbits
.global CombatRestore2
.type CombatRestore2,@function
CombatRestore2:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    ret
.size CombatRestore2,.-CombatRestore2

.section .text.CombatRestore3,"ax",@progbits
.global CombatRestore3
.type CombatRestore3,@function
CombatRestore3:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r12
    ret
.size CombatRestore3,.-CombatRestore3

.section .text.CombatRestore4,"ax",@progbits
.global CombatRestore4
.type CombatRestore4,@function
CombatRestore4:
    pop r29
    pop r28
    pop r16
    ret
.size CombatRestore4,.-CombatRestore4

.section .text.CombatRestore5,"ax",@progbits
.global CombatRestore5
.type CombatRestore5,@function
CombatRestore5:
    pop r16
    pop r15
    pop r14
    ret
.size CombatRestore5,.-CombatRestore5

.section .text.CombatShared7,"ax",@progbits
.global CombatShared7
.type CombatShared7,@function
CombatShared7:
    ldd r19,Y+1
    add r24,r18
    adc r25,r19
    call Clamp
    st Y,r24
    std Y+1,r25
    ret
.size CombatShared7,.-CombatShared7

.section .text.CombatShared8,"ax",@progbits
.global CombatShared8
.type CombatShared8,@function
CombatShared8:
    call CombatShared0
    call CombatShared0
    lsl r24
    rol r25
    ret
.size CombatShared8,.-CombatShared8

.section .text.CombatShared9,"ax",@progbits
.global CombatShared9
.type CombatShared9,@function
CombatShared9:
    ldi r18,3
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(sequence_action))
    sbci r31,hi8(-(sequence_action))
    ret
.size CombatShared9,.-CombatShared9

.section .text.CombatShared10,"ax",@progbits
.global CombatShared10
.type CombatShared10,@function
CombatShared10:
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r16
    adc r31,r1
    ret
.size CombatShared10,.-CombatShared10

.section .text.CombatShared11,"ax",@progbits
.global CombatShared11
.type CombatShared11,@function
CombatShared11:
    mov r24,r16
    call StepReaction
    call FighterReactionPointer
    call CombatShared6
    ret
.size CombatShared11,.-CombatShared11

.section .text.CombatShared12,"ax",@progbits
.global CombatShared12
.type CombatShared12,@function
CombatShared12:
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+83))
    sbci r31,hi8(-(game+83))
    ret
.size CombatShared12,.-CombatShared12

.section .text.CombatShared13,"ax",@progbits
.global CombatShared13
.type CombatShared13,@function
CombatShared13:
    call ShapeActor
    movw r24,r26
    call AirAttack
    tst r24
    ret
.size CombatShared13,.-CombatShared13

.section .text.CombatShared14,"ax",@progbits
.global CombatShared14
.type CombatShared14,@function
CombatShared14:
    ldi r26,10
    mul r17,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
.size CombatShared14,.-CombatShared14

.section .text.CombatShared15,"ax",@progbits
.global CombatShared15
.type CombatShared15,@function
CombatShared15:
    lds r10,game+10
    lds r11,game+11
    lds r18,game
    lds r19,game+1
    sub r10,r18
    sbc r11,r19
    ret
.size CombatShared15,.-CombatShared15

.section .text.CombatShared16,"ax",@progbits
.global CombatShared16
.type CombatShared16,@function
CombatShared16:
    mov r24,r12
    lsr r24
    lsr r24
    lsr r24
    lsr r24
    lsr r24
    call CombatZ16_game_61
    st Z,r24
    ret
.size CombatShared16,.-CombatShared16

.section .text.CombatShared17,"ax",@progbits
.global CombatShared17
.type CombatShared17,@function
CombatShared17:
    lsl r22
    rol r23
    lsl r22
    rol r23
    ret
.size CombatShared17,.-CombatShared17

.section .text.CombatShared18,"ax",@progbits
.global CombatShared18
.type CombatShared18,@function
CombatShared18:
    ld r22,Z+
    ld r23,Z+
    ld r24,Z+
    ld r25,Z
    ret
.size CombatShared18,.-CombatShared18

.section .text.CombatShared19,"ax",@progbits
.global CombatShared19
.type CombatShared19,@function
CombatShared19:
    mul r24,r18
    movw r22,r0
    mul r25,r18
    add r23,r0
    clr r1
    ret
.size CombatShared19,.-CombatShared19

.section .text.CombatShared20,"ax",@progbits
.global CombatShared20
.type CombatShared20,@function
CombatShared20:
    call CombatZ16_game_69
    ld r22,Z
    mov r24,r16
    ldi r20,19
    call SequenceShotWord
    movw r14,r24
    ret
.size CombatShared20,.-CombatShared20

.section .text.CombatShared21,"ax",@progbits
.global CombatShared21
.type CombatShared21,@function
CombatShared21:
    mov r24,r16
    call FighterIdentity
    mov r7,r24
    call CombatZ16_game_69
    ld r22,Z
    cpi r24,2
    ret
.size CombatShared21,.-CombatShared21

.section .text.CombatShared22,"ax",@progbits
.global CombatShared22
.type CombatShared22,@function
CombatShared22:
    movw r12,r24
    call FighterOtherPointer
    ld r18,Z
    ldd r19,Z+1
    movw r14,r12
    sub r14,r18
    sbc r15,r19
    ret
.size CombatShared22,.-CombatShared22

.section .text.CombatShared23,"ax",@progbits
.global CombatShared23
.type CombatShared23,@function
CombatShared23:
    call AirStepContext
    movw r30,r14
    ld r18,Z
    ldd r19,Z+1
    ret
.size CombatShared23,.-CombatShared23

.section .text.CombatShared24,"ax",@progbits
.global CombatShared24
.type CombatShared24,@function
CombatShared24:
    mov r24,r16
    call GameActor
    adiw r26,4
    ld r18,X
    ret
.size CombatShared24,.-CombatShared24

.section .text.CombatShared25,"ax",@progbits
.global CombatShared25
.type CombatShared25,@function
CombatShared25:
    ldi r30,lo8(walk_cache+COMBAT_CUSTOM_OFFSET)
    ldi r31,hi8(walk_cache+COMBAT_CUSTOM_OFFSET)
    add r30,r24
    adc r31,r1
    add r30,r24
    adc r31,r1
    ld r26,Z
    ldd r27,Z+1
    ret
.size CombatShared25,.-CombatShared25

.section .text.CombatShared26,"ax",@progbits
.global CombatShared26
.type CombatShared26,@function
CombatShared26:
    add r18,r20
    adc r19,r21
    mov r24,r19
    swap r24
    lsr r24
    andi r24,7
    andi r19,31
    ret
.size CombatShared26,.-CombatShared26

.section .text.CombatShared27,"ax",@progbits
.global CombatShared27
.type CombatShared27,@function
CombatShared27:
    mov r24,r14
    andi r24,31
    clr r25
    subi r24,lo8(-(L_FT_impact_low_health))
    sbci r25,hi8(-(L_FT_impact_low_health))
    call ImpactByte
    ret
.size CombatShared27,.-CombatShared27

.section .text.CombatShared28,"ax",@progbits
.global CombatShared28
.type CombatShared28,@function
CombatShared28:
    mov r24,r16
    call CollisionLift
    mov r21,r24
    mov r22,r25
    clr r20
    clr r23
    ret
.size CombatShared28,.-CombatShared28

.section .text.CombatShared29,"ax",@progbits
.global CombatShared29
.type CombatShared29,@function
CombatShared29:
    movw r30,r2
    add r30,r17
    adc r31,r1
    add r30,r17
    adc r31,r1
    ld r14,Z+
    ld r15,Z
    ret
.size CombatShared29,.-CombatShared29

.section .text.CombatShared30,"ax",@progbits
.global CombatShared30
.type CombatShared30,@function
CombatShared30:
    mov r16,r24
    ldi r17,1
    eor r17,r24
    movw r10,r22
    movw r12,r20
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    ret
.size CombatShared30,.-CombatShared30

.section .text.CombatShared31,"ax",@progbits
.global CombatShared31
.type CombatShared31,@function
CombatShared31:
    mov r24,r17
    call GamePose
    sts command_victim_pose,r24
    sts command_victim_pose+1,r25
    ret
.size CombatShared31,.-CombatShared31

.section .text.CombatShared32,"ax",@progbits
.global CombatShared32
.type CombatShared32,@function
CombatShared32:
    mov r24,r16
    call SuperAdvance
    call CombatShared1
    ldd r18,Z+1
    std Y+6,r18
    ret
.size CombatShared32,.-CombatShared32

.section .text.CombatShared33,"ax",@progbits
.global CombatShared33
.type CombatShared33,@function
CombatShared33:
    ld r22,Z
    ldd r23,Z+1
    ldd r20,Z+8
    ldd r21,Z+9
    mov r24,r16
    call Command
    ret
.size CombatShared33,.-CombatShared33
