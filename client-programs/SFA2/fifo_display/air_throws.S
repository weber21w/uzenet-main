.global AirDisplace
/* Hand-written foreground air-throw helpers. Original units and AVR ABI. */
.macro AIR_PTR base,size,index
    ldi r26,\size
    mul \index,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(\base))
    sbci r31,hi8(-(\base))
.endm
.macro AIR_FUNC name
.section .text.\name,"ax",@progbits
.type \name,@function
\name:
.endm
/* fraction r24 pointer, vx r22 signed16; preserve X for the caller's actor. */
AIR_FUNC AirDisplace
    movw r30,r24
    ldi r21,25
    mul r22,r21
    movw r18,r0
    clr r20
    mulsu r23,r21
    add r19,r0
    adc r20,r1
    clr r1
    ld r24,Z
    ldd r25,Z+1
    add r18,r24
    adc r19,r25
    adc r20,r1
    mov r24,r19
    swap r24
    lsr r24
    andi r24,7
    lsl r20
    lsl r20
    lsl r20
    or r24,r20
    andi r19,31
    st Z,r18
    std Z+1,r19
    ret
AIR_FUNC AirIntegrate
.global AirIntegrate
    push r16
    push r28
    push r29
    mov r16,r24
    call GameActor
    call AirPointer16
    movw r28,r30
    movw r24,r28
    adiw r24,6
    ldd r22,Y+4
    ldd r23,Y+5
    /* AIR_PTR clobbered X; form the actor after forming Y. */
    push r24
    push r25
    mov r24,r16
    call GameActor
    pop r25
    pop r24
    call AirDisplace
    clr r25
    sbrc r24,7
    com r25
    ld r18,X+
    ld r19,X
    sbiw r26,1
    add r24,r18
    adc r25,r19
    call Clamp
    st X+,r24
    st X,r25
    ld r18,Y
    ldd r19,Y+1
    ldd r20,Y+2
    ldd r21,Y+3
    add r18,r20
    adc r19,r21
    st Y,r18
    std Y+1,r19
    call AirReactionPointer16
    ldd r22,Z+4
    ldd r23,Z+5
    ldd r24,Z+6
    ldd r25,Z+7
    ldd r18,Y+4
    ldd r19,Y+5
    add r18,r22
    adc r19,r23
    std Y+4,r18
    std Y+5,r19
    add r20,r24
    adc r21,r25
    std Y+2,r20
    std Y+3,r21
    jmp CombatRestore4
AIR_FUNC AirDamage
    push r16
    push r17
    mov r16,r24
    mov r17,r22
    call FighterIdentity
    lds r18,game+144
    sbrs r18,1
    rjmp .Lair_damage_full
    cpi r24,3
    breq .Lair_damage_full
    cpi r24,6
    breq .Lair_damage_full
    lsr r17
.Lair_damage_full:
    ldi r24,1
    eor r24,r16
    call GameActor
    adiw r26,5
    ld r18,X
    cp r17,r18
    brlo .Lair_damage_subtract
    clr r18
    rjmp .Lair_damage_store
.Lair_damage_subtract:
    sub r18,r17
.Lair_damage_store:
    st X,r18
    ldi r22,3
    tst r18
    breq 1f
    ldi r22,4
1:  ldi r30,lo8(game_sfx)
    ldi r31,hi8(game_sfx)
    add r30,r24
    adc r31,r1
    ldi r18,3
    st Z,r18
    pop r17
    pop r16
    jmp Voice
AIR_FUNC AirRelease
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    ldi r17,1
    eor r17,r16
    mov r24,r17
    call GameActor
    movw r28,r26
    mov r24,r16
    call GameActor
    movw r30,r26
    ldd r14,Z+4
    call FighterIdentity
    cpi r24,4
    brne 1f
    ldi r18,2
    or r14,r18
1:  cpi r24,1
    breq .Lair_release_reverse
    cpi r24,6
    brne .Lair_release_tech
