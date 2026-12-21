/* GPL-3.0-or-later. Hand-written sequence entry/completion.
 * Saved: input4:5,edge6:7,events8:9,move10,button/rapid11,
 * hyakki12,air13,jumping/gain14,command/voice15,slot16,id17,Y=actor.
 * No interrupt masking, SP commits or persistent scratch allocations. */
#include <avr/io.h>
#include "voice_event_ids.h"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
.macro PTRINDEX lo,hi,address,index
    ldi \lo,lo8(\address)
    ldi \hi,hi8(\address)
    add \lo,\index
    adc \hi,r1
.endm
.macro MOVE_RET label
    jmp \label
.endm
FUNC SequenceControl
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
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
    movw r4,r22
    movw r6,r20
    movw r8,r18
    call GameActor
    movw r28,r26
    clr r14
    ldd r24,Y+2
    cpi r24,19
    brne 1f
    call SequenceMoveByte
    subi r24,4
    cpi r24,2
    brsh 1f
    inc r14
1:  ldi r24,255
    mov r15,r24
    tst r16
    breq .Lcontrol_command
    lds r24,game_mode
    cpi r24,1
    brne .Lcontrol_jump_normal
.Lcontrol_command:
    mov r24,r16
    movw r22,r4
    movw r20,r8
    call CustomCommand
    mov r15,r24
.Lcontrol_jump_normal:
    mov r24,r15
    cpi r24,255
    brne .Lcontrol_identity
    tst r14
    breq .Lcontrol_identity
    ldd r24,Y+6
    tst r24
    breq .Lcontrol_identity
    ldd r24,Y+7
    tst r24
    brne .Lcontrol_identity
    sbrc r5,7
    rjmp .Lcontrol_identity
    movw r24,r6
    call AttackButton
    mov r11,r24
    cpi r24,255
    breq .Lcontrol_identity
    call SequenceMoveByte
    subi r24,4
    ldi r18,6
    mul r24,r18
    ldi r24,18
    add r24,r0
    add r24,r11
    clr r1
    call CombatZ16_game_54
    st Z,r24
    call CustomLatchMove
    ldi r24,13
    std Y+7,r24
    call CustomAirRecoveryPointer
    st Z,r1
    call SequenceActionPointer
    ldi r24,2
    st Z,r24
    call SequenceClearContacts
    mov r22,r11
    cpi r22,3
    brlo 1f
    subi r22,3
1:  mov r24,r16
    call GainSuper
.Lcontrol_identity:
    mov r24,r16
    call FighterIdentity
    mov r17,r24
    cpi r24,9
    brlo .Lcontrol_modes
    call CombatZ16_game_59
    ld r24,Z
    tst r24
    breq .Lcontrol_modes
    movw r24,r28
    call Ready
    mov r10,r24
    tst r24
    breq .Lcontrol_pending_decay
    mov r24,r15
    cpi r24,255
    brne .Lcontrol_pending_clear
    call CombatZ16_game_52
    ld r24,Z
    dec r24
    mov r15,r24
    rjmp .Lcontrol_pending_clear
.Lcontrol_pending_decay:
    call CombatZ16_game_59
    ld r24,Z
    dec r24
    st Z,r24
    brne .Lcontrol_modes
.Lcontrol_pending_clear:
    call CombatZ16_game_59
    st Z,r1
    sbiw r30,7
    st Z,r1
.Lcontrol_modes:
    clr r11
    cpi r17,4
    brne 1f
    mov r24,r15
    subi r24,33
    cpi r24,3
    brsh 1f
    inc r11
1:  clr r12
    clr r13
    cpi r17,10
    brne .Lcontrol_adon
    ldd r24,Y+6
    tst r24
    breq 1f
    tst r14
    breq 1f
    inc r13
1:  ldd r24,Y+2
    cpi r24,19
    brne .Lcontrol_adon
    call SequenceMoveByte
    mov r10,r24
    subi r24,84
    cpi r24,3
    brsh .Lcontrol_adon
    call SequenceFlagByte
    sbrs r24,4
    rjmp .Lcontrol_adon
    mov r24,r8
    andi r24,3
    mov r25,r9
    andi r25,15
    or r24,r25
    breq .Lcontrol_adon
    ldi r24,93
    mov r18,r8
    andi r18,3
    mov r19,r9
    andi r19,4
    or r18,r19
    breq 1f
    ldi r24,90
