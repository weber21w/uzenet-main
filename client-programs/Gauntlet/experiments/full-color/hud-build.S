/* C ABI: r24:r25 points to 30 glyph IDs. FC_HUD_FONT is an eight-byte
 * per-glyph flash bitmap, MSB first, unless FC_HUD_SHARED_FONT selects the
 * seven-row compact bank plus existing five-column alphabet. Rebuild after
 * scanout releases the overlapping descriptor buffers. No scratch SRAM or SPI.
 */
.global fc_hud_build
.type fc_hud_build,@function
fc_hud_build:
    push r28
    push r29
    movw r28,r24
    ldi r26,1
    ldi r27,5
#if FC_HUD_SHARED_FONT
    /* Compact glyphs 0..19 and percent use seven rows; alphabet columns
     * come from the game's existing 5x7 error font. Row seven is always zero.
     * All working column registers are C-ABI scratch, including r0.
     */
    ldi r21,30
.Lhud_glyph:
    ld r18,Y+
    cpi r18,20
    brlo .Lhud_compact
    cpi r18,46
    brlo .Lhud_letter
    ldi r18,20
.Lhud_compact:
    ldi r19,7
    mul r18,r19
    movw r30,r0
    clr r1
    subi r30,lo8(-(FC_HUD_FONT))
    sbci r31,hi8(-(FC_HUD_FONT))
    ldi r20,7
1:  lpm r18,Z+
    st X,r18
    adiw r26,30
    dec r20
    brne 1b
    rjmp .Lhud_guard
.Lhud_letter:
    subi r18,20
    ldi r19,5
    mul r18,r19
    movw r30,r0
    clr r1
    subi r30,lo8(-(FC_HUD_LETTERS))
    sbci r31,hi8(-(FC_HUD_LETTERS))
    lpm r22,Z+
    lpm r23,Z+
    lpm r24,Z+
    lpm r25,Z+
    lpm r0,Z
    ldi r20,7
2:  clr r18
    .irp column,22,23,24,25,0
    lsr r\column
    rol r18
    .endr
    lsl r18
    lsl r18
    st X,r18
    adiw r26,30
    dec r20
    brne 2b
.Lhud_guard:
    st X,r1
    subi r26,209
    sbci r27,0
    dec r21
    brne .Lhud_glyph
#else
    ldi r19,8
    ldi r21,30
1:  ld r18,Y+
    mul r18,r19
    movw r30,r0
    subi r30,lo8(-(FC_HUD_FONT))
    sbci r31,hi8(-(FC_HUD_FONT))
    /* Eight fixed rows: avoid a counter/branch for every bitmap byte. */
    .rept 8
    lpm r18,Z+
    st X,r18
    adiw r26,30
    .endr
    subi r26,239
    sbci r27,0
    dec r21
    brne 1b
    clr r1
#endif
    pop r29
    pop r28
    ret
.size fc_hud_build,.-fc_hud_build
