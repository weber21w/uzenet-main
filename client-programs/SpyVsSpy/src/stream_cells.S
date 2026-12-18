/* Packed cell access for the SPI renderer. r22=X pixel, r20=Y pixel.
 * get returns r24=symbol. set takes r24=symbol and returns zero.
 * Preserve r2-r17/Y, r1=0; X/Z/r18..r27 are scratch. Caller owns blank cache. */
.section .text.spy_stream_cell_get,"ax",@progbits
.global spy_stream_cell_get,spy_stream_cell_set
spy_stream_cell_get:
    rcall .Lcell_pointer
    ld r24,X+
    ld r25,X
    tst r18
    breq .Lget_ready
.Lget_shift:
    lsr r25
    ror r24
    dec r18
    brne .Lget_shift
.Lget_ready:
    andi r24,63
    ret
spy_stream_cell_set:
    mov r21,r24
    rcall .Lcell_pointer
    ld r22,X+
    ld r23,X
    ldi r24,63
    clr r25
    clr r20
    mov r19,r21
    tst r18
    breq .Lset_shifted
.Lset_shift:
    lsl r24
    rol r25
    lsl r19
    rol r20
    dec r18
    brne .Lset_shift
.Lset_shifted:
    com r24
    com r25
    and r22,r24
    and r23,r25
    or r22,r19
    or r23,r20
    st X,r23
    st -X,r22
    clr r24
    ret
.Lcell_pointer:
    mov r18,r22
    lsr r18
    lsr r18
    lsr r18
    mov r19,r20
    andi r19,248
    ldi r24,4
    mul r19,r24
    add r0,r18
    /* row*32 + column fits ten bits; low-byte addition cannot carry. */
    mov r24,r0
    mov r25,r1
    clr r1
    /* Original row multiplication low byte is always a multiple32, so
     * adding column0..31 cannot carry. The high product byte is unchanged. */
    lsr r25
    ror r24
    lsr r25
    ror r24                 /* group of four cells */
    movw r26,r24
    lsl r26
    rol r27
    add r26,r24
    adc r27,r25             /* three bytes per group */
    ldi r24,lo8(spy_stream_cells)
    ldi r25,hi8(spy_stream_cells)
    add r26,r24
    adc r27,r25
    andi r18,3
    ldi r24,6
    mul r18,r24
    mov r18,r0
    clr r1
    /* Select byte and bit within the group's 24-bit packed word. */
    cpi r18,8
    brlo .Lpointer_ready
    adiw r26,1
    subi r18,8
    cpi r18,8
    brlo .Lpointer_ready
    adiw r26,1
    subi r18,8
.Lpointer_ready:
    ret
