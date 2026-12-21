/* GPL-3.0-or-later. Original pose-to-shape selection and collision geometry.
 * Keep destination and actor identity in saved registers across nested lookups.
 * Shape memory0..33 never overlaps lookup scratch176..190 or selected banks. */
#include <avr/io.h>
#include "loader_runtime.inc"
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
FUNC SequenceCurrent
    push r14
    push r15
    push r16
    push r28
    push r29
    mov r16,r24
    call GameActor
    movw r28,r26
    ldd r18,Y+2
    cpi r18,19
    brne .Lcurrent_age
    call CombatShared1
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z+
    ld r22,Z
    jmp .Lcurrent_return
.Lcurrent_age:
    ldd r14,Y+3
    inc r14
    clr r15
    cpi r18,1
    brne .Lcurrent_crouch
    ldi r24,1
    mov r15,r24
    ldi r18,2
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+22))
    sbci r31,hi8(-(game+22))
    ld r18,Z
    ldd r19,Y+4
    tst r19
    breq 1f
    sbrc r18,7
    inc r15
    rjmp 2f
1:  sbrc r18,6
    inc r15
2:  mov r24,r16
    mov r22,r15
    call SequenceProfileAt
    movw r22,r24
    lds r24,game+20
    lds r25,game+21
    rjmp .Lcurrent_period
.Lcurrent_crouch:
    mov r19,r18
    subi r19,10
    cpi r19,3
    brsh .Lcurrent_idle
    ldi r24,3
    mov r15,r24
    ldi r24,1
    mov r14,r24
    jmp .Lcurrent_lookup
.Lcurrent_idle:
    tst r18
    breq .Lcurrent_idle_period
    cpi r18,22
    brne .Lcurrent_reaction
.Lcurrent_idle_period:
    mov r24,r16
    clr r22
    call SequenceProfileAt
    movw r22,r24
    ldd r24,Y+3
    clr r25
.Lcurrent_period:
    call __udivmodhi4
    mov r14,r24
    inc r14
    jmp .Lcurrent_lookup
.Lcurrent_reaction:
    ldi r22,0
    cpi r18,6
    breq .Lcurrent_script
    inc r22
    cpi r18,13
    breq .Lcurrent_script
    ldi r22,8
    cpi r18,16
    breq .Lcurrent_script
    call CurrentReactionPointer
    ldd r22,Z+13
.Lcurrent_script:
    mov r15,r22
    ldi r24,51
    add r15,r24
    ldi r24,1
    ldd r18,Y+2
    cpi r18,5
    brne 1f
    call CombatZ16_game_133
    ld r24,Z
    rjmp .Lcurrent_script_age
1:  cpi r18,16
    brne 1f
    ldd r18,Y+3
    ldi r24,30
    sub r24,r18
    rjmp .Lcurrent_script_age
1:  cpi r18,7
    brne 1f
    call CurrentReactionPointer
    ldd r18,Z+11
    cpi r18,5
    brne .Lcurrent_fall_age
    ldi r24,255
    rjmp .Lcurrent_script_age
1:  cpi r18,14
    brne .Lcurrent_script_age
.Lcurrent_fall_age:
    ldd r24,Y+3
.Lcurrent_script_age:
    mov r14,r24
    cpi r22,20
    brne .Lcurrent_lookup
    tst r14
    breq .Lcurrent_lookup
    mov r24,r14
    dec r24
    call SequenceMod12
    inc r24
    mov r14,r24
.Lcurrent_lookup:
    mov r24,r16
    mov r22,r15
    mov r20,r14
    clr r21
    call SequenceFrameAt
.Lcurrent_return:
    pop r29
    pop r28
    jmp CombatRestore5
.type CurrentReactionPointer,@function
CurrentReactionPointer:
    ldi r18,14
    mul r16,r18
    call CombatShared2
    ret
FUNC FighterShape
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    movw r28,r22
    call ShapeActor
    ldd r18,Z+2
    cpi r18,19
    breq .Lshape_stored
    cpi r18,20
    brne .Lshape_identity
    lds r18,game+144
    sbrs r18,6
    rjmp .Lshape_identity
.Lshape_stored:
    ldi r18,31
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_combat))
    sbci r31,hi8(-(super_combat))
    movw r26,r28
    ldi r24,17
1:  ld r18,Z+
    st X+,r18
    dec r24
    brne 1b
    jmp .Lshape_return
.Lshape_identity:
    mov r24,r16
    call FighterIdentity
    mov r17,r24
    cpi r24,2
    brlo .Lshape_legacy
    mov r24,r16
    call SequenceCurrent
    mov r24,r16
    movw r20,r28
    ldi r18,17
    call SequenceCombatRead
    jmp .Lshape_return
.Lshape_legacy:
    call CombatZ16_game_131
    ld r14,Z
    tst r14
    breq .Lshape_recoil
    ldi r24,1
    mov r14,r24
    ldi r24,19
    mov r15,r24
    jmp .Lshape_reaction_call
