/* Packed SMS nibbles -> existing RGB332 RAM tiles. No interrupt masking,
 * shared scratch, palette reduction, or SPI access. AVR GCC calling convention:
 * X destination (r24), source row (r22), flash palette (r20), first source
 * column (r18), count 1..8 (r16), mode: reverse bit0 / peer tint bit1 (r14).
 * Zero nibbles leave the underlying tile untouched. */
#if RAM_TILES_COUNT != 30 || VRAM_TILES_H != 32
#error Sprite compositor requires 30 RAM tiles and 32 tile columns
#endif
.text
.global game_sprite_span
.type game_sprite_span, @function
game_sprite_span:
    push r28
    push r29
    movw r26,r24
    movw r28,r22
    mov r23,r16
1:
    movw r30,r28
    mov r19,r18
    lsr r19
    add r30,r19
    adc r31,r1
    ld r19,Z
    sbrs r18,0
    swap r19
    andi r19,15
    breq 3f
    movw r30,r20
    add r30,r19
    adc r31,r1
    lpm r19,Z
    sbrs r14,1
    rjmp 2f
    andi r19,63
    ori r19,128
2:
    st X,r19
3:
    adiw r26,1
    inc r18
    sbrc r14,0
    subi r18,2
    dec r23
    brne 1b
    pop r29
    pop r28
    ret
.size game_sprite_span, .-game_sprite_span

/* Common case: a whole 8x8 cell inside the playfield. Compute destination
 * tile pointers once per row/span rather than doing signed C pixel arithmetic.
 * x r24, y r22, packed pattern r20, flash palette r18, mode r16:
 * horizontal flip bit0, vertical flip bit1, peer tint bit2. */
/* Each packed byte supplies two pixels. Keep it in r18 across destination
 * tile crossings (.Lcell_dest preserves r18), and select the source direction
 * once per row. Unrolling removes per-pixel address/flip/loop arithmetic. */
.macro CELL_PIXEL high,last
    mov r19,r18
    .if \high
    swap r19
    .endif
    andi r19,15
    breq .Lcell_transparent_\@
    movw r30,r14
    add r30,r19
    adc r31,r1
    lpm r19,Z
    sbrs r11,2
    rjmp .Lcell_store_\@
    andi r19,63
    ori r19,128
.Lcell_store_\@:
    st X,r19
.Lcell_transparent_\@:
    adiw r26,1
    .if !\last
    dec r24
    brne .Lcell_same_tile_\@
    subi r22,255
    sbci r23,255
    clr r25
    rcall .Lcell_dest
.Lcell_same_tile_\@:
    .endif
.endm
.macro CELL_PAIR reverse,last
    .if \reverse
    ld r18,-Y
    CELL_PIXEL 0,0
    CELL_PIXEL 1,\last
    .else
    ld r18,Y+
    CELL_PIXEL 1,0
    CELL_PIXEL 0,\last
    .endif
.endm
.global game_sprite_cell
.type game_sprite_cell, @function
game_sprite_cell:
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r28
    push r29
    mov r8,r24
    mov r9,r22
    movw r12,r20
    movw r14,r18
    mov r11,r16
    ldi r24,8
    mov r10,r24
    sbrs r11,1
    rjmp .Lcell_row
    ldi r24,28
    add r12,r24
    adc r13,r1
.Lcell_row:
    mov r22,r9
    andi r22,248
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    mov r19,r8
    lsr r19
    lsr r19
    lsr r19
    add r22,r19
    mov r25,r8
    andi r25,7
    rcall .Lcell_dest
    ldi r24,8
    sub r24,r25
    movw r28,r12
    sbrc r11,0
    rjmp .Lcell_reverse
    CELL_PAIR 0,0
    CELL_PAIR 0,0
    CELL_PAIR 0,0
    CELL_PAIR 0,1
    rjmp .Lcell_next_row
.Lcell_reverse:
    adiw r28,4
    CELL_PAIR 1,0
    CELL_PAIR 1,0
    CELL_PAIR 1,0
    CELL_PAIR 1,1
.Lcell_next_row:
    inc r9
    ldi r19,4
    sbrc r11,1
    ldi r19,252
    add r12,r19
    adc r13,r1
    sbrc r11,1
    dec r13
    dec r10
    breq .Lcell_done
    rjmp .Lcell_row
.Lcell_done:
    pop r29
    pop r28
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    ret
.Lcell_dest:
    movw r30,r22
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
    ld r20,Z
    ldi r21,64
    mul r20,r21
    movw r26,r0
    clr r1
    subi r26,lo8(-(ram_tiles))
    sbci r27,hi8(-(ram_tiles))
    mov r19,r9
    andi r19,7
    lsl r19
    lsl r19
    lsl r19
    add r19,r25
    add r26,r19
    adc r27,r1
    ret
.size game_sprite_cell, .-game_sprite_cell

/* Fixed 64-byte flash background copy. Unroll eight bytes per iteration;
 * all registers are call-clobbered and interrupts remain enabled. */
.global game_sprite_copy_tile
.type game_sprite_copy_tile, @function
game_sprite_copy_tile:
    movw r26,r24
    movw r30,r22
    ldi r18,8
1:
    .rept 8
    lpm r19,Z+
    st X+,r19
    .endr
    dec r18
    brne 1b
    ret
