/* Six pixels per glyph, nine CPU cycles per pixel. Existing 5x7 font tiles
 * supply the left spacer and five ink pixels; no new font or RAM tiles.
 * Each 3-byte packed group feeds four glyphs. Y is restored by the standard
 * scanline overflow exit, exactly as for the normal and score paths. */
.macro CHAT_CHAR kind,next
    out VIDEO,r16
    ld r17,X
    .if \kind==0
    mov r24,r7
    lsl r24
    lsl r24
    bst r6,6
    bld r24,0
    bst r6,7
    .elseif \kind==1
    mov r24,r7
    swap r24
    andi r24,15
    mov r25,r8
    swap r25
    andi r25,48
    .elseif \kind==2
    mov r24,r8
    lsr r24
    lsr r24
    WAIT r19,3
    .else
    ld r6,Y+
    ld r7,Y+
    ld r8,Y+
    .endif

    out VIDEO,r17
    lpm XL,Z+
    ld r16,X+
    .if \kind==0
    bld r24,1
    andi r24,63
    subi r24,lo8(-(JoustUzeboxTileBankBgRemap+32))
    .elseif \kind==1
    or r24,r25
    subi r24,lo8(-(JoustUzeboxTileBankBgRemap+32))
    nop
    .elseif \kind==2
    subi r24,lo8(-(JoustUzeboxTileBankBgRemap+32))
    WAIT r19,2
    .else
    mov r24,r6
    andi r24,63
    subi r24,lo8(-(JoustUzeboxTileBankBgRemap+32))
    .endif

    out VIDEO,r16
    ld r17,X
    lpm r12,Z+
    dec r14
    brne .Lchat_keep\@
    ldi r24,lo8(JoustUzeboxTileBankBgRemap+32)
.Lchat_keep\@:

    out VIDEO,r17
    mov XL,r12
    ld r16,X+
    mov ZL,r24
    ldi ZH,hi8(JoustUzeboxTileBankBgRemap+32)
    lpm r24,Z

    out VIDEO,r16
    ld r17,X
    mul r24,r15
    add r0,r4
    adc r1,r11
    movw ZL,r0
    nop

    out VIDEO,r17
    lpm XL,Z+
    ld r16,X+
    nop
    rjmp \next
.endm
joust_chat_tile_line:
    push YL
    push YH
    ldi r16,lo8(0xffff-(9*8*SCREEN_TILES_H)+3-30-8)
    ldi r17,hi8(0xffff-(9*8*SCREEN_TILES_H)+3-30-8)
    sts _SFR_MEM_ADDR(TCNT1H),r17
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    ldi r24,26
    lds r25,joust_chat+22
    sub r24,r25
    mov r14,r24
    lds r21,joust_chat+25
    lds r24,joust_chat+24
    mov r4,r22
    lsl r4
    lsl r4
    lds r11,tile_table_hi
    ldi r19,32
    mov r15,r19
    ldi XH,hi8(palette)
    clr r2
    ldi YL,lo8(joust_chat)
    ldi YH,hi8(joust_chat)
    ld r6,Y+
    ld r7,Y+
    ld r8,Y+
    mul r24,r15
    add r0,r4
    adc r1,r11
    movw ZL,r0
    lpm XL,Z+
    ld r16,X+
.Lchat_prefix:
    out VIDEO,r2
    WAIT r19,5
    dec r21
    brne .Lchat_prefix
    nop
.Lchat_char0:
    CHAT_CHAR 0,.Lchat_char1
.Lchat_char1:
    CHAT_CHAR 1,.Lchat_char2
.Lchat_char2:
    CHAT_CHAR 2,.Lchat_char3
.Lchat_char3:
    CHAT_CHAR 3,.Lchat_char0
