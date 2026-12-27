/* Packed native rock records: [Y|sprite code, flags|hit, timer].
 * Slot0/outside1..6 retains each original accessor's sentinel.
 * All temporaries are call-clobbered. RockX avoids three accessor calls. */
.section .text.ArcadeRockY,"ax",@progbits
.global ArcadeRockY
.type ArcadeRockY,@function
ArcadeRockY:
    dec r24
    cpi r24,6
    brsh .L_rock_y_absent
    ldi r25,3
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_rocks))
    sbci r31,hi8(-(arcade_rocks))
    ld r24,Z
    andi r24,248
    ret
.L_rock_y_absent:
    ldi r24,96
    ret
.size ArcadeRockY,.-ArcadeRockY

.section .text.ArcadeRockFlags,"ax",@progbits
.global ArcadeRockFlags
.type ArcadeRockFlags,@function
ArcadeRockFlags:
    dec r24
    cpi r24,6
    brsh .L_rock_flags_absent
    ldi r25,3
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_rocks))
    sbci r31,hi8(-(arcade_rocks))
    ldd r24,Z+1
    cpi r24,255
    breq .L_rock_flags_return
    andi r24,223
.L_rock_flags_return:
    ret
.L_rock_flags_absent:
    ldi r24,255
    ret
.size ArcadeRockFlags,.-ArcadeRockFlags

.section .text.ArcadeRockX,"ax",@progbits
.global ArcadeRockX
.type ArcadeRockX,@function
ArcadeRockX:
    mov r22,r24
    dec r24
    cpi r24,6
    brsh .L_rock_x_zero
    ldi r25,3
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_rocks))
    sbci r31,hi8(-(arcade_rocks))
    ldd r18,Z+1
    sbrc r18,4
    rjmp .L_rock_x_zero
    ld r19,Z
    andi r19,248
    brne .L_rock_x_spawn
    sbrs r18,7
    rjmp .L_rock_x_spawn
    ldd r19,Z+2
    cpi r19,4
    brlo .L_rock_x_zero
.L_rock_x_spawn:
    ldi r24,1
    call ArcadeSpawn
    tst r24
    breq .L_rock_x_return
    swap r24
    andi r24,240
    inc r24
.L_rock_x_return:
    ret
.L_rock_x_zero:
    clr r24
    ret
.size ArcadeRockX,.-ArcadeRockX

.section .text.ArcadeRockHit,"ax",@progbits
.global ArcadeRockHit
.type ArcadeRockHit,@function
ArcadeRockHit:
    dec r24
    cpi r24,6
    brsh .L_rock_hit_zero
    ldi r25,3
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_rocks))
    sbci r31,hi8(-(arcade_rocks))
    ldd r24,Z+1
    cpi r24,255
    breq .L_rock_hit_zero
    sbrs r24,5
    rjmp .L_rock_hit_zero
    ldi r24,255
    ret
.L_rock_hit_zero:
    clr r24
    ret
.size ArcadeRockHit,.-ArcadeRockHit

.section .text.ArcadeRockTimer,"ax",@progbits
.global ArcadeRockTimer
.type ArcadeRockTimer,@function
ArcadeRockTimer:
    dec r24
    cpi r24,6
    brsh .L_rock_timer_zero
    ldi r25,3
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_rocks))
    sbci r31,hi8(-(arcade_rocks))
    ldd r24,Z+2
    ret
.L_rock_timer_zero:
    clr r24
    ret
.size ArcadeRockTimer,.-ArcadeRockTimer

.section .text.ArcadeRockSprite,"ax",@progbits
.global ArcadeRockSprite
.type ArcadeRockSprite,@function
ArcadeRockSprite:
    dec r24
    cpi r24,6
    brsh .L_rock_sprite_absent
    ldi r25,3
    mul r24,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_rocks))
    sbci r31,hi8(-(arcade_rocks))
    ld r24,Z
    andi r24,7
    cpi r24,2
    brlo .L_rock_sprite_whole
    cpi r24,4
    brsh .L_rock_sprite_gone
    subi r24,lo8(-114)
    ret
.L_rock_sprite_whole:
    subi r24,lo8(-30)
    ret
.L_rock_sprite_absent:
    ldi r24,30
    ret
.L_rock_sprite_gone:
    ldi r24,50
    ret
.size ArcadeRockSprite,.-ArcadeRockSprite
