/* PopeyeFull turbo Mode 13 4bpp sprite blitter.
 *
 * Source byte format (generated, still 32 bytes per 8x8 tile):
 *   0..224  : fully opaque pair, already encoded for Mode 13 extended palette
 *   225..239: low pixel only, colour = code - 225
 *   240..254: high pixel only, colour = code - 240
 *   255     : both pixels transparent
 *
 * ABI: BlitSpriteExtended(sprNo, ramTileIndex, tytx, dydx).
 * Lower-case .s, with no C preprocessor dependency.
 */

    .section .text.BlitSpriteExtended,"ax",@progbits
    .global BlitSpriteExtended
    .type BlitSpriteExtended, @function

BlitSpriteExtended:
    push r16
    push r17
    push r28
    push r29

    mov  r16, r18                /* original dx */
    mov  r17, r19                /* original dy */

#if defined(DD_GAME_STATIC_BANKS) && MAX_SPRITES == 1
    /* Direct actors always use the single scratch descriptor, slot zero. */
    lds r24,sprites+2
    lds r25,sprites+3
#else
    /* X = &sprites[sprNo].tileIndex. */
    ldi  r25, 4
    mul  r24, r25
    movw r26, r0
    clr  r1
    subi r26, lo8(-(sprites))
    sbci r27, hi8(-(sprites))
    adiw r26, 2
    ld   r24, X+
    ld   r25, X                  /* flags */
#endif
    /* Horizontal hose tiles have transparent rows 5..7. Real horizontal
     * shots are Y aligned; crop only those fragments, bank zero, no Y flip.
     * Bit 5 is internal scratch, never a bank/flip option. */
    andi r25, 0xDF
    mov  r23, r24
    subi r23, 166
    cpi  r23, 3
    brsh .L_hose_ready
    mov  r23, r25
    andi r23, 0xC2
    brne .L_hose_ready
    tst  r17
    brne .L_hose_ready
    tst  r21
    brne .L_hose_ready
    ori  r25, 0x20
.L_hose_ready:

    /* Y = sprites_tile_banks[flags >> 6] + tileIndex * 32. */
#ifdef DD_GAME_STATIC_BANKS
    ldi r28,lo8(sprite_tiles)
    ldi r29,hi8(sprite_tiles)
    sbrc r25,6
    ldi r28,lo8(bonus_sprite_tiles)
    sbrc r25,6
    ldi r29,hi8(bonus_sprite_tiles)
#else
    mov  r23, r25
    andi r23, 0xC0
    swap r23
    lsr  r23                     /* bank * 2 */
    mov  r26, r23
    clr  r27
    subi r26, lo8(-(sprites_tile_banks))
    sbci r27, hi8(-(sprites_tile_banks))
    ld   r28, X+
    ld   r29, X
#endif
    ldi  r23, 32
    mul  r24, r23
    add  r28, r0
    adc  r29, r1
    clr  r1

    /* X = destination tile base, retained through fragment setup. */
    ldi  r23, 32
    mul  r22, r23
    movw r26, r0
    clr  r1
    subi r26, lo8(-(ram_tiles))
    sbci r27, hi8(-(ram_tiles))

    /* Exact full tile: dispatch once for all four flip combinations. */
    lds  r23, arcade_coop
    sbrc r23, 3
    rjmp .L_fragment_setup
    tst  r20
    brne .L_fragment_setup
    tst  r21
    brne .L_fragment_setup
    tst  r16
    brne .L_fragment_setup
    tst  r17
    brne .L_fragment_setup

    mov  r23, r25
    andi r23, 3
    brne .L_fragment_setup
    ldi  r22, 32
    rcall .L_forward_span
    rjmp .L_done

.L_fragment_setup:
    /* Y fragment. Output: rows=r19, logical source y=r22, dest y=r23. */
    tst  r21
    brne .L_y_bottom
    ldi  r19, 8
    sub  r19, r17
    clr  r22
    mov  r23, r17
    rjmp .L_y_ready
.L_y_bottom:
    mov  r19, r17
    ldi  r22, 8
    sub  r22, r17
    clr  r23