.Lair_release_reverse:
    ldi r18,1
    eor r14,r18
.Lair_release_tech:
    lds r15,game+144
    mov r24,r17
    call FighterIdentity
    cpi r24,2
    breq .Lair_release_heavy
    cpi r24,8
    breq .Lair_release_heavy
    cpi r24,9
    breq .Lair_release_heavy
    cpi r24,11
    brne .Lair_release_tables
.Lair_release_heavy:
    ldi r18,128
    or r15,r18
.Lair_release_tables:
    lds r20,walk_cache+74
    lds r21,walk_cache+75
    lds r22,walk_cache+76
    lds r23,walk_cache+77
    lds r24,walk_cache+78
    lds r25,walk_cache+79
    lds r18,walk_cache+80
    lds r19,walk_cache+81
    sbrs r15,1
    rjmp .Lair_release_direction
    ldi r20,lo8(426)
    ldi r21,hi8(426)
    clr r22
    clr r23
    ldi r24,lo8(1344)
    ldi r25,hi8(1344)
    ldi r18,lo8(-63)
    ldi r19,hi8(-63)
.Lair_release_direction:
    sbrs r15,7
    rjmp .Lair_release_face
    ldi r18,lo8(-66)
    ldi r19,hi8(-66)
    sbrc r15,1
    rjmp .Lair_release_face
    sbrc r14,1
    ldi r18,lo8(-72)
.Lair_release_face:
    sbrs r14,0
    rjmp .Lair_release_velocity
    neg r21
    neg r20
    sbci r21,0
    neg r23
    neg r22
    sbci r23,0
.Lair_release_velocity:
    call AirReactionPointer17
    std Z+4,r24
    std Z+5,r25
    std Z+6,r20
    std Z+7,r21
    std Z+8,r1
    ldi r24,16
    std Z+9,r24
    ldi r24,128
    std Z+10,r24
    std Z+11,r1
    ldi r24,1
    sbrc r15,1
    clr r24
    ldd r25,Y+5
    tst r25
    brne 1f
    ldi r24,1
1:  std Z+12,r24
    ldi r24,2
    std Z+13,r24
    AIR_PTR game+83,9,r17
    std Z+4,r22
    std Z+5,r23
    std Z+2,r18
    std Z+3,r19
    movw r24,r28
    ldi r22,14
    ldd r18,Y+5
    tst r18
    brne 1f
    ldi r22,7
1:  call State
    ldi r18,1
    std Y+3,r18
    jmp CombatRestore0
/* Positive height in8.8, return min127,ceil(height/256)*5/7. */
/* Signed source-pixel offset -> rounded port25/32-pixel offset. */
AIR_FUNC AirScaleOffset
    ldi r25,25
    muls r24,r25
    movw r24,r0
    clr r1
    adiw r24,16
.rept 5
    asr r25
    ror r24
.endr
    ret
AIR_FUNC AirPublish
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    ldi r17,1
    eor r17,r16
    call GameActor
    movw r28,r26
    AIR_PTR super_frame,5,r16
    lds r18,walk_cache+82
    st Z,r18
    std Z+1,r1
    std Z+2,r1
    std Z+3,r1
    std Z+4,r1
    call AirReactionPointer16
    ldd r18,Z+10
    ldi r19,107
    mul r18,r19
    movw r14,r0
    clr r1
    lds r18,walk_cache+68
    lds r19,walk_cache+69
    add r14,r18
    adc r15,r19
    AIR_PTR super_combat,31,r16
    movw r20,r30
    movw r22,r14
    subi r22,lo8(-4)
    sbci r23,hi8(-4)
    ldi r18,31
    mov r24,r16
    call SequenceRead
    call AirPointer16
    ld r24,Z
    ldd r25,Z+1
    clr r18
    sbrc r25,7
    rjmp .Lair_publish_owner_lift
    call AirHeightLift
    mov r18,r24
