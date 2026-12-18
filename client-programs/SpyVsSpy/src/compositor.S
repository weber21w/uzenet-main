/* Native NES 8x8 sprite composition into Spy256's mixed ROM/RAM tile map.
 * Source semantics: original OAM order, transparent color zero, attributes
 * $20/$40/$80, left-column clipping, and the PPU's first-eight-per-line rule.
 * This is presentation code, independent of authoritative game state.
 *
 * Caller supplies 64 OAM records, 16 sprite palette -> scene-color indices,
 * a flash CHR bank pointer (4096 bytes), and a flash opacity table pointer
 * (256 tile IDs * 8 rows). Opacity is the original BG 2bpp nonzero mask,
 * not a comparison of resulting colors. Existing RAM BG tiles are pinned
 * in IDs 8..8+pinned-1; remaining IDs below 63 form the dynamic sprite cache.
 *
 * spy_compose_oam returns r24=0 on success, 1 on cache exhaustion. Exhaustion
 * is explicit; callers must not present a partially composed frame. This
 * implementation does not yet promise completion inside one vertical blank.
 * AVR ABI: r1=0, r2-r17/Y preserved, other registers/flags clobbered.
 */
.section .bss
.global spy_oam,spy_sprite_colors,spy_pinned_tiles,spy_sprite_left,spy_sprite_enabled
.global spy_sprite_chr_ptr,spy_bg_opacity_ptr,spy_cache_used,spy_line_admission
spy_oam: .skip 256
spy_sprite_colors: .skip 16
spy_pinned_tiles: .skip 1
spy_sprite_left: .skip 1
spy_sprite_enabled: .skip 1
spy_sprite_chr_ptr: .skip 2
spy_bg_opacity_ptr: .skip 2
spy_cache_used: .skip 1
spy_line_admission: .skip 240
spy_cache_cells: .skip 55*2
spy_cache_original: .skip 55
spy_compositor_tile: .skip 1
spy_compositor_row: .skip 1
spy_sprite_pair_lut: .skip 16
spy_last_palette: .skip 1
spy_last_cell_y: .skip 1
spy_last_cell_x: .skip 1
spy_last_cell_id: .skip 1
spy_last_cell_bg: .skip 1

.section .progmem.spy_compositor,"a",@progbits
spy_pair_decode:
    .incbin "../data/native-palette-indices.bin"
spy_pair_encode:
    .incbin "../data/native-pair-encode.bin"
spy_reverse_bits:
    .incbin "../data/reverse-bits.bin"

.section .text.spy_restore_background,"ax",@progbits
.global spy_restore_background
.type spy_restore_background,@function
spy_restore_background:
    push r28
    push r29
    ldi r28,lo8(spy_cache_cells)
    ldi r29,hi8(spy_cache_cells)
    ldi r26,lo8(spy_cache_original)
    ldi r27,hi8(spy_cache_original)
    lds r18,spy_cache_used
    tst r18
    breq .Lrestore_done
.Lrestore_cell:
    ld r30,Y+
    ld r31,Y+
    ld r19,X+
    st Z,r19
    dec r18
    brne .Lrestore_cell
.Lrestore_done:
    sts spy_cache_used,r1
    pop r29
    pop r28
    ret
.size spy_restore_background,.-spy_restore_background

.section .text.spy_compose_oam,"ax",@progbits
.global spy_compose_oam
.type spy_compose_oam,@function
spy_compose_oam:
    .irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\reg
    .endr
    clr r2
    call spy_restore_background
    lds r18,spy_sprite_enabled
    tst r18
    brne .Lcompose_enabled
    rjmp .Lcompose_done
.Lcompose_enabled:
    ldi r18,255
    sts spy_last_palette,r18
    sts spy_last_cell_y,r18
    lds r3,spy_pinned_tiles
    mov r18,r3
    subi r18,lo8(-8)
    mov r4,r18
    lds r5,spy_rom_bank_xor
    lds r6,spy_sprite_chr_ptr
    lds r7,spy_sprite_chr_ptr+1
    lds r8,spy_bg_opacity_ptr
    lds r9,spy_bg_opacity_ptr+1
    ldi r26,lo8(spy_line_admission)
    ldi r27,hi8(spy_line_admission)
    ldi r18,240
.Lclear_admission:
    st X+,r1
    dec r18
    brne .Lclear_admission
    clr r10
    ldi r28,lo8(spy_oam)
    ldi r29,hi8(spy_oam)
