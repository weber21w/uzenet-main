/* Four native terrain probes, in original short-circuit order.
 * Y holds the current native address across passage calls. The fourth probe
 * is a tail call after restoring Y; passage helpers already return bool. */
.section .text.ArcadeEnemyWalkable,"ax",@progbits
.global ArcadeEnemyWalkable
.type ArcadeEnemyWalkable,@function
ArcadeEnemyWalkable:
    andi r20,7
    push r28
    push r29
    subi r24,17
    lsr r24
    lsr r24
    lsr r24
    lsr r22
    lsr r22
    lsr r22
    ldi r28,160
    ldi r29,131
    add r28,r22
    adc r29,r1
    ldi r18,32
    mul r24,r18
    sub r28,r0
    sbc r29,r1
    clr r1
    cpi r20,2
    breq .L_walk_right
    cpi r20,4
    breq .L_walk_down
    tst r20
    breq .L_walk_up
.L_walk_left:
    movw r24,r28
    rcall HorizontalPassage
    tst r24
    breq .L_walk_blocked
    adiw r28,1
    movw r24,r28
    rcall HorizontalPassage
    tst r24
    breq .L_walk_blocked
    adiw r28,31
    movw r24,r28
    rcall HorizontalPassage
    tst r24
    breq .L_walk_blocked
    adiw r28,1
    rjmp .L_walk_horizontal_last
.L_walk_blocked:
    pop r29
    pop r28
.L_walk_no_frame:
    clr r24
    ret
.L_walk_right:
    sbiw r28,32
    movw r24,r28
    rcall HorizontalPassage
    tst r24
    breq .L_walk_blocked
    adiw r28,1
    movw r24,r28
    rcall HorizontalPassage
    tst r24
    breq .L_walk_blocked
    sbiw r28,33
    movw r24,r28
    rcall HorizontalPassage
    tst r24
    breq .L_walk_blocked
    adiw r28,1
.L_walk_horizontal_last:
    movw r24,r28
    pop r29
    pop r28
    rjmp HorizontalPassage
.L_walk_down:
    lds r18,arcade_game_state+35
    sbrc r18,0
    rjmp .L_walk_blocked
    adiw r28,1
    movw r24,r28
    rcall VerticalPassage
    tst r24
    breq .L_walk_blocked
    sbiw r28,32
    movw r24,r28
    rcall VerticalPassage
    tst r24
    breq .L_walk_blocked
    adiw r28,33
    movw r24,r28
    rcall VerticalPassage
    tst r24
    breq .L_walk_blocked
    sbiw r28,32
    rjmp .L_walk_vertical_last
.L_walk_up:
    movw r24,r28
    rcall VerticalPassage
    tst r24
    breq .L_walk_blocked
    sbiw r28,32
    movw r24,r28
    rcall VerticalPassage
    tst r24
    breq .L_walk_blocked
    adiw r28,31
    movw r24,r28
    rcall VerticalPassage
    tst r24
    breq .L_walk_blocked
    sbiw r28,32
.L_walk_vertical_last:
    movw r24,r28
    pop r29
    pop r28
    rjmp VerticalPassage
.size ArcadeEnemyWalkable,.-ArcadeEnemyWalkable