.L_y_ready:
    sbrc r25, 5
    ldi  r19, 5
    tst  r19
    brne .L_have_rows
    rjmp .L_done
.L_have_rows:

    sbrs r25, 1
    rjmp .L_y_physical_ready
    ldi  r24, 7
    sub  r24, r22
    mov  r22, r24
.L_y_physical_ready:
    lsl  r22
    lsl  r22
    add  r28, r22
    adc  r29, r1
    lsl  r23
    lsl  r23
    add  r26, r23
    adc  r27, r1

    /* X fragment. Output: width=r17, source x=r18, dest x=r20. */
    tst  r20
    brne .L_x_right
    ldi  r17, 8
    sub  r17, r16
    clr  r18
    mov  r20, r16
    rjmp .L_x_ready
.L_x_right:
    mov  r17, r16
    ldi  r24, 8
    sub  r24, r16
    mov  r18, r24
    clr  r20
.L_x_ready:
    tst  r17
    brne .L_have_width
    rjmp .L_done
.L_have_width:

    sbrs r25, 0
    rjmp .L_x_physical_ready
    ldi  r24, 7
    sub  r24, r18
    mov  r18, r24
.L_x_physical_ready:

    /* Pair paths whenever original dx is even (unless P2 color-remapped). */
    lds  r23, arcade_coop
    sbrc r23, 3
    rjmp .L_odd_enter
    sbrs r16, 0
    rjmp .L_pair_dispatch
.L_odd_enter:
    /* Only odd X (or P2 recolor) needs the four decoded source-byte registers. */
    push r14
    push r15
    movw r14,r26
    push r4
    push r5
    push r6
    push r7
    rjmp .L_general_dispatch
.L_pair_dispatch:
    sbrc r25, 0
    rjmp .L_flip_pair_setup
    rjmp .L_pair_setup

.L_pair_setup:
    mov  r22, r18
    lsr  r22
    add  r28, r22
    adc  r29, r1
    mov  r22, r20
    lsr  r22
    add  r26, r22
    adc  r27, r1
    /* X-aligned fragments span complete contiguous rows when not Y flipped. */
    cpi  r17, 8
    brne .L_pair_rows
    sbrc r25, 1
    rjmp .L_pair_rows
    mov  r22, r19
    lsl  r22
    lsl  r22
    rcall .L_forward_span
    rjmp .L_done
.L_pair_rows:
    mov  r16, r17
    lsr  r16                     /* pair count */
    ldi  r20, 4
    sub  r20, r16                /* destination row gap */
    mov  r17, r20
    clr  r21
    sbrs r25, 1
    rjmp .L_pair_start
    subi r17, 8                  /* source gap for vertical flip */
    dec  r21                     /* high byte of signed source gap */
.L_pair_start:
.L_pair_row:
    mov  r22, r16
    rcall .L_forward_span
    add  r28, r17
    adc  r29, r21
    add  r26, r20
    adc  r27, r1
    dec  r19
    brne .L_pair_row
    rjmp .L_done

.L_flip_pair_setup:
    mov  r22, r18
    lsr  r22
    add  r28, r22
    adc  r29, r1
    mov  r22, r20
    lsr  r22
    add  r26, r22
    adc  r27, r1
    mov  r16, r17
    lsr  r16
    ldi  r20, 4
    sub  r20, r16
    ldi  r17, 4
    add  r17, r16
    clr  r21
    sbrs r25, 1
    rjmp .L_flip_pair_start
    subi r17, 8
    breq .L_flip_pair_start     /* full rows have a zero source gap */
    dec  r21
.L_flip_pair_start:
.L_flip_pair_row:
    mov  r22, r16
    rcall .L_flip_span
    add  r28, r17
    adc  r29, r21
    add  r26, r20
    adc  r27, r1
    dec  r19
    brne .L_flip_pair_row
    rjmp .L_done

.L_general_dispatch:
    sbrc r25, 0
    rjmp .L_odd_flip_dispatch
    tst  r20
    breq .L_odd_nf_right_dispatch
    cpi  r16, 1
    brne .L_odd_nf_l_not1
    rjmp .L_shape_nf_l1
