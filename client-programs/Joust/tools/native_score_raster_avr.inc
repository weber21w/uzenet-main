/* Transparent dual-score raster. Glyph masks reuse the dead admission map.
 * Rows without ink read a permanent zero mask; the last two icon masks in
 * row five reuse the two guaranteed-empty P0 icon/gap bytes at offsets 52/53.
 * Original olive/gold score-plaque tiles sit beneath the text. */
.macro JS_FETCH
    brts .Ljs_rom\@
    ld XL,Z+
    rjmp .Ljs_fetched\@
.Ljs_rom\@:
    lpm XL,Z+
.Ljs_fetched\@:
.endm
.macro JS_ADDRESS
    mov r19,r17
    andi r19,127
    mul r19,r15
    add r0,r24
    adc r1,r18
.endm
joust_score_tile_line:
/* Nineteen cycles, balanced for active and empty font rows. */
    mov r19,r22
    dec r19
    cpi r19,5
    brsh .Ljs_blank_row
    ldi r21,12
    mul r19,r21
    movw r6,r0
    ldi r19,lo8(joust_native_tile_scratch)
    add r6,r19
    ldi r19,hi8(joust_native_tile_scratch)
    adc r7,r19
    ldi r19,1
    mov r11,r19
    rjmp .Ljs_row_ready
.Ljs_blank_row:
    ldi r19,lo8(joust_native_tile_scratch+52)
    mov r6,r19
    ldi r19,hi8(joust_native_tile_scratch+52)
    mov r7,r19
    clr r11
    WAIT r19,6
.Ljs_row_ready:
    movw ZL,r6
    ld r23,Z
    push YL
    push YH
    ldi r16,lo8(0xffff-(9*8*SCREEN_TILES_H)+3-30)
    ldi r17,hi8(0xffff-(9*8*SCREEN_TILES_H)+3-30)
    sts _SFR_MEM_ADDR(TCNT1H),r17
    sts _SFR_MEM_ADDR(TCNT1L),r16
    sei
    lds r18,tile_table_hi
    ldi r20,4
    mov r24,r22
    lsl r24
    lsl r24
    ldi XH,hi8(palette)
    ldi r16,32
    mov r15,r16
    clr r2
    ld r17,Y+
    bst r17,7
    andi r17,127
    mul r17,r15
    add r0,r24
    adc r1,r18
    movw ZL,r0
    JS_FETCH
    ld r16,X+
    rjmp .
/* First left tile also prepares the rock row and score colors. */
    out VIDEO,r16
    ld r16,X
    ld r17,Y+
    lds r12,palette+6
    lds r13,palette+26
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    mov r8,r15
    out VIDEO,r16
    ld r16,X
    JS_ADDRESS
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    mov r4,r24
    out VIDEO,r16
    ld r16,X
    rjmp .
    ldi r19,hi8(JOUST_SCORE_ROCK_BASE)
    mov r5,r19
    dec r20
    mov r9,r15
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    nop
    out VIDEO,r16
    ld r25,X
    movw ZL,r0
    bst r17,7
    rjmp .
    rjmp .Ljs_left7
.Ljs_left_more6:
    movw ZL,r0
    bst r17,7
    rjmp .Ljs_left7
.Ljs_left7:
    out VIDEO,r25
    JS_FETCH
    ld r16,X+
    nop
.Ljs_left0:
    out VIDEO,r16
    ld r16,X
    ld r17,Y+
    WAIT r19,4
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    nop
    out VIDEO,r16
    ld r16,X
    JS_ADDRESS
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    nop
    out VIDEO,r16
    ld r16,X
    dec r20
    WAIT r19,5
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    movw ZL,r4
    out VIDEO,r16
    ld r25,X
    brne .Ljs_left_more6
    lpm XL,Z+
    ld r16,X+
    out VIDEO,r25
    movw YL,r6
    add YL,r11
    adc YH,r2
    mov r21,r12
    sbrc r23,7
    mov r16,r21
    ldi r20,11
    nop
/* Eleven ordinary rock cells; one final cell prepares live right-edge VRAM. */
.Ljs_rock0:
    out VIDEO,r16
    ld r16,X
    sbrc r23,6
    mov r16,r21
    ld r19,Y
    add YL,r11
    adc YH,r2
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    sbrc r23,5
    mov r16,r21
    lsr r8
    out VIDEO,r16
    ld r16,X
    rjmp .
    cpi YL,lo8(joust_native_tile_scratch+58)
    brne .Ljs_mask_in_bounds
    ldi YL,lo8(joust_native_tile_scratch+52)
