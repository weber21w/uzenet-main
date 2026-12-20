/* Native immutable-cache reclamation + exact row sharing + BG/metadata updates.
 * r25:r24=278 scratch, r22=new ctrl,r20=new mask. Inputs stable, blanked SPI.
 * Requires guard-protocol MUXR2 and native dirty masks covering ALL changes
 * since that plan. status0/1 malformed/2 capacity or non-guard plan.
 * Success r22=changed rows. Candidate admission writes only private shadow
 * storage; published plan/cache survive rejection. Commit invalidates magic,
 * then copies candidate cache spans and dirty records. MFGS is invalidated, since
 * its compact offsets become stale; future updates use this entry/dispatcher.
 * Preserve r2-r17/Y/r1=0. No active publication or render deadline qualified.
 */
#include "sparse_config.h"
#include "mux_reclaim_retained.h"
.macro REC_ROW base,row=r2
    ldi r18,92
    mul \row,r18
    movw r22,r0
    clr r1
    clr r24
    subi r22,lo8(-(\base))
    sbci r23,hi8(-(\base))
    sbci r24,hh8(-(\base))
.endm
.section .text.spy_mux_reclaim_retained_field,"ax",@progbits
.global spy_mux_reclaim_retained_field
spy_mux_reclaim_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r30,r14
.macro REC_EXPECT offset,value
    ldd r18,Z+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lrec_bad
.endm
    REC_EXPECT 0,'M'
    REC_EXPECT 1,'U'
    REC_EXPECT 2,'X'
    REC_EXPECT 3,'R'
    REC_EXPECT 4,2
    REC_EXPECT 8,240
    REC_EXPECT 9,0
    REC_EXPECT 10,92
    REC_EXPECT 11,0
    ldd r18,Z+54
    tst r18
    SPARSE_FAR_NE .Lrec_full
    ldd r18,Z+55
    cpi r18,1
    SPARSE_FAR_NE .Lrec_full
    ldd r6,Z+56
    ldd r7,Z+57
    movw r12,r6
    mov r18,r6
    andi r18,3
    SPARSE_FAR_NE .Lrec_bad
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r18,r6
    cpc r19,r7
    SPARSE_FAR_HS .Lrec_used_valid
    rjmp .Lrec_bad
.Lrec_used_valid:
    /* Reconstruct live occupancy, rather than treating historical high-water
     * storage as allocated. Only unchanged rows retain their old references.
     * Dirty rows are entirely private until all candidate records fit. */
    movw r30,r14
    ldi r18,48
.Lrec_zero_map:
    st Z+,r1
    dec r18
    brne .Lrec_zero_map
    MUX_PLAN_PTR SPY_MUX_RECLAIM_MAP
    movw r20,r14
    ldi r18,48
    clr r19
    call SpiRamWriteFrom
    clr r6
    clr r7
    clr r2