.L_odd_nf_l_not1:
    cpi  r16, 3
    brne .L_odd_nf_l_not3
    rjmp .L_shape_nf_l3
.L_odd_nf_l_not3:
    cpi  r16, 5
    brne .L_odd_nf_l_not5
    rjmp .L_shape_nf_l5
.L_odd_nf_l_not5:
    rjmp .L_shape_nf_l7
.L_odd_nf_right_dispatch:
    cpi  r16, 1
    brne .L_odd_nf_r_not1
    rjmp .L_shape_nf_r1
.L_odd_nf_r_not1:
    cpi  r16, 3
    brne .L_odd_nf_r_not3
    rjmp .L_shape_nf_r3
.L_odd_nf_r_not3:
    cpi  r16, 5
    brne .L_odd_nf_r_not5
    rjmp .L_shape_nf_r5
.L_odd_nf_r_not5:
    rjmp .L_shape_nf_r7
.L_odd_flip_dispatch:
    tst  r20
    breq .L_odd_fx_right_dispatch
    cpi  r16, 1
    brne .L_odd_fx_l_not1
    rjmp .L_shape_fx_l1
.L_odd_fx_l_not1:
    cpi  r16, 3
    brne .L_odd_fx_l_not3
    rjmp .L_shape_fx_l3
.L_odd_fx_l_not3:
    cpi  r16, 5
    brne .L_odd_fx_l_not5
    rjmp .L_shape_fx_l5
.L_odd_fx_l_not5:
    rjmp .L_shape_fx_l7
.L_odd_fx_right_dispatch:
    cpi  r16, 1
    brne .L_odd_fx_r_not1
    rjmp .L_shape_fx_r1
.L_odd_fx_r_not1:
    cpi  r16, 3
    brne .L_odd_fx_r_not3
    rjmp .L_shape_fx_r3
.L_odd_fx_r_not3:
    cpi  r16, 5
    brne .L_odd_fx_r_not5
    rjmp .L_shape_fx_r5
.L_odd_fx_r_not5:
    rjmp .L_shape_fx_r7

.L_shape_nf_l1:
    rcall .L_decode_fast_row
    movw r26, r14
    mov  r24, r4
    swap r24
    andi r24, 0xF0
    ldi  r23, 0x0F
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r4
    swap r24
    andi r24, 0x0F
    mov  r23, r5
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r5
    swap r24
    andi r24, 0x0F
    mov  r23, r6
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r6
    swap r24
    andi r24, 0x0F
    mov  r23, r7
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_nf_l1_source_ready
    sbiw r28, 8
.L_shape_nf_l1_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_nf_l1
    rjmp .L_restore_odd

.L_shape_nf_l3:
    rcall .L_decode_first3
    movw r26, r14
    adiw r26, 1
    mov  r24, r4
    swap r24
    andi r24, 0xF0
    ldi  r23, 0x0F
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r4
    swap r24
    andi r24, 0x0F
    mov  r23, r5
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r5
    swap r24
    andi r24, 0x0F
    mov  r23, r6
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_nf_l3_source_ready
    sbiw r28, 8
.L_shape_nf_l3_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_nf_l3
    rjmp .L_restore_odd

.L_shape_nf_l5:
    rcall .L_decode_first2
    movw r26, r14
    adiw r26, 2
    mov  r24, r4
    swap r24
    andi r24, 0xF0
    ldi  r23, 0x0F
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r4
    swap r24
    andi r24, 0x0F
    mov  r23, r5
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_nf_l5_source_ready
    sbiw r28, 8
.L_shape_nf_l5_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_nf_l5
    rjmp .L_restore_odd

.L_shape_nf_l7:
    rcall .L_decode_first1
    movw r26, r14
    adiw r26, 3
    mov  r24, r4
    swap r24
    andi r24, 0xF0
    ldi  r23, 0x0F
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_nf_l7_source_ready
    sbiw r28, 8