1:  add r24,r10
    subi r24,84
    mov r15,r24
    ldi r24,1
    mov r12,r24
    mov r13,r24
.Lcontrol_adon:
    cpi r17,13
    brne .Lcontrol_dan
    ldd r24,Y+2
    cpi r24,19
    brne .Lcontrol_dan
    call SequenceMoveByte
    cpi r24,47
    brne .Lcontrol_dan
    mov r24,r15
    subi r24,72
    cpi r24,2
    brsh .Lcontrol_dan
    ldi r24,1
    mov r12,r24
    mov r13,r24
.Lcontrol_dan:
    cpi r17,15
    brne .Lcontrol_buffer
    ldd r24,Y+2
    cpi r24,19
    brne .Ldan_clear
    call SequenceMoveByte
    mov r10,r24
    subi r24,30
    cpi r24,3
    brlo 1f
    subi r24,42
    cpi r24,3
    brsh .Ldan_clear
1:  mov r23,r24
    call SequenceFlagByte
    mov r25,r24
    sbrs r24,4
    rjmp .Ldan_clear
    tst r23
    brne 1f
    sbrc r6,0
    rjmp .Ldan_latch
    rjmp .Ldan_check
1:  mov r24,r23
    cpi r24,1
    brne 1f
    sbrc r6,1
    rjmp .Ldan_latch
    rjmp .Ldan_check
1:  sbrs r7,2
    rjmp .Ldan_check
.Ldan_latch:
    call SequenceDemonPointer
    ldi r24,1
    std Z+2,r24
.Ldan_check:
    call SequenceDemonPointer
    ldd r24,Z+2
    tst r24
    breq .Lcontrol_buffer
    sbrs r25,7
    rjmp .Lcontrol_buffer
    std Z+2,r1
    mov r24,r10
    cpi r24,33
    brsh 1f
    subi r24,-42
    rjmp 2f
1:  subi r24,-3
2:  mov r15,r24
    ldi r24,1
    mov r12,r24
    mov r13,r24
    rjmp .Lcontrol_buffer
.Ldan_clear:
    call SequenceDemonPointer
    std Z+2,r1
.Lcontrol_buffer:
    cpi r17,9
    brlo .Lcontrol_eligible
    cpi r17,10
    breq .Lcontrol_eligible
    mov r24,r15
    cpi r24,255
    breq .Lcontrol_eligible
    tst r14
    breq .Lcontrol_eligible
    inc r24
    call CombatZ16_game_52
    st Z,r24
    adiw r30,7
    ldi r24,10
    st Z,r24
    jmp SequenceControlReturn
.Lcontrol_eligible:
    movw r24,r28
    call Ready
    tst r24
    brne .Lcontrol_air_gate
    call CustomGate
    mov r18,r15
    cpi r18,255
    breq .Lcontrol_custom_normal
    ldd r18,Y+6
    tst r18
    breq .Lcontrol_custom_ground
    andi r24,4
    ldi r18,1
    mov r13,r18
    rjmp .Lcontrol_custom_gate
.Lcontrol_custom_ground:
    andi r24,2
    rjmp .Lcontrol_custom_gate
.Lcontrol_custom_normal:
    mov r18,r24
    movw r24,r6
    call AttackButton
    cpi r24,255
    brne .Lcontrol_custom_button
    clr r24
    rjmp .Lcontrol_custom_gate
.Lcontrol_custom_button:
    mov r24,r18
    andi r24,1
.Lcontrol_custom_gate:
    tst r24
    brne .Lcontrol_air_gate
    call CustomFlags16
    andi r18,17
    breq .Lcontrol_ordinary_exceptions
    jmp SequenceControlReturn
.Lcontrol_ordinary_exceptions:
    tst r13
    brne .Lcontrol_air_gate
    cpi r17,10
    brne .Lcontrol_rapid_gate
    mov r24,r15
    cpi r24,82
    brne .Lcontrol_rapid_gate
    ldd r24,Y+2
    cpi r24,19
    brne .Lcontrol_rapid_gate
    call SequenceMoveByte
    subi r24,6
    cpi r24,12
    brlo .Lcontrol_air_gate
.Lcontrol_rapid_gate:
    tst r11
    breq .Lcontrol_exit_early
    ldd r24,Y+2
    cpi r24,19
    brne .Lcontrol_exit_early
    call SequenceMoveByte
    subi r24,6
    cpi r24,12
    brlo .Lcontrol_air_gate
