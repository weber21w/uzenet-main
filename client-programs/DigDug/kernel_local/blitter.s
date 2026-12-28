/*
 * PopeyeFull Mode 13 extended-palette sprite blitter.
 *
 * This is a Mode-13-specific adaptation of the packed-byte ideas from the
 * supplied BlitSpritePart4bpp package.  The supplied routine itself cannot be
 * used directly: it targets 64-byte 8bpp RAM tiles, treats colour 0 as
 * transparent, uses different fragment coordinates, and has no Y flip.
 *
 * Popeye / Mode 13 contract:
 *   - source sprite tile: 32-byte standard 4bpp, low nibble is left pixel
 *   - source nibble 15 is transparent
 *   - destination RAM tile: 32-byte Mode 13 extended-palette encoding
 *   - SPRITE_FLIP_X = bit 0, SPRITE_FLIP_Y = bit 1
 *   - source bank = flags bits 7..6
 *   - ordinary avr-gcc C ABI:
 *       r24     sprNo
 *       r22     ramTileIndex
 *       r21:r20 tytx (r21=tile Y fragment, r20=tile X fragment)
 *       r19:r18 dydx (r19=dy, r18=dx)
 *
 * Fast paths:
 *   - complete aligned 8x8 tile, no flips
 *   - any no-X-flip fragment with even dx (source and destination pair-aligned)
 * General path handles odd dx plus X/Y flipping.
 */

    .section .text.BlitSpriteExtended,"ax",@progbits
    .global BlitSpriteExtended
    .type BlitSpriteExtended, @function

BlitSpriteExtended:
    /* Preserve every call-saved register used below.  The assembly build has
     * no file-scope C scratch block, so this 15-byte transient frame replaces
     * roughly thirty bytes of permanent BSS from the reference blitter. */
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17

    mov  r14, r18                /* dx */
    mov  r15, r19                /* dy */
    mov  r12, r20                /* xtile */
    mov  r13, r21                /* ytile */
    mov  r16, r22                /* RAM tile index */

    /* X = &sprites[sprNo], SpriteStruct is x,y,tileIndex,flags. */
    ldi  r25, 4
    mul  r24, r25
    movw r26, r0
    clr  r1
    subi r26, lo8(-(sprites))
    sbci r27, hi8(-(sprites))
    adiw r26, 2
    ld   r17, X+                  /* tile index */
    ld   r11, X                   /* flags */

    /* Z = sprites_tile_banks[flags >> 6] + tileIndex * 32. */
    mov  r24, r11
    lsr  r24
    lsr  r24
    lsr  r24
    lsr  r24
    lsr  r24
    lsr  r24
    lsl  r24                     /* uint16_t bank pointer index */
    mov  r26, r24
    clr  r27
    subi r26, lo8(-(sprites_tile_banks))
    sbci r27, hi8(-(sprites_tile_banks))
    ld   r30, X+
    ld   r31, X

    ldi  r25, 32
    mul  r17, r25
    add  r30, r0
    adc  r31, r1
    clr  r1

    /* X = ram_tiles + ramTileIndex * 32. */
    ldi  r25, 32
    mul  r16, r25
    movw r26, r0
    clr  r1
    subi r26, lo8(-(ram_tiles))
    sbci r27, hi8(-(ram_tiles))

    /* Complete aligned tile: no clipping and no flip. */
    mov  r24, r11
    andi r24, 0x03
    brne .L_not_full
    tst  r12
    brne .L_not_full
    tst  r13
    brne .L_not_full
    tst  r14
    brne .L_not_full
    tst  r15
    brne .L_not_full
    ldi  r20, 32
.L_full_loop:
    lpm  r22, Z+
    movw r4, r30
    rcall .L_merge_pair
    movw r30, r4
    adiw r26, 1
    dec  r20
    brne .L_full_loop
    rjmp .L_done

.L_not_full:
    /* Correct stock Mode 13 Y-fragment semantics:
     * top fragment:    source y=0,      dest y=dy, rows=8-dy
     * bottom fragment: source y=8-dy,   dest y=0,  rows=dy
     */
    tst  r13
    brne .L_y_bottom
    ldi  r24, 8
    mov  r3, r24
    sub  r3, r15                 /* rows */
    clr  r24                     /* logical source y */
    mov  r25, r15                /* destination y */
    rjmp .L_y_ready