.Lair_publish_owner_lift:
    std Y+6,r18
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrs r16,0
    adiw r30,10
    ldd r18,Z+2
    cpi r18,21
    breq .Lair_publish_attached
    jmp .Lair_publish_return
.Lair_publish_attached:
    mov r24,r17
    call FighterIdentity
    clr r25
    lsl r24
    rol r25
    lsl r24
    rol r25
    adiw r24,35
    add r24,r14
    adc r25,r15
    movw r22,r24
    ldi r20,lo8(walk_cache+86)
    ldi r21,hi8(walk_cache+86)
    ldi r18,4
    mov r24,r16
    call SequenceRead
    lds r24,walk_cache+86
    ldd r18,Y+4
    tst r18
    brne 1f
    neg r24
1:  call AirScaleOffset
    ld r18,Y
    ldd r19,Y+1
    add r24,r18
    adc r25,r19
    movw r22,r24
    call Clamp
    movw r14,r24
    sub r24,r22
    sbc r25,r23
    ld r18,Y
    call CombatShared7
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrs r16,0
    adiw r30,10
    st Z,r14
    std Z+1,r15
    lds r18,walk_cache+89
    lsr r18
    lsr r18
    std Z+3,r18
    lds r18,walk_cache+88
    mov r19,r18
    lsl r19
    clr r19
    rol r19
    std Z+8,r19
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    andi r18,1
    ldd r19,Y+4
    eor r18,r19
    std Z+4,r18
    call AirPointer16
    ld r18,Z
    ldd r19,Z+1
    clr r20
    clr r21
    sbrs r19,7
    rjmp 1f
    com r20
    com r21
1:  lds r22,walk_cache+87
    clr r23
    sbrc r22,7
    com r23
    add r19,r22
    adc r20,r23
    adc r21,r23
    call AirReactionPointer17
    st Z,r18
    std Z+1,r19
    std Z+2,r20
    std Z+3,r21
    clr r14
    clr r15
    sbrc r21,7
    rjmp .Lair_publish_below
    tst r20
    brne .Lair_publish_high
    movw r24,r18
    call AirHeightLift
    mov r14,r24
    rjmp .Lair_publish_victim_lift
.Lair_publish_high:
    ldi r18,127
    mov r14,r18
    rjmp .Lair_publish_victim_lift
.Lair_publish_below:
    /* -height, truncated to whole source pixels before scaling. */
    com r19
    tst r18
    brne 1f
    inc r19
1:  clr r24
    mov r25,r19
    call AirHeightLift
    mov r15,r24
.Lair_publish_victim_lift:
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrs r16,0
    adiw r30,10
    std Z+6,r14
    std Z+7,r15
.Lair_publish_return:
    jmp CombatRestore0

/* Compile-oracle baseline, then explicit interruptible PUSH/POP frames.
 * Source: air_throws.c. Runtime is this assembly file only. */
__SP_H__ = 0x3e
__SP_L__ = 0x3d
__SREG__ = 0x3f
__tmp_reg__ = 0
__zero_reg__ = 1
	.text
	.section	.text.AirNodeRead,"ax",@progbits
	.type	AirNodeRead, @function
AirNodeRead:
/* prologue: function */
/* frame size = 0 */
/* stack size = 0 */
.L__stack_usage = 0
	ldi r18,lo8(14)
	mul r24,r18
	movw r30,r0
	clr __zero_reg__
	subi r30,lo8(-(game+113))
	sbci r31,hi8(-(game+113))
	ld r25,Z
	lds r22,walk_cache+68
	lds r23,walk_cache+68+1
	ldi r18,lo8(107)
	mul r25,r18
	add r22,r0
	adc r23,r1
	clr __zero_reg__
	ldi r18,lo8(4)
	ldi r20,lo8(walk_cache+82)
	ldi r21,hi8(walk_cache+82)
	jmp SequenceRead
	.size	AirNodeRead, .-AirNodeRead
