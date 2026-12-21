/* GPL-3.0-or-later. Projectile motion, clash and two-phase contacts.
 * Existing37-byte ProjectileScratch0..36 retains both hit decisions. Two
 * disposable origins use37..46, after melee ends and before row composition.
 * Keep life-byte underflow, release-frame Dhalsim rules and the original
 * owner-independent low-HP damage variance. All transport remains guarded. */
#include <avr/io.h>
.macro SLOT_Z base,slot
    ldi r30,lo8(\base)
    ldi r31,hi8(\base)
    add r30,\slot
    adc r31,r1
.endm
.section .text.StepProjectiles,"ax",@progbits
.global StepProjectiles
.type StepProjectiles,@function
StepProjectiles:
    push r2
    push r3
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
    movw r2,r24
    mov r6,r22
    lds r18,shot_released
    lds r24,game+29
    lds r25,game+30
    sbrs r18,0
    rjmp 1f
    lds r24,game
    lds r25,game+1
    adiw r24,16
1:  movw r4,r24
    lds r24,game+34
    lds r25,game+35
    sbrs r18,1
    rjmp 1f
    lds r24,game+10
    lds r25,game+11
    adiw r24,16
1:  sub r4,r24
    sbc r5,r25
    clr r16
.Lproject_motion:
    mov r24,r16
    call FighterIdentity
    mov r7,r24
    call ProjectPointer
    movw r28,r30
    ldd r24,Y+2
    tst r24
    brne .Lhit_far_63
    jmp .Lproject_motion_next
.Lhit_far_63:
    call CombatZ16_shot_wait
    ld r24,Z
    tst r24
    breq 1f
    dec r24
    st Z,r24
1:  mov r18,r7
    cpi r18,12
    brne .Lproject_speed
    ldi r18,1
    tst r16
    breq 1f
    lsl r18
1:  lds r19,shot_released
    and r18,r19
    breq .Lproject_speed
    ldd r24,Y+4
    dec r24
    std Y+4,r24
    jmp .Lproject_motion_next
.Lproject_speed:
    mov r18,r7
    cpi r18,2
    brlo .Lproject_legacy_speed
    call CombatZ16_game_69
    ld r22,Z
    mov r24,r16
    ldi r20,17
    call SequenceShotWord
    ldi r18,25
    mul r24,r18
    movw r20,r0
    mul r25,r18
    mov r22,r1
    add r21,r0
    clr r1
    adc r22,r1
    ldi r18,64
    add r20,r18
    adc r21,r1
    adc r22,r1
    /* (u32(word)*25+64)>>7, exact up to word65535. */
    lsl r20
    rol r21
    rol r22
    mov r24,r21
    mov r25,r22
    rjmp .Lproject_fraction
.Lproject_legacy_speed:
    call CombatZ16_game_69
    ld r24,Z
    cpi r24,3
    brlo 1f
    clr r24
1:  ldi r18,25
    mul r24,r18
    movw r24,r0
    clr r1
    adiw r24,63
    adiw r24,37
.Lproject_fraction:
    call CombatZ16_game_67
    ld r18,Z
    add r24,r18
    adc r25,r1
    mov r18,r24
    andi r18,63
    st Z,r18
    /* Maximum fixed13055<16384, so >>6 fits a byte. */
    call CombatShared0
    mov r24,r25
    clr r25
    ld r18,Y
    ldd r19,Y+1
    ldd r20,Y+3
    tst r20
    breq 1f
    sub r18,r24
    sbc r19,r25
    rjmp 2f
1:  add r18,r24
    adc r19,r25
2:  st Y,r18
    std Y+1,r19
    mov r18,r7
    cpi r18,10
    brne .Lproject_life
    call CombatShared20
    call ProjectYPointer
    ld r22,Z
    ldd r23,Z+1
    sbrs r25,7
    rjmp .Lproject_vertical_add
    movw r18,r24
    neg r19
    neg r18
    sbci r19,0
    cp r22,r18
    cpc r23,r19
    brsh .Lproject_vertical_add
    std Y+2,r1
    rjmp .Lproject_life
