/* GPL-3.0-or-later. Final simulation phase: animation, contacts, stage
 * separation and lethal-contact scheduling, retaining the original order. */
#include <avr/io.h>
#include "combat_scratch.h"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
.macro ACTOR_Y slot
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    sbrc \slot,0
    adiw r28,10
.endm
.macro ACTOR_Z slot
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrc \slot,0
    adiw r30,10
.endm
FUNC StepFinish
    push r8
    push r9
    push r10
    push r11
    push r12
    push r14
    push r16
    push r17
    push r28
    push r29
    mov r8,r24
    mov r9,r22
    clr r14
.Lfinish_normals:
    mov r24,r14
    call CustomPaused
    brne .Lfinish_normal_next
    ACTOR_Y r14
    ldd r18,Y+2
    subi r18,2
    cpi r18,2
    brlo .Lfinish_is_normal
    subi r18,9
    cpi r18,2
    brsh .Lfinish_normal_next
.Lfinish_is_normal:
    mov r24,r14
    call NormalId
    mov r16,r24
    mov r24,r14
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  mov r22,r16
    call NormalMoveAt
    ldd r18,Y+3
    cp r25,r18
    brsh .Lfinish_normal_age
    movw r24,r28
    call Crouched
    clr r22
    tst r24
    breq 1f
    ldi r22,10
1:  movw r24,r28
    call State
    rjmp .Lfinish_normal_next
.Lfinish_normal_age:
    inc r18
    std Y+3,r18
.Lfinish_normal_next:
    inc r14
    ldi r18,2
    cp r14,r18
    brlo .Lfinish_normals
    sts walk_cache+57,r1
    clr r24
    call Connect
    clr r14
    tst r24
    breq 1f
    inc r14
1:  ldi r24,1
    call Connect
    tst r24
    breq 1f
    ldi r18,2
    or r14,r18
1:  ldi r24,lo8(walk_cache+COMBAT_TICK_OFFSET)
    ldi r25,hi8(walk_cache+COMBAT_TICK_OFFSET)
    mov r22,r14
    call ResolveMelee
    ldi r24,lo8(walk_cache+COMBAT_TICK_OFFSET)
    ldi r25,hi8(walk_cache+COMBAT_TICK_OFFSET)
    mov r22,r9
    call StepProjectiles
    clr r14
.Lfinish_recovering:
    mov r18,r8
    tst r14
    breq 1f
    lsr r18
1:  sbrs r18,0
    rjmp .Lfinish_recover_next
    ACTOR_Z r14
    ldd r18,Z+2
    cpi r18,16
    brne .Lfinish_recover_next
    ldd r18,Z+3
    tst r18
    breq .Lfinish_recover_next
    dec r18
    std Z+3,r18
.Lfinish_recover_next:
    inc r14
    ldi r18,2
    cp r14,r18
    brlo .Lfinish_recovering
    call CombatShared15
    call GroundAnchor
    mov r12,r24
    clr r24
    call Teleporting
    tst r24
    breq .Lfinish_teleport_second
    ldi r18,2
    mov r12,r18
    rjmp .Lfinish_separate
.Lfinish_teleport_second:
    ldi r24,1
    call Teleporting
    tst r24
    breq .Lfinish_separate
    ldi r18,1
    mov r12,r18
.Lfinish_separate:
    tst r12
    breq .Lfinish_unanchored
    mov r14,r12
    dec r14
    mov r24,r14
    ldi r18,1
    eor r24,r18
    ACTOR_Z r24
    ldd r24,Z+2
    ldi r16,112
    clr r17
    call FinishFallenState
    tst r24
    breq 1f
    ldi r16,128
1:  cp r16,r10
    cpc r17,r11
    brlt .Lfinish_anchor_limit
    movw r18,r16
    neg r19
    neg r18
    sbci r19,0
    cp r10,r18
    cpc r11,r19
    brlt .Lfinish_far_161
    jmp .Lfinish_ground
.Lfinish_far_161:
.Lfinish_anchor_limit:
    ACTOR_Y r14
    mov r24,r14
    ldi r18,1
    eor r24,r18
    ACTOR_Z r24
    ld r24,Z
    ldd r25,Z+1
    ld r18,Y
    ldd r19,Y+1
    cp r18,r24
    cpc r19,r25
    brlt .Lfinish_anchor_positive
    sub r18,r16
    sbc r19,r17
    rjmp 1f
.Lfinish_anchor_positive:
    add r18,r16
    adc r19,r17
1:  st Z,r18
    std Z+1,r19
    jmp .Lfinish_ground
.Lfinish_unanchored:
    lds r18,game+2
    cpi r18,21
    breq .Lfinish_ground
    lds r18,game+12
    cpi r18,21
    breq .Lfinish_ground
    ldi r18,112
    cp r18,r10
    cpc r1,r11
    brge .Lfinish_negative_gap
    movw r24,r10
    subi r24,lo8(111)
    sbci r25,hi8(111)
    lsr r25
    ror r24
    lds r18,game
    lds r19,game+1
    add r18,r24
    adc r19,r25
    sts game,r18
    sts game+1,r19
    subi r18,lo8(-112)
    sbci r19,hi8(-112)
    sts game+10,r18
    sts game+11,r19
    rjmp .Lfinish_ground
.Lfinish_negative_gap:
    ldi r18,lo8(-112)
    ldi r19,hi8(-112)
    cp r10,r18
    cpc r11,r19
    brge .Lfinish_ground
    movw r24,r10
    neg r25
    neg r24
    sbci r25,0
    subi r24,lo8(111)
    sbci r25,hi8(111)
    lsr r25
    ror r24
    lds r18,game+10
    lds r19,game+11
    add r18,r24
    adc r19,r25
    sts game+10,r18
    sts game+11,r19
    subi r18,lo8(-112)
    sbci r19,hi8(-112)
    sts game,r18
    sts game+1,r19