.L_shape_nf_l7_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_nf_l7
    rjmp .L_restore_odd

.L_shape_nf_r1:
    rcall .L_decode_last1
    movw r26, r14
    mov  r24, r7
    swap r24
    andi r24, 0x0F
    ldi  r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_nf_r1_source_ready
    sbiw r28, 8
.L_shape_nf_r1_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_nf_r1
    rjmp .L_restore_odd

.L_shape_nf_r3:
    rcall .L_decode_last2
    movw r26, r14
    mov  r24, r6
    swap r24
    andi r24, 0x0F
    mov  r23, r7
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r7
    swap r24
    andi r24, 0x0F
    ldi  r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_nf_r3_source_ready
    sbiw r28, 8
.L_shape_nf_r3_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_nf_r3
    rjmp .L_restore_odd

.L_shape_nf_r5:
    rcall .L_decode_last3
    movw r26, r14
    mov  r24, r5
    swap r24
    andi r24, 0x0F
    mov  r23, r6
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r6
    swap r24
    andi r24, 0x0F
    mov  r23, r7
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r7
    swap r24
    andi r24, 0x0F
    ldi  r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_nf_r5_source_ready
    sbiw r28, 8
.L_shape_nf_r5_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_nf_r5
    rjmp .L_restore_odd

.L_shape_nf_r7:
    rcall .L_decode_fast_row
    movw r26, r14
    mov  r24, r4
    swap r24
    andi r24, 0x0F
    mov  r23, r5
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r5
    swap r24
    andi r24, 0x0F
    mov  r23, r6
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r6
    swap r24
    andi r24, 0x0F
    mov  r23, r7
    swap r23
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r7
    swap r24
    andi r24, 0x0F
    ldi  r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_nf_r7_source_ready
    sbiw r28, 8
.L_shape_nf_r7_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_nf_r7
    rjmp .L_restore_odd

.L_shape_fx_l1:
    rcall .L_decode_fast_row
    movw r26, r14
    mov  r24, r7
    andi r24, 0xF0
    ldi  r23, 0x0F
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r7
    andi r24, 0x0F
    mov  r23, r6
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r6
    andi r24, 0x0F
    mov  r23, r5
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r5
    andi r24, 0x0F
    mov  r23, r4
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_fx_l1_source_ready
    sbiw r28, 8
.L_shape_fx_l1_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_fx_l1
    rjmp .L_restore_odd

.L_shape_fx_l3:
    rcall .L_decode_last3
    movw r26, r14
    adiw r26, 1
    mov  r24, r7
    andi r24, 0xF0
    ldi  r23, 0x0F
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r7
    andi r24, 0x0F
    mov  r23, r6
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r6
    andi r24, 0x0F
    mov  r23, r5
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_fx_l3_source_ready
    sbiw r28, 8
.L_shape_fx_l3_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_fx_l3
    rjmp .L_restore_odd

.L_shape_fx_l5:
    rcall .L_decode_last2
    movw r26, r14
    adiw r26, 2
    mov  r24, r7
    andi r24, 0xF0
    ldi  r23, 0x0F
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r7
    andi r24, 0x0F
    mov  r23, r6
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_fx_l5_source_ready
    sbiw r28, 8
.L_shape_fx_l5_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_fx_l5
    rjmp .L_restore_odd

.L_shape_fx_l7:
    rcall .L_decode_last1
    movw r26, r14
    adiw r26, 3
    mov  r24, r7
    andi r24, 0xF0
    ldi  r23, 0x0F
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_fx_l7_source_ready
    sbiw r28, 8
.L_shape_fx_l7_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_fx_l7
    rjmp .L_restore_odd

.L_shape_fx_r1:
    rcall .L_decode_first1
    movw r26, r14
    mov  r24, r4
    andi r24, 0x0F
    ldi  r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_fx_r1_source_ready
    sbiw r28, 8
.L_shape_fx_r1_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_fx_r1
    rjmp .L_restore_odd

.L_shape_fx_r3:
    rcall .L_decode_first2
    movw r26, r14
    mov  r24, r5
    andi r24, 0x0F
    mov  r23, r4
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r4
    andi r24, 0x0F
    ldi  r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_fx_r3_source_ready
    sbiw r28, 8