.Lproject_vertical_add:
    add r22,r14
    adc r23,r15
    st Z,r22
    std Z+1,r23
.Lproject_life:
    ldd r24,Y+4
    dec r24
    std Y+4,r24
    breq .Lproject_offscreen
    ld r24,Y
    ldd r25,Y+1
    adiw r24,12
    ldi r18,hi8(425)
    cpi r24,lo8(425)
    cpc r25,r18
    brlo .Lproject_dhalsim
.Lproject_offscreen:
    std Y+2,r1
.Lproject_dhalsim:
    mov r18,r7
    cpi r18,12
    brne .Lproject_motion_next
    call CombatShared20
    call CombatZ16_game_69
    ld r24,Z
    cpi r24,3
    brlo .Lproject_dhalsim_limit
    call ProjectActorPointer
    ld r24,Z
    ldd r25,Z+1
    adiw r24,16
    mov r18,r14
    clr r19
    ldd r20,Y+3
    tst r20
    breq 1f
    sub r24,r18
    sbc r25,r19
    rjmp 2f
1:  add r24,r18
    adc r25,r19
2:  st Y,r24
    std Y+1,r25
    ldd r18,Z+2
    cpi r18,19
    breq .Lproject_dhalsim_limit
    std Y+2,r1
.Lproject_dhalsim_limit:
    ldd r18,Y+4
    ldi r24,254
    clr r25
    sub r24,r18
    sbc r25,r1
    cp r24,r15
    cpc r25,r1
    brlo .Lproject_motion_next
    std Y+2,r1
.Lproject_motion_next:
    inc r16
    cpi r16,2
    brsh .Lproject_clash
    jmp .Lproject_motion
.Lproject_clash:
    lds r14,game+29
    lds r15,game+30
    lds r24,game+34
    lds r25,game+35
    sub r14,r24
    sbc r15,r25
    sts shot_released,r1
    lds r18,game+31
    tst r18
    breq .Lproject_contacts_begin
    lds r18,game+36
    tst r18
    breq .Lproject_contacts_begin
    clr r24
    call GameShotHeight
    mov r10,r24
    ldi r24,1
    call GameShotHeight
    mov r22,r10
    clr r23
    sub r22,r24
    sbc r23,r1
    subi r22,lo8(-21)
    sbci r23,hi8(-21)
    cpi r22,43
    cpc r23,r1
    brsh .Lproject_contacts_begin
    movw r24,r14
    adiw r24,23
    cpi r24,47
    cpc r25,r1
    brlo .Lproject_clash_hit
    sbrs r5,7
    rjmp .Lproject_before_positive
    sbrs r15,7
    rjmp .Lproject_clash_hit
    rjmp .Lproject_contacts_begin
.Lproject_before_positive:
    mov r18,r4
    or r18,r5
    breq .Lproject_contacts_begin
    sbrc r15,7
    rjmp .Lproject_clash_hit
    mov r18,r14
    or r18,r15
    brne .Lproject_contacts_begin
.Lproject_clash_hit:
    lds r18,game+31
    lds r19,game+36
    mov r24,r18
    cp r18,r19
    brlo 1f
    mov r24,r19
1:  sub r18,r24
    sub r19,r24
    sts game+31,r18
    sts game+36,r19
.Lproject_contacts_begin:
    sts walk_cache+35,r1
    sts walk_cache+36,r1
    clr r16
.Lproject_detect:
    ldi r17,1
    eor r17,r16
    call ProjectPointer
    movw r28,r30
    tst r6
    breq .Lhit_far_310
    jmp .Lproject_detect_next
.Lhit_far_310:
    ldd r18,Y+2
    tst r18
    brne .Lhit_far_313
    jmp .Lproject_detect_next
.Lhit_far_313:
    call CombatZ16_shot_wait
    ld r18,Z
    tst r18
    breq .Lhit_far_317
    jmp .Lproject_detect_next
