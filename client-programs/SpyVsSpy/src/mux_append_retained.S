/* Native immutable-cache foreground append + BG/metadata plan updates.
 * r25:r24=278 scratch, r22=new ctrl,r20=new mask. Inputs stable, blanked SPI.
 * Requires guard-protocol MUXR2 and native dirty masks covering ALL changes
 * since that plan. status0/1 malformed/2 capacity or non-guard plan.
 * Success r22=changed rows. Candidate admission writes only private shadow
 * storage; published plan/cache survive rejection. Commit invalidates magic,
 * then appends cache data and copies dirty records. MFGS is invalidated, since
 * its compact offsets become stale; future updates use this entry/dispatcher.
 * Preserve r2-r17/Y/r1=0. No active publication or render deadline qualified.
 */
#include "sparse_config.h"
#include "mux_append_retained.h"
.macro APP_ROW base
    ldi r18,92
    mul r2,r18
    movw r22,r0
    clr r1
    clr r24
    subi r22,lo8(-(\base))
    sbci r23,hi8(-(\base))
    sbci r24,hh8(-(\base))
.endm
.section .text.spy_mux_append_retained_field,"ax",@progbits
.global spy_mux_append_retained_field
spy_mux_append_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r30,r14
.macro APP_EXPECT offset,value
    ldd r18,Z+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lapp_bad
.endm
    APP_EXPECT 0,'M'
    APP_EXPECT 1,'U'
    APP_EXPECT 2,'X'
    APP_EXPECT 3,'R'
    APP_EXPECT 4,2
    APP_EXPECT 8,240
    APP_EXPECT 9,0
    APP_EXPECT 10,92
    APP_EXPECT 11,0
    ldd r18,Z+54
    tst r18
    SPARSE_FAR_NE .Lapp_full
    ldd r18,Z+55
    cpi r18,1
    SPARSE_FAR_NE .Lapp_full
    ldd r6,Z+56
    ldd r7,Z+57
    movw r12,r6
    mov r18,r6
    andi r18,3
    SPARSE_FAR_NE .Lapp_bad
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r18,r6
    cpc r19,r7
    SPARSE_FAR_HS .Lapp_used_valid
    rjmp .Lapp_bad
.Lapp_used_valid:
    clr r2
    clr r16
.Lapp_stage_row:
    rcall .Lapp_dirty
    tst r18
    SPARSE_FAR_EQ .Lapp_stage_next
    inc r16
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_mux_retained_background_row
    tst r24
    SPARSE_FAR_NE .Lapp_bad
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
.Lapp_compact:
    lsr r21
    ror r20
    ror r19
    ror r18
    brcc .Lapp_compact_bg
    .rept 4
    ld r24,X+
    st Y+,r24
    .endr
    ldi r24,4
    add r5,r24
    rjmp .Lapp_compact_next
.Lapp_compact_bg:
    adiw r26,4