.Ladmit_sprite:
    ld r20,Y
    inc r20
    breq .Ladmit_next           /* OAM Y=$FF is hidden, not row zero */
    cpi r20,240
    brsh .Ladmit_next
    ldi r22,8
.Ladmit_row:
    ldi r30,lo8(spy_line_admission)
    ldi r31,hi8(spy_line_admission)
    add r30,r20
    adc r31,r1
    ld r21,Z
    sbrc r21,7
    rjmp .Ladmit_row_next
    inc r21
    cpi r21,8
    brne .Ladmit_store
    mov r21,r10
    ori r21,128                 /* high bit + index of the eighth sprite */
.Ladmit_store:
    st Z,r21
.Ladmit_row_next:
    inc r20
    cpi r20,240
    breq .Ladmit_next
    dec r22
    brne .Ladmit_row
.Ladmit_next:
    adiw r28,4
    inc r10
    ldi r18,64
    cp r10,r18
    brne .Ladmit_sprite

    ldi r18,63
    mov r10,r18
.Ldraw_sprite:
    mov r18,r10
    ldi r19,4
    mul r18,r19
    ldi r26,lo8(spy_oam)
    ldi r27,hi8(spy_oam)
    add r26,r0
    adc r27,r1
    clr r1
    ld r11,X+
    inc r11
    breq .Ldraw_next_jump
    ldi r18,240
    cp r11,r18
    brsh .Ldraw_next_jump
    ld r18,X+
    sts spy_compositor_tile,r18
    ld r13,X+
    ld r12,X
    call .Lprepare_pairs
    sts spy_compositor_row,r1
    rjmp .Ldraw_row
.Ldraw_next_jump:
    rjmp .Ldraw_next
.Ldraw_row:
    ldi r30,lo8(spy_line_admission)
    ldi r31,hi8(spy_line_admission)
    add r30,r11
    adc r31,r1
    ld r18,Z
    sbrs r18,7
    rjmp .Ldraw_row_allowed
    andi r18,63
    cp r18,r10
    brsh .Ldraw_row_allowed
    rjmp .Ldraw_row_next
.Ldraw_row_allowed:
    lds r18,spy_compositor_tile
    ldi r19,16
    mul r18,r19
    movw r30,r6
    add r30,r0
    adc r31,r1
    clr r1
    lds r18,spy_compositor_row
    sbrc r13,7
    ldi r19,7
    sbrc r13,7
    eor r18,r19
    add r30,r18
    adc r31,r1
    lpm r14,Z
    adiw r30,8
    lpm r15,Z
    sbrs r13,6
    rjmp .Ldraw_row_unflipped
    ldi r30,lo8(spy_reverse_bits)
    ldi r31,hi8(spy_reverse_bits)
    add r30,r14
    adc r31,r1
    lpm r14,Z
    ldi r30,lo8(spy_reverse_bits)
    ldi r31,hi8(spy_reverse_bits)
    add r30,r15
    adc r31,r1
    lpm r15,Z
.Ldraw_row_unflipped:
    mov r17,r12
    andi r17,0xfe
    ldi r16,4
    clr r3
    sbrs r12,0
    rjmp .Ldraw_pair
    /* Odd X: insert a transparent left pixel, save the ninth planar bit
     * as the final pair's left pixel. This also handles X=255 clipping. */
    lsr r15
    rol r3
    lsr r14
    rol r3
    lsl r3
    lsl r3
    ldi r16,5
.Ldraw_pair:
    cpi r16,1
    brne .Lpair_from_planes
    sbrs r12,0
    rjmp .Lpair_from_planes
    mov r18,r3
    rjmp .Lpair_pattern_ready
.Lpair_from_planes:
    clr r18
    lsl r15
    rol r18
    lsl r14
    rol r18
    lsl r15
    rol r18
    lsl r14
    rol r18                     /* pattern = left value << 2 | right */
.Lpair_pattern_ready:
    tst r18
    breq .Ldraw_pair_next
    cpi r17,8
    brsh .Ldraw_pair_visible
    lds r19,spy_sprite_left
    tst r19
    breq .Ldraw_pair_next
.Ldraw_pair_visible:
    ldi r19,1                   /* opacity: bit 1 left, bit 0 right */
    cpi r18,4
    brlo .Lpair_mask_ready
    ldi r19,2
    mov r20,r18
    andi r20,3
    breq .Lpair_mask_ready
    ldi r19,3