.L_shape_fx_r3_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_fx_r3
    rjmp .L_restore_odd

.L_shape_fx_r5:
    rcall .L_decode_first3
    movw r26, r14
    mov  r24, r6
    andi r24, 0x0F
    mov  r23, r5
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r5
    andi r24, 0x0F
    mov  r23, r4
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r4
    andi r24, 0x0F
    ldi  r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_fx_r5_source_ready
    sbiw r28, 8
.L_shape_fx_r5_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_fx_r5
    rjmp .L_restore_odd

.L_shape_fx_r7:
    rcall .L_decode_fast_row
    movw r26, r14
    mov  r24, r7
    andi r24, 0x0F
    mov  r23, r6
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r6
    andi r24, 0x0F
    mov  r23, r5
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r5
    andi r24, 0x0F
    mov  r23, r4
    andi r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    mov  r24, r4
    andi r24, 0x0F
    ldi  r23, 0xF0
    or   r24, r23
    rcall .L_merge_standard_advance
    sbrs r25, 1
    rjmp .L_shape_fx_r7_source_ready
    sbiw r28, 8
.L_shape_fx_r7_source_ready:
    ldi  r23, 4
    add  r14, r23
    adc  r15, r1
    dec  r19
    brne .L_shape_fx_r7
    rjmp .L_restore_odd

/* Decode one 4-byte fast-encoded source row to standard packed pairs r4..r7.
 * Y advances to the next source row. */
/* Narrow odd-X fragments decode only source pairs actually used. Keep Y at
 * the row base until the common +4, so flipped-Y correction stays identical. */
.L_decode_first3:
    movw r30,r28
    adiw r30,2
    lpm r24,Z
    mov r30,r24
    ldi r31,hi8(BlitCodeToStandardTable)
    lpm r6,Z

.L_decode_first2:
    movw r30,r28
    adiw r30,1
    lpm r24,Z
    mov r30,r24
    ldi r31,hi8(BlitCodeToStandardTable)
    lpm r5,Z

.L_decode_first1:
    movw r30,r28
    lpm r24,Z
    mov r30,r24
    ldi r31,hi8(BlitCodeToStandardTable)
    lpm r4,Z
    adiw r28,4
    ret

.L_decode_last3:
    movw r30,r28
    adiw r30,1
    lpm r24,Z
    mov r30,r24
    ldi r31,hi8(BlitCodeToStandardTable)
    lpm r5,Z

.L_decode_last2:
    movw r30,r28
    adiw r30,2
    lpm r24,Z
    mov r30,r24
    ldi r31,hi8(BlitCodeToStandardTable)
    lpm r6,Z

.L_decode_last1:
    movw r30,r28
    adiw r30,3
    lpm r24,Z
    mov r30,r24
    ldi r31,hi8(BlitCodeToStandardTable)
    lpm r7,Z
    adiw r28,4
    ret

.L_decode_fast_row:
    movw r30, r28
    lpm  r24, Z+
    movw r28, r30
    mov  r30, r24
    ldi  r31, hi8(BlitCodeToStandardTable)
    lpm  r4, Z
    movw r30, r28
    lpm  r24, Z+
    movw r28, r30
    mov  r30, r24
    ldi  r31, hi8(BlitCodeToStandardTable)
    lpm  r5, Z
    movw r30, r28
    lpm  r24, Z+
    movw r28, r30
    mov  r30, r24
    ldi  r31, hi8(BlitCodeToStandardTable)
    lpm  r6, Z
    movw r30, r28
    lpm  r24, Z+
    movw r28, r30
    mov  r30, r24
    ldi  r31, hi8(BlitCodeToStandardTable)
    lpm  r7, Z
    ret