.Lrec_reserve_row:
    REC_ROW (SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamReadInto
    rcall .Lrec_old_span
    tst r24
    SPARSE_FAR_NE .Lrec_bad
    rcall .Lrec_dirty
    tst r18
    brne .Lrec_reserve_next
    tst r5
    breq .Lrec_reserve_next
    rcall .Lrec_high_water
    rcall .Lrec_claim
.Lrec_reserve_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lrec_reserve_row
    clr r2
    clr r16
.Lrec_stage_row:
    rcall .Lrec_dirty
    tst r18
    SPARSE_FAR_EQ .Lrec_stage_next
    inc r16
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_mux_retained_background_row
    tst r24
    SPARSE_FAR_NE .Lrec_bad
    /* Compact the new FG cells at0..63. */
    SPARSE_PTR r30,r31,128
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z
    movw r26,r14
    movw r28,r14
    ldi r22,32
    clr r5
.Lrec_compact:
    lsr r21
    ror r20
    ror r19
    ror r18
    brcc .Lrec_compact_bg
    .rept 4
    ld r24,X+
    st Y+,r24
    .endr
    ldi r24,4
    add r5,r24
    rjmp .Lrec_compact_next
.Lrec_compact_bg:
    adiw r26,4
.Lrec_compact_next:
    dec r22
    brne .Lrec_compact
    tst r5
    SPARSE_FAR_EQ .Lrec_empty_fg
    /* Search unchanged old rows and already staged dirty rows. All matches
     * compare full original payload bytes, never only a hash or a tile ID. */
    clr r17
.Lrec_find_row:
    push r2
    mov r2,r17
    rcall .Lrec_dirty
    pop r2
    SPARSE_PTR r30,r31,180
    st Z,r18
    tst r18
    breq .Lrec_find_old
    cp r17,r2
    SPARSE_FAR_HS .Lrec_find_next
    REC_ROW SPY_MUX_APPEND_ROWS,r17
    rjmp .Lrec_find_header
.Lrec_find_old:
    REC_ROW (SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS),r17
.Lrec_find_header:
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamReadInto
    rcall .Lrec_mask_length
    cp r5,r23
    SPARSE_FAR_NE .Lrec_find_next
    SPARSE_PTR r30,r31,168
    ld r8,Z+
    ld r9,Z
    movw r10,r8
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    sub r10,r18
    sbc r11,r19
    SPARSE_PTR r30,r31,180
    ld r18,Z
    tst r18
    breq .Lrec_find_old_cache
    MUX_PLAN_PTR SPY_MUX_APPEND_CACHE
    rjmp .Lrec_find_cache
.Lrec_find_old_cache:
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
.Lrec_find_cache:
    add r22,r10
    adc r23,r11
    adc r24,r1
    SPARSE_PTR r20,r21,64
    mov r18,r5
    clr r19
    call SpiRamReadInto
    movw r26,r14
    SPARSE_PTR r28,r29,64
    mov r20,r5
.Lrec_compare:
    ld r18,X+
    ld r19,Y+
    cp r18,r19
    brne .Lrec_find_next
    dec r20
    brne .Lrec_compare
    rjmp .Lrec_stage_payload
.Lrec_find_next:
    inc r17
    ldi r18,240
    cp r17,r18
    SPARSE_FAR_NE .Lrec_find_row
    /* Four-byte aligned first fit through the live occupancy bitmap. */
    clr r8
    clr r9
    clr r17
.Lrec_find_hole:
    rcall .Lrec_bit
    and r18,r21
    brne .Lrec_hole_busy
    tst r17
    brne .Lrec_hole_extend
    movw r10,r8
.Lrec_hole_extend:
    subi r17,lo8(-4)
    cp r17,r5
    breq .Lrec_allocate
    rjmp .Lrec_hole_next
.Lrec_hole_busy:
    clr r17
.Lrec_hole_next:
    ldi r18,4
    add r8,r18
    adc r9,r1
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r8,r18
    cpc r9,r19
    SPARSE_FAR_NE .Lrec_find_hole
    rjmp .Lrec_full
.Lrec_allocate:
    rcall .Lrec_high_water
    rcall .Lrec_claim
    movw r8,r10
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    add r8,r18
    adc r9,r19
.Lrec_stage_payload:
    /* Stage every dirty span, including aliases of immutable old bytes.
     * Overlapping aliases contain identical bytes; commit never needs to
     * distinguish their ownership or copy from the old published cache. */
    MUX_PLAN_PTR SPY_MUX_APPEND_CACHE
    add r22,r10
    adc r23,r11
    adc r24,r1
    movw r20,r14
    mov r18,r5
    clr r19
    call SpiRamWriteFrom
    rjmp .Lrec_record
.Lrec_empty_fg:
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    mov r8,r18
    ldi r18,hi8(SPY_MUX_CACHE_BASE)
    mov r9,r18
.Lrec_record:
    SPARSE_PTR r30,r31,168
    st Z+,r8
    st Z+,r9
    SPARSE_PTR r26,r27,128
    .rept 4
    ld r18,X+
    st Z+,r18
    .endr
    st Z+,r1
    ldi r18,hi8(SPY_MUX_CACHE_BASE+SPY_MUX_CACHE_BYTES)
    st Z,r18
    SPARSE_PTR r30,r31,132
    ldi r18,35
.Lrec_clear_refills:
    st Z+,r1
    dec r18
    brne .Lrec_clear_refills
    SPARSE_PTR r30,r31,128
    ldi r22,20
    ldi r20,4
    ldi r21,0x54
.Lrec_refill_byte:
    ld r18,Z+
    and r18,r21
    ldi r21,0x55
    ldi r19,8
.Lrec_refill_bit:
    lsr r18
    adc r22,r1
    dec r19
    brne .Lrec_refill_bit
    dec r20
    brne .Lrec_refill_byte
    movw r24,r14
    call spy_mux_interleave
    tst r24
    SPARSE_FAR_NE .Lrec_bad
    REC_ROW SPY_MUX_APPEND_ROWS
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamWriteFrom
    REC_ROW (SPY_MUX_APPEND_ROWS+8)
    movw r20,r14
    ldi r18,84
    clr r19
    call SpiRamWriteFrom
.Lrec_stage_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lrec_stage_row
    /* Validate header even if no dirty row was visited. */
    movw r24,r14
    mov r22,r3
    mov r20,r4
    clr r18
    call spy_sparse_retained_packet
    tst r24
    SPARSE_FAR_NE .Lrec_bad
    rcall .Lrec_bands
    tst r24
    SPARSE_FAR_NE .Lrec_bad
    MUX_PLAN_PTR SPY_MUX_APPEND_META
    SPARSE_PTR r20,r21,192
    ldi r18,60
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    clr r20
    call SpiRamWriteU8
    MUX_PLAN_PTR SPY_MUX_FG_BASE
    clr r20
    call SpiRamWriteU8
    /* Copy only dirty candidate spans. Unchanged rows and their aliases
     * remain protected; private staging handles holes before/after old used. */
    clr r2
.Lrec_commit_row:
    rcall .Lrec_dirty
    tst r18
    SPARSE_FAR_EQ .Lrec_commit_next
    REC_ROW SPY_MUX_APPEND_ROWS
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamReadInto
    rcall .Lrec_mask_length
    mov r5,r23
    tst r5
    breq .Lrec_commit_record
    SPARSE_PTR r30,r31,168
    ld r8,Z+
    ld r9,Z
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    sub r8,r18
    sbc r9,r19
    MUX_PLAN_PTR SPY_MUX_APPEND_CACHE
    add r22,r8
    adc r23,r9
    adc r24,r1
    movw r20,r14
    mov r18,r5
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
    add r22,r8
    adc r23,r9
    adc r24,r1
    movw r20,r14
    mov r18,r5
    clr r19
    call SpiRamWriteFrom
.Lrec_commit_record:
    REC_ROW SPY_MUX_APPEND_ROWS
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamReadInto
    REC_ROW (SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamWriteFrom
.Lrec_commit_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lrec_commit_row
    MUX_PLAN_PTR SPY_MUX_APPEND_META
    movw r20,r14
    ldi r18,60
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+64)
    movw r20,r14
    ldi r18,60
    clr r19
    call SpiRamWriteFrom
    movw r30,r14
    st Z+,r3
    st Z,r4
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+5)
    movw r20,r14
    ldi r18,2
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR SPY_PPU_PALETTE
    movw r20,r14
    ldi r18,32
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+16)
    movw r20,r14
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    movw r30,r14
    st Z+,r6
    st Z,r7
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+56)
    movw r20,r14
    ldi r18,2
    clr r19
    call SpiRamWriteFrom
    movw r30,r14
    ldi r18,'M'
    st Z+,r18
    ldi r18,'U'
    st Z+,r18
    ldi r18,'X'
    st Z+,r18
    ldi r18,'R'
    st Z,r18