AIR_FUNC AirRead
    mov r19,r18
    AIR_PTR game+103,14,r24
    ldd r26,Z+8
    ldd r27,Z+9
    add r22,r26
    adc r23,r27
    mov r18,r19
    jmp SequenceRead
AIR_FUNC AirBeginContext
    std Y+10,r24
    mov r24,r16
    call AirNodeRead
    lds r18,walk_cache+83
    std Y+13,r18
    ret
AIR_FUNC AirStepContext
    mov r24,r16
    jmp AirIntegrate
/* Return Z=air and Z flag set only for the strictly-below-floor landing
 * predicate used by Guy and Chun-Li after a descending integration. */
AIR_FUNC AirBelowContext
    movw r30,r14
    ldd r18,Z+3
    sbrs r18,7
    rjmp .Lair_below_no
    ld r18,Z
    ldd r19,Z+1
    sbrs r19,7
    rjmp .Lair_below_no
    cpi r19,255
    brne .Lair_below_yes
    tst r18
    breq .Lair_below_yes
.Lair_below_no:
    ldi r18,1
    tst r18
    ret
.Lair_below_yes:
    clr r18
    ret
AIR_FUNC AirImpactContext
    lds r22,walk_cache+73
    mov r24,r16
    jmp AirDamage
AIR_FUNC AirReleaseContext
    mov r24,r16
    jmp AirRelease
AIR_FUNC AirThrowAdvance
.global AirThrowAdvance
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    clr r22
    clr r23
    ldi r20,lo8(walk_cache+64)
    ldi r21,hi8(walk_cache+64)
    ldi r18,18
    call AirRead
    mov r24,r16
    call AirNodeRead
    mov r24,r16
    call FighterIdentity
    mov r17,r24
    call AirPointer16
    movw r14,r30
    call AirReactionPointer16
    movw r28,r30
    mov r24,r16
    call GameActor
    adiw r26,3
    ld r18,X
    tst r18
    brne .Lair_adv_age
    inc r18
    st X,r18
    jmp .Lair_adv_publish
.Lair_adv_age:
    cpi r18,255
    breq 1f
    inc r18
    st X,r18
1:  cpi r17,1
    brne 1f
    jmp .Lair_adv_ken
1:  cpi r17,3
    brne 1f
    jmp .Lair_adv_charlie
1:  cpi r17,4
    breq .Lair_adv_guy_chun
    cpi r17,6
    breq .Lair_adv_guy_chun
    jmp .Lair_adv_bison
.Lair_adv_guy_chun:
    ldd r18,Y+11
    cpi r18,2
    brne .Lair_adv_gc_air
    ldd r18,Y+12
    dec r18
    std Y+12,r18
    brne 1f
    ldi r18,4
    std Y+11,r18
1:  jmp .Lair_adv_publish
.Lair_adv_gc_air:
    cpi r18,4
    brne .Lair_adv_gc_later
    call AirStepContext
    call AirBelowContext
    brne .Lair_adv_gc_not_ground
    st Z,r1
    std Z+1,r1
    ldi r18,8
    cpi r17,4
    breq .Lair_adv_chun_ground
    ldi r18,6
    std Y+11,r18
    call AirImpactContext
    lds r24,walk_cache+71
    rjmp .Lair_adv_gc_ground_begin
.Lair_adv_chun_ground:
    std Y+11,r18
    lds r24,walk_cache+72
.Lair_adv_gc_ground_begin:
    call AirBeginContext
    jmp .Lair_adv_publish
.Lair_adv_gc_not_ground:
    cpi r17,4
    brne .Lair_adv_gc_animate
    lds r18,walk_cache+84
    andi r18,127
    breq .Lair_adv_gc_animate
    ldi r18,6
    std Y+11,r18
    call AirImpactContext
    call AirReleaseContext
.Lair_adv_gc_animate:
    jmp .Lair_adv_animate