.Lcontrol_exit_early:
    jmp SequenceControlReturn
.Lcontrol_air_gate:
    tst r13
    breq .Lcontrol_choose
    tst r12
    brne .Lcontrol_choose
    mov r24,r15
    subi r24,48
    cpi r24,3
    brlo .Lcontrol_choose
    subi r24,24
    cpi r24,6
    brsh .Lcontrol_exit_early
.Lcontrol_choose:
    movw r24,r6
    call AttackButton
    mov r11,r24
    lds r24,game+28
    call SequenceMod3
    mov r14,r24
    ldi r24,255
    mov r10,r24
    sbrs r5,7
    rjmp .Lcontrol_human
    sbrs r6,1
    rjmp 1f
    ldi r24,30
    add r24,r14
    mov r10,r24
1:  sbrs r7,0
    rjmp 1f
    ldi r24,33
    add r24,r14
    mov r10,r24
1:  sbrs r7,1
    rjmp 1f
    ldi r24,36
    add r24,r14
    mov r10,r24
1:  sbrs r6,0
    rjmp 1f
    ldi r24,39
    add r24,r14
    mov r10,r24
1:  mov r24,r7
    andi r24,12
    brne .Lseq_far_358
    jmp .Lcontrol_action
.Lseq_far_358:
    call CombatZ16_game_135
    ld r24,Z
    cpi r24,48
    brlo .Lcontrol_action
    ldi r18,3
    mul r14,r18
    ldi r24,42
    add r24,r0
    clr r1
    mov r10,r24
    rjmp .Lcontrol_action
.Lcontrol_human:
    mov r24,r15
    cpi r24,255
    breq 1f
    mov r10,r24
    rjmp .Lcontrol_action
1:  call CustomIdle
    sbrs r4,4
    rjmp .Lcontrol_normal
    tst r16
    breq .Lcontrol_jump
    lds r24,game_mode
    cpi r24,1
    breq .Lcontrol_jump
    lds r24,game+28
    call SequenceMod12
    subi r24,-18
    mov r10,r24
    rjmp .Lcontrol_action
.Lcontrol_jump:
    ldi r24,4
    mov r18,r4
    andi r18,192
    breq 1f
    inc r24
1:  mov r10,r24
    ldd r24,Y+4
    tst r24
    breq 1f
    mov r18,r4
    andi r18,128
    rjmp 2f
1:  mov r18,r4
    andi r18,64
2:  ldi r24,1
    tst r18
    breq 1f
    ldi r24,255
1:    call CombatZ16_game_49
    st Z,r24
    rjmp .Lcontrol_action
.Lcontrol_normal:
    mov r24,r11
    cpi r24,255
    breq .Lcontrol_action
    subi r24,-6
    sbrc r4,5
    subi r24,-6
    mov r10,r24
.Lcontrol_action:
    mov r24,r10
    cpi r24,255
    brne .Lcontrol_read_action
    ldi r22,0
    sbrc r4,5
    ldi r22,10
    sbrc r4,5
    rjmp 1f
    mov r24,r4
    andi r24,192
    breq 1f
    ldi r22,1
1:  ldd r24,Y+2
    cp r24,r22
    brne .Lseq_far_433
    jmp .Lcontrol_exit
.Lseq_far_433:
    movw r24,r28
    call State
    rjmp .Lcontrol_exit
.Lcontrol_read_action:
    mov r24,r16
    mov r22,r10
    call SequenceActionAt
    mov r14,r18
    mov r6,r19
    mov r15,r20
    cpi r22,255
    breq .Lcontrol_check_meter
    ldi r24,5
    mul r16,r24
    ldi r30,lo8(game+31)
    ldi r31,hi8(game+31)
    add r30,r0
    adc r31,r1
    clr r1
    ld r24,Z
    tst r24
    breq .Lseq_far_455
    jmp .Lcontrol_exit
.Lseq_far_455:
.Lcontrol_check_meter:
    call CombatZ16_game_135
    ld r24,Z
    cp r24,r6
    brsh .Lseq_far_460
    jmp .Lcontrol_exit
.Lseq_far_460:
    mov r24,r10
    call CustomLatchMove
    call SequenceActionPointer
    mov r24,r21
    tst r6
    breq 1f
    ori r24,32
1:  cpi r17,10
    brne .Lcontrol_action_fields
    tst r12
    breq .Lcontrol_action_fields
    mov r18,r8
    andi r18,3
    mov r19,r9
    andi r19,4
    or r18,r19
    breq .Lcontrol_action_fields
    mov r18,r9
    andi r18,11
    breq .Lcontrol_action_fields
    ori r24,64
