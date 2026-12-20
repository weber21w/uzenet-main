/* Included in the indexed allocator's section. No additional static SRAM.
 * Occupancy is local at192 during reservation and at132 during allocation.
 */
/* Mark the ten-row index group containing r2, in local three-byte flags at
 * offset r20. Preserve payload/signature and row registers. */
.Lidx_mark_group:
    mov r18,r2
    clr r19
.Lidx_group_divide:
    cpi r18,10
    brlo .Lidx_group_divided
    subi r18,10
    inc r19
    rjmp .Lidx_group_divide
.Lidx_group_divided:
    mov r18,r19
    andi r18,7
    lsr r19
    lsr r19
    lsr r19
    ldi r21,1
.Lidx_mark_shift:
    tst r18
    breq .Lidx_mark_ready
    lsl r21
    dec r18
    rjmp .Lidx_mark_shift
.Lidx_mark_ready:
    movw r30,r14
    add r30,r20
    adc r31,r1
    add r30,r19
    adc r31,r1
    ld r18,Z
    or r18,r21
    st Z,r18
    ret
.Lidx_claim_old:
    ldi r20,192
/* r10:r11=byte offset,r5=length,r20=local bitmap offset. */
.Lidx_claim:
    movw r8,r10
    mov r17,r5
.Lidx_claim_unit:
    rcall .Lidx_bit
    or r18,r21
    st Z,r18
    ldi r18,4
    add r8,r18
    adc r9,r1
    subi r17,4
    brne .Lidx_claim_unit
    ret
/* r8:r9=unit byte offset,r20=local map offset. Return byte r18,mask r21,Z. */
.Lidx_bit:
    movw r22,r8
    ldi r18,5
.Lidx_bit_address:
    lsr r23
    ror r22
    dec r18
    brne .Lidx_bit_address
    movw r30,r14
    add r30,r22
    adc r31,r23
    add r30,r20
    adc r31,r1
    ld r18,Z
    mov r19,r8
    lsr r19
    lsr r19
    andi r19,7
    ldi r21,1
.Lidx_bit_shift:
    tst r19
    breq .Lidx_bit_done
    lsl r21
    dec r19
    rjmp .Lidx_bit_shift
.Lidx_bit_done:
    ret
/* Two wrapping sums, deliberately non-authoritative. r8=sum(bytes),
 * r9=sum(prefix sums), from scratch0..length-1. Length r5 is nonzero. */
.Lidx_signature:
    clr r8
    clr r9
    movw r26,r14
    mov r18,r5
.Lidx_signature_byte:
    ld r19,X+
    add r8,r19
    add r9,r8
    dec r18
    brne .Lidx_signature_byte
    ret
/* Old immutable payload signatures can be memoized by exact pointer/length.
 * r10:r11=old offset,r5=length. Return r8:r9 signature, preserve source bound.
 */
.Lidx_memo_pointer:
    movw r22,r10
    lsr r23
    ror r22
    lsr r23
    ror r22
    movw r18,r22
    lsl r22
    rol r23
    add r22,r18
    adc r23,r19
    clr r24
    subi r22,lo8(-(SPY_MUX_INDEX_MEMO))
    sbci r23,hi8(-(SPY_MUX_INDEX_MEMO))
    sbci r24,hh8(-(SPY_MUX_INDEX_MEMO))
    ret
.Lidx_old_signature:
    rcall .Lidx_memo_pointer
    SPARSE_PTR r20,r21,180
    ldi r18,3
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,180
    ld r18,Z+
    cp r18,r5
    brne .Lidx_signature_miss
    ld r8,Z+
    ld r9,Z
    ret
.Lidx_signature_miss:
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
    add r22,r10
    adc r23,r11
    adc r24,r1
    movw r20,r14
    mov r18,r5
    clr r19
    call SpiRamReadInto
    rcall .Lidx_signature
    SPARSE_PTR r30,r31,180
    st Z+,r5
    st Z+,r8
    st Z,r9
    rcall .Lidx_memo_pointer
    SPARSE_PTR r20,r21,180
    ldi r18,3
    clr r19
    call SpiRamWriteFrom
    ret
/* Verify a signature candidate against ALL bytes. A collision must never
 * share data. Preserve the index chunk at64 and its end pointer Y. SPI reads
 * use scratch168..183, leaving new FG0..63,mask128 and BG192..255 intact.
 * Input pointer r8:r9,offset r10:r11,length r5,state scratch184 (0 old/2 new).
 * Return r24=0 equal,1 different. Restore row/offset/index registers and Y.
 */
.Lidx_exact:
    push r2
    push r10
    push r11
    push r17
    push r28
    push r29
    mov r2,r5
    movw r28,r14
.Lidx_exact_chunk:
    ldi r17,16
    cp r2,r17
    brsh .Lidx_exact_count
    mov r17,r2
.Lidx_exact_count:
    SPARSE_PTR r30,r31,184
    ld r18,Z
    tst r18
    breq .Lidx_exact_old
    MUX_PLAN_PTR SPY_MUX_APPEND_CACHE
    rjmp .Lidx_exact_address
.Lidx_exact_old:
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
.Lidx_exact_address:
    add r22,r10
    adc r23,r11
    adc r24,r1
    SPARSE_PTR r20,r21,168
    mov r18,r17
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r26,r27,168
    mov r20,r17
.Lidx_exact_byte:
    ld r18,X+
    ld r19,Y+
    cp r18,r19
    brne .Lidx_exact_different
    dec r20
    brne .Lidx_exact_byte
    sub r2,r17
    breq .Lidx_exact_equal
    add r10,r17
    adc r11,r1
    rjmp .Lidx_exact_chunk
.Lidx_exact_different:
    ldi r24,1
    rjmp .Lidx_exact_return
.Lidx_exact_equal:
    clr r24
.Lidx_exact_return:
    pop r29
    pop r28
    pop r17
    pop r11
    pop r10
    pop r2
    ret