.size game_sprite_copy_tile, .-game_sprite_copy_tile

/* Materialize an already-admitted list. C has checked used+count <= 30.
 * needed r24, count r22, used r20, dirty r18, flash tile-window base r16.
 * Return new used r24. Copy first, then publish dirty/VRAM, matching C.
 * No work or memory access is performed for an empty list. */
.global game_sprite_prepare
.type game_sprite_prepare, @function
game_sprite_prepare:
    tst r22
    brne 1f
    mov r24,r20
    ret
1:
    .irp reg,8,9,10,11,12,13,14,15,28,29
    push r\reg
    .endr
    movw r28,r24
    mov r10,r22
    mov r11,r20
    movw r12,r18
    movw r14,r16
.Lprepare_tile:
    ld r8,Y+
    ld r9,Y+
    movw r30,r8
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
    ld r18,Z
    subi r18,30
    ldi r19,64
    mul r18,r19
    movw r22,r0
    clr r1
    add r22,r14
    adc r23,r15
    mul r11,r19
    movw r24,r0
    clr r1
    subi r24,lo8(-(ram_tiles))
    sbci r25,hi8(-(ram_tiles))
    rcall game_sprite_copy_tile
    movw r26,r12
    mov r20,r11
    lsl r20
    add r26,r20
    adc r27,r1
    st X+,r8
    st X,r9
    movw r30,r8
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
    st Z,r11
    inc r11
    dec r10
    brne .Lprepare_tile
.Lprepare_done:
    mov r24,r11
    .irp reg,29,28,15,14,13,12,11,10,9,8
    pop r\reg
    .endr
    ret
.size game_sprite_prepare, .-game_sprite_prepare

/* Whole-pose tile discovery, preserving source order and de-duplicating
 * destination tiles. No VRAM/RAM tile changes until C admits the whole pose.
 * x r24:r25, y r22:r23, RAM pose r20:r21, needed[24] r18:r19.
 * Return count r24. The generated pose bounds guarantee at most 24 entries. */
.global game_sprite_needed
.type game_sprite_needed, @function
game_sprite_needed:
    .irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17
    push r\reg
    .endr
    movw r2,r24
    movw r4,r22
    movw r6,r20
    movw r8,r18
    movw r30,r6
    ld r10,Z+
    ldi r18,127             /* Pose high bit selects the SPI pattern window. */
    and r10,r18
    movw r6,r30
    clr r11
    tst r10
    brne .Lneed_cell
    rjmp .Lneed_done
.Lneed_cell:
    movw r30,r6
    ld r24,Z+
    ld r21,Z+
    adiw r30,1
    movw r6,r30
    andi r24,63
    sbrc r24,5
    ori r24,192
    clr r25
    sbrc r24,7
    ser r25
    add r24,r2
    adc r25,r3
    ldi r22,255
    rcall .Lneed_axis
    cpi r18,255
    brne 1f
    rjmp .Lneed_next
1:
    mov r12,r18
    mov r13,r19
    mov r24,r21
    clr r25
    sbrc r24,7
    ser r25
    add r24,r4
    adc r25,r5
    ldi r22,159
    rcall .Lneed_axis
    cpi r18,255
    breq .Lneed_next
    mov r14,r18
    mov r15,r19
    mov r17,r14
.Lneed_row:
    mov r16,r12
.Lneed_col:
    ldi r18,32
    mul r17,r18
    movw r20,r0
    clr r1
    add r20,r16
    adc r21,r1
    movw r30,r20
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
    ld r18,Z
    cpi r18,30
    brlo .Lneed_skip
    movw r26,r8
    mov r23,r11
    tst r23
    breq .Lneed_append
.Lneed_search:
    ld r24,X+
    ld r25,X+
    cp r24,r20
    cpc r25,r21
    breq .Lneed_skip
    dec r23
    brne .Lneed_search
.Lneed_append:
    st X+,r20
    st X,r21
    inc r11
.Lneed_skip:
    inc r16
    cp r13,r16
    brsh .Lneed_col
    inc r17
    cp r15,r17
    brsh .Lneed_row
.Lneed_next:
    dec r10
    breq .Lneed_done
    rjmp .Lneed_cell
.Lneed_done:
    mov r24,r11
    .irp reg,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\reg
    .endr
    ret
/* Clip the 8-pixel axis to [0,r22]. Result: first/last tile r18/r19,
 * or r18=255 if wholly outside. r21 (the saved Y offset) is preserved. */
.Lneed_axis:
    tst r25
    breq .Lneed_positive
    cpi r25,255
    brne .Lneed_outside
    cpi r24,249
    brlo .Lneed_outside
    clr r18
    clr r19
    ret
.Lneed_positive:
    cp r22,r24
    brlo .Lneed_outside
    mov r18,r24
    lsr r18
    lsr r18
    lsr r18
    mov r19,r18
    andi r24,7
    breq .Lneed_axis_done
    inc r19
    lsr r22
    lsr r22
    lsr r22
    cp r22,r19
    brsh .Lneed_axis_done
    mov r19,r22
.Lneed_axis_done:
    ret
.Lneed_outside:
    ldi r18,255
    ret
.size game_sprite_needed, .-game_sprite_needed
