/* Select an axis target and candidate direction using byte comparisons.
 * e=r25:r24, vertical=r22 (any nonzero). Only call-clobbered registers.
 * Store the candidate before reverse rejection, exactly as native Try does. */
.section .text.Pursue,"ax",@progbits
.global Pursue
.type Pursue,@function
Pursue:
    movw r30,r24
    tst r22
    breq .L_pursue_horizontal
    lds r18,arcade_game_state+1
    ldd r19,Z+4
    rjmp .L_pursue_kind
.L_pursue_horizontal:
    lds r18,arcade_game_state
    ldd r19,Z+3
.L_pursue_kind:
    ld r24,Z
    sbrc r24,0
    rjmp .L_pursue_choose
    lds r24,arcade_game_state+35
    sbrs r24,0
    rjmp .L_pursue_equal
    ldi r18,0
    tst r22
    breq .L_pursue_equal
    ldi r18,8
.L_pursue_equal:
    cp r18,r19
    breq .L_pursue_none
.L_pursue_choose:
    tst r22
    breq .L_pursue_choose_x
    ldi r20,0
    cp r18,r19
    brlo .L_pursue_try
    ldi r20,4
    rjmp .L_pursue_try
.L_pursue_choose_x:
    ldi r20,6
    cp r18,r19
    brlo .L_pursue_try
    ldi r20,2
.L_pursue_try:
    std Z+10,r20
    ldd r18,Z+9
    subi r18,lo8(-4)
    andi r18,7
    cp r18,r20
    breq .L_pursue_none
    ldd r22,Z+4
    ldd r24,Z+3
    rjmp ArcadeEnemyWalkable
.L_pursue_none:
    clr r24
    ret
.size Pursue,.-Pursue
