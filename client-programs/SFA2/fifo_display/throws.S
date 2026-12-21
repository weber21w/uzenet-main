/* Hand-written normal throw acquisition and frame advancement.
 * GPL-3.0-or-later. Ordinary throw acquisition and shared post-acquire cleanup. */
#include <avr/io.h>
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
FUNC TryThrow
    push r10
    push r11
    push r12
    push r13
    push r16
    push r17
    push r28
    push r29
    call CombatShared30
    sbrc r16,0
    adiw r28,10
    movw r24,r28
    call Ready
    tst r24
    brne .Lthrow_far_35
    jmp .Ltry_throw_return
.Lthrow_far_35:
    ldd r18,Y+5
    tst r18
    brne .Lthrow_far_38
    jmp .Ltry_throw_return
.Lthrow_far_38:
    call ThrowOtherPointer
    ldd r18,Z+5
    tst r18
    brne .Lthrow_far_42
    jmp .Ltry_throw_return
.Lthrow_far_42:
    ldd r18,Y+6
    tst r18
    breq .Lthrow_far_45
    jmp .Ltry_throw_return
.Lthrow_far_45:
    ldd r18,Z+6
    tst r18
    breq .Lthrow_far_48
    jmp .Ltry_throw_return
.Lthrow_far_48:
    mov r24,r17
    call Displaced
    tst r24
    breq .Lthrow_far_52
    jmp .Ltry_throw_return
.Lthrow_far_52:
    call ThrowOtherPointer
    movw r24,r30
    call Invulnerable
    tst r24
    breq .Lthrow_far_57
    jmp .Ltry_throw_return
.Lthrow_far_57:
    SLOT_Z game+73,r17
    ld r18,Z
    tst r18
    breq .Lthrow_far_61
    jmp .Ltry_throw_return
.Lthrow_far_61:
    call ThrowOtherPointer
    ld r18,Z
    ldd r19,Z+1
    ld r24,Y
    ldd r25,Y+1
    sub r24,r18
    sbc r25,r19
    adiw r24,24
    cpi r24,49
    cpc r25,r1
    brlo .Lthrow_far_72
    jmp .Ltry_throw_return
.Lthrow_far_72:
    mov r18,r10
    andi r18,192
    brne .Lthrow_far_75
    jmp .Ltry_throw_return
.Lthrow_far_75:
    sbrc r11,7
    rjmp .Ltry_throw_return
    mov r18,r10
    andi r18,48
    breq .Lthrow_far_80
    jmp .Ltry_throw_return
.Lthrow_far_80:
    mov r18,r12
    andi r18,2
    mov r19,r13
    andi r19,14
    or r18,r19
    brne .Lthrow_far_86
    jmp .Ltry_throw_return
.Lthrow_far_86:
    ldi r26,5
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+39))
    sbci r31,hi8(-(game+39))
    ld r18,Z
    cpi r18,2
    brsh .Ltry_throw_return
    ldd r18,Z+2
    cpi r18,2
    brsh .Ltry_throw_return
    ldi r26,2
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+63))
    sbci r31,hi8(-(game+63))
    ld r18,Z
    cpi r18,2
    brsh .Ltry_throw_return
    ldi r26,4
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_motion))
    sbci r31,hi8(-(super_motion))
    ld r18,Z
    cpi r18,3
    brsh .Ltry_throw_return
    ldd r18,Z+2
    cpi r18,3
    brsh .Ltry_throw_return
    mov r24,r16
    call FighterIdentity
    cpi r24,10
    brne .Ltry_throw_begin
    ldi r26,6
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(command_motion))
    sbci r31,hi8(-(command_motion))
    ld r18,Z
    tst r18
    brne .Ltry_throw_return
.Ltry_throw_begin:
    clr r24
    sbrc r10,6
    inc r24
    sts game+144,r24
    call CombatShared31
    lds r24,game+144
    std Y+4,r24
    call ThrowCommit
.Ltry_throw_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r13
    pop r12
    pop r11
    pop r10
    ret