.Lpair_mask_ready:
    ldi r26,lo8(spy_sprite_pair_lut)
    ldi r27,hi8(spy_sprite_pair_lut)
    add r26,r18
    adc r27,r1
    ld r18,X
    call .Lwrite_pair
    tst r2
    breq .Ldraw_pair_next
    rjmp .Lcompose_done
.Ldraw_pair_next:
    inc r17
    inc r17
    breq .Ldraw_row_next         /* aligned pair reaches the right edge */
    dec r16
    breq .Ldraw_row_next
    rjmp .Ldraw_pair
.Ldraw_row_next:
    inc r11
    ldi r18,240
    cp r11,r18
    brsh .Ldraw_next
    lds r18,spy_compositor_row
    inc r18
    sts spy_compositor_row,r18
    cpi r18,8
    breq .Ldraw_next
    rjmp .Ldraw_row
.Ldraw_next:
    dec r10
    brmi .Lcompose_done
    rjmp .Ldraw_sprite
.Lcompose_done:
    mov r24,r2
    clr r1
    .irp reg,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\reg
    .endr
    ret

/* Prepare the selected sprite palette's 16 ordered source-color pairs.
 * A one-palette cache keeps this table to 16 SRAM bytes. */
.Lprepare_pairs:
    mov r18,r13
    andi r18,3
    lds r19,spy_last_palette
    cp r18,r19
    breq .Lpairs_ready
    sts spy_last_palette,r18
    lsl r18
    lsl r18
    ldi r26,lo8(spy_sprite_colors)
    ldi r27,hi8(spy_sprite_colors)
    add r26,r18
    adc r27,r1
    ldi r28,lo8(spy_sprite_pair_lut)
    ldi r29,hi8(spy_sprite_pair_lut)
    clr r21
.Lprepare_pair:
    mov r20,r21
    lsr r20
    lsr r20
    movw r30,r26
    add r30,r20
    adc r31,r1
    ld r22,Z
    mov r20,r21
    andi r20,3
    movw r30,r26
    add r30,r20
    adc r31,r1
    ld r23,Z
    swap r23
    or r22,r23
    ldi r30,lo8(spy_pair_encode)
    ldi r31,hi8(spy_pair_encode)
    add r30,r22
    adc r31,r1
    lpm r19,Z
    st Y+,r19
    inc r21
    cpi r21,16
    brne .Lprepare_pair
.Lpairs_ready:
    ret

/* r18 encoded desired pair, r19 source opacity (2=left, 1=right).
 * Fully opaque pairs need no destination read, decode or re-encode. */
.Lwrite_pair:
    push r19
    call .Lfind_cell
    pop r19
    tst r2
    breq .Lpair_has_cell
    ret
.Lpair_has_cell:
    mov r21,r11
    andi r21,7
    lsl r21
    lsl r21
    mov r20,r17
    andi r20,7
    lsr r20
    add r21,r20
    ldi r20,32
    mul r24,r20
    movw r28,r0
    clr r1
    add r28,r21
    adc r29,r1
    sbrs r13,5
    rjmp .Lpair_foreground
    ldi r20,8
    mul r25,r20
    movw r30,r8
    add r30,r0
    adc r31,r1
    clr r1
    mov r20,r11
    andi r20,7
    add r30,r20
    adc r31,r1
    lpm r22,Z
    mov r20,r17
    andi r20,6
    cpi r20,4
    brsh .Lmask_low_nibble
    swap r22
.Lmask_low_nibble:
    sbrc r20,1
    rjmp .Lmask_pair_ready
    lsr r22
    lsr r22
.Lmask_pair_ready:
    andi r22,3
    mov r23,r22
    and r23,r19                 /* source pixels which must restore BG */
    breq .Lpair_foreground
    ldi r20,32
    mul r25,r20
    movw r30,r0
    clr r1
    add r30,r21
    adc r31,r1
    sbrs r25,7
    rjmp .Lpair_original_ram
    eor r31,r5
    lpm r20,Z
    rjmp .Lpair_original_loaded
.Lpair_original_ram:
    ld r20,Z
.Lpair_original_loaded:
    cp r23,r19
    breq .Lpair_wholly_behind
    /* Both source pixels are opaque; only one is behind BG. Blend the
     * original BG over the sprite pair, then store the whole result. */
    mov r22,r18
    mov r18,r20
    mov r20,r22
    mov r19,r23
    call .Lblend_pair
    st Y,r18
    ret
