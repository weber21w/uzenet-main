#if !GAUNTLET_TAS_COMPAT
.section .text.PlayerMotion,"ax",@progbits
.global PlayerMotion
.type PlayerMotion,@function
/* x r24,y r22,who r20,prior_work r18 -> packed x/y r25:r24.
 * r16/r17 axes, r12 who,r13 prior, r11 old moves,r10 speed,
 * r9:r8 initial diagonal obstruction. No gameplay work limits change. */
PlayerMotion:
    clr r26
    clr r27
    ldi r30,lo8(pm(.Lmotion_start))
    ldi r31,hi8(pm(.Lmotion_start))
    jmp __prologue_saves__+12
.Lmotion_start:
    mov r16,r24
    mov r17,r22
    mov r12,r20
    mov r13,r18
    lds r24,player_attack
    cpi r24,17
    brne 1f
    rjmp .Lmotion_done
1:  lds r11,player_moves
    clr r8
    clr r9
    rcall .Lmotion_diagonal
    breq .Lmotion_direction
    ldi r18,1
    rcall .Lmotion_probe
    movw r8,r24
    sbiw r24,1
    brne .Lmotion_direction
    mov r14,r16
    clr r16
    ldi r18,1
    rcall .Lmotion_probe
    or r24,r25
    breq .Lmotion_direction
    mov r16,r14
    mov r14,r17
    clr r17
    ldi r18,1
    rcall .Lmotion_probe
    or r24,r25
    breq .Lmotion_direction
    mov r17,r14
    rcall .Lmotion_facing
    sts player_attack,r1
    rjmp .Lmotion_done
.Lmotion_direction:
    rcall .Lmotion_facing
    ldi r30,lo8(hero_speed)
    ldi r31,hi8(hero_speed)
    rcall .Lmotion_diagonal
    breq 1f
    ldi r30,lo8(hero_diagonal)
    ldi r31,hi8(hero_diagonal)
1:  lds r24,player_upgrades
    andi r24,4
    lds r25,player_class
    or r24,r25
    add r30,r24
    adc r31,r1
    lpm r10,Z
    rcall .Lmotion_diagonal
    breq .Lmotion_axes
.Lmotion_sweep:
    mov r18,r10
    rcall .Lmotion_probe
    or r24,r25
    breq .Lmotion_advance
    mov r24,r10
    cpi r24,2
    brlo .Lmotion_blocked
    mov r24,r8
    or r24,r9
    brne .Lmotion_blocked
    dec r10
    rjmp .Lmotion_sweep
.Lmotion_blocked:
    mov r24,r9
    andi r24,3
    breq .Lmotion_axes
    ldi r18,1
    rcall .Lmotion_endpoint
    call PlayerBumpAt
    rjmp .Lmotion_coordinates
.Lmotion_advance:
    mov r18,r10
    rcall .Lmotion_endpoint
    sts player_px,r24
    sts player_px+1,r25
    sts player_py,r22
    sts player_py+1,r23
    mov r18,r10
    lsl r18
    lds r24,player_moves
    lds r25,player_moves+1
    add r24,r18
    adc r25,r1
    sts player_moves,r24
    sts player_moves+1,r25
    sts player_attack,r1
    rjmp .Lmotion_coordinates
.Lmotion_axes:
    tst r16
    breq .Lmotion_axis_y
    mov r24,r16
    clr r22
    mov r20,r10
    ldi r18,1
    cpse r17,r1
    clr r18
    push r16
    mov r16,r13
    call PlayerAxis
    pop r16
.Lmotion_axis_y:
    tst r17
    breq .Lmotion_coordinates
    lds r24,player_transition
    tst r24
    brne .Lmotion_coordinates
    lds r24,interaction_work
    cp r24,r13
    brne .Lmotion_coordinates
    clr r24
    mov r22,r17
    mov r20,r10
    ldi r18,1
    cpse r16,r1
    clr r18
    push r16
    mov r16,r13
    call PlayerAxis
    pop r16
.Lmotion_coordinates:
    lds r24,player_px
    lds r25,player_px+1
    andi r25,1
    sts player_px+1,r25
    rcall .Lmotion_tile
    sts player_x,r24
    lds r24,player_py
    lds r25,player_py+1
    rcall .Lmotion_tile
    sts player_y,r24
    lds r24,player_moves
    cp r24,r11
    breq .Lmotion_done
    mov r24,r12
    call PlayerRelink
.Lmotion_done:
    mov r24,r16
    mov r25,r17
    ldi r30,12
    jmp __epilogue_restores__+12
.Lmotion_facing:
    mov r24,r16
    mov r22,r17
    call Facing
    sts player_direction,r24
    ret
.Lmotion_diagonal:
    tst r16
    breq 1f
    tst r17
1:  ret
.Lmotion_probe:
    rcall .Lmotion_endpoint
    jmp PlayerObstruction
.Lmotion_endpoint:
    lds r24,player_px
    lds r25,player_px+1
    muls r16,r18
    add r24,r0
    adc r25,r1
    lds r22,player_py
    lds r23,player_py+1
    muls r17,r18
    add r22,r0
    adc r23,r1
    clr r1
    ret
.Lmotion_tile:
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
    ret
.size PlayerMotion,.-PlayerMotion
#endif