/* Caller has already selected profile, saved victim pose and set throw flags.
 * Slot16, opponent17 and Y=actor remain live; no persistent scratch is used. */
.global ThrowCommit
.type ThrowCommit,@function
ThrowCommit:
    movw r24,r28
    ldi r22,20
    call State
    call ThrowOtherPointer
    movw r24,r30
    ldi r22,21
    call State
    call CombatZ16_game_52
    st Z,r1
    call CombatZ16_game_59
    st Z,r1
    ldi r18,1
    tst r17
    breq 1f
    lsl r18
1:  com r18
    lds r19,game+143
    and r19,r18
    sts game+143,r19
    SLOT_Z game+137,r17
    st Z,r1
    SLOT_Z game+139,r17
    st Z,r1
    SLOT_Z game+75,r17
    st Z,r1
    SLOT_Z game+81,r17
    st Z,r1
    SLOT_Z game+131,r17
    st Z,r1
    mov r24,r16
    lds r18,game+144
    sbrc r18,7
    rjmp 1f
    call FighterIdentity
    cpi r24,9
    breq 2f
    cpi r24,15
    breq 2f
    mov r24,r16
1:
    ldi r22,VOICE_THROW
    jmp Voice
2:  ret
.type ThrowOtherPointer,@function
ThrowOtherPointer:
    ldi r26,10
    mul r17,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
FUNC ThrowAdvance
    lds r18,game+144
    sbrc r18,6
    jmp AirThrowAdvance
    push r12
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    ldi r17,1
    eor r17,r24
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    sbrc r16,0
    adiw r28,10
    mov r24,r16
    ldi r22,lo8(walk_cache+80)
    ldi r23,hi8(walk_cache+80)
    call InteractionLoad
    mov r24,r16
    call SequenceAge
    lds r18,walk_cache+90
    lds r19,walk_cache+91
    cp r24,r18
    cpc r25,r19
    brlo .Lthrow_frame_read
    std Y+6,r1
    movw r24,r28
    clr r22
    call State
    sts game+144,r1
    jmp .Lthrow_advance_return
.Lthrow_frame_read:
    lsl r24
    rol r25
    lsl r24
    rol r25
    lsl r24
    rol r25
    lds r18,walk_cache+80
    lds r19,walk_cache+81
    add r24,r18
    adc r25,r19
    ldi r22,lo8(walk_cache+95)
    ldi r23,hi8(walk_cache+95)
    ldi r20,8
    call ThrowRead
    lds r14,walk_cache+101
    lds r15,game+144
    ldi r18,1
    and r15,r18
    mov r24,r14
    swap r24
    andi r24,15
    ldi r18,5
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_frame+3))
    sbci r31,hi8(-(super_frame+3))
    st Z,r24
    mov r22,r14
    lsr r22
    lsr r22
    lsr r22
    lsr r22
    lsr r22
    breq .Lthrow_age
    cpi r22,1
    brne 1f
    ldi r22,VOICE_INTRO
    rjmp 2f
1:  cpi r22,5
    brne 1f
    ldi r22,VOICE_THROW
    rjmp 2f
1:  cpi r22,6
    brne 1f
    ldi r22,VOICE_SUPER_FINISH
    rjmp 2f
1:  subi r22,-(VOICE_ATOMIC-2)
2:  mov r24,r16
    call Voice
.Lthrow_age:
    ldd r24,Y+3
    inc r24
    std Y+3,r24
    brne 1f
    SLOT_Z sequence_age_high,r16
    ld r24,Z
    inc r24
    st Z,r24
1:  lds r24,walk_cache+96
    clr r25
    sbrc r24,7
    com r25
    tst r15
    breq 1f
    neg r25
    neg r24
    sbci r25,0
1:  ld r18,Y
    ldd r19,Y+1
    add r24,r18
    adc r25,r19
    call Clamp
    st Y,r24
    std Y+1,r25
    lds r18,walk_cache+97
    std Y+6,r18
    mov r24,r15
    sbrc r14,1
    ldi r24,1
    sbrc r14,1
    eor r24,r15
    std Y+4,r24
    call ThrowOtherPointer
    ldd r18,Z+2
    cpi r18,21
    breq .Lthrow_far_313
    jmp .Lthrow_advance_return