.L_y_bottom:
    mov  r3, r15                 /* rows */
    ldi  r24, 8
    sub  r24, r15                /* logical source y */
    clr  r25                     /* destination y */
.L_y_ready:
    tst  r3
    brne .L_have_rows
    rjmp .L_done
.L_have_rows:

    /* Apply Y flip to source row only. Destination rows always progress down. */
    sbrs r11, 1
    rjmp .L_y_no_flip
    ldi  r20, 7
    sub  r20, r24                /* actual source y = 7-logical */
    rjmp .L_y_source_ready
.L_y_no_flip:
    mov  r20, r24
.L_y_source_ready:
    lsl  r20
    lsl  r20                     /* source byte row offset = y*4 */
    add  r30, r20
    adc  r31, r1
    movw r6, r30                 /* source row base */

    mov  r20, r25
    lsl  r20
    lsl  r20                     /* destination byte row offset = y*4 */
    add  r26, r20
    adc  r27, r1
    movw r8, r26                 /* destination row base */

    /* Correct stock Mode 13 X-fragment semantics:
     * left/top tile:  source x=0,      dest x=dx, width=8-dx
     * right tile:     source x=8-dx,   dest x=0,  width=dx
     */
    tst  r12
    brne .L_x_right
    ldi  r24, 8
    mov  r2, r24
    sub  r2, r14                 /* width */
    clr  r4                      /* logical source x */
    mov  r5, r14                 /* destination x */
    rjmp .L_x_ready
.L_x_right:
    mov  r2, r14                 /* width */
    ldi  r24, 8
    mov  r4, r24
    sub  r4, r14                 /* logical source x */
    clr  r5                      /* destination x */
.L_x_ready:
    tst  r2
    brne .L_have_width
    rjmp .L_done
.L_have_width:

    /* X flip changes source traversal, never destination traversal. */
    sbrs r11, 0
    rjmp .L_source_x_ready
    ldi  r20, 7
    sub  r20, r4
    mov  r4, r20
.L_source_x_ready:

    /* For no-X-flip, even dx makes both source and destination pair-aligned.
     * Width is also even, so the whole fragment can use packed-byte merging. */
    sbrc r11, 0
    rjmp .L_general_rows
    sbrc r14, 0
    rjmp .L_general_rows
    rjmp .L_pair_rows

/* ------------------------------------------------------------------------- */
/* Pair-aligned no-X-flip rows.                                               */
/* ------------------------------------------------------------------------- */
.L_pair_rows:
    tst  r3
    brne .L_pair_row_body
    rjmp .L_done
.L_pair_row_body:
    movw r4, r6                  /* current source byte pointer */
    mov  r20, r4                 /* overwritten below after pointer saved */
    /* source x is always even here; rebuild byte offset from fragment type. */
    tst  r12
    brne .L_pair_source_right
    clr  r20
    rjmp .L_pair_source_offset
.L_pair_source_right:
    ldi  r20, 8
    sub  r20, r14
    lsr  r20
.L_pair_source_offset:
    add  r4, r20
    adc  r5, r1

    movw r26, r8
    mov  r20, r5                 /* r5 no longer holds dest x reliably here */
    /* Rebuild destination byte offset without relying on the reused r4:r5. */
    tst  r12
    brne .L_pair_dest_zero
    mov  r20, r14
    lsr  r20
    rjmp .L_pair_dest_offset
.L_pair_dest_zero:
    clr  r20
.L_pair_dest_offset:
    add  r26, r20
    adc  r27, r1

    mov  r20, r2
    lsr  r20                     /* pair count */
.L_pair_loop:
    movw r30, r4
    lpm  r22, Z+
    movw r4, r30
    rcall .L_merge_pair
    adiw r26, 1
    dec  r20
    brne .L_pair_loop

    rcall .L_advance_rows
    dec  r3
    rjmp .L_pair_rows

/* ------------------------------------------------------------------------- */
/* General odd-alignment and/or X-flip path.                                 */
/* ------------------------------------------------------------------------- */
.L_general_rows:
    tst  r3
    brne .L_general_row_body
    rjmp .L_done
.L_general_row_body:
    mov  r16, r4                 /* current source x */
    mov  r17, r5                 /* current destination x/parity */

    movw r26, r8
    mov  r20, r17
    lsr  r20
    add  r26, r20
    adc  r27, r1

    mov  r20, r2                 /* remaining pixels */