.Lshape_recoil:
    mov r24,r16
    call Recoiling
    tst r24
    breq .Lshape_ordinary_hit
    call CombatShared13
    brne .Lshape_fall_block
    ldi r24,19
    mov r15,r24
    rjmp .Lshape_hit_age
.Lshape_ordinary_hit:
    call ShapeActor
    ldd r18,Z+2
    cpi r18,5
    brne .Lshape_fall_block
    SLOT_Z game+81,r16
    ld r24,Z
    tst r24
    brne .Lshape_fall_block
    call ShapeReactionPointer
    ldd r15,Z+13
.Lshape_hit_age:
    call CombatZ16_game_133
    ld r14,Z
    rjmp .Lshape_reaction_call
.Lshape_fall_block:
    call ShapeActor
    ldd r18,Z+2
    cpi r18,14
    breq .Lshape_fall
    ldi r24,0
    mov r15,r24
    cpi r18,6
    breq .Lshape_guard
    inc r15
    cpi r18,13
    breq .Lshape_guard
    rjmp .Lshape_air
.Lshape_fall:
    ldd r14,Z+3
    call ShapeReactionPointer
    ldd r15,Z+13
    rjmp .Lshape_reaction_call
.Lshape_guard:
    ldi r24,1
    mov r14,r24
.Lshape_reaction_call:
    mov r24,r17
    tst r24
    breq 1f
    ldi r24,1
1:  mov r22,r15
    mov r20,r14
    call ReactionFrameAt
    ldi r22,lo8(L_FT_reaction_shapes)
    ldi r23,hi8(L_FT_reaction_shapes)
    jmp .Lshape_read_record
.Lshape_air:
    cpi r18,18
    brne .Lshape_special_hurt
    call CombatZ16_game_61
    ld r22,Z
    call ShapeActor
    ldd r20,Z+3
    ldi r18,9
    mul r16,r18
    call CombatShared12
    ldd r18,Z+8
    mov r24,r17
    tst r24
    breq 1f
    ldi r24,1
1:  call AirFrameAt
    mov r24,r20
    ldi r22,lo8(L_FT_air_shapes)
    ldi r23,hi8(L_FT_air_shapes)
    jmp .Lshape_read_record
.Lshape_special_hurt:
    cpi r18,5
    brne .Lshape_profiled
    SLOT_Z game+81,r16
    ld r24,Z
    tst r24
    breq .Lshape_profiled
    dec r24
    mov r14,r24
    ldi r19,20
    tst r24
    breq 1f
    ldi r19,24
1:  call ShapeActor
    ldd r18,Z+3
    clr r24
    cp r18,r19
    brsh 1f
    mov r24,r19
    sub r24,r18
    cpi r24,24
    brlo 1f
    ldi r24,23
1:  ldi r18,24
    mul r14,r18
    add r0,r24
    clr r25
    adc r1,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(L_FT_special_hurt_frames))
    sbci r25,hi8(-(L_FT_special_hurt_frames))
    call ImpactByte
    ldi r22,lo8(L_FT_special_hurt_shapes)
    ldi r23,hi8(L_FT_special_hurt_shapes)
    jmp .Lshape_read_record
.Lshape_profiled:
    call ShapeActor
    movw r24,r26
    call Profiled
    tst r24
    breq .Lshape_normal
    call CombatShared13
    brne .Lshape_normal
    mov r24,r16
    call ProfileId
    mov r22,r24
    call ShapeActor
    ldd r20,Z+3
    mov r24,r17
    tst r24
    breq 1f
    ldi r24,1
1:  call MotionFrameAt
    mov r24,r21
    ldi r22,lo8(L_FT_motion_shapes)
    ldi r23,hi8(L_FT_motion_shapes)
    rjmp .Lshape_read_record
.Lshape_normal:
    call ShapeActor
    movw r24,r26
    call IsNormal
    tst r24
    brne .Lshape_normal_frame
    call CombatShared13
    brne .Lshape_normal_frame
    call ShapeActor
    movw r24,r26
    call Crouched
    mov r22,r24
    mov r24,r17
    tst r24
    breq 1f
    ldi r24,1
1:  call NormalNeutralShape
    rjmp .Lshape_normal_record
.Lshape_normal_frame:
    mov r24,r16
    call FighterFrame
    mov r24,r25
.Lshape_normal_record:
    ldi r22,lo8(L_FT_normal_shapes)
    ldi r23,hi8(L_FT_normal_shapes)
.Lshape_read_record:
    ldi r18,17
    mul r24,r18
    add r22,r0
    adc r23,r1
    clr r1
    movw r24,r28
    ldi r20,17
    call FighterTableRead
.Lshape_return:
    jmp CombatRestore0
/* These private leaves preserve input22 and actor state19 used by callers. */
.type ShapeActor,@function
ShapeActor:
    mov r24,r16
    call GameActor
    movw r30,r26
    ret
.type ShapeReactionPointer,@function
ShapeReactionPointer:
    ldi r18,14
    mul r16,r18
    call CombatShared2
    ret

.global ShapeActor