.Lthrow_far_313:
    lds r24,walk_cache+98
    clr r25
    sbrc r24,7
    com r25
    tst r15
    breq 1f
    neg r25
    neg r24
    sbci r25,0
1:  ld r18,Y
    ldd r19,Y+1
    add r24,r18
    adc r25,r19
    call Clamp
    call ThrowOtherPointer
    st Z,r24
    std Z+1,r25
    lds r24,walk_cache+99
    cpi r24,1
    brge 1f
    clr r24
1:  std Z+6,r24
    mov r24,r15
    sbrc r14,2
    ldi r24,1
    sbrc r14,2
    eor r24,r15
    std Z+4,r24
    ldi r24,0
    sbrc r14,3
    inc r24
    std Z+8,r24
    lds r24,walk_cache+99
    sbrc r24,7
    rjmp 1f
    clr r24
    rjmp 2f
1:  neg r24
2:  std Z+7,r24
    lds r24,walk_cache+100
    std Z+3,r24
    lds r18,game+144
    sbrs r18,1
    rjmp .Lthrow_full_damage
    mov r24,r16
    call FighterIdentity
    cpi r24,2
    breq .Lthrow_full_damage
    lds r24,walk_cache+102
    lsr r24
    rjmp .Lthrow_damage
.Lthrow_full_damage:
    lds r24,walk_cache+102
.Lthrow_damage:
    call ThrowOtherPointer
    ldd r18,Z+5
    clr r19
    cp r24,r18
    brsh 1f
    mov r19,r18
    sub r19,r24
1:  std Z+5,r19
    tst r24
    breq .Lthrow_release_test
    SLOT_Z game_sfx,r17
    ldi r18,SFX_HIT_HARD
    st Z,r18
    call ThrowOtherPointer
    ldd r18,Z+5
    ldi r22,VOICE_HIT1
    tst r18
    brne 1f
    ldi r22,VOICE_DEFEAT
1:  mov r24,r17
    call Voice
    call ThrowOtherPointer
    ldd r18,Z+5
    tst r18
    brne .Lthrow_release_test
    lds r18,game+144
    sbrs r18,7
    rjmp .Lthrow_release_test
    mov r24,r16
    call Charged
    tst r24
    breq .Lthrow_release_test
    mov r24,r16
    call SuperKO
.Lthrow_release_test:
    sbrc r14,0
    jmp .Lthrow_advance_return
    call ThrowOtherPointer
    ldd r12,Z+6
    mov r24,r12
    lsl r24
    ldi r22,5
    call __udivmodqi4
    ldi r18,lo8(358)
    mul r12,r18
    movw r20,r0
    ldi r18,hi8(358)
    mul r12,r18
    add r21,r0
    clr r1
    add r20,r24
    adc r21,r1
    clr r22
    clr r23
    call ThrowOtherReactionPointer
    movw r24,r30
    ldi r18,7
    mov r12,r18
    lds r18,game+144
    ldi r19,1
    mov r14,r19
    sbrc r18,1
    clr r14
    push r16
    mov r16,r15
    clr r18
    call ReactionInit
    pop r16
    lds r24,walk_cache+86
    lds r25,walk_cache+87
    tst r15
    breq 1f
    neg r25
    neg r24
    sbci r25,0
1:  call ThrowOtherReactionPointer
    std Z+6,r24
    std Z+7,r25
    lds r24,walk_cache+88
    lds r25,walk_cache+89
    std Z+4,r24
    std Z+5,r25
    call ThrowOtherPointer
    ldd r18,Z+5
    ldi r22,14
    tst r18
    brne 1f
    ldi r22,7
1:  movw r24,r30
    call State
    call ThrowOtherPointer
    ldi r24,1
    std Z+3,r24
    ldd r18,Z+5
    tst r18
    brne .Lthrow_advance_return
    call ThrowOtherReactionPointer
    std Z+12,r24
