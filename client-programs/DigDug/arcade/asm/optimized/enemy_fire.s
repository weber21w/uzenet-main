/* ArcadeEnemyFireLength(slot): native state/range/timer mapping unchanged.
 * Reject inactive fire before reading the timer. Direct pointer and no frame. */
.section .text.ArcadeEnemyFireLength,"ax",@progbits
.global ArcadeEnemyFireLength
.type ArcadeEnemyFireLength,@function
ArcadeEnemyFireLength:
    ldi r25,11
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_enemies))
    sbci r31,hi8(-(arcade_enemies))
    ld r24,Z
    cpi r24,1
    brne .L_fire_zero
    ldd r25,Z+2
    sbrc r25,7
    rjmp .L_fire_zero
    ldd r18,Z+1
    sbrs r18,6
    rjmp .L_fire_zero
    ldd r18,Z+7
    cpi r18,4
    breq .L_fire_return
    andi r25,3
    cpi r18,3
    breq .L_fire_three
    cpi r18,2
    breq .L_fire_two
    cpi r18,1
    brne .L_fire_zero
    tst r25
    brne .L_fire_zero
    ldi r24,3
    ret
.L_fire_two:
    cpi r25,2
    brsh .L_fire_zero
    ldi r24,3
    sub r24,r25
    ret
.L_fire_three:
    cpi r25,2
    brsh .L_fire_return
    ldi r24,2
.L_fire_return:
    ret
.L_fire_zero:
    clr r24
    ret
.size ArcadeEnemyFireLength,.-ArcadeEnemyFireLength