/* Merge standard packed pair r24 into X and advance X by one byte. */
.L_merge_standard_advance:
    cpi  r24, 0xFF
    breq .L_merge_standard_transparent
    mov  r18, r24
    andi r18, 0x0F
    cpi  r18, 0x0F
    breq .L_merge_standard_partial
    mov  r18, r24
    andi r18, 0xF0
    cpi  r18, 0xF0
    breq .L_merge_standard_partial
    mov  r30, r24
    ldi  r31, hi8(PaletteStandardToExtendedTable)
    lpm  r23, Z
    st   X+, r23
    ret
.L_merge_standard_partial:
    ld   r23, X
    mov  r30, r23
    ldi  r31, hi8(PaletteExtendedToStandardTable)
    lpm  r23, Z
    mov  r18, r24
    andi r18, 0x0F
    cpi  r18, 0x0F
    breq .L_merge_keep_low
    andi r23, 0xF0
    or   r23, r18
.L_merge_keep_low:
    mov  r18, r24
    andi r18, 0xF0
    cpi  r18, 0xF0
    breq .L_merge_standard_encode
    andi r23, 0x0F
    or   r23, r18
.L_merge_standard_encode:
    mov  r30, r23
    ldi  r31, hi8(PaletteStandardToExtendedTable)
    lpm  r23, Z
    st   X+, r23
    ret
.L_merge_standard_transparent:
    adiw r26, 1
    ret

/* Blit r22 fast-encoded pairs from Y to X. The common opaque and fully
 * transparent cases stay in the loop; only partial pairs call the merge path. */
.L_forward_span:
    movw r30, r28
.L_forward_span_loop:
    lpm  r24, Z+
    cpi  r24, 225
    brsh .L_forward_special
    st   X+, r24
    dec  r22
    brne .L_forward_span_loop
.L_forward_end:
    movw r28, r30
    ret
.L_forward_special:
    cpi  r24, 0xFF
    breq .L_forward_transparent
    /* Preserve the source pointer only when the palette merge needs Z. */
    movw r28, r30
    rcall .L_merge_partial_code
    movw r30, r28
    dec  r22
    brne .L_forward_span_loop
    rjmp .L_forward_end
.L_forward_transparent:
    adiw r26, 1
    dec  r22
    brne .L_forward_span_loop
    rjmp .L_forward_end

/* Same span operation while walking source pairs right-to-left. A 256-byte
 * flash table flips both the packed pixels and the partial-pair tag. */
.L_flip_span:
.L_flip_span_loop:
    movw r30, r28
    lpm  r24, Z
    sbiw r28, 1
    cpi  r24, 225
    brsh .L_flip_special
    mov  r30, r24
    ldi  r31, hi8(BlitCodeFlipTable)
    lpm  r24, Z
    st   X+, r24
    dec  r22
    brne .L_flip_span_loop
    ret
.L_flip_special:
    cpi  r24, 0xFF
    breq .L_flip_transparent
    mov  r30, r24
    ldi  r31, hi8(BlitCodeFlipTable)
    lpm  r24, Z
    rcall .L_merge_partial_code
    dec  r22
    brne .L_flip_span_loop
    ret
.L_flip_transparent:
    adiw r26, 1
    dec  r22
    brne .L_flip_span_loop
    ret

/* Merge one partial fast code (225..254) into the extended-palette byte at X
 * and advance X by 1. Fast zero-LPM closed-form path for 0x00 (empty tunnel). */
.global BlitMergePartialCode
BlitMergePartialCode:
.L_merge_partial_code:
    ld   r30, X
    tst  r30
    breq .L_partial_on_black
    ldi  r31, hi8(PaletteExtendedToStandardTable)
    lpm  r23, Z
    cpi  r24, 240
    brsh .L_partial_high_only
    subi r24, 225
    andi r23, 0xF0
    or   r23, r24
    rjmp .L_partial_encode
.L_partial_high_only:
    subi r24, 240
    andi r23, 0x0F
    swap r24
    or   r23, r24
.L_partial_encode:
    mov  r30, r23
    ldi  r31, hi8(PaletteStandardToExtendedTable)
    lpm  r23, Z
    st   X+, r23
    ret
.L_partial_on_black:
    cpi  r24, 240
    brsh .L_pob_high
    subi r24, 225
    breq .L_pob_zero
    lsl  r24
    subi r24, lo8(-196)
    st   X+, r24
    ret
