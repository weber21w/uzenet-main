/* Native indexed immutable-cache reclamation + exact byte-verified row sharing.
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
#include "mux_indexed_retained.h"
.macro IDX_ROW base,row=r2
    ldi r18,92
    mul \row,r18
    movw r22,r0
    clr r1
    clr r24
    subi r22,lo8(-(\base))
    sbci r23,hi8(-(\base))
    sbci r24,hh8(-(\base))
.endm
.macro INDEX_PTR row
    ldi r18,6
    mul \row,r18
    movw r22,r0
    clr r1
    clr r24
    subi r22,lo8(-(SPY_MUX_INDEX_ROWS))
    sbci r23,hi8(-(SPY_MUX_INDEX_ROWS))
    sbci r24,hh8(-(SPY_MUX_INDEX_ROWS))
.endm
.section .text.spy_mux_indexed_retained_field,"ax",@progbits
.global spy_mux_indexed_retained_field
spy_mux_indexed_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r30,r14
.macro IDX_EXPECT offset,value
    ldd r18,Z+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lidx_bad
.endm
    IDX_EXPECT 0,'M'
    IDX_EXPECT 1,'U'
    IDX_EXPECT 2,'X'
    IDX_EXPECT 3,'R'
    IDX_EXPECT 4,2
    IDX_EXPECT 8,240
    IDX_EXPECT 9,0
    IDX_EXPECT 10,92
    IDX_EXPECT 11,0
    ldd r18,Z+54
    tst r18
    SPARSE_FAR_NE .Lidx_full
    ldd r18,Z+55
    cpi r18,1
    SPARSE_FAR_NE .Lidx_full
    ldd r6,Z+56
    ldd r7,Z+57
    movw r12,r6
    mov r18,r6
    andi r18,3
    SPARSE_FAR_NE .Lidx_bad
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r18,r6
    cpc r19,r7
    SPARSE_FAR_HS .Lidx_used_valid
    rjmp .Lidx_bad
.Lidx_used_valid:
    /* Reconstruct live occupancy, rather than treating historical high-water
     * storage as allocated. Only unchanged rows retain their old references.
     * Dirty rows are entirely private until all candidate records fit. */
    /* Workspace192..239 is free before composition: hold occupancy locally.
     * Zero the pointer/length signature memo; no host metadata is supplied. */
    SPARSE_PTR r30,r31,192
    ldi r18,48
.Lidx_zero_map:
    st Z+,r1
    dec r18
    brne .Lidx_zero_map
    movw r30,r14
    ldi r18,128
.Lidx_zero_memo_buffer:
    st Z+,r1
    dec r18
    brne .Lidx_zero_memo_buffer
    SPARSE_PTR r30,r31,240
    st Z+,r1
    st Z+,r1
    st Z,r1
    clr r8
    clr r9
    ldi r17,20
.Lidx_zero_memo:
    MUX_PLAN_PTR SPY_MUX_INDEX_ROWS
    add r22,r8
    adc r23,r9
    adc r24,r1
    movw r20,r14
    ldi r18,128
    clr r19
    call SpiRamWriteFrom
    ldi r18,128
    add r8,r18
    adc r9,r1
    dec r17
    brne .Lidx_zero_memo
    MUX_PLAN_PTR (SPY_MUX_INDEX_ROWS+20*128)
    movw r20,r14
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    clr r6
    clr r7
    clr r2