.Lthrow_advance_return:
    pop r29
    pop r28
    jmp CombatRestore3
.type ThrowOtherReactionPointer,@function
ThrowOtherReactionPointer:
    ldi r26,14
    mul r17,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+103))
    sbci r31,hi8(-(game+103))
    ret
/* Command-grab record64..78 remains separate from collision scratch0..56.
 * Only the retained14-character path is emitted; omitted counter-only code
 * stays outside this assembly profile. */
.section .progmem.throw_edge,"a",@progbits
.balign 2
ThrowNearEdges:
    .byte -10,-10,-10,-14,-13,-13,-11,-10,-13,-20,-11,-17,-9,-13,-9,-10,-13,-21
FUNC CommandGrabAcquire
    push r4
    push r5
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
    mov r14,r22
    ldi r17,1
    eor r17,r24
    call FighterIdentity
    cpi r24,9
    brsh .Lthrow_far_536
    jmp .Lgrab_no
.Lthrow_far_536:
    call GrabActionPointer
    ld r18,Z
    sbrs r18,7
    jmp .Lgrab_no
    mov r24,r16
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    sbrc r16,0
    adiw r28,10
.Lgrab_retry:
    call CombatZ16_sequence_move
    ld r22,Z
    mov r24,r16
    ldi r20,lo8(walk_cache+64)
    ldi r21,hi8(walk_cache+64)
    call CommandGrabLoad
    mov r24,r16
    call SequenceAge
    movw r4,r24
    tst r14
    breq .Lthrow_far_555
    jmp .Lgrab_no
.Lthrow_far_555:
    lds r18,walk_cache+64
    lds r19,walk_cache+65
    or r18,r19
    brne .Lthrow_far_559
    jmp .Lgrab_miss
.Lthrow_far_559:
    lds r18,walk_cache+68
    lds r19,walk_cache+69
    cp r4,r18
    cpc r5,r19
    brsh .Lthrow_far_564
    jmp .Lgrab_miss
.Lthrow_far_564:
    lds r18,walk_cache+70
    lds r19,walk_cache+71
    cp r18,r4
    cpc r19,r5
    brsh .Lthrow_far_569
    jmp .Lgrab_miss
.Lthrow_far_569:
    call ThrowOtherPointer
    ldd r18,Z+5
    tst r18
    brne .Lthrow_far_573
    jmp .Lgrab_miss
.Lthrow_far_573:
    lds r15,walk_cache+76
    mov r24,r17
    call Displaced
    tst r24
    breq .Lgrab_invulnerability
    sbrs r15,4
    jmp .Lgrab_miss
    call ThrowOtherPointer
    ldd r18,Z+2
    cpi r18,14
    breq .Lthrow_far_584
    jmp .Lgrab_miss
.Lthrow_far_584:
.Lgrab_invulnerability:
    call ThrowOtherPointer
    movw r24,r30
    call Invulnerable
    tst r24
    breq .Lthrow_far_590
    jmp .Lgrab_miss
.Lthrow_far_590:
    SLOT_Z game+73,r17
    ld r18,Z
    tst r18
    breq .Lthrow_far_594
    jmp .Lgrab_miss
.Lthrow_far_594:
    lds r12,walk_cache+72
    clr r13
    sbrc r12,7
    com r13
    lds r18,walk_cache+66
    lds r19,walk_cache+67
    or r18,r19
    breq .Lgrab_centers
    lds r18,walk_cache+68
    lds r19,walk_cache+69
    cp r18,r4
    cpc r19,r5
    brsh .Lgrab_centers
    lds r18,walk_cache+77
    cp r4,r18
    cpc r5,r1
    brsh .Lthrow_far_611
    jmp .Lgrab_miss
.Lthrow_far_611:
    lds r18,walk_cache+78
    sts walk_cache+73,r18
.Lgrab_centers:
    ld r24,Y
    ldd r25,Y+1
    call SourceX
    movw r10,r24
    call ThrowOtherPointer
    ld r24,Z
    ldd r25,Z+1
    call SourceX
    sub r10,r24
    sbc r11,r25
    ldd r18,Y+4
    tst r18
    breq 1f
    add r10,r12
    adc r11,r13
    rjmp 2f