.global spy_mux_reclaim_retained_publish
spy_mux_reclaim_retained_publish:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    mov r22,r16
    clr r23
    clr r24
    SPARSE_LEAVE
.Lrec_full:
    ldi r24,2
    clr r22
    clr r23
    SPARSE_LEAVE
.Lrec_bad:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
/* Mask length from record at168; r23=4*popcount(mask). */
.Lrec_mask_length:
    SPARSE_PTR r30,r31,170
    clr r23
    ldi r22,4
.Lrec_mask_byte:
    ld r18,Z+
    ldi r19,8
.Lrec_mask_bit:
    lsr r18
    adc r23,r1
    dec r19
    brne .Lrec_mask_bit
    dec r22
    brne .Lrec_mask_byte
    lsl r23
    lsl r23
    ret
/* Validate all old references, including dirty ones, before reuse. */
.Lrec_old_span:
    rcall .Lrec_mask_length
    mov r5,r23
    cpi r23,65
    brsh .Lrec_span_bad
    SPARSE_PTR r30,r31,168
    ld r10,Z+
    ld r11,Z
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    sub r10,r18
    sbc r11,r19
    brlo .Lrec_span_bad
    mov r18,r10
    andi r18,3
    brne .Lrec_span_bad
    movw r18,r10
    add r18,r5
    adc r19,r1
    cp r12,r18
    cpc r13,r19
    brlo .Lrec_span_bad
    SPARSE_PTR r30,r31,174
    ld r18,Z+
    tst r18
    brne .Lrec_span_bad
    ld r18,Z
    cpi r18,hi8(SPY_MUX_CACHE_BASE+SPY_MUX_CACHE_BYTES)
    brne .Lrec_span_bad
    clr r24
    ret
