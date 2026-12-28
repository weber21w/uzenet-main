/* Display-only round1 entrance. Script scratch=x,y,fractional clock in
 * arcade_demo[3]; no native actor/AI/timing state is changed. Native shaft
 * is masked only while READY freezes terrain reads; original tiles are
 * reconstructed before the music ends. All registers are call-clobbered. */
.section .text.ArcadeEntryTerrain,"ax",@progbits
.global ArcadeEntryTerrain
.type ArcadeEntryTerrain,@function
ArcadeEntryTerrain:
    lds r24,arcade_intro
    tst r24
    breq .L_entry_abort
    cpi r24,1
    breq .L_entry_round
    ret
.L_entry_abort:
    /* Explicitly ending the presentation also restores the native map.
     * Fractional clocks are multiples of16 plus the active low-bit tag. */
    lds r25,arcade_demo+2
    sbrs r25,0
    ret
    lds r24,arcade_game_state+7
    cpi r24,1
    breq .L_entry_restore
    ret
.L_entry_restore:
    ldi r24,113
    sts arcade_demo,r24
    ldi r19,128
    sts arcade_demo+1,r19
    rjmp .L_entry_paint
.L_entry_round:
    lds r24,arcade_game_state+7
    cpi r24,1
    breq .L_entry_y
    ret
.L_entry_y:
    lds r19,arcade_demo+1
    cpi r19,128
    brlo .L_entry_active
    ret
.L_entry_active:
    lds r24,arcade_demo
    ldi r20,80
    cpi r24,113
    brne .L_entry_speed
    ldi r20,64
.L_entry_speed:
    lds r25,arcade_demo+2
    sub r25,r20
    sts arcade_demo+2,r25
    brcc .L_entry_paint
    cpi r24,113
    breq .L_entry_down
    subi r24,2
    sts arcade_demo,r24
    rjmp .L_entry_paint
.L_entry_down:
    subi r19,lo8(-2)
    sts arcade_demo+1,r19
.L_entry_paint:
    subi r19,lo8(-31)
    ldi r18,4
    ldi r20,32
    ldi r30,lo8(vram+124)
    ldi r31,hi8(vram+124)
.L_entry_row:
    ldi r21,142
    cpi r18,12
    brlo .L_entry_depth
    ldi r21,162
.L_entry_depth:
    cpi r18,4
    brne .L_entry_mask
    ldi r21,205
.L_entry_mask:
    mov r22,r21
    cpi r24,113
    brne .L_entry_store
    cp r19,r20
    brlo .L_entry_store
    subi r21,11
    mov r22,r21
    dec r22
    cpi r18,4
    brne .L_entry_bottom
    ldi r21,143
    mov r22,r21
.L_entry_bottom:
    cpi r18,18
    brne .L_entry_store
    ldi r21,140
    mov r22,r21
.L_entry_store:
    st Z,r21
    std Z+1,r22
    adiw r30,28
    subi r20,lo8(-8)
    inc r18
    cpi r18,19
    brlo .L_entry_row
.L_entry_done:
    /* Mask Round 1 center chamber (rows 18..19, cols 10..15) to solid dirt
     * until Dig Dug lands at y==128 (r19==159), then restore native tiles. */
    sbiw r30,30                  /* Z = vram + 514 (row 18, col 10) */
    cpi r19,159
    breq .L_entry_open_room
    ldi r21,162
    st Z,r21
    std Z+1,r21
    std Z+4,r21
    std Z+5,r21
    ldi r21,182
    std Z+28,r21
    std Z+29,r21
    std Z+30,r21
    std Z+31,r21
    std Z+32,r21
    std Z+33,r21
    cpi r24,113
    brne .L_entry_return
    cpi r19,152
    brlo .L_entry_return
    ldi r21,177
    std Z+30,r21
    std Z+31,r21
    ret
.L_entry_open_room:
    ld r21,Z
    cpi r21,162
    brne .L_entry_clear_tag
    ldi r21,154
    st Z,r21
    ldi r21,156
    std Z+1,r21
    std Z+4,r21
    ldi r21,158
    std Z+5,r21
    ldi r21,175
    std Z+28,r21
    ldi r21,177
    std Z+29,r21
    std Z+30,r21
    std Z+31,r21
    std Z+32,r21
    ldi r21,179
    std Z+33,r21
.L_entry_clear_tag:
    sts arcade_demo+2,r1
.L_entry_return:
    ret
.size ArcadeEntryTerrain,.-ArcadeEntryTerrain

/* Normal player selector matches the C renderer, including dirt contact,
 * action priority and native death codes. Intro substitutes only draw args.
 * Actor ABI: x=r25:r24,y=r23:r22,frame=r20. Tail call adds no saved frame. */
.section .text.ArcadeDrawPlayer,"ax",@progbits
.global ArcadeDrawPlayer
.type ArcadeDrawPlayer,@function
ArcadeDrawPlayer:
    ldi r30,lo8(arcade_game_state)
    ldi r31,hi8(arcade_game_state)
    lds r24,arcade_intro
    cpi r24,1
    brne .L_player_normal
    ldd r24,Z+7
    cpi r24,1
    brne .L_player_normal
    lds r22,arcade_demo+1
    cpi r22,128
    brsh .L_player_normal
    lds r24,arcade_demo
    ldi r20,52
    mov r21,r24
    cpi r24,113
    brne .L_player_entry_pose
    ldi r20,28
    mov r21,r22
.L_player_entry_pose:
    lsr r21
    lsr r21
    andi r21,1
    add r20,r21
    rjmp .L_player_coordinates
.L_player_normal:
    ldd r18,Z+5
    ldd r19,Z+6
    sbrs r18,7
    rjmp .L_player_base
    cpi r19,50
    breq .L_player_done
.L_player_base:
    ldd r24,Z+2
    andi r24,15
    ldi r20,0
    tst r24
    breq .L_player_pose
    ldi r20,26
    cpi r24,4
    breq .L_player_pose
    ldi r20,52
    cpi r24,6
    breq .L_player_pose
    ldi r20,65
.L_player_pose:
    ldi r21,7
    sbrc r18,7
    rjmp .L_player_death
    ldd r24,Z+24
    sbrc r24,0
    rjmp .L_player_add_pose
    ldi r21,6
    sbrc r18,3
    rjmp .L_player_add_pose
    ldd r24,Z+23
    ldi r21,4
    sbrs r24,1
    rjmp .L_player_motion
    sbrc r24,2
    inc r21
    rjmp .L_player_add_pose
.L_player_motion:
    mov r21,r19
    lsr r21
    andi r21,1
    sbrs r18,4
    subi r21,lo8(-2)
    rjmp .L_player_add_pose
.L_player_death:
    cpi r19,28
    breq .L_player_add_pose
    ldi r21,8
    cpi r19,76
    brsh .L_player_add_pose
    mov r21,r19
    subi r21,20
    andi r21,3
    subi r21,lo8(-9)
.L_player_add_pose:
    add r20,r21
    ld r24,Z
    ldd r22,Z+1
.L_player_coordinates:
    clr r25
    subi r24,17
    sbc r25,r1
    clr r23
    subi r22,lo8(-16)
    sbci r23,hi8(-16)
    jmp Actor
.L_player_done:
    ret
.size ArcadeDrawPlayer,.-ArcadeDrawPlayer