.Lhit_far_317:
    call ProjectOtherPointer
    movw r24,r30
    call Invulnerable
    tst r24
    breq .Lhit_far_322
    jmp .Lproject_detect_next
.Lhit_far_322:
    call ProjectOtherPointer
    ldd r18,Z+5
    tst r18
    brne .Lhit_far_326
    jmp .Lproject_detect_next
.Lhit_far_326:
    SLOT_Z game+101,r17
    ld r18,Z
    tst r18
    breq .Lhit_far_330
    jmp .Lproject_detect_next
.Lhit_far_330:
    call CombatShared21
    brlo .Lproject_legacy_frame
    mov r24,r16
    call SequenceShotFrame
    rjmp .Lproject_frame_ready
.Lproject_legacy_frame:
    tst r24
    breq 1f
    ldi r24,1
1:  ldd r18,Y+4
    ldi r20,255
    sub r20,r18
    call ShotFrame
.Lproject_frame_ready:
    ldi r30,lo8(walk_cache)
    ldi r31,hi8(walk_cache)
    st Z+,r18
    st Z+,r19
    st Z+,r20
    st Z+,r21
    st Z,r22
    mov r24,r17
    ldi r22,lo8(walk_cache+5)
    ldi r23,hi8(walk_cache+5)
    call FighterShape
    ld r24,Y
    ldd r25,Y+1
    sbiw r24,16
    call SourceX
    sts walk_cache+37,r24
    sts walk_cache+38,r25
    mov r24,r16
    call GameShotHeight
    clr r25
    neg r25
    neg r24
    sbci r25,0
    sts walk_cache+39,r24
    sts walk_cache+40,r25
    ldd r18,Y+3
    ldi r24,0
    tst r18
    brne 1f
    inc r24
1:  sts walk_cache+41,r24
    call ProjectOtherPointer
    ld r24,Z
    ldd r25,Z+1
    call SourceX
    sts walk_cache+42,r24
    sts walk_cache+43,r25
    mov r24,r17
    call CollisionLift
    neg r25
    neg r24
    sbci r25,0
    sts walk_cache+44,r24
    sts walk_cache+45,r25
    call ProjectOtherPointer
    ldd r18,Z+4
    ldi r24,0
    tst r18
    brne 1f
    inc r24
1:  sts walk_cache+46,r24
    ldi r24,1
    mov r14,r24
    clr r15
.Lproject_box:
    lds r24,walk_cache+21
    and r24,r14
    breq .Lproject_box_next
    mov r24,r15
    lsl r24
    lsl r24
    clr r25
    subi r24,lo8(-(walk_cache+5))
    sbci r25,hi8(-(walk_cache+5))
    movw r26,r24
    mov r24,r17
    push r16
    push r17
    movw r16,r26
    ldi r22,lo8(walk_cache+37)
    ldi r23,hi8(walk_cache+37)
    ldi r20,lo8(walk_cache+1)
    ldi r21,hi8(walk_cache+1)
    ldi r18,lo8(walk_cache+42)
    ldi r19,hi8(walk_cache+42)
    call SparkOverlap
    pop r17
    pop r16
    tst r24
    breq .Lproject_box_next
    call CombatZ16_walk_cache_35
    ldi r24,1
    st Z,r24
    rjmp .Lproject_detect_next
.Lproject_box_next:
    lsl r14
    inc r15
    mov r24,r15
    cpi r24,3
    brlo .Lproject_box
.Lproject_detect_next:
    inc r16
    cpi r16,2
    brsh .Lproject_apply_begin
    jmp .Lproject_detect
.Lproject_apply_begin:
    clr r16
.Lproject_apply:
    ldi r17,1
    eor r17,r16
    call CombatZ16_walk_cache_35
    ld r24,Z
    tst r24
    brne .Lhit_far_453
    jmp .Lproject_apply_next
