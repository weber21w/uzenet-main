/* GPL-3.0-or-later. Actor predicates and original collision coordinates.
 * Pointer arguments address one of the two ten-byte actors. Slot arguments
 * are0/1. Preserve raw facing-byte comparisons and signed jump directions. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "combat_scratch.h"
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
/* Interruptible shared actor address; same volatile registers/SREG. */
.macro ACTOR
    call GameActor
.endm
FUNC Crouched
    movw r30,r24
    ldd r24,Z+2
    subi r24,10
    cpi r24,4
    ldi r24,0
    brsh 1f
    inc r24
1:  ret
FUNC Profiled
    movw r30,r24
    ldd r18,Z+2
    ldi r24,1
    cpi r18,4
    breq 1f
    cpi r18,8
    breq 1f
    cpi r18,9
    breq 1f
    cpi r18,17
    breq 1f
    clr r24
1:  ret
FUNC IsNormal
    movw r30,r24
    ldd r18,Z+2
    subi r18,2
    cpi r18,2
    brlo .Lnormal_yes
    subi r18,9
    cpi r18,2
    brlo .Lnormal_yes
    clr r24
    ret
.Lnormal_yes:
    ldi r24,1
    ret
FUNC AirAttack
    movw r30,r24
    ldd r18,Z+2
    cpi r18,4
    brne .Lair_not_attack
    ldd r24,Z+7
    tst r24
    breq .Lair_not_attack
    cpi r24,255
    breq .Lair_not_attack
    ldi r24,1
    ret
.Lair_not_attack:
    clr r24
    ret
FUNC Recoiling
    ACTOR
    movw r30,r26
    ldd r18,Z+2
    cpi r18,4
    brne .Lnot_recoiling
    ldi r18,14
    mul r24,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+113))
    sbci r31,hi8(-(game+113))
    ld r18,Z
    cpi r18,4
    brne .Lnot_recoiling
    ldi r24,1
    ret
.Lnot_recoiling:
    clr r24
    ret
FUNC Displaced
    ACTOR
    movw r30,r26
    ldd r18,Z+2
    mov r19,r18
    subi r19,5
    cpi r19,3
    brlo .Ldisplaced_yes
    subi r19,8
    cpi r19,4
    brlo .Ldisplaced_yes
    cpi r18,4
    breq 1f
    clr r24
    ret
1:  jmp Recoiling
.Ldisplaced_yes:
    ldi r24,1
    ret
FUNC GroundAnchor
    lds r18,game+6
    tst r18
    breq .Lanchor_second
    lds r18,game+2
    cpi r18,14
    breq 1f
    cpi r18,7
    brne .Lanchor_second
1:  lds r18,game+16
    tst r18
    brne .Lanchor_second
    ldi r24,2
    ret
.Lanchor_second:
    lds r18,game+16
    tst r18
    breq .Lanchor_displaced
    lds r18,game+12
    cpi r18,14
    breq 1f
    cpi r18,7
    brne .Lanchor_displaced
1:  lds r18,game+6
    tst r18
    brne .Lanchor_displaced
    ldi r24,1
    ret
.Lanchor_displaced:
    push r16
    clr r16
.Lanchor_loop:
    mov r24,r16
    call Displaced
    tst r24
    breq .Lanchor_next
    ldi r24,1
    eor r24,r16
    call Displaced
    tst r24
    brne .Lanchor_next
    ldi r24,1
    eor r24,r16
    ACTOR
    movw r30,r26
    ldd r18,Z+6
    tst r18
    brne .Lanchor_next
    subi r24,-1
    pop r16
    ret
.Lanchor_next:
    inc r16
    cpi r16,2
    brlo .Lanchor_loop
    clr r24
    pop r16
    ret
FUNC Teleporting
    ACTOR
    movw r30,r26
    ldd r18,Z+2
    cpi r18,19
    brne .Lnot_teleporting
    ldi r18,5
    mul r24,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_frame+3))
    sbci r31,hi8(-(super_frame+3))
    ld r18,Z
    sbrs r18,6
    rjmp .Lnot_teleporting
    ldi r24,1
    ret
.Lnot_teleporting:
    clr r24
    ret
FUNC ProfileId
    ACTOR
    movw r30,r26
    ldd r19,Z+2
    cpi r19,4
    brne .Lprofile_special
    ldd r20,Z+4
    SLOT_Z game+49,r24
    ld r18,Z
    ldi r24,6
    tst r18
    breq .Lprofile_return
    ldi r19,0
    cpi r18,1
    brlt 1f
    inc r19
1:  ldi r24,8
    cp r19,r20
    breq .Lprofile_return
    dec r24
    ret
.Lprofile_special:
    SLOT_Z game+61,r24
    ld r24,Z
    cpi r19,17
    brne 1f
    subi r24,-9
    ret
1:  cpi r19,9
    brne .Lprofile_return
    subi r24,-3
.Lprofile_return:
    ret
FUNC NormalId
    ACTOR
    movw r30,r26
    ldd r19,Z+2
    ldi r20,3
    clr r18
    cpi r19,11
    brne 1f
    ldi r18,6
    rjmp .Lnormal_id_move
1:  cpi r19,12
    brne 1f
    ldi r18,9
    rjmp .Lnormal_id_move
1:  cpi r19,3
    brne 1f
    ldi r18,3
    rjmp .Lnormal_id_move
1:  cpi r19,4
    brne .Lnormal_id_move
    ldi r18,12
    ldi r20,12
.Lnormal_id_move:
    SLOT_Z game+54,r24
    ld r24,Z
    mov r19,r24
    sub r19,r18
    cp r19,r20
    brlo 1f
    mov r24,r18