.Lcontrol_action_fields:
    st Z+,r24
    st Z+,r22
    st Z,r23
    call CombatZ16_game_135
    ld r24,Z
    sub r24,r6
    st Z,r24
    tst r6
    breq 1f
    call CombatZ16_game_sfx
    ldi r24,SFX_SUPER_CHARGE
    st Z,r24
1:  clr r24
    tst r13
    breq .Lcontrol_bias
    mov r24,r16
    mov r22,r10
    ldi r20,1
    clr r21
    call SequenceFrameAt
    ldd r24,Y+6
    sub r24,r19
.Lcontrol_bias:
    call CombatZ16_sequence_air_bias
    st Z,r24
    call CombatZ16_sequence_move
    st Z,r10
    call SequenceClearContacts
    call CustomNormalStart
    movw r24,r28
    ldi r22,19
    call State
    std Y+3,r12
    mov r24,r16
    mov r22,r14
    call GainSuper
    mov r22,r15
    cpi r22,VOICE_NONE
    breq .Lcontrol_exit
    mov r24,r16
    call Voice
.Lcontrol_exit:
SequenceControlReturn:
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
    ret

/* Private pointer leaves preserve23/25 and all live action-return fields.
 * Only18/0/1/Z are scratch; Byte getters additionally return24. */
.type SequenceMoveByte,@function
SequenceMoveByte:
    call CombatZ16_sequence_move
    ld r24,Z
    ret
.type SequenceActionPointer,@function
SequenceActionPointer:
    ldi r18,3
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(sequence_action))
    sbci r31,hi8(-(sequence_action))
    ret
.type SequenceFlagByte,@function
SequenceFlagByte:
    ldi r18,5
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_frame+3))
    sbci r31,hi8(-(super_frame+3))
    ld r24,Z
    ret
.type SequenceDemonPointer,@function
SequenceDemonPointer:
    ldi r18,6
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(command_motion))
    sbci r31,hi8(-(command_motion))
    ret
.type SequenceClearContacts,@function
SequenceClearContacts:
    ldi r30,lo8(game+72)
    ldi r31,hi8(game+72)
    sub r30,r16
    sbc r31,r1
    st Z,r1
    ret
FUNC SequenceMod3
    ldi r18,171
    mul r24,r18
    mov r19,r1
    clr r1
    lsr r19
    mov r18,r19
    lsl r18
    add r18,r19
    sub r24,r18
    ret
FUNC SequenceMod12
    mov r25,r24
    ldi r18,171
    mul r24,r18
    mov r19,r1
    clr r1
    lsr r19
    lsr r19
    lsr r19
    ldi r18,12
    mul r19,r18
    sub r25,r0
    clr r1
    mov r24,r25
    ret
FUNC SequenceFinish
    push r12
    push r13
    push r14
    push r15
    push r16
    push r28
    push r29
    mov r16,r24
    call GameActor
    movw r28,r26
    call CombatZ16_sequence_air_bias
    ld r24,Z
    tst r24
    breq .Lfinish_ground
    sbrc r24,7
    rjmp .Lfinish_ground
    ldd r24,Y+6
    tst r24
    breq .Lfinish_ground
    mov r24,r16
    ldi r22,4
    call SequenceProfileAt
    movw r14,r24
    lsr r25
    ror r24
    movw r12,r24
.Lfinish_find:
    cp r12,r14
    cpc r13,r15
    brsh .Lfinish_rejoin
    mov r24,r16
    ldi r22,4
    movw r20,r12
    call SequenceFrameAt
    ldd r24,Y+6
    cp r24,r19
    brsh .Lfinish_rejoin
    ldi r24,1
    add r12,r24
    adc r13,r1
    rjmp .Lfinish_find
.Lfinish_rejoin:
    call CombatZ16_sequence_move
    ldi r24,4
    st Z,r24
    movw r24,r28
    ldi r22,19
    call State
    std Y+3,r12
    call SequenceActionPointer
    st Z+,r1
    ldi r24,255
    st Z,r24
    rjmp .Lfinish_done
.Lfinish_ground:
    std Y+6,r1
    movw r24,r28
    clr r22
    call State
.Lfinish_done:
    call CombatZ16_sequence_air_bias
    st Z,r1
    pop r29
    pop r28
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