.Lair_adv_gc_later:
    cpi r17,4
    breq .Lair_adv_chun_later
    cpi r18,6
    brne .Lair_adv_gc_return_flight
    lds r18,walk_cache+84
    tst r18
    breq .Lair_adv_gc_animate
    ldi r18,8
    std Y+11,r18
    call AirReleaseContext
    movw r30,r14
    std Z+2,r1
    ldi r18,4
    std Z+3,r18
    call AirStepContext
    rjmp .Lair_adv_gc_animate
.Lair_adv_chun_later:
    cpi r18,6
    breq .Lair_adv_gc_return_flight
    cpi r18,8
    brne .Lair_adv_chun_wait
    ldi r18,10
    std Y+11,r18
    ldi r22,17
    mov r24,r16
    call AirDamage
    call AirReleaseContext
    rjmp .Lair_adv_gc_animate
.Lair_adv_chun_wait:
    lds r18,walk_cache+84
    sbrs r18,7
    rjmp .Lair_adv_gc_animate
    jmp .Lair_adv_finish
.Lair_adv_gc_return_flight:
    call AirStepContext
    call AirBelowContext
    brne .Lair_adv_gc_animate
    jmp .Lair_adv_finish
.Lair_adv_ken:
    ldd r18,Y+11
    cpi r18,2
    brne .Lair_adv_ken_air
    ldd r18,Y+12
    dec r18
    std Y+12,r18
    brne .Lair_adv_ken_animate
    ldi r18,4
    std Y+11,r18
.Lair_adv_ken_animate:
    jmp .Lair_adv_animate
.Lair_adv_ken_air:
    cpi r18,4
    brne .Lair_adv_ken_later
    std Y+4,r1
    std Y+5,r1
    call CombatShared23
    sbrc r19,7
    rjmp .Lair_adv_ken_floor
    or r19,r18
    brne .Lair_adv_ken_animate
.Lair_adv_ken_floor:
    clr r19
    tst r18
    breq 1f
    com r19
1:  std Z+1,r19
    ldi r18,6
    std Y+11,r18
    call CombatShared24
    ldi r19,hi8(-1024)
    tst r18
    breq 1f
    ldi r19,hi8(1024)
1:  movw r30,r14
    std Z+4,r1
    std Z+5,r19
    std Z+2,r1
    std Z+3,r1
    std Y+4,r1
    std Y+5,r1
    std Y+6,r1
    std Y+7,r1
    rjmp .Lair_adv_ken_animate
.Lair_adv_ken_later:
    cpi r18,6
    brne .Lair_adv_ken_wait
    call AirStepContext
    lds r18,walk_cache+84
    andi r18,127
    breq .Lair_adv_ken_animate
    ldi r18,8
    std Y+11,r18
    call AirImpactContext
    call AirReleaseContext
    rjmp .Lair_adv_ken_animate
.Lair_adv_ken_wait:
    lds r18,walk_cache+84
    sbrs r18,7
    rjmp .Lair_adv_ken_animate
    call CombatShared24
    ldi r19,1
    eor r18,r19
    st X,r18
    jmp .Lair_adv_finish
.Lair_adv_charlie:
    ldd r18,Y+11
    cpi r18,2
    brne .Lair_adv_charlie_air
    ldd r18,Y+12
    dec r18
    std Y+12,r18
    breq 1f
    jmp .Lair_adv_animate
1:  ldi r18,4
    std Y+11,r18
.Lair_adv_charlie_air:
    cpi r18,4
    brne .Lair_adv_charlie_ground
    call CombatShared23
    sbrc r19,7
    rjmp .Lair_adv_charlie_floor
    or r19,r18
    breq .Lair_adv_charlie_floor
    jmp .Lair_adv_animate
.Lair_adv_charlie_floor:
    st Z,r1
    std Z+1,r1
    ldi r18,6
    std Y+11,r18
    call AirImpactContext
    lds r24,walk_cache+71
    call AirBeginContext
    jmp .Lair_adv_publish