.Lpair_wholly_behind:
    mov r18,r20
.Lpair_foreground:
    cpi r19,3
    breq .Lpair_store
    ld r20,Y
    call .Lblend_pair
.Lpair_store:
    st Y,r18
    ret

/* Blend wanted pair r18 over existing pair r20 using r19=1 or 2.
 * Returns encoded result r18. No source CPU state is involved. */
.Lblend_pair:
    ldi r30,lo8(spy_pair_decode)
    ldi r31,hi8(spy_pair_decode)
    add r30,r18
    adc r31,r1
    cpi r19,2
    breq .Lblend_left
    adiw r30,1
    lpm r23,Z
    ldi r30,lo8(spy_pair_decode)
    ldi r31,hi8(spy_pair_decode)
    add r30,r20
    adc r31,r1
    lpm r22,Z
    rjmp .Lblend_encode
.Lblend_left:
    lpm r22,Z
    ldi r30,lo8(spy_pair_decode)
    ldi r31,hi8(spy_pair_decode)
    add r30,r20
    adc r31,r1
    adiw r30,1
    lpm r23,Z
.Lblend_encode:
    swap r23
    or r22,r23
    ldi r30,lo8(spy_pair_encode)
    ldi r31,hi8(spy_pair_encode)
    add r30,r22
    adc r31,r1
    lpm r18,Z
    ret

/* Return r24=dynamic tile ID, r25=original background tile ID.
 * r18 (incoming color) and r2-r17 remain untouched except r2 on overflow. */
.Lfind_cell:
    lds r20,spy_last_cell_y
    cp r20,r11
    brne .Lfind_cell_miss
    mov r20,r17
    andi r20,0xf8
    lds r21,spy_last_cell_x
    cp r20,r21
    brne .Lfind_cell_miss
    lds r24,spy_last_cell_id
    lds r25,spy_last_cell_bg
    ret
.Lfind_cell_miss:
    mov r19,r11
    lsr r19
    lsr r19
    lsr r19
    ldi r20,33
    mul r19,r20
    ldi r30,lo8(vram)
    ldi r31,hi8(vram)
    add r30,r0
    adc r31,r1
    clr r1
    mov r19,r17
    lsr r19
    lsr r19
    lsr r19
    add r30,r19
    adc r31,r1
    ld r24,Z
    sbrc r24,7
    rjmp .Lallocate_cell
    cp r24,r4
    brlo .Lallocate_cell
    mov r22,r24
    sub r22,r4
    ldi r26,lo8(spy_cache_original)
    ldi r27,hi8(spy_cache_original)
    add r26,r22
    adc r27,r1
    ld r25,X
    rjmp .Lcell_found
.Lallocate_cell:
    mov r25,r24
    lds r22,spy_cache_used
    mov r23,r4
    add r23,r22
    cpi r23,63
    brlo .Lallocate_available
    ldi r19,1
    mov r2,r19
    ret
.Lallocate_available:
    mov r19,r22
    lsl r19
    ldi r26,lo8(spy_cache_cells)
    ldi r27,hi8(spy_cache_cells)
    add r26,r19
    adc r27,r1
    st X+,r30
    st X,r31
    ldi r26,lo8(spy_cache_original)
    ldi r27,hi8(spy_cache_original)
    add r26,r22
    adc r27,r1
    st X,r25
    inc r22
    sts spy_cache_used,r22
    st Z,r23
    ldi r20,32
    mul r23,r20
    movw r28,r0
    mul r25,r20
    movw r30,r0
    clr r1
    sbrs r25,7
    rjmp .Lcopy_background_ram
    eor r31,r5
.Lcopy_background_rom:
    .rept 32
    lpm r19,Z+
    st Y+,r19
    .endr
    mov r24,r23
    rjmp .Lcell_found
.Lcopy_background_ram:
    .rept 32
    ld r19,Z+
    st Y+,r19
    .endr
    mov r24,r23
.Lcell_found:
    sts spy_last_cell_y,r11
    mov r19,r17
    andi r19,0xf8
    sts spy_last_cell_x,r19
    sts spy_last_cell_id,r24
    sts spy_last_cell_bg,r25
    ret
.size spy_compose_oam,.-spy_compose_oam
