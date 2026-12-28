/* Native enemy order: frame low three bits select the first of eight.
 * Skip an inflated hooked enemy because foreground already draws it.
 * Three saved registers; no 16-bit pass index or high frame-byte read. */
.section .text.DrawEnemiesRotating,"ax",@progbits
.global DrawEnemiesRotating
.type DrawEnemiesRotating,@function
DrawEnemiesRotating:
    push r16
    push r17
    push r28
    mov r17,r24
    lds r16,arcade_world_frame
    andi r16,7
    ldi r28,8
.L_rotate_next:
    lds r24,arcade_draw_closed
    tst r24
    brne .L_rotate_done
    mov r24,r16
    inc r24
    cp r24,r17
    brne .L_rotate_draw
    ldi r25,11
    mul r16,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(arcade_enemies))
    sbci r31,hi8(-(arcade_enemies))
    ld r24,Z
    andi r24,60
    brne .L_rotate_advance
.L_rotate_draw:
    mov r24,r16
    call Enemy
.L_rotate_advance:
    inc r16
    andi r16,7
    dec r28
    brne .L_rotate_next
.L_rotate_done:
    pop r28
    pop r17
    pop r16
    ret
.size DrawEnemiesRotating,.-DrawEnemiesRotating