.Lrec_span_bad:
    ldi r24,1
    ret
/* r10:r11=byte offset,r5=length. Track highest live byte (not history). */
.Lrec_high_water:
    movw r18,r10
    add r18,r5
    adc r19,r1
    cp r6,r18
    cpc r7,r19
    brsh .Lrec_high_done
    movw r6,r18
.Lrec_high_done:
    ret
/* r8:r9=4-byte unit's byte offset; r18=map byte,r21=bit mask.
 * Preserves r8-r17 and r20. */
.Lrec_bit:
    movw r22,r8
    ldi r18,5
.Lrec_bit_address:
    lsr r23
    ror r22
    dec r18
    brne .Lrec_bit_address
    clr r24
    subi r22,lo8(-(SPY_MUX_RECLAIM_MAP))
    sbci r23,hi8(-(SPY_MUX_RECLAIM_MAP))
    sbci r24,hh8(-(SPY_MUX_RECLAIM_MAP))
    call SpiRamReadU8
    mov r18,r24
    mov r19,r8
    lsr r19
    lsr r19
    andi r19,7
    ldi r21,1
.Lrec_bit_shift:
    tst r19
    breq .Lrec_bit_done
    lsl r21
    dec r19
    rjmp .Lrec_bit_shift
.Lrec_bit_done:
    ret
/* Claim r5 bytes at r10:r11. Preserve offset, length, row/ABI registers. */
.Lrec_claim:
    movw r8,r10
    mov r17,r5
.Lrec_claim_unit:
    rcall .Lrec_bit
    mov r20,r18
    or r20,r21
    ldi r24,hh8(SPY_MUX_RECLAIM_MAP)
    call SpiRamWriteU8
    ldi r18,4
    add r8,r18
    adc r9,r1
    subi r17,4
    brne .Lrec_claim_unit
    ret
.Lrec_dirty:
    MUX_PLAN_PTR SPY_RETAIN_DIRTY_BASE
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    adc r24,r1
    SPARSE_PTR r20,r21,176
    ldi r18,4
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,176
    ld r18,Z+
    ld r19,Z+
    or r18,r19
    ld r19,Z+
    or r18,r19
    ld r19,Z
    or r18,r19
    ret
.Lrec_bands:
    clr r2
    SPARSE_PTR r18,r19,192
    movw r10,r18
    ldi r18,15
    mov r5,r18
.Lrec_band:
    mov r23,r2
    clr r22
    lsr r23
    ror r22
    clr r24
    subi r22,lo8(-(SPY_RETAIN_SLOTS+100))
    sbci r23,hi8(-(SPY_RETAIN_SLOTS+100))
    sbci r24,hh8(-(SPY_RETAIN_SLOTS+100))
    movw r20,r14
    ldi r18,16
    clr r19
    call SpiRamReadInto
    movw r26,r14
    movw r28,r10
    ldi r21,4
.Lrec_band_group:
    clr r20
    clr r22
    ldi r19,4
.Lrec_band_selector:
    ld r18,X+
    cpi r18,4
    brsh .Lrec_band_bad
    mov r23,r22
.Lrec_band_shift:
    tst r23
    breq .Lrec_band_or
    lsl r18
    dec r23
    rjmp .Lrec_band_shift
.Lrec_band_or:
    or r20,r18
    subi r22,lo8(-2)
    dec r19
    brne .Lrec_band_selector
    st Y+,r20
    dec r21
    brne .Lrec_band_group
    movw r10,r28
    ldi r18,16
    add r2,r18
    dec r5
    brne .Lrec_band
    clr r24
    ret
.Lrec_band_bad:
    ldi r24,1
    ret
.section .text.spy_mux_reclaim_increment_retained_field,"ax",@progbits
.global spy_mux_reclaim_increment_retained_field
spy_mux_reclaim_increment_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    call spy_mux_reclaim_retained_field
    cpi r24,2
    breq .Lrec_rebuild
    tst r24
    brne .Lrec_increment_error
    mov r21,r22
    clr r20
    rjmp .Lrec_increment_done
.Lrec_rebuild:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_build_guard_retained_field
    tst r24
    brne .Lrec_increment_error
    ldi r20,1
    ldi r21,240
.Lrec_increment_done:
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    clr r24
    SPARSE_LEAVE
.Lrec_increment_error:
    clr r20
    clr r21
    clr r22
    clr r23
    SPARSE_LEAVE
