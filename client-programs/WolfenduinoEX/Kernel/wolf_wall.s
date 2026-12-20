/* Packed 2-bit wall texels -> masked, alternating display-page bytes.
 * ABI arguments: dst r25:r24, flash source r23:r22, RAM patterns r21:r20,
 * width r18, first page bit r16, pixel count r14, initial error r13:r12.
 * Patterns have stride two; the caller selects the side and column parity.
 * All call-saved registers are restored. No SPI access or interrupt masking.
 */
.section .progmem.data.WolfWall_spanMasks,"a",@progbits
.Lwall_masks:
.set wall_shift, 0
.rept 8
    .set wall_count, 1
    .rept 8
        .byte (((1 << wall_count) - 1) << wall_shift) & 255
        .set wall_count, wall_count + 1
    .endr
    .set wall_shift, wall_shift + 1
.endr

.section .text.WolfWall_drawPacked,"ax",@progbits
.global WolfWall_drawPacked
.type WolfWall_drawPacked, @function
WolfWall_drawPacked:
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
    movw r26, r24
    movw r10, r22
    movw r28, r20
    clr r22                  /* page write mask */
    clr r23                  /* page value */
    movw r30, r10
    lpm r15, Z+
    movw r10, r30
    mov r19, r15
    andi r19, 3
    lsr r15
    lsr r15
    ldi r17, 3
    sbrc r13, 7
    rjmp .Lwall_advance
.Lwall_sample:
    movw r30, r28
    mov r24, r19
    lsl r24
    add r30, r24
    adc r31, r1
    ld r21, Z                /* finished alternating pattern */
    ldi r24, 137
    mul r12, r24
    mov r20, r1
    clr r1
    lsr r20
    lsr r20
    lsr r20
    inc r20                  /* exact error/15 + 1 */
    cp r14, r20
    brsh .Lwall_run_ready
    mov r20, r14
.Lwall_run_ready:
    sub r14, r20
    ldi r24, 15
    mul r20, r24
    sub r12, r0
    sbc r13, r1
    clr r1
.Lwall_page:
    ldi r24, 8
    sub r24, r16
    cp r20, r24
    brsh .Lwall_count_ready
    mov r24, r20
.Lwall_count_ready:
    mov r25, r16
    lsl r25
    lsl r25
    lsl r25
    add r25, r24
    ldi r30, lo8(.Lwall_masks - 1)
    ldi r31, hi8(.Lwall_masks - 1)
    add r30, r25
    adc r31, r1
    lpm r25, Z               /* mask indexed by shift*8 + count-1 */
    or r22, r25
    and r25, r21
    or r23, r25
    add r16, r24
    sub r20, r24
    cpi r16, 8
    breq .Lwall_flush
    tst r20
    brne .Lwall_page
    tst r14
    breq .Lwall_flush
    rjmp .Lwall_advance
.Lwall_flush:
    ld r24, X
    com r22
    and r24, r22
    or r24, r23
    st X, r24
    tst r20
    brne .Lwall_next_page
    tst r14
    breq .Lwall_done
.Lwall_next_page:
    subi r26, lo8(-128)
    sbci r27, hi8(-128)
    clr r16
    clr r22
    clr r23
    tst r20
    brne .Lwall_page
.Lwall_advance:
    tst r17
    brne .Lwall_unpack
    movw r30, r10
    lpm r15, Z+
    movw r10, r30
    ldi r17, 4
.Lwall_unpack:
    mov r19, r15
    andi r19, 3
    lsr r15
    lsr r15
    dec r17
    add r12, r18
    adc r13, r1
    sbrc r13, 7
    rjmp .Lwall_advance
    rjmp .Lwall_sample
.Lwall_done:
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
    ret
.size WolfWall_drawPacked, .-WolfWall_drawPacked
