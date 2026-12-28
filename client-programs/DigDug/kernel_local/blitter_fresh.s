/* Compact Mode 13 aligned fresh-tile composer (shared forward/flip merge).
 * ABI: r24=sprite, r22=RAM tile, r20=background ROM tile.
 * Writes all 32 output bytes; supports all four flip combinations; 0 pushes. */
.section .text.BlitFreshAligned,"ax",@progbits
.global BlitFreshAligned
.type BlitFreshAligned,@function
BlitFreshAligned:
    ldi r18,32
    mul r20,r18
    movw r20,r0
    lds r18,tile_table_hi
    add r21,r18
    ldi r18,32
    mul r22,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(ram_tiles))
    sbci r27,hi8(-(ram_tiles))
    sub r20,r26
    sbc r21,r27
    movw r22,r26
#if defined(DD_GAME_STATIC_BANKS) && MAX_SPRITES == 1
    lds r0,sprites+2
    lds r19,sprites+3
#else
    ldi r18,4
    mul r24,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(sprites))
    sbci r27,hi8(-(sprites))
    adiw r26,2
    ld r0,X+
    ld r19,X
#endif
#ifdef DD_GAME_STATIC_BANKS
    ldi r24,lo8(sprite_tiles)
    ldi r25,hi8(sprite_tiles)
    sbrc r19,6
    ldi r24,lo8(bonus_sprite_tiles)
    sbrc r19,6
    ldi r25,hi8(bonus_sprite_tiles)
#else
    mov r18,r19
    andi r18,0xc0
    swap r18
    lsr r18
    mov r26,r18
    clr r27
    subi r26,lo8(-(sprites_tile_banks))
    sbci r27,hi8(-(sprites_tile_banks))
    ld r24,X+
    ld r25,X
#endif
    ldi r18,32
    mul r0,r18
    add r24,r0
    adc r25,r1
    clr r1
    movw r26,r22
    sbrc r19,1
    adiw r24,28
    sbrc r19,0
    adiw r24,3
    ldi r18,8
.L_fresh_row:
    ldi r22,4
    mov r0,r22
.L_fresh_col:
    movw r30,r24
    lpm r22,Z
    sbrc r19,0
    rjmp .L_fresh_flip_src
    adiw r24,1
    rjmp .L_fresh_got_src
.L_fresh_flip_src:
    sbiw r24,1
    mov r30,r22
    ldi r31,hi8(BlitCodeFlipTable)
    lpm r22,Z
.L_fresh_got_src:
    cpi r22,225
    brlo .L_fresh_store
    movw r30,r26
    add r30,r20
    adc r31,r21
    lpm r23,Z
    cpi r22,255
    breq .L_fresh_bg
    mov r30,r23
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r23,Z
    cpi r22,240
    brsh .L_fresh_high
    subi r22,225
    andi r23,240
    or r22,r23
    rjmp .L_fresh_encode
.L_fresh_high:
    subi r22,240
    swap r22
    andi r23,15
    or r22,r23
.L_fresh_encode:
    mov r30,r22
    ldi r31,hi8(PaletteStandardToExtendedTable)
    lpm r22,Z
    rjmp .L_fresh_store
.L_fresh_bg:
    mov r22,r23
.L_fresh_store:
    st X+,r22
    dec r0
    brne .L_fresh_col
    sbrs r19,0
    rjmp .L_fresh_fwd_next
    sbrs r19,1
    adiw r24,8
    rjmp .L_fresh_next_row
.L_fresh_fwd_next:
    sbrc r19,1
    sbiw r24,8
.L_fresh_next_row:
    dec r18
    brne .L_fresh_row
    ret
.size BlitFreshAligned,.-BlitFreshAligned