.Lair_adv_charlie_ground:
    cpi r18,6
    brne .Lair_adv_charlie_wait
    lds r18,walk_cache+84
    tst r18
    brne 1f
    jmp .Lair_adv_animate
1:  ldi r18,8
    std Y+11,r18
    call AirReleaseContext
    jmp .Lair_adv_animate
.Lair_adv_charlie_wait:
    lds r18,walk_cache+84
    sbrc r18,7
    rjmp .Lair_adv_finish
    jmp .Lair_adv_animate
.Lair_adv_bison:
    ldd r18,Y+11
    cpi r18,2
    brne .Lair_adv_bison_flight
    lds r18,walk_cache+84
    cpi r18,2
    breq 1f
    call AirStepContext
1:  lds r18,walk_cache+84
    cpi r18,1
    brne .Lair_adv_animate
    ldi r18,4
    std Y+11,r18
    call AirImpactContext
    call AirReleaseContext
    call CombatShared24
    ldi r24,lo8(-170)
    ldi r25,hi8(-170)
    ldi r22,3
    clr r23
    tst r18
    breq 1f
    ldi r24,lo8(170)
    ldi r25,hi8(170)
    ldi r22,lo8(-3)
    ldi r23,hi8(-3)
1:  movw r30,r14
    std Z+2,r1
    std Z+3,r1
    std Z+4,r24
    std Z+5,r25
    std Y+4,r22
    std Y+5,r23
    rjmp .Lair_adv_animate
.Lair_adv_bison_flight:
    call CombatShared23
    sbrc r19,7
    rjmp .Lair_adv_finish
    or r19,r18
    brne .Lair_adv_animate
.Lair_adv_finish:
    mov r24,r16
    call GameActor
    movw r30,r26
    std Z+6,r1
    movw r24,r26
    clr r22
    call State
    movw r30,r28
    ldi r24,14
    call GameClear
    sts game+144,r1
    rjmp .Lair_adv_return
.Lair_adv_animate:
    ldd r18,Y+13
    dec r18
    std Y+13,r18
    brne .Lair_adv_publish
    lds r24,walk_cache+85
    call AirBeginContext
.Lair_adv_publish:
    mov r24,r16
    call AirPublish
.Lair_adv_return:
    jmp CombatRestore0

AIR_FUNC TryAirThrow
.global TryAirThrow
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
    movw r10,r22
    andi r20,2
    andi r21,4
    or r20,r21
    brne 1f
    jmp .Lair_try_return
1:  sbrc r11,7
    jmp .Lair_try_return
    call GameActor
    movw r28,r26
    ldd r18,Y+2
    cpi r18,4
    breq .Lair_try_jump_eligible
    cpi r18,19
    breq 1f
    jmp .Lair_try_return
1:  ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r16
    adc r31,r1
    ld r18,Z
    subi r18,4
    cpi r18,2
    brlo .Lair_try_jump_eligible
    jmp .Lair_try_return
.Lair_try_jump_eligible:
    ldd r18,Y+7
    tst r18
    breq 1f
    cpi r18,255
    breq 1f
    jmp .Lair_try_return
1:  ldd r18,Y+5
    tst r18
    brne 1f
    jmp .Lair_try_return
1:  ldd r18,Y+6
    tst r18
    brne 1f
    jmp .Lair_try_return
1:  mov r24,r16
    call Recoiling
    tst r24
    breq 1f
    jmp .Lair_try_return
1:  ldi r24,1
    eor r24,r16
    call GameActor
    movw r30,r26
    ldd r18,Z+5
    tst r18
    brne 1f
    jmp .Lair_try_return
1:  ldd r18,Z+6
    tst r18
    brne 1f
    jmp .Lair_try_return
1:  ldd r18,Z+2
    cpi r18,4
    breq 1f
    cpi r18,18
    breq 1f
    cpi r18,19
    breq 1f
    jmp .Lair_try_return
