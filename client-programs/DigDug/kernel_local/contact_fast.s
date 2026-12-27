/* Native Manhattan contact radius <10; flame radius <11 on each axis.
 * Byte subtraction plus carry handles the full0..255 coordinate range,
 * including wrap boundaries, without treating opposite edges as adjacent.
 * Only call-clobbered registers are used; r1 stays zero. Hits tail-call
 * the unchanged C damage handler (fire=r24,slot=r22). */
.section .text.ArcadePlayerContact,"ax",@progbits
.global ArcadePlayerContact
.type ArcadePlayerContact,@function
ArcadePlayerContact:
    lds r24,arcade_life+3
    sbrc r24,7
    ret
    lds r18,arcade_game_state
    lds r19,arcade_game_state+1
    ldi r30,lo8(arcade_enemies)
    ldi r31,hi8(arcade_enemies)
    clr r22
.L_contact_next_slot:
    ld r24,Z
    andi r24,188
    brne .L_contact_next
    ldd r24,Z+3
    sub r24,r18
    brcc .L_contact_x_positive
    neg r24
.L_contact_x_positive:
    cpi r24,10
    brsh .L_contact_next
    ldi r20,10
    sub r20,r24
    ldd r24,Z+4
    sub r24,r19
    brcc .L_contact_y_positive
    neg r24
.L_contact_y_positive:
    cp r24,r20
    brsh .L_contact_next
    clr r24
    jmp ArcadePlayerHit
.L_contact_next:
    adiw r30,11
    inc r22
    cpi r22,8
    brlo .L_contact_next_slot
    ret
.size ArcadePlayerContact,.-ArcadePlayerContact

.section .text.ArcadePlayerFireHit,"ax",@progbits
.global ArcadePlayerFireHit
.type ArcadePlayerFireHit,@function
ArcadePlayerFireHit:
    lds r18,arcade_life+3
    sbrc r18,7
    ret
    lds r18,arcade_coop
    sbrc r18,0
    rjmp .L_fire_2p
.L_fire_one:
    lds r18,arcade_game_state
    sub r24,r18
    brcc .L_fire_x_positive
    neg r24
.L_fire_x_positive:
    cpi r24,11
    brsh .L_fire_return
    lds r18,arcade_game_state+1
    sub r22,r18
    brcc .L_fire_y_positive
    neg r22
.L_fire_y_positive:
    cpi r22,11
    brsh .L_fire_return
    ldi r24,1
    clr r22
    jmp ArcadePlayerHit
.L_fire_return:
    ret
.L_fire_2p:
    push r24
    push r22
    sbrc r18,1
    rjmp .L_fire_2p_p2
    lds r19,arcade_game_state+24
    sbrs r19,0
    rcall .L_fire_one
.L_fire_2p_p2:
    pop r22
    pop r24
    lds r18,arcade_coop
    sbrc r18,2
    ret
    call CoopSwapPlayer
    lds r19,arcade_game_state+24
    sbrs r19,0
    rcall .L_fire_one
    jmp CoopSwapPlayer
.size ArcadePlayerFireHit,.-ArcadePlayerFireHit