.L_pob_high:
    subi r24, 240
    breq .L_pob_zero
    cpi  r24, 1
    breq .L_pob_store
    lsl  r24
    subi r24, lo8(-195)
.L_pob_store:
    st   X+, r24
    ret
.L_pob_zero:
    adiw r26, 1
    ret

.L_restore_odd:
    pop  r7
    pop  r6
    pop  r5
    pop  r4
    pop  r15
    pop  r14
.L_done:
    clr  r1
    pop  r29
    pop  r28
    pop  r17
    pop  r16
    ret

    .size BlitSpriteExtended, .-BlitSpriteExtended

    .section .progmem.data,"a",@progbits
    .balign 256, 0
    .global BlitCodeToStandardTable
    .type BlitCodeToStandardTable, @object
BlitCodeToStandardTable:
    .byte 0x00, 0x10, 0x11, 0x21, 0x22, 0x32, 0x33, 0x43, 0x44, 0x54, 0x55, 0x65, 0x66, 0x76, 0x77, 0x87
    .byte 0x88, 0x98, 0x99, 0xA9, 0xAA, 0xBA, 0xBB, 0xCB, 0xCC, 0xDC, 0xDD, 0xED, 0xEE, 0x1E, 0x31, 0x53
    .byte 0x75, 0x97, 0xB9, 0xDB, 0x2D, 0x42, 0x64, 0x86, 0xA8, 0xCA, 0xEC, 0x2E, 0x52, 0x85, 0xB8, 0xEB
    .byte 0x3E, 0x63, 0x96, 0xC9, 0x1C, 0x41, 0x74, 0xA7, 0xDA, 0x1D, 0x51, 0x95, 0xD9, 0x3D, 0x73, 0xB7
    .byte 0x2B, 0x62, 0xA6, 0xEA, 0x4E, 0x84, 0xC8, 0x2C, 0x72, 0xC7, 0x3C, 0x83, 0xD8, 0x4D, 0x94, 0xE9
    .byte 0x5E, 0xA5, 0x1A, 0x61, 0xB6, 0x1B, 0x71, 0xD7, 0x5D, 0xB5, 0x3B, 0x93, 0x29, 0x82, 0xE8, 0x6E
    .byte 0xC6, 0x4C, 0xA4, 0x2A, 0x92, 0x19, 0x81, 0x38, 0xA3, 0x4A, 0xB4, 0x5B, 0xC5, 0x6C, 0xD6, 0x7D
    .byte 0xE7, 0x7E, 0x17, 0x91, 0x39, 0xB3, 0x4B, 0xC4, 0x5C, 0xD5, 0x6D, 0xE6, 0x8E, 0x28, 0xA2, 0x3A
    .byte 0xC3, 0x7C, 0x27, 0xB2, 0x6B, 0x16, 0xA1, 0x5A, 0xE5, 0x9E, 0x49, 0xD4, 0x8D, 0x18, 0xB1, 0x7B
    .byte 0x37, 0xD3, 0x9D, 0x59, 0x25, 0xC2, 0x8C, 0x48, 0xE4, 0xAE, 0x6A, 0x26, 0xD2, 0xAD, 0x7A, 0x47
    .byte 0x14, 0xC1, 0x9C, 0x69, 0x36, 0xE3, 0xBE, 0x8B, 0x58, 0x15, 0xD1, 0xBD, 0x9B, 0x79, 0x57, 0x35
    .byte 0x23, 0xE2, 0xCE, 0xAC, 0x8A, 0x68, 0x46, 0x24, 0x12, 0xE1, 0xDE, 0xCD, 0xBC, 0xAB, 0x9A, 0x89
    .byte 0x78, 0x67, 0x56, 0x45, 0x34, 0x13, 0x01, 0x20, 0x02, 0x30, 0x03, 0x40, 0x04, 0x50, 0x05, 0x60
    .byte 0x06, 0x70, 0x07, 0x80, 0x08, 0x90, 0x09, 0xA0, 0x0A, 0xB0, 0x0B, 0xC0, 0x0C, 0xD0, 0x0D, 0xE0
    .byte 0x0E, 0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE
    .byte 0x0F, 0x1F, 0x2F, 0x3F, 0x4F, 0x5F, 0x6F, 0x7F, 0x8F, 0x9F, 0xAF, 0xBF, 0xCF, 0xDF, 0xEF, 0xFF
    .size BlitCodeToStandardTable, .-BlitCodeToStandardTable


    .balign 256, 0
    .global BlitCodeFlipTable
    .type BlitCodeFlipTable, @object