1:  movw r24,r30
    call Invulnerable
    tst r24
    breq 1f
    jmp .Lair_try_return
1:  mov r24,r16
    call FighterIdentity
    mov r17,r24
    cpi r24,1
    breq .Lair_try_supported
    cpi r24,3
    breq .Lair_try_supported
    cpi r24,4
    breq .Lair_try_supported
    cpi r24,6
    breq .Lair_try_supported
    cpi r24,8
    breq .Lair_try_supported
    jmp .Lair_try_return
.Lair_try_supported:
    mov r24,r16
    ldi r22,10
    clr r23
    ldi r20,lo8(walk_cache+176)
    ldi r21,hi8(walk_cache+176)
    ldi r18,2
    call TauntRead
    lds r14,walk_cache+176
    lds r15,walk_cache+177
    mov r18,r14
    or r18,r15
    brne 1f
    jmp .Lair_try_return
1:  mov r24,r16
    movw r22,r14
    ldi r20,lo8(walk_cache+64)
    ldi r21,hi8(walk_cache+64)
    ldi r18,18
    call SequenceRead
    call JumpSeedContext
    ldi r18,48
    cpi r17,4
    brne 1f
    lds r19,walk_cache+103
    sbrc r19,7
    ldi r18,32
1:  lds r19,walk_cache+99
    sbrc r19,7
    jmp .Lair_try_return
    cp r19,r18
    brsh 1f
    jmp .Lair_try_return
1:  ld r24,Y
    ldd r25,Y+1
    call SourceX
    movw r12,r24
    ldi r24,1
    eor r24,r16
    call GameActor
    ld r24,X+
    ld r25,X
    call SourceX
    sub r12,r24
    sbc r13,r25
    lds r24,walk_cache+64
    ldd r18,Y+4
    tst r18
    brne 1f
    neg r24
1:  clr r25
    sbrc r24,7
    com r25
    add r12,r24
    adc r13,r25
    lds r18,walk_cache+65
    add r12,r18
    adc r13,r1
    lsl r18
    cp r18,r12
    cpc r1,r13
    brsh 1f
    jmp .Lair_try_return
1:  ldi r24,1
    eor r24,r16
    call CollisionLift
    clr r25
    lds r18,walk_cache+99
    sub r24,r18
    sbc r25,r1
    lds r18,walk_cache+66
    clr r19
    sbrc r18,7
    com r19
    sub r24,r18
    sbc r25,r19
    lds r18,walk_cache+67
    add r24,r18
    adc r25,r1
    lsl r18
    cp r18,r24
    cpc r1,r25
    brsh 1f
    jmp .Lair_try_return
1:  ldi r24,1
    eor r24,r16
    ldi r22,lo8(walk_cache)
    ldi r23,hi8(walk_cache)
    call FighterShape
    lds r18,walk_cache+16
    andi r18,7
    brne 1f
    jmp .Lair_try_return
1:  ldi r24,1
    eor r24,r16
    call GamePose
    sts command_victim_pose,r24
    sts command_victim_pose+1,r25
    ldi r18,64
    sts game+144,r18
    ldi r17,1
    eor r17,r16
    call ThrowCommit
    mov r24,r16
    call FighterIdentity
    mov r17,r24
    ldd r11,Y+4
    call AirSeedStore
    cpi r17,1
    brne .Lair_try_other_facing
    mov r18,r24
    or r18,r25
    breq .Lair_try_kinematics
    ldi r18,1
    sbrc r25,7
    clr r18
    std Y+4,r18
    rjmp .Lair_try_kinematics
.Lair_try_other_facing:
    cpi r17,6
    brne .Lair_try_chun_facing
    std Z+4,r1
    std Z+5,r1
    sts walk_cache+104,r1
    sts walk_cache+105,r1
    ldi r18,1
    sbrc r10,6
    clr r18
    std Y+4,r18
    rjmp .Lair_try_kinematics