.Lapp_compact_next:
    dec r22
    brne .Lapp_compact
    APP_ROW (SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,168
    ld r8,Z+
    ld r9,Z+
    clr r23
    ldi r22,4
.Lapp_old_mask_byte:
    ld r18,Z+
    ldi r19,8
.Lapp_old_mask_bit:
    lsr r18
    adc r23,r1
    dec r19
    brne .Lapp_old_mask_bit
    dec r22
    brne .Lapp_old_mask_byte
    lsl r23
    lsl r23
    tst r5
    breq .Lapp_empty_fg
    cp r5,r23
    SPARSE_FAR_NE .Lapp_allocate
    movw r10,r8
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    sub r10,r18
    sbc r11,r19
    brsh .Lapp_old_pointer_valid
    rjmp .Lapp_bad
.Lapp_old_pointer_valid:
    movw r18,r10
    add r18,r5
    adc r19,r1
    cp r12,r18
    cpc r13,r19
    SPARSE_FAR_HS .Lapp_old_span_valid
    rjmp .Lapp_bad
.Lapp_old_span_valid:
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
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
.Lapp_compare:
    ld r18,X+
    ld r19,Y+
    cp r18,r19
    SPARSE_FAR_NE .Lapp_allocate
    dec r20
    brne .Lapp_compare
    rjmp .Lapp_record
.Lapp_empty_fg:
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    mov r8,r18
    ldi r18,hi8(SPY_MUX_CACHE_BASE)
    mov r9,r18
    rjmp .Lapp_record
.Lapp_allocate:
    movw r10,r6
    add r10,r5
    adc r11,r1
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r18,r10
    cpc r19,r11
    SPARSE_FAR_HS .Lapp_allocate_valid
    rjmp .Lapp_full
.Lapp_allocate_valid:
    movw r8,r6
    ldi r18,lo8(SPY_MUX_CACHE_BASE)
    ldi r19,hi8(SPY_MUX_CACHE_BASE)
    add r8,r18
    adc r9,r19
    MUX_PLAN_PTR SPY_MUX_APPEND_CACHE
    add r22,r6
    adc r23,r7
    adc r24,r1
    movw r20,r14
    mov r18,r5
    clr r19
    call SpiRamWriteFrom
    movw r6,r10
.Lapp_record:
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
.Lapp_clear_refills:
    st Z+,r1
    dec r18
    brne .Lapp_clear_refills
    SPARSE_PTR r30,r31,128
    ldi r22,20
    ldi r20,4
    ldi r21,0x54
.Lapp_refill_byte:
    ld r18,Z+
    and r18,r21
    ldi r21,0x55
    ldi r19,8
.Lapp_refill_bit:
    lsr r18
    adc r22,r1
    dec r19
    brne .Lapp_refill_bit
    dec r20
    brne .Lapp_refill_byte
    movw r24,r14
    call spy_mux_interleave
    tst r24
    SPARSE_FAR_NE .Lapp_bad
    APP_ROW SPY_MUX_APPEND_ROWS
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamWriteFrom
    APP_ROW (SPY_MUX_APPEND_ROWS+8)
    movw r20,r14
    ldi r18,84
    clr r19
    call SpiRamWriteFrom
.Lapp_stage_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lapp_stage_row
    /* Validate header even if no dirty row was visited. */
    movw r24,r14
    mov r22,r3
    mov r20,r4
    clr r18
    call spy_sparse_retained_packet
    tst r24
    SPARSE_FAR_NE .Lapp_bad
    rcall .Lapp_bands
    tst r24
    SPARSE_FAR_NE .Lapp_bad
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
    /* Commit only the appended cache interval; the old prefix is immutable. */
.Lapp_commit_cache:
    cp r12,r6
    cpc r13,r7
    breq .Lapp_commit_rows_start
    movw r8,r6
    sub r8,r12
    sbc r9,r13
    ldi r17,128
    tst r9
    brne .Lapp_chunk
    cp r8,r17
    brsh .Lapp_chunk
    mov r17,r8
.Lapp_chunk:
    MUX_PLAN_PTR SPY_MUX_APPEND_CACHE
    add r22,r12
    adc r23,r13
    adc r24,r1
    movw r20,r14
    mov r18,r17
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
    add r22,r12
    adc r23,r13
    adc r24,r1
    movw r20,r14
    mov r18,r17
    clr r19
    call SpiRamWriteFrom
    add r12,r17
    adc r13,r1
    rjmp .Lapp_commit_cache
.Lapp_commit_rows_start:
    clr r2
.Lapp_commit_row:
    rcall .Lapp_dirty
    tst r18
    breq .Lapp_commit_next
    APP_ROW SPY_MUX_APPEND_ROWS
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamReadInto
    APP_ROW (SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamWriteFrom
.Lapp_commit_next:
    inc r2
    ldi r18,240
    cp r2,r18
    brlo .Lapp_commit_row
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
.global spy_mux_append_retained_publish
spy_mux_append_retained_publish:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    mov r22,r16
    clr r23
    clr r24
    SPARSE_LEAVE
.Lapp_full:
    ldi r24,2
    clr r22
    clr r23
    SPARSE_LEAVE
.Lapp_bad:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
.Lapp_dirty:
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
.Lapp_bands:
    clr r2
    SPARSE_PTR r18,r19,192
    movw r10,r18
    ldi r18,15
    mov r5,r18
.Lapp_band:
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
.Lapp_band_group:
    clr r20
    clr r22
    ldi r19,4
.Lapp_band_selector:
    ld r18,X+
    cpi r18,4
    brsh .Lapp_band_bad
    mov r23,r22
.Lapp_band_shift:
    tst r23
    breq .Lapp_band_or
    lsl r18
    dec r23
    rjmp .Lapp_band_shift
.Lapp_band_or:
    or r20,r18
    subi r22,lo8(-2)
    dec r19
    brne .Lapp_band_selector
    st Y+,r20
    dec r21
    brne .Lapp_band_group
    movw r10,r28
    ldi r18,16
    add r2,r18
    dec r5
    brne .Lapp_band
    clr r24
    ret
.Lapp_band_bad:
    ldi r24,1
    ret
.section .text.spy_mux_build_guard_retained_field,"ax",@progbits
.global spy_mux_build_guard_retained_field
spy_mux_build_guard_retained_field:
    SPARSE_ENTER
    call spy_mux_unique_retained_field
    tst r24
    brne .Lapp_build_error
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+54)
    call SpiRamReadU8
    tst r24
    brne .Lapp_build_done
    movw r24,r14
    call spy_mux_guard_plan
    tst r24
    brne .Lapp_build_error
.Lapp_build_done:
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    clr r24
    SPARSE_LEAVE
.Lapp_build_error:
    clr r22
    clr r23
    SPARSE_LEAVE
.section .text.spy_mux_increment_retained_field,"ax",@progbits
.global spy_mux_increment_retained_field
spy_mux_increment_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    call spy_mux_append_retained_field
    cpi r24,2
    breq .Lapp_rebuild
    tst r24
    brne .Lapp_increment_error
    mov r21,r22
    clr r20
    rjmp .Lapp_increment_done
.Lapp_rebuild:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_build_guard_retained_field
    tst r24
    brne .Lapp_increment_error
    ldi r20,1
    ldi r21,240
.Lapp_increment_done:
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    clr r24
    SPARSE_LEAVE
.Lapp_increment_error:
    clr r20
    clr r21
    clr r22
    clr r23
    SPARSE_LEAVE