1:  ret
FUNC Cancelable
    push r16
    push r17
    mov r16,r24
    ACTOR
    movw r30,r26
    ldd r17,Z+3
    movw r24,r26
    call IsNormal
    tst r24
    breq .Lcancelable_done
    mov r24,r16
    call NormalId
    mov r22,r17
    call NormalSpecialCancelable
.Lcancelable_done:
    pop r17
    pop r16
    ret
FUNC FighterFrame
    push r16
    push r17
    mov r16,r24
    ACTOR
    movw r30,r26
    ldd r17,Z+3
    ldd r18,Z+2
    cpi r18,4
    brne 1f
    ldd r17,Z+7
1:  mov r24,r16
    call NormalId
    push r24
    mov r24,r16
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  pop r22
    mov r20,r17
    pop r17
    pop r16
    jmp NormalFrameAt
/* Pointer argument may take the lookup path; keep it in Y across readers. */
FUNC Invulnerable
    ldi r26,lo8(custom_invulnerable)
    ldi r27,hi8(custom_invulnerable)
    cpi r24,lo8(game)
    breq 1f
    adiw r26,1
1:  ld r18,X
    tst r18
    brne .Linvulnerable_yes
    movw r30,r24
    ldd r18,Z+2
    cpi r18,20
    brne .Linvulnerable_thrown
    lds r18,game+144
    sbrs r18,6
    rjmp .Linvulnerable_yes
    subi r24,lo8(game)
    sbci r25,hi8(game)
    or r24,r25
    lds r18,game+12
    breq 1f
    lds r18,game+2
1:  cpi r18,21
    breq .Linvulnerable_yes
    clr r24
    ret
.Linvulnerable_thrown:
    cpi r18,21
    breq .Linvulnerable_yes
    cpi r18,23
    breq .Linvulnerable_roll
    cpi r18,19
    breq .Linvulnerable_super
    cpi r18,9
    breq .Linvulnerable_uppercut
    cpi r18,14
    brne 1f
    ldd r18,Z+6
    tst r18
    breq .Linvulnerable_yes
1:  ldd r18,Z+2
    cpi r18,15
    breq .Linvulnerable_yes
    cpi r18,16
    breq .Linvulnerable_yes
    clr r24
    ret
.Linvulnerable_yes:
    ldi r24,1
    ret
.Linvulnerable_roll:
    ldd r20,Z+3
    subi r24,lo8(game)
    sbci r25,hi8(game)
    or r24,r25
    ldi r30,lo8(game+61)
    ldi r31,hi8(game+61)
    breq 1f
    adiw r30,1
1:  ld r24,Z
    ldi r18,12
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,24
    cp r24,r20
    cpc r25,r1
    brsh .Linvulnerable_yes
    clr r24
    ret
.Linvulnerable_super:
    subi r24,lo8(game)
    sbci r25,hi8(game)
    or r24,r25
    ldi r30,lo8(super_combat+16)
    ldi r31,hi8(super_combat+16)
    breq 1f
    adiw r30,31
1:  ld r24,Z
    andi r24,7
    breq .Linvulnerable_yes
    clr r24
    ret
.Linvulnerable_uppercut:
    push r16
    push r28
    push r29
    movw r28,r30
    subi r24,lo8(game)
    sbci r25,hi8(game)
    or r24,r25
    ldi r16,0
    breq 1f
    inc r16
1:  mov r24,r16
    call ProfileId
    push r24
    mov r24,r16
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  pop r22
    ldd r20,Y+3
    call MotionFrameAt
    ldi r18,17
    mul r21,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-(L_FT_motion_shapes+16))
    sbci r25,hi8(-(L_FT_motion_shapes+16))
    call ImpactByte
    andi r24,7
    breq 1f
    clr r24
    rjmp 2f
1:  ldi r24,1
2:  pop r29
    pop r28
    pop r16
    ret
FUNC CollisionLift
    push r16
    push r28
    push r29
    mov r16,r24
    ACTOR
    movw r28,r26
    ldd r18,Y+2
    cpi r18,14
    breq .Lcollision_reaction
    mov r24,r16
    call Recoiling
    tst r24
    brne .Lcollision_reaction
    ldd r18,Y+2
    cpi r18,18
    breq .Lcollision_air
    cpi r18,17
    breq .Lcollision_motion
    cpi r18,9
    breq .Lcollision_motion
    ldd r24,Y+6
    ldi r18,7
    mul r24,r18
    movw r24,r0
    clr r1
    rjmp .Lcollision_divide
.Lcollision_reaction:
    ldi r18,14
    mul r16,r18
    call CombatShared2
    ld r18,Z
    ldd r24,Z+1
    ldd r25,Z+2
    ldi r19,255
    add r18,r19
    adc r24,r1
    adc r25,r1
    rjmp .Lcollision_return
.Lcollision_air:
    ldi r18,9
    mul r16,r18
    call CombatShared12
    ld r18,Z
    ldd r24,Z+1
    ldi r19,255
    add r18,r19
    adc r24,r1
    clr r25
    sbrc r24,7
    com r25
    rjmp .Lcollision_return
.Lcollision_motion:
    mov r24,r16
    call ProfileId
    push r24
    mov r24,r16
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  pop r22
    ldd r20,Y+3
    call MotionFrameAt
    mov r24,r22
    lsr r24
    lsr r24
    andi r24,7
    ldi r18,7
    clr r25
    mul r19,r18
    add r0,r24
    adc r1,r25
    movw r24,r0
    clr r1
    sbiw r24,3
.Lcollision_divide:
    ldi r22,5
    clr r23
    call __udivmodhi4
    movw r24,r22
.Lcollision_return:
    jmp CombatRestore4

/* Shared foreground leaves sit near the combat callers so CALL/JMP can relax. */
#include "combat_shared.inc"
