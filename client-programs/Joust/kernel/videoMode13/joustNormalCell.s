/* Normal compressed-row sprite cell. AVR ABI: flags r24, tile r22,
 * dx r20, dy r18, four SRAM slots r17:r16. Flash tables are page aligned.
 * No VRAM publication: the caller commits only after this returns.
 */
.macro BLEND
    cpi r18,255
    breq 74f
    mov r30,r18
    andi r30,15
    cpi r30,15
    breq 71f
    /* After excluding a transparent low nibble, the high nibble is opaque
     * exactly when the unsigned packed byte is below 0xf0. */
    cpi r18,240
    brlo 73f
    ld r30,X
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r30,Z
    andi r30,240
    andi r18,15
    or r18,r30
    rjmp 73f
71: ld r30,X
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r30,Z
    andi r30,15
    andi r18,240
    or r18,r30
73: mov r30,r18
    ldi r31,hi8(PaletteStandardToExtendedTable)
    lpm r18,Z
    st X,r18
74: adiw r26,1
.endm

.macro ALIGNED reverse
.Laligned_loop\@:
    movw r30,r24
    lpm r18,Z
.if \reverse
    sbiw r24,1
    swap r18
.else
    adiw r24,1
.endif
    BLEND
    dec r21
    brne .Laligned_loop\@
    ret
.endm

.macro SHIFT_READ reg, reverse
    movw r30,r24
    lpm \reg,Z
.if \reverse
    sbiw r24,1
    swap \reg
.else
    adiw r24,1
.endif
.endm

.macro SHIFTED reverse
    ldi r19,255
    sbrc r23,2
    rjmp .Lshift_ready\@
    SHIFT_READ r19,\reverse
.Lshift_ready\@:
    sbrc r23,3
    dec r21
    tst r21
    breq .Lshift_tail\@
.Lshift_loop\@:
    SHIFT_READ r20,\reverse
    mov r18,r19
    swap r18
    andi r18,15
    mov r30,r20
    swap r30
    andi r30,240
    or r18,r30
    mov r19,r20
    BLEND
    dec r21
    brne .Lshift_loop\@
.Lshift_tail\@:
    sbrs r23,3
    ret
    mov r18,r19
    swap r18
    andi r18,15
    ori r18,240
    BLEND
    ret
.endm

.section .text.JoustNormalCell,"ax",@progbits
.global JoustNormalCell
.type JoustNormalCell,@function
JoustNormalCell:
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r12,r16
    mov r8,r20
    mov r9,r18
    mov r10,r24
    ldi r18,1
    and r10,r18
    swap r24
    lsr r24
    andi r24,6
    mov r19,r24
    ldi r30,lo8(sprites_tile_banks)
    ldi r31,hi8(sprites_tile_banks)
    add r30,r19
    adc r31,r1
    ld r2,Z+
    ld r3,Z
    ldi r30,lo8(JoustNativeCoverage)
    ldi r31,hi8(JoustNativeCoverage)
    add r30,r19
    adc r31,r1
    lpm r6,Z+
    lpm r7,Z
    ldi r30,lo8(JoustNativeRowMaps)
    ldi r31,hi8(JoustNativeRowMaps)
    add r30,r19
    adc r31,r1
    lpm r4,Z+
    lpm r5,Z
    andi r22,63
    ldi r18,8
    mul r22,r18
    add r4,r0
    adc r5,r1
    clr r1
    ldi r30,lo8(JoustNativeVerticalBounds)
    ldi r31,hi8(JoustNativeVerticalBounds)
    add r30,r19
    adc r31,r1
    lpm r24,Z+
    lpm r25,Z
    movw r30,r24
    add r30,r22
    adc r31,r1
    lpm r18,Z
    sbrc r18,7
    rjmp .Lnormal_done
    mov r14,r18
    ldi r19,7
    and r14,r19
    lsr r18
    lsr r18
    lsr r18
    mov r15,r18
    /* r10 is already normalized to flip bit 0; dx in r8 is 0..7. */
    mov r30,r8
    sbrc r10,0
    subi r30,-8
    ldi r31,0
    subi r30,lo8(-(JoustLeftMasks))
    sbci r31,hi8(-(JoustLeftMasks))
    lpm r11,Z
.Lnormal_row:
    movw r30,r4
    add r30,r14
    adc r31,r1
    lpm r18,Z
    movw r30,r6
    add r30,r18
    adc r31,r1
    lpm r16,Z
    tst r16
    brne .Lnormal_nonempty
    rjmp .Lnormal_next
.Lnormal_nonempty:
    ldi r19,4
    mul r18,r19
    movw r28,r0
    clr r1
    add r28,r2
    adc r29,r3
    mov r17,r14
    add r17,r9
    mov r18,r16
    and r18,r11
    breq .Lnormal_right
    rcall .Lnormal_destination
    cpi r18,255
    breq .Lnormal_right
    mov r18,r8
    lsr r18
    add r26,r18
    adc r27,r1
    movw r24,r28
    tst r10
    breq .Lnormal_left_source
    adiw r24,3
.Lnormal_left_source:
    ldi r21,9
    sub r21,r8
    lsr r21
    mov r23,r10
    sbrc r8,0
    ori r23,6
    rcall .Lnormal_span
.Lnormal_right:
    mov r18,r11
    com r18
    and r18,r16
    breq .Lnormal_next
    movw r30,r12
    sbrc r17,3
    adiw r30,2
    ldd r18,Z+1
    cpi r18,255
    breq .Lnormal_next
    rcall .Lnormal_tile_address
    movw r24,r28
    ldi r18,8
    sub r18,r8
    tst r10
    breq .Lnormal_right_source
    mov r18,r8
    dec r18
.Lnormal_right_source:
    lsr r18
    add r24,r18
    adc r25,r1
    mov r21,r8
    inc r21
    lsr r21
    mov r23,r10
    sbrc r8,0
    ori r23,10
    rcall .Lnormal_span
.Lnormal_next:
    inc r14
    cp r15,r14
    brlo .Lnormal_done
    rjmp .Lnormal_row
.Lnormal_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    ret

/* Z retains the slot pointer for the right-hand lookup. */
.Lnormal_destination:
    movw r30,r12
    sbrc r17,3
    adiw r30,2
    ld r18,Z
    cpi r18,255
    breq .Lnormal_no_tile
.Lnormal_tile_address:
    ldi r19,32
    mul r18,r19
    movw r26,r0
    clr r1
    subi r26,lo8(-(ram_tiles))
    sbci r27,hi8(-(ram_tiles))
    mov r19,r17
    andi r19,7
    lsl r19
    lsl r19
    add r26,r19
    adc r27,r1
.Lnormal_no_tile:
    ret
.Lnormal_span:
    sbrc r23,1
    rjmp .Lnormal_shifted
    sbrc r23,0
    rjmp .Lnormal_aligned_reverse
    ALIGNED 0
.Lnormal_aligned_reverse:
    ALIGNED 1
.Lnormal_shifted:
    sbrc r23,0
    rjmp .Lnormal_shifted_reverse
    SHIFTED 0
.Lnormal_shifted_reverse:
    SHIFTED 1
.size JoustNormalCell,.-JoustNormalCell
.purgem BLEND
.purgem ALIGNED
.purgem SHIFT_READ
.purgem SHIFTED