.L_pixel_loop:
    /* Read current source nibble. */
    movw r30, r6
    mov  r21, r16
    lsr  r21
    add  r30, r21
    adc  r31, r1
    lpm  r22, Z
    sbrc r16, 0
    swap r22
    andi r22, 0x0f
    cpi  r22, 0x0f
    breq .L_pixel_transparent
    rcall .L_merge_pixel
.L_pixel_transparent:

    /* Source may move either direction; destination always moves right. */
    sbrc r11, 0
    rjmp .L_pixel_source_left
    inc  r16
    rjmp .L_pixel_source_done
.L_pixel_source_left:
    dec  r16
.L_pixel_source_done:
    inc  r17
    sbrs r17, 0                  /* after high pixel, advance destination byte */
    adiw r26, 1
    dec  r20
    brne .L_pixel_loop

    rcall .L_advance_rows
    dec  r3
    rjmp .L_general_rows

/* Advance source/destination row bases. Source direction follows Y flip. */
.L_advance_rows:
    ldi  r21, 4
    sbrc r11, 1
    rjmp .L_source_row_up
    add  r6, r21
    adc  r7, r1
    rjmp .L_dest_row_down
.L_source_row_up:
    sub  r6, r21
    sbc  r7, r1
.L_dest_row_down:
    add  r8, r21
    adc  r9, r1
    ret

/* Merge a standard packed source pair in r22 into Mode 13 destination *X.
 * Transparent source pair 0xFF leaves the destination unchanged. */
.L_merge_pair:
    cpi  r22, 0xff
    breq .L_merge_pair_done

    /* If both source pixels are opaque, the source byte can be encoded
     * directly without decoding the destination first. */
    mov  r23, r22
    andi r23, 0x0f
    cpi  r23, 0x0f
    breq .L_merge_pair_partial
    mov  r23, r22
    andi r23, 0xf0
    cpi  r23, 0xf0
    breq .L_merge_pair_partial
    mov  r24, r22
    rjmp .L_encode_pair

.L_merge_pair_partial:
    ld   r24, X
    ldi  r30, lo8(PaletteExtendedToStandardTable)
    ldi  r31, hi8(PaletteExtendedToStandardTable)
    add  r30, r24
    adc  r31, r1
    lpm  r24, Z                  /* destination in standard nibble format */

    mov  r23, r22
    andi r23, 0x0f
    cpi  r23, 0x0f
    breq .L_pair_keep_low
    andi r24, 0xf0
    or   r24, r23
.L_pair_keep_low:
    mov  r23, r22
    andi r23, 0xf0
    cpi  r23, 0xf0
    breq .L_encode_pair
    andi r24, 0x0f
    or   r24, r23

.L_encode_pair:
    ldi  r30, lo8(PaletteStandardToExtendedTable)
    ldi  r31, hi8(PaletteStandardToExtendedTable)
    add  r30, r24
    adc  r31, r1
    lpm  r24, Z
    st   X, r24
.L_merge_pair_done:
    ret

/* Merge opaque source nibble r22 into low/high destination pixel selected by
 * r17 bit 0. */
.L_merge_pixel:
    ld   r24, X
    ldi  r30, lo8(PaletteExtendedToStandardTable)
    ldi  r31, hi8(PaletteExtendedToStandardTable)
    add  r30, r24
    adc  r31, r1
    lpm  r24, Z

    sbrc r17, 0
    rjmp .L_merge_pixel_high
    andi r24, 0xf0
    or   r24, r22
    rjmp .L_merge_pixel_encode
.L_merge_pixel_high:
    andi r24, 0x0f
    swap r22
    or   r24, r22
.L_merge_pixel_encode:
    ldi  r30, lo8(PaletteStandardToExtendedTable)
    ldi  r31, hi8(PaletteStandardToExtendedTable)
    add  r30, r24
    adc  r31, r1
    lpm  r24, Z
    st   X, r24
    ret

.L_done:
    clr  r1
    pop  r17
    pop  r16
    pop  r15
    pop  r14
    pop  r13
    pop  r12
    pop  r11
    pop  r9
    pop  r8
    pop  r7
    pop  r6
    pop  r5
    pop  r4
    pop  r3
    pop  r2
    ret

    .size BlitSpriteExtended, .-BlitSpriteExtended