.Lfinish_ground:
    lds r18,game+6
    lds r19,game+16
    or r18,r19
    breq .Lfinish_far_239
    jmp .Lfinish_ko
.Lfinish_far_239:
    lds r18,game+2
    cpi r18,21
    brne .Lfinish_far_242
    jmp .Lfinish_ko
.Lfinish_far_242:
    lds r18,game+12
    cpi r18,21
    brne .Lfinish_far_245
    jmp .Lfinish_ko
.Lfinish_far_245:
    clr r24
    call RecoveryRolling
    tst r24
    breq .Lfinish_far_249
    jmp .Lfinish_ko
.Lfinish_far_249:
    ldi r24,1
    call RecoveryRolling
    tst r24
    breq .Lfinish_far_253
    jmp .Lfinish_ko
.Lfinish_far_253:
    clr r24
    call Teleporting
    tst r24
    breq .Lfinish_far_257
    jmp .Lfinish_ko
.Lfinish_far_257:
    ldi r24,1
    call Teleporting
    tst r24
    breq .Lfinish_far_261
    jmp .Lfinish_ko
.Lfinish_far_261:
    call CombatShared15
    movw r24,r10
    adiw r24,19
    cpi r24,39
    cpc r25,r1
    brlo .Lfinish_far_272
    jmp .Lfinish_ko
.Lfinish_far_272:
    tst r12
    breq .Lfinish_midpoint
    ldi r18,2
    sub r18,r12
    mov r14,r18
    ACTOR_Z r14
    ldd r24,Z+2
    call FinishFallenState
    tst r24
    breq .Lfinish_midpoint
    mov r18,r12
    dec r18
    ACTOR_Y r18
    ldi r16,lo8(-20)
    ldi r17,hi8(-20)
    tst r14
    breq .Lfinish_victim_first
    sbrs r11,7
    rjmp .Lfinish_body_positive
    rjmp .Lfinish_body_next
.Lfinish_victim_first:
    sbrs r11,7
    rjmp .Lfinish_body_next
.Lfinish_body_positive:
    ldi r16,20
    clr r17
.Lfinish_body_next:
    ld r18,Y
    ldd r19,Y+1
    movw r24,r18
    add r24,r16
    adc r25,r17
    sbrc r25,7
    rjmp .Lfinish_body_below
    cpi r24,lo8(369)
    ldi r20,hi8(369)
    cpc r25,r20
    brlo .Lfinish_body_store
    movw r24,r18
    sbiw r24,20
    rjmp .Lfinish_body_store
.Lfinish_body_below:
    movw r24,r18
    adiw r24,20
.Lfinish_body_store:
    ACTOR_Z r14
    st Z,r24
    std Z+1,r25
    rjmp .Lfinish_ko
.Lfinish_midpoint:
    clr r14
    sbrc r11,7
    inc r14
    lds r16,game
    lds r17,game+1
    lds r18,game+10
    lds r19,game+11
    add r16,r18
    adc r17,r19
    sbrs r17,7
    rjmp 1f
    subi r16,lo8(-1)
    sbci r17,hi8(-1)
1:  asr r17
    ror r16
    subi r16,lo8(10)
    sbci r17,hi8(10)
    sbrs r17,7
    rjmp .Lfinish_midpoint_upper
    clr r16
    clr r17
.Lfinish_midpoint_upper:
    cpi r16,lo8(349)
    ldi r18,hi8(349)
    cpc r17,r18
    brlo .Lfinish_midpoint_store
    ldi r16,lo8(348)
    ldi r17,hi8(348)
.Lfinish_midpoint_store:
    ACTOR_Z r14
    st Z,r16
    std Z+1,r17
    ldi r18,1
    eor r14,r18
    ACTOR_Z r14
    subi r16,lo8(-20)
    sbci r17,hi8(-20)
    st Z,r16
    std Z+1,r17
.Lfinish_ko:
    tst r9
    brne .Lfinish_return
    lds r18,game+5
    tst r18
    brne .Lfinish_ko_second
    lds r18,game+2
    cpi r18,21
    brne .Lfinish_ko_begin
.Lfinish_ko_second:
    lds r18,game+15
    tst r18
    brne .Lfinish_return
    lds r18,game+12
    cpi r18,21
    breq .Lfinish_return
.Lfinish_ko_begin:
    clr r14
.Lfinish_ko_points:
    ACTOR_Z r14
    ldd r18,Z+5
    tst r18
    breq .Lfinish_ko_next
    ldd r18,Z+9
    inc r18
    std Z+9,r18
    cpi r18,2
    brne .Lfinish_ko_next
    mov r18,r14
    inc r18
    sts game+27,r18
.Lfinish_ko_next:
    inc r14
    ldi r18,2
    cp r14,r18
    brlo .Lfinish_ko_points
    ldi r18,90
    sts ko_slow,r18
    ldi r18,3
    sts ko_divider,r18
    ldi r18,120
    sts game+26,r18
    sts game+31,r1
    sts game+36,r1
.Lfinish_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r14
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    ret
/* Boolean fallen-state class; preserve Z and all callee registers. */
.type FinishFallenState,@function
FinishFallenState:
    cpi r24,14
    breq 1f
    cpi r24,7
    breq 1f
    cpi r24,15
    breq 1f
    cpi r24,16
    breq 1f
    clr r24
    ret
1:  ldi r24,1
    ret
