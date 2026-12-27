/* Compose an aligned fresh RAM tile directly from sprite and ROM background.
 * ABI r24=sprite, r22=RAM tile, r20=background ROM tile. All 32 output bytes
 * are written, including transparent sprite pairs. Both flip axes supported.
 * Only call-clobbered registers are used; no register-save stack traffic. */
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
    /* Keep a constant ROM-background minus RAM-destination address delta.
     * X already advances for every output pair; opaque pairs then need no
     * separate background-pointer increment. */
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
