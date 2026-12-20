/* Exact signed coordinate * 111 / positive depth.
 * AVR ABI: coordinate r25:r24, depth r23:r22; result r25:r22.
 * Only call-clobbered registers are used. Interrupts remain enabled; the
 * kernel preserves SREG, including the saved coordinate sign in T.
 */
.section .text.FixedMath_project111,"ax",@progbits
.global FixedMath_project111
.type FixedMath_project111, @function
FixedMath_project111:
    bst r25, 7
    sbrs r25, 7
    rjmp .Lproject_magnitude
    com r25
    neg r24
    sbci r25, 255
.Lproject_magnitude:
    movw r18, r24
    ldi r20, 111
    mul r18, r20
    movw r24, r0
    mul r19, r20
    add r25, r0
    mov r21, r1
    clr r0
    adc r21, r0
    clr r1
    clr r26
    clr r27
    ldi r20, 24
    /* Usually the high numerator byte is already below depth. Seed the
     * remainder with that byte and divide only the remaining 16 bits. */
    cp r21, r22
    cpc r1, r23
    brsh .Lproject_loop
    mov r26, r21
    mov r21, r25
    mov r25, r24
    clr r24
    ldi r20, 16
.Lproject_loop:
    lsl r24
    rol r25
    rol r21
    rol r26
    rol r27
    cp r26, r22
    cpc r27, r23
    brlo .Lproject_next
    sub r26, r22
    sbc r27, r23
    ori r24, 1
.Lproject_next:
    dec r20
    brne .Lproject_loop
    movw r22, r24
    mov r24, r21
    clr r25
    brtc .Lproject_return
    com r25
    com r24
    com r23
    neg r22
    sbci r23, 255
    sbci r24, 255
    sbci r25, 255
.Lproject_return:
    ret
.size FixedMath_project111, .-FixedMath_project111

/* Exact 3552 / positive signed-16 depth. The quotient needs at most
 * 12 bits, eight for depth >= 16, or four for depth >= 256.
 * AVR ABI: depth r25:r24, quotient r25:r24. Call-clobbered registers only;
 * r1 is untouched and interrupts remain enabled.
 */
.section .text.FixedMath_height3552,"ax",@progbits
.global FixedMath_height3552
.type FixedMath_height3552, @function
FixedMath_height3552:
    ldi r18, 13
    cpi r24, 225
    cpc r25, r18
    brsh .Lheight_zero
    tst r25
    breq .Lheight_small
    movw r18, r24
    lsl r18
    rol r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    ldi r22, 4
    rjmp .Lheight_setup
.Lheight_small:
    cpi r24, 16
    brlo .Lheight_tiny
    /* Eight-bit depth << 7, without a variable-width shift. */
    mov r19, r24
    lsr r19
    clr r18
    ror r18
    ldi r22, 8
    rjmp .Lheight_setup
.Lheight_tiny:
    clr r18
    mov r19, r24
    lsl r19
    lsl r19
    lsl r19
    ldi r22, 12
.Lheight_setup:
    ldi r20, 224
    ldi r21, 13
    clr r24
    clr r25
.Lheight_loop:
    lsl r24
    rol r25
    cp r20, r18
    cpc r21, r19
    brlo .Lheight_next
    sub r20, r18
    sbc r21, r19
    ori r24, 1
.Lheight_next:
    lsr r19
    ror r18
    dec r22
    brne .Lheight_loop
    ret
.Lheight_zero:
    clr r24
    clr r25
    ret
.size FixedMath_height3552, .-FixedMath_height3552