.Lhit_far_453:
    call ProjectPointer
    movw r28,r30
    call CombatShared21
    brlo .Lproject_legacy_impact
    mov r24,r16
    clr r20
    ldi r18,lo8(walk_cache+22)
    ldi r19,hi8(walk_cache+22)
    push r16
    ldi r16,13
    call SequenceShotRead
    pop r16
    rjmp .Lproject_damage
.Lproject_legacy_impact:
    tst r24
    breq 1f
    ldi r24,1
1:  ldd r18,Y+4
    ldi r20,255
    sub r20,r18
    call ShotFrame
    mov r24,r18
    ldi r22,lo8(walk_cache+22)
    ldi r23,hi8(walk_cache+22)
    call SpecialImpactLoad
.Lproject_damage:
    lds r24,game+58
    ldi r18,109
    call CombatShared5
    mov r8,r24
    lsr r8
    lsr r8
    lsr r8
    call CombatShared5
    mov r9,r24
    lsr r9
    lsr r9
    lsr r9
    ldi r24,lo8(walk_cache+22)
    ldi r25,hi8(walk_cache+22)
    push r16
    call ProjectDamageArgs
    clr r12
    call SpecialDamageFrom
    pop r16
    mov r10,r24
    ldi r24,lo8(walk_cache+22)
    ldi r25,hi8(walk_cache+22)
    push r16
    call ProjectDamageArgs
    clr r12
    inc r12
    call SpecialDamageFrom
    pop r16
    mov r11,r24
    mov r18,r7
    cpi r18,2
    brsh .Lproject_multi_contact
    call CombatZ16_game_69
    ld r24,Z
    cpi r24,3
    brsh .Lproject_multi_contact
    std Y+2,r1
    rjmp .Lproject_dhalsim_recovery
.Lproject_multi_contact:
    ldd r24,Y+2
    dec r24
    std Y+2,r24
    call CombatZ16_shot_wait
    ldi r18,5
    st Z,r18
    tst r24
    breq .Lproject_dhalsim_recovery
    sts walk_cache+34,r1
.Lproject_dhalsim_recovery:
    mov r18,r7
    cpi r18,12
    brne .Lproject_strike
    call CombatZ16_game_69
    ld r24,Z
    subi r24,3
    cpi r24,3
    brsh .Lproject_strike
    subi r24,-82
    call CombatZ16_sequence_move
    st Z,r24
    call ProjectActorPointer
    movw r24,r30
    ldi r22,19
    call State
.Lproject_strike:
    push r16
    ldi r24,lo8(walk_cache+22)
    ldi r25,hi8(walk_cache+22)
    movw r12,r24
    mov r20,r10
    mov r18,r11
    ldi r24,1
    lds r18,shot_super
    sbrc r16,0
    lsr r18
    sbrc r18,4
    ori r24,128
    mov r10,r24
    lds r8,walk_cache+34
    ldd r22,Y+3
    call CombatShared29
    ldi r16,3
    mov r24,r17
    call Strike
    pop r16
.Lproject_apply_next:
    inc r16
    cpi r16,2
    brsh .Lproject_return
    jmp .Lproject_apply
.Lproject_return:
    jmp CombatRestore2
/* Private pointer leaves preserve all argument registers18..25. */
.type ProjectPointer,@function
ProjectPointer:
    ldi r26,5
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+29))
    sbci r31,hi8(-(game+29))
    ret
.type ProjectActorPointer,@function
ProjectActorPointer:
    ldi r26,10
    mul r16,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ret
.type ProjectOtherPointer,@function
ProjectOtherPointer:
    call CombatShared14
    ret
.type ProjectYPointer,@function
ProjectYPointer:
    mov r26,r16
    lsl r26
    ldi r30,lo8(shot_y)
    ldi r31,hi8(shot_y)
    add r30,r26
    adc r31,r1
    ret
.type ProjectDamageArgs,@function
ProjectDamageArgs:
    call ProjectOtherPointer
    ldd r20,Z+5
    SLOT_Z game+56,r17
    ld r18,Z
    clr r22
    mov r16,r8
    mov r14,r9
    ret
