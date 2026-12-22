/* Joust Mode 13 protected-spawn tint / flame underlay cell.
 * ABI bank r25:r24, rows r23:r22, dx r20, dy r18, flip r16,
 * slots r15:r14, color r12. Source/palette are flash; slots/pixels are SRAM.
 * dx/dy 0..7, color low bits 0..14, bit 7 forces scenery priority; slots 0..RAM_TILES_COUNT-1 or 255 (absent).
 * Walk y then x, preserving transparency, scenery priority and aliasing order.
 * Palette conversion tables must retain their private-linker page alignment.
 */
.section .text.JoustTintCell,"ax",@progbits
.global JoustTintCell
.type JoustTintCell,@function
JoustTintCell:
    push r2
    push r3
    push r4
    push r5
    push r10
    push r11
    push r17
    push r28
    push r29
    /* r18 is caller-clobbered. Keep dy in bits 0..2 and cache the uniform
     * tint mode in bit 7; mask it out before choosing a destination row. */
    tst r12
    breq .Ltint_mode_ready
    sbrc r12,7
    rjmp .Ltint_mode_ready
    ori r18,128
.Ltint_mode_ready:
    clr r17
.Ltint_row:
    movw r30,r22
    lpm r19,Z+
    movw r22,r30
    ldi r26,4
    mul r19,r26
    movw r10,r0
    clr r1
    add r10,r24
    adc r11,r25
    /* Resolve the two destination row pointers once, not for each pixel.
     * SRAM begins at 0x100, so a zero high byte marks an absent slot. */
    mov r19,r17
    add r19,r18
    andi r19,15
    mov r21,r19
    andi r21,7
    lsl r21
    lsl r21
    lsr r19
    lsr r19
    lsr r19
    lsl r19
    movw r26,r14
    add r26,r19
    adc r27,r1
.macro TINT_ROW_POINTER low,high
    ld r19,X+
    clr \low
    clr \high
    cpi r19,255
    breq .Ltint_absent\@
    ldi r30,32
    mul r19,r30
    movw r28,r0
    clr r1
    subi r28,lo8(-(ram_tiles))
    sbci r29,hi8(-(ram_tiles))
    add r28,r21
    adc r29,r1
    movw \low,r28
.Ltint_absent\@:
.endm
    TINT_ROW_POINTER r2,r3
    TINT_ROW_POINTER r4,r5
    /* X is dead after slot lookup. r26 caches the packed byte; r27 walks
     * the four source bytes in the selected direction. */
    ldi r27,0
    tst r16
    breq .Ltint_cursor_ready
    ldi r27,3
.Ltint_cursor_ready:
    clr r21
.Ltint_pixel:
    /* One flash read supplies two pixels; odd x reuses the cached byte. */
    sbrc r21,0
    rjmp .Ltint_cached
    movw r30,r10
    add r30,r27
    adc r31,r1
    lpm r26,Z
    tst r16
    breq .Ltint_forward
    dec r27
    swap r26
    rjmp .Ltint_cached
.Ltint_forward:
    inc r27
.Ltint_cached:
    mov r19,r26
    swap r26
    andi r19,15
    cpi r19,15
    breq .Ltint_next
    mov r0,r19                 /* Keep source ink for color-zero underlay. */
    mov r30,r21
    add r30,r20
    bst r30,0                  /* Destination nibble; no calls alter T. */
    movw r28,r2
    sbrc r30,3
    movw r28,r4
    tst r29
    breq .Ltint_next
    andi r30,7
    lsr r30
    add r28,r30
    adc r29,r1
    ld r30,Y
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r19,Z
    mov r30,r12
    sbrc r18,7
    rjmp .Ltint_blend
.Ltint_underlay:
    mov r30,r19
    brtc .Ltint_low_check
    swap r30
.Ltint_low_check:
    andi r30,15
    brne .Ltint_next
    mov r30,r12
    andi r30,127
    brne .Ltint_blend
    mov r30,r0
.Ltint_blend:
    brts .Ltint_high
    andi r19,240
    or r19,r30
    rjmp .Ltint_encode
.Ltint_high:
    swap r30
    andi r19,15
    or r19,r30
.Ltint_encode:
    mov r30,r19
    ldi r31,hi8(PaletteStandardToExtendedTable)
    lpm r19,Z
    st Y,r19
.Ltint_next:
    inc r21
    cpi r21,8
    brsh .Ltint_row_done
    rjmp .Ltint_pixel
.Ltint_row_done:
    inc r17
    cpi r17,8
    brsh .Ltint_done
    rjmp .Ltint_row
.Ltint_done:
    pop r29
    pop r28
    pop r17
    pop r11
    pop r10
    pop r5
    pop r4
    pop r3
    pop r2
    ret
.size JoustTintCell,.-JoustTintCell