.Lair_try_chun_facing:
    cpi r17,4
    brne .Lair_try_bison_velocity
    clr r18
    sbrc r10,6
    inc r18
    std Y+4,r18
    rjmp .Lair_try_kinematics
.Lair_try_bison_velocity:
    std Z+2,r1
    std Z+3,r1
.Lair_try_kinematics:
    call AirSeedAxesStore
    std Z+8,r14
    std Z+9,r15
    lds r18,walk_cache+70
    std Z+10,r18
    ldi r18,2
    std Z+11,r18
    ldi r18,12
    cpi r17,1
    brne 1f
    ldi r18,10
1:  cpi r17,8
    brne 1f
    clr r18
1:  std Z+12,r18
    mov r24,r16
    call AirNodeRead
    call AirReactionPointer16
    lds r18,walk_cache+83
    std Z+13,r18
.Lair_try_return:
    jmp CombatRestore1

AIR_FUNC JumpSeedContext
.global JumpSeedContext
    mov r24,r16
    ldi r22,12
    clr r23
    ldi r20,lo8(walk_cache+90)
    ldi r21,hi8(walk_cache+90)
    ldi r18,2
    call TauntRead
    ldi r30,lo8(game+49)
    ldi r31,hi8(game+49)
    add r30,r16
    adc r31,r1
    ld r18,Z
    clr r24
    ldd r19,Y+2
    cpi r19,19
    brne .Lair_try_legacy_direction
    call CombatZ16_sequence_move
    ld r19,Z
    cpi r19,4
    breq .Lair_try_jump_seed
    ldi r24,12
    sbrc r18,7
    ldi r24,24
    rjmp .Lair_try_jump_seed
.Lair_try_legacy_direction:
    tst r18
    breq .Lair_try_jump_seed
    clr r19
    sbrc r18,7
    inc r19
    ldd r18,Y+4
    ldi r24,12
    cp r19,r18
    breq .Lair_try_jump_seed
    ldi r24,24
.Lair_try_jump_seed:
    clr r25
    lds r18,walk_cache+90
    lds r19,walk_cache+91
    add r24,r18
    adc r25,r19
    movw r22,r24
    ldi r20,lo8(walk_cache+96)
    ldi r21,hi8(walk_cache+96)
    ldi r18,12
    mov r24,r16
    call SequenceRead
    sts walk_cache+98,r1
    sts walk_cache+99,r1
    lds r18,walk_cache+96
    ldd r19,Y+3
.Lair_try_jump_loop:
    cp r18,r19
    brsh .Lair_try_jump_ready
    lds r22,walk_cache+98
    lds r23,walk_cache+99
    lds r24,walk_cache+102
    lds r25,walk_cache+103
    add r22,r24
    adc r23,r25
    sts walk_cache+98,r22
    sts walk_cache+99,r23
    lds r20,walk_cache+106
    lds r21,walk_cache+107
    add r24,r20
    adc r25,r21
    sts walk_cache+102,r24
    sts walk_cache+103,r25
    lds r22,walk_cache+100
    lds r23,walk_cache+101
    lds r20,walk_cache+104
    lds r21,walk_cache+105
    add r22,r20
    adc r23,r21
    sts walk_cache+100,r22
    sts walk_cache+101,r23
    inc r18
    rjmp .Lair_try_jump_loop
.Lair_try_jump_ready:
    ret

AIR_FUNC JumpSeed
.global JumpSeed
    push r16
    push r28
    push r29
    mov r16,r24
    call GameActor
    movw r28,r26
    call JumpSeedContext
    jmp CombatRestore4


.global AirStepContext

AIR_FUNC AirPointer16
    AIR_PTR game+83,9,r16
    ret

AIR_FUNC AirReactionPointer16
    AIR_PTR game+103,14,r16
    ret

AIR_FUNC AirReactionPointer17
    AIR_PTR game+103,14,r17
    ret