.Ljs_mask_in_bounds:
    bst r9,0
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    sbrc r23,3
    mov r16,r21
    bld r4,6
    out VIDEO,r16
    ld r16,X
    sbrc r23,2
    mov r16,r21
    sbrc r19,0
    mov r21,r13
    bst r8,0
    bld r4,5
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    sbrc r23,1
    mov r16,r21
    lsr r9
    out VIDEO,r16
    ld r25,X
    rjmp .
    movw ZL,r4
    lpm XL,Z+
    out VIDEO,r25
    ld r16,X+
    mov r23,r19
    sbrc r23,7
    mov r16,r21
    dec r20
    brne .Ljs_rock0
    nop
/* Final eight pixels; source spaces stay rock, shadows clip at x127. */
    out VIDEO,r16
    ld r16,X
    sbrc r23,6
    mov r16,r21
    ldi YL,lo8(vram+21*20+16)
    ldi YH,hi8(vram+21*20+16)
    ld r17,Y+
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    sbrc r23,5
    mov r16,r21
    nop
    out VIDEO,r16
    ld r16,X
    rjmp .
    bst r17,7
    andi r17,127
    mul r17,r15
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    sbrc r23,3
    mov r16,r21
    nop
    out VIDEO,r16
    ld r16,X
    sbrc r23,2
    mov r16,r21
    add r0,r24
    adc r1,r18
    ldi r20,4
    nop
    out VIDEO,r16
    lpm XL,Z+
    ld r16,X+
    sbrc r23,1
    mov r16,r21
    movw ZL,r0
    out VIDEO,r16
    ld r25,X
    JS_FETCH
    nop
    out VIDEO,r25
    ld r16,X+
    WAIT r19,4
    rjmp .Ljs_right0
.Ljs_right7:
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    nop
.Ljs_right0:
    out VIDEO,r16
    ld r16,X
    ld r17,Y+
    WAIT r19,4
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    nop
    out VIDEO,r16
    ld r16,X
    JS_ADDRESS
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    nop
    out VIDEO,r16
    ld r16,X
    dec r20
    WAIT r19,5
    out VIDEO,r16
    JS_FETCH
    ld r16,X+
    nop
    out VIDEO,r16
    ld r16,X
    movw ZL,r0
    bst r17,7
    nop
    nop
    brne .Ljs_right7
    nop
    out VIDEO,r16
.Ljs_wait_end:
    rjmp .Ljs_wait_end
/* C ABI leaf: r24:r25 = original HUD buffer, r22 = two-player flag. */
.global JoustPackScoreRow
JoustPackScoreRow:
    movw ZL,r24
    ldi XL,lo8(vram+21*20+4)
    ldi XH,hi8(vram+21*20+4)
    ldi r20,12
.Ljs_pack:
    ld r18,Z+
    st X+,r18
    dec r20
    brne .Ljs_pack
    tst r22
    brne .Ljs_packed
    sbiw XL,6
    ld r18,X
    andi r18,15
    st X+,r18
    ldi r20,5
.Ljs_blank_p2:
    st X+,r1
    dec r20
    brne .Ljs_blank_p2
.Ljs_packed:
    lds r18,vram+21*20+9
    ori r18,240
    sts vram+21*20+9,r18
    ret

/* No arguments; build 58 retained mask bytes after admission/composition.
 * Bytes 52/53 are zero because the original life icon has no fifth-row ink. */
.global JoustBuildScoreBitmap
JoustBuildScoreBitmap:
    lds r18,vram+21*20+9
    cpi r18,240
    brsh .Ljs_bitmap_game
    ret
.Ljs_bitmap_game:
    push YL
    push YH
    ldi XL,lo8(joust_native_tile_scratch)
    ldi XH,hi8(joust_native_tile_scratch)
    ldi r18,lo8(JoustScoreFont)
    ldi r19,hi8(JoustScoreFont)
    ldi r22,58
.Ljs_bitmap_row:
    ldi YL,lo8(vram+21*20+4)
    ldi YH,hi8(vram+21*20+4)
    ldi r20,12
.Ljs_bitmap_byte:
    ld r23,Y+
    mov ZL,r23
    andi ZL,15
    or ZL,r18
    mov ZH,r19
    lpm r24,Z
    mov ZL,r23
    swap ZL
    andi ZL,15
    or ZL,r18
    lpm r25,Z
    swap r25
    or r24,r25
    cpi r20,7
    brsh .Ljs_bitmap_p0
    ori r24,1
.Ljs_bitmap_p0:
    st X+,r24
    dec r22
    breq .Ljs_bitmap_done
    dec r20
    brne .Ljs_bitmap_byte
    subi r18,lo8(-16)
    sbci r19,hi8(-16)
    rjmp .Ljs_bitmap_row
.Ljs_bitmap_done:
    pop YH
    pop YL
    ret
