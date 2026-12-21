/* Pair-based unaligned 8x8 compositor. Same C ABI and source format as
 * piece-blend.S. Odd X assembles five destination pairs from four source
 * bytes; explicit opacity keeps opaque palette index zero intact. */
.global FullColorPieceBlend
FullColorPieceBlend:
    .irp n,8,9,10,11,12,13,14,16,17,28,29
    push r\n
    .endr
    movw r28,r24
    movw r12,r22
    mov r16,r20
    /* T is untouched by the pixel arithmetic, palette loads or stores.
     * Cache parity once instead of testing/skipping a jump for every pair. */
    bst r20,0
    mov r17,r18
    mov r24,r20
    andi r24,1
    subi r24,-4
    mov r25,r24
    clr r14
.Lpair_row:
    ld r10,Y+
    tst r10
    brne .Lpair_row_visible
    adiw r28,4
    rjmp .Lpair_row_done
.Lpair_row_visible:
    clr r11
    brtc .Lpair_mask_ready
    lsr r10
    ror r11
.Lpair_mask_ready:
    mov r19,r14
    add r19,r17
    mov r22,r19
    andi r22,8
    lsr r22
    lsr r22
    movw r30,r12
    add r30,r22
    adc r31,r1
    ld r20,Z+
    ld r21,Z
    ldi r24,4
    mul r21,r24
    movw r8,r0
    mul r20,r24
    movw r26,r0
    clr r1
    andi r19,7
    subi r19,-6
    add r27,r19
    add r9,r19
    mov r23,r16
    lsr r23
    add r26,r23
    /* A four-byte slot plus the 0..3 pair offset stays within its page. */
    clr r24
.Lpair_pixel:
    brts .Lpair_odd
    ld r18,Y+
    rjmp .Lpair_source_ready
.Lpair_odd:
    tst r24
    breq .Lpair_first
    cpi r24,4
    breq .Lpair_last
    ld r21,Y+
    mov r18,r20
    swap r18
    andi r18,240
    mov r19,r21
    swap r19
    andi r19,15
    or r18,r19
    mov r20,r21
    rjmp .Lpair_source_ready
.Lpair_first:
    ld r20,Y+
    mov r18,r20
    swap r18
    andi r18,15
    rjmp .Lpair_source_ready
.Lpair_last:
    mov r18,r20
    swap r18
    andi r18,240
.Lpair_source_ready:
    mov r22,r10
    andi r22,192
    lsl r11
    rol r10
    lsl r11
    rol r10
    tst r22
    breq .Lpair_advance
    cpi r22,192
    breq .Lpair_encode
    ld r30,X
    ldi r31,hi8(FC_PAIR_DECODE)
    lpm r19,Z
    cpi r22,128
    breq .Lpair_high
    andi r19,240
    andi r18,15
    rjmp .Lpair_merge
.Lpair_high:
    andi r19,15
    andi r18,240
.Lpair_merge:
    or r18,r19
.Lpair_encode:
    mov r30,r18
    ldi r31,hi8(FC_PAIR_ENCODE)
    lpm r18,Z
    st X,r18
.Lpair_advance:
    adiw r26,1
    inc r23
    cpi r23,4
    brne .Lpair_next
    movw r26,r8
.Lpair_next:
    inc r24
    cp r24,r25
    breq .Lpair_row_done
    rjmp .Lpair_pixel
.Lpair_row_done:
    inc r14
    mov r24,r14
    cpi r24,8
    breq .Lpair_done
    rjmp .Lpair_row
.Lpair_done:
    .irp n,29,28,17,16,14,13,12,11,10,9,8
    pop r\n
    .endr
    ret
