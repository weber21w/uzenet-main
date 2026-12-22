/* Seeded background occupancy. Count only set bits; preserve bitmap bytes.
 * r25:r24 = bitmap, r22 = byte length, r24 = count modulo 256.
 * Caller-clobbered registers only, no temporary RAM or stack frame. */
.section .text.JoustCountBackgroundCells,"ax",@progbits
.global JoustCountBackgroundCells
.type JoustCountBackgroundCells,@function
JoustCountBackgroundCells:
    movw r30,r24
    clr r24
    tst r22
    breq .Lbg_count_done
.Lbg_count_byte:
    ld r18,Z+
.Lbg_count_bit:
    tst r18
    breq .Lbg_count_next
    mov r19,r18
    dec r19
    and r18,r19
    inc r24
    rjmp .Lbg_count_bit
.Lbg_count_next:
    dec r22
    brne .Lbg_count_byte
.Lbg_count_done:
    ret
.size JoustCountBackgroundCells,.-JoustCountBackgroundCells

/* Shake-span visitor ABI: context r25:r24 ignored; left r22, right r20,
 * row r18, shift r16 ignored. Columns 0..19, inclusive span; empty is a no-op.
 * Initialize one mask/pointer and advance them instead of rebuilding each cell.
 * Only caller-clobbered registers are touched; preserve unrelated bitmap bits. */
.section .text.JoustMarkShakeSpan,"ax",@progbits
.global JoustMarkShakeSpan
.type JoustMarkShakeSpan,@function
JoustMarkShakeSpan:
    cp r20,r22
    brlo .Lshake_done
    sub r20,r22
    inc r20
    ldi r19,20
    mul r18,r19
    movw r30,r0
    clr r1
    add r30,r22
    adc r31,r1
    mov r18,r30
    andi r18,7
    ldi r19,1
    rjmp .Lshake_mask_test
.Lshake_mask_shift:
    lsl r19
.Lshake_mask_test:
    dec r18
    brpl .Lshake_mask_shift
    ldi r18,3
.Lshake_index_shift:
    lsr r31
    ror r30
    dec r18
    brne .Lshake_index_shift
    subi r30,lo8(-(joust_native_tile_scratch))
    sbci r31,hi8(-(joust_native_tile_scratch))
.Lshake_cell:
    ld r18,Z
    or r18,r19
    st Z,r18
    lsl r19
    brne .Lshake_next
    ldi r19,1
    adiw r30,1
.Lshake_next:
    dec r20
    brne .Lshake_cell
.Lshake_done:
    ret
.size JoustMarkShakeSpan,.-JoustMarkShakeSpan
