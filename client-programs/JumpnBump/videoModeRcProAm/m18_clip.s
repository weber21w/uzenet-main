/* Descriptor24:25, screen_y0=22, screen_y1=20 (inclusive, <=167).
 * Caller already validates dimensions/non-null descriptor. Return four-byte
 * struct in r22..25: source X, source Y, visible width, visible height.
 * Width zero means empty. Full signed 16-bit positions; dimensions 1..16.
 * Reject before subtracting far-offscreen coordinates, avoiding overflow.
 * Call-clobbered registers only; no stack, SRAM, SPI or interrupt masking. */
.section .text.M18ClipSpriteRun,"ax",@progbits
.global M18ClipSpriteRun
.type M18ClipSpriteRun,@function
M18ClipSpriteRun:
    movw r30,r24
    ld r18,Z+
    ld r19,Z+
    ld r26,Z+
    ld r27,Z+
    ld r24,Z+
    ld r25,Z
    cpi r18,240
    cpc r19,r1
    brge .Lclip_empty
    tst r19
    brmi .Lclip_left
    ldi r21,240
    sub r21,r18
    cp r24,r21
    brlo .Lclip_right_done
    mov r24,r21
.Lclip_right_done:
    clr r0
    rjmp .Lclip_vertical
.Lclip_left:
    mov r21,r24
    add r18,r21
    adc r19,r1
    cp r18,r1
    cpc r19,r1
    breq .Lclip_empty
    brlt .Lclip_empty
    sub r21,r18
    mov r0,r21
    mov r24,r18
.Lclip_vertical:
    /* Reject y > end, or y+height <= start. The first rejection bounds
     * the subsequent positive sum; the second bounds the source offset. */
    cp r20,r26
    ldi r21,0
    cpc r21,r27
    brlt .Lclip_empty
    movw r30,r26
    add r30,r25
    adc r31,r1
    cp r22,r30
    ldi r21,0
    cpc r21,r31
    brge .Lclip_empty
    sub r22,r26
    sbc r21,r27
    brpl .Lclip_source_y
    clr r22
.Lclip_source_y:
    sub r25,r22
    sub r20,r26
    sub r20,r22
    inc r20
    cp r25,r20
    brlo .Lclip_bottom_done
    mov r25,r20
.Lclip_bottom_done:
    mov r23,r22
    mov r22,r0
    ret
.Lclip_empty:
    clr r22
    clr r23
    clr r24
    clr r25
    ret
.size M18ClipSpriteRun,.-M18ClipSpriteRun