.Lidx_reserve_row:
    IDX_ROW (SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamReadInto
    rcall .Lidx_old_span
    tst r24
    SPARSE_FAR_NE .Lidx_bad
    rcall .Lidx_dirty
    tst r18
    brne .Lidx_reserve_next
    tst r5
    breq .Lidx_reserve_next
    rcall .Lidx_high_water
    rcall .Lidx_claim_old
    rcall .Lidx_old_signature
    SPARSE_PTR r30,r31,168
    ld r18,Z+
    ld r19,Z
    SPARSE_PTR r30,r31,184
    st Z+,r18
    st Z+,r19
    st Z+,r5
    st Z+,r1
    st Z+,r8
    st Z,r9
    INDEX_PTR r2
    SPARSE_PTR r20,r21,184
    ldi r18,6
    clr r19
    call SpiRamWriteFrom
    ldi r20,240
    rcall .Lidx_mark_group
.Lidx_reserve_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lidx_reserve_row
    MUX_PLAN_PTR SPY_MUX_RECLAIM_MAP
    SPARSE_PTR r20,r21,192
    ldi r18,48
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR SPY_MUX_INDEX_FLAGS
    SPARSE_PTR r20,r21,240
    ldi r18,3
    clr r19
    call SpiRamWriteFrom
    clr r2
    clr r16
.Lidx_stage_row:
    rcall .Lidx_dirty
    tst r18
    SPARSE_FAR_EQ .Lidx_stage_next
    inc r16
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_mux_retained_background_row
    tst r24
    SPARSE_FAR_NE .Lidx_bad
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
.Lidx_compact:
    lsr r21
    ror r20
    ror r19
    ror r18
    brcc .Lidx_compact_bg
    .rept 4
    ld r24,X+
    st Y+,r24
    .endr
    ldi r24,4
    add r5,r24
    rjmp .Lidx_compact_next
.Lidx_compact_bg:
    adiw r26,4
.Lidx_compact_next:
    dec r22
    brne .Lidx_compact
    tst r5
    SPARSE_FAR_EQ .Lidx_empty_fg
    rcall .Lidx_signature
    movw r12,r8
.global spy_mux_indexed_retained_lookup
spy_mux_indexed_retained_lookup:
    MUX_PLAN_PTR SPY_MUX_INDEX_FLAGS
    SPARSE_PTR r20,r21,132
    ldi r18,3
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,135
    st Z,r1
    clr r17
.Lidx_find_chunk:
    SPARSE_PTR r30,r31,135
    ld r19,Z
    mov r18,r19
    inc r19
    st Z,r19
    mov r19,r18
    andi r19,7
    ldi r21,1
.Lidx_group_shift:
    tst r19
    breq .Lidx_group_ready
    lsl r21
    dec r19
    rjmp .Lidx_group_shift
.Lidx_group_ready:
    lsr r18
    lsr r18
    lsr r18
    SPARSE_PTR r30,r31,132
    add r30,r18
    adc r31,r1
    ld r18,Z
    and r18,r21
    brne .Lidx_read_chunk
    subi r17,lo8(-10)
    cpi r17,240
    SPARSE_FAR_EQ .Lidx_search_done
    rjmp .Lidx_find_chunk
.Lidx_read_chunk:
    INDEX_PTR r17
    SPARSE_PTR r20,r21,64
    ldi r18,60
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,64
    SPARSE_PTR r28,r29,124
.Lidx_find_entry:
    ld r8,Z+
    ld r9,Z+
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z+
    cpi r19,1
    breq .Lidx_find_next
    cp r18,r5
    brne .Lidx_find_next
    cp r20,r12
    cpc r21,r13
    brne .Lidx_find_next
    SPARSE_PTR r26,r27,184
    st X,r19
    movw r10,r8
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    sub r10,r18
    sbc r11,r19
    push r30
    push r31
    rcall .Lidx_exact
    pop r31
    pop r30
    tst r24
    SPARSE_FAR_EQ .Lidx_stage_payload
.Lidx_find_next:
    inc r17
    ldi r18,240
    cp r17,r18
    breq .Lidx_search_done
    cp r30,r28
    cpc r31,r29
    brne .Lidx_find_entry
    rjmp .Lidx_find_chunk
.Lidx_search_done:
    MUX_PLAN_PTR SPY_MUX_RECLAIM_MAP
    SPARSE_PTR r20,r21,132
    ldi r18,48
    clr r19
    call SpiRamReadInto
    /* Four-byte aligned first fit through the live occupancy bitmap. */
    clr r8
    clr r9
    clr r17
.Lidx_find_hole:
    ldi r20,132
    rcall .Lidx_bit
    and r18,r21
    brne .Lidx_hole_busy
    tst r17
    brne .Lidx_hole_extend
    movw r10,r8
.Lidx_hole_extend:
    subi r17,lo8(-4)
    cp r17,r5
    breq .Lidx_allocate
    rjmp .Lidx_hole_next
.Lidx_hole_busy:
    clr r17
.Lidx_hole_next:
    ldi r18,4
    add r8,r18
    adc r9,r1
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r8,r18
    cpc r9,r19
    SPARSE_FAR_NE .Lidx_find_hole
    rjmp .Lidx_full
.Lidx_allocate:
    rcall .Lidx_high_water
    ldi r20,132
    rcall .Lidx_claim
    MUX_PLAN_PTR SPY_MUX_RECLAIM_MAP
    SPARSE_PTR r20,r21,132
    ldi r18,48
    clr r19
    call SpiRamWriteFrom
    movw r8,r10
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    add r8,r18
    adc r9,r19
.Lidx_stage_payload:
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
    rjmp .Lidx_record
.Lidx_empty_fg:
    clr r12
    clr r13
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    mov r8,r18
    ldi r18,hi8(SPY_MUX_CACHE_BASE)
    mov r9,r18
.Lidx_record:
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
.Lidx_clear_refills:
    st Z+,r1
    dec r18
    brne .Lidx_clear_refills
    SPARSE_PTR r30,r31,128
    ldi r22,20
    ldi r20,4
    ldi r21,0x54
.Lidx_refill_byte:
    ld r18,Z+
    and r18,r21
    ldi r21,0x55
    ldi r19,8
.Lidx_refill_bit:
    lsr r18
    adc r22,r1
    dec r19
    brne .Lidx_refill_bit
    dec r20
    brne .Lidx_refill_byte
    movw r24,r14
    call spy_mux_interleave
    tst r24
    SPARSE_FAR_NE .Lidx_bad
    IDX_ROW SPY_MUX_APPEND_ROWS
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamWriteFrom
    IDX_ROW (SPY_MUX_APPEND_ROWS+8)
    movw r20,r14
    ldi r18,84
    clr r19
    call SpiRamWriteFrom
    /* Publish nonempty rows only to the private index. Empty/unavailable
     * entries were zeroed and cannot match a nonempty foreground query. */
    tst r5
    breq .Lidx_stage_next
    SPARSE_PTR r30,r31,184
    st Z+,r8
    st Z+,r9
    st Z+,r5
    ldi r18,2
    st Z+,r18
    st Z+,r12
    st Z,r13
    INDEX_PTR r2
    SPARSE_PTR r20,r21,184
    ldi r18,6
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR SPY_MUX_INDEX_FLAGS
    SPARSE_PTR r20,r21,180
    ldi r18,3
    clr r19
    call SpiRamReadInto
    ldi r20,180
    rcall .Lidx_mark_group
    MUX_PLAN_PTR SPY_MUX_INDEX_FLAGS
    SPARSE_PTR r20,r21,180
    ldi r18,3
    clr r19
    call SpiRamWriteFrom
.Lidx_stage_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lidx_stage_row
    /* Validate header even if no dirty row was visited. */
    movw r24,r14
    mov r22,r3
    mov r20,r4
    clr r18
    call spy_sparse_retained_packet
    tst r24
    SPARSE_FAR_NE .Lidx_bad
    rcall .Lidx_bands
    tst r24
    SPARSE_FAR_NE .Lidx_bad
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
.Lidx_commit_row:
    rcall .Lidx_dirty
    tst r18
    SPARSE_FAR_EQ .Lidx_commit_next
    IDX_ROW SPY_MUX_APPEND_ROWS
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamReadInto
    rcall .Lidx_mask_length
    mov r5,r23
    tst r5
    breq .Lidx_commit_record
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
.Lidx_commit_record:
    IDX_ROW SPY_MUX_APPEND_ROWS
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamReadInto
    IDX_ROW (SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamWriteFrom
.Lidx_commit_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lidx_commit_row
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
.global spy_mux_indexed_retained_publish
spy_mux_indexed_retained_publish:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    mov r22,r16
    clr r23
    clr r24
    SPARSE_LEAVE
.Lidx_full:
    ldi r24,2
    clr r22
    clr r23
    SPARSE_LEAVE
.Lidx_bad:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
/* Mask length from record at168; r23=4*popcount(mask). */
.Lidx_mask_length:
    SPARSE_PTR r30,r31,170
    clr r23
    ldi r22,4
.Lidx_mask_byte:
    ld r18,Z+
    ldi r19,8
.Lidx_mask_bit:
    lsr r18
    adc r23,r1
    dec r19
    brne .Lidx_mask_bit
    dec r22
    brne .Lidx_mask_byte
    lsl r23
    lsl r23
    ret
/* Validate all old references, including dirty ones, before reuse. */
.Lidx_old_span:
    rcall .Lidx_mask_length
    mov r5,r23
    cpi r23,65
    brsh .Lidx_span_bad
    SPARSE_PTR r30,r31,168
    ld r10,Z+
    ld r11,Z
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    sub r10,r18
    sbc r11,r19
    brlo .Lidx_span_bad
    mov r18,r10
    andi r18,3
    brne .Lidx_span_bad
    movw r18,r10
    add r18,r5
    adc r19,r1
    cp r12,r18
    cpc r13,r19
    brlo .Lidx_span_bad
    SPARSE_PTR r30,r31,174
    ld r18,Z+
    tst r18
    brne .Lidx_span_bad
    ld r18,Z
    cpi r18,hi8(SPY_MUX_CACHE_BASE+SPY_MUX_CACHE_BYTES)
    brne .Lidx_span_bad
    clr r24
    ret
.Lidx_span_bad:
    ldi r24,1
    ret
/* r10:r11=byte offset,r5=length. Track highest live byte (not history). */
.Lidx_high_water:
    movw r18,r10
    add r18,r5
    adc r19,r1
    cp r6,r18
    cpc r7,r19
    brsh .Lidx_high_done
    movw r6,r18
.Lidx_high_done:
    ret
#include "mux_indexed_helpers.inc"
.Lidx_dirty:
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
.Lidx_bands:
    clr r2
    SPARSE_PTR r18,r19,192
    movw r10,r18
    ldi r18,15
    mov r5,r18
.Lidx_band:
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
.Lidx_band_group:
    clr r20
    clr r22
    ldi r19,4
.Lidx_band_selector:
    ld r18,X+
    cpi r18,4
    brsh .Lidx_band_bad
    mov r23,r22
.Lidx_band_shift:
    tst r23
    breq .Lidx_band_or
    lsl r18
    dec r23
    rjmp .Lidx_band_shift
.Lidx_band_or:
    or r20,r18
    subi r22,lo8(-2)
    dec r19
    brne .Lidx_band_selector
    st Y+,r20
    dec r21
    brne .Lidx_band_group
    movw r10,r28
    ldi r18,16
    add r2,r18
    dec r5
    brne .Lidx_band
    clr r24
    ret
.Lidx_band_bad:
    ldi r24,1
    ret
.section .text.spy_mux_indexed_increment_retained_field,"ax",@progbits
.global spy_mux_indexed_increment_retained_field
spy_mux_indexed_increment_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    call spy_mux_indexed_retained_field
    cpi r24,2
    breq .Lidx_rebuild
    tst r24
    brne .Lidx_increment_error
    mov r21,r22
    clr r20
    rjmp .Lidx_increment_done
.Lidx_rebuild:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_build_guard_retained_field
    tst r24
    brne .Lidx_increment_error
    ldi r20,1
    ldi r21,240
.Lidx_increment_done:
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    clr r24
    SPARSE_LEAVE
.Lidx_increment_error:
    clr r20
    clr r21
    clr r22
    clr r23
    SPARSE_LEAVE