1:  sub r10,r12
    sbc r11,r13
2:  mov r18,r15
    andi r18,3
    brne .Lgrab_vertical
    mov r24,r17
    call FighterIdentity
    ldi r30,lo8(ThrowNearEdges)
    ldi r31,hi8(ThrowNearEdges)
    add r30,r24
    adc r31,r1
    lpm r18,Z
    clr r19
    sbrc r18,7
    com r19
    call ThrowOtherPointer
    ld r22,Z
    ldd r23,Z+1
    ld r24,Y
    ldd r25,Y+1
    cp r22,r24
    cpc r23,r25
    brlt 1f
    sub r10,r18
    sbc r11,r19
    rjmp 2f
1:  add r10,r18
    adc r11,r19
2:  ldd r18,Z+6
    tst r18
    breq .Lthrow_far_661
    jmp .Lgrab_miss
.Lthrow_far_661:
    rjmp .Lgrab_horizontal
.Lgrab_vertical:
    sbrs r15,0
    rjmp 1f
    call ThrowOtherPointer
    ldd r18,Z+6
    tst r18
    brne .Lthrow_far_669
    jmp .Lgrab_miss
.Lthrow_far_669:
1:  mov r24,r17
    call CollisionLift
    movw r12,r24
    mov r24,r16
    call CollisionLift
    sub r12,r24
    sbc r13,r25
    lds r24,walk_cache+74
    clr r25
    sbrc r24,7
    com r25
    sub r12,r24
    sbc r13,r25
    lds r18,walk_cache+75
    movw r24,r12
    add r24,r18
    adc r25,r1
    clr r19
    lsl r18
    rol r19
    cp r18,r24
    cpc r19,r25
    brlo .Lgrab_miss
.Lgrab_horizontal:
    lds r18,walk_cache+73
    movw r24,r10
    add r24,r18
    adc r25,r1
    clr r19
    lsl r18
    rol r19
    mov r20,r15
    andi r20,3
    breq .Lgrab_exclusive
    cp r18,r24
    cpc r19,r25
    brlo .Lgrab_miss
    rjmp .Lgrab_acquired
.Lgrab_exclusive:
    cp r24,r18
    cpc r25,r19
    brsh .Lgrab_miss
.Lgrab_acquired:
    lds r24,walk_cache+64
    lds r25,walk_cache+65
    sbrc r15,3
    rjmp .Lgrab_profile
    lds r18,walk_cache+66
    lds r19,walk_cache+67
    mov r20,r18
    or r20,r19
    breq .Lgrab_profile
    lds r20,walk_cache+77
    cp r4,r20
    cpc r5,r1
    brlo .Lgrab_profile
    movw r24,r18
.Lgrab_profile:
    sts command_throw_profile,r24
    sts command_throw_profile+1,r25
    call CombatShared31
    ldd r18,Y+4
    ori r18,128
    sts game+144,r18
    call ThrowCommit
    mov r24,r16
    call ThrowAdvance
    ldi r24,1
    rjmp .Lgrab_return
.Lgrab_miss:
    call GrabActionPointer
    ld r18,Z
    sbrs r18,6
    rjmp .Lgrab_no
    andi r18,191
    st Z,r18
    call CombatZ16_sequence_move
    ld r22,Z
    subi r22,-3
    st Z,r22
    mov r24,r16
    ldi r20,1
    clr r21
    call SequenceFrameAt
    ldd r24,Y+6
    sub r24,r19
    call CombatZ16_sequence_air_bias
    st Z,r24
    jmp .Lgrab_retry
.Lgrab_no:
    clr r24
.Lgrab_return:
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
    pop r5
    pop r4
    ret
.type GrabActionPointer,@function
GrabActionPointer:
    ldi r26,3
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(sequence_action))
    sbci r31,hi8(-(sequence_action))
    ret
FUNC TryCommandGrab
    clr r22
    jmp CommandGrabAcquire