BlitCodeFlipTable:
    .byte 0x00, 0xC6, 0x02, 0xB8, 0x04, 0xB0, 0x06, 0xC4, 0x08, 0xC3, 0x0A, 0xC2, 0x0C, 0xC1, 0x0E, 0xC0
    .byte 0x10, 0xBF, 0x12, 0xBE, 0x14, 0xBD, 0x16, 0xBC, 0x18, 0xBB, 0x1A, 0xBA, 0x1C, 0xB9, 0xC5, 0xAF
    .byte 0xAE, 0xAD, 0xAC, 0xAB, 0x9C, 0xB7, 0xB6, 0xB5, 0xB4, 0xB3, 0xB2, 0xB1, 0x94, 0xA8, 0xA7, 0xA6
    .byte 0xA5, 0xA4, 0xA3, 0xA2, 0xA1, 0xA0, 0x9F, 0x9E, 0x9D, 0xAA, 0xA9, 0x93, 0x92, 0x91, 0x90, 0x8F
    .byte 0x83, 0x9B, 0x9A, 0x99, 0x98, 0x97, 0x96, 0x95, 0x82, 0x81, 0x80, 0x67, 0x8C, 0x8B, 0x8A, 0x89
    .byte 0x88, 0x87, 0x86, 0x85, 0x84, 0x8E, 0x72, 0x6F, 0x79, 0x6B, 0x75, 0x74, 0x64, 0x7D, 0x7C, 0x7B
    .byte 0x6D, 0x77, 0x69, 0x7E, 0x5C, 0x73, 0x8D, 0x4B, 0x7F, 0x62, 0x76, 0x59, 0x78, 0x60, 0x7A, 0x57
    .byte 0x71, 0x70, 0x56, 0x65, 0x5B, 0x5A, 0x6A, 0x61, 0x6C, 0x58, 0x6E, 0x5F, 0x5E, 0x5D, 0x63, 0x68
    .byte 0x4A, 0x49, 0x48, 0x40, 0x54, 0x53, 0x52, 0x51, 0x50, 0x4F, 0x4E, 0x4D, 0x4C, 0x66, 0x55, 0x3F
    .byte 0x3E, 0x3D, 0x3C, 0x3B, 0x2C, 0x47, 0x46, 0x45, 0x44, 0x43, 0x42, 0x41, 0x24, 0x38, 0x37, 0x36
    .byte 0x35, 0x34, 0x33, 0x32, 0x31, 0x30, 0x2F, 0x2E, 0x2D, 0x3A, 0x39, 0x23, 0x22, 0x21, 0x20, 0x1F
    .byte 0x05, 0x2B, 0x2A, 0x29, 0x28, 0x27, 0x26, 0x25, 0x03, 0x1D, 0x1B, 0x19, 0x17, 0x15, 0x13, 0x11
    .byte 0x0F, 0x0D, 0x0B, 0x09, 0x07, 0x1E, 0x01, 0xC8, 0xC7, 0xCA, 0xC9, 0xCC, 0xCB, 0xCE, 0xCD, 0xD0
    .byte 0xCF, 0xD2, 0xD1, 0xD4, 0xD3, 0xD6, 0xD5, 0xD8, 0xD7, 0xDA, 0xD9, 0xDC, 0xDB, 0xDE, 0xDD, 0xE0
    .byte 0xDF, 0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE
    .byte 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF, 0xFF
    .size BlitCodeFlipTable, .-BlitCodeFlipTable
