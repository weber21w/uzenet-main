/* Reuse an existing MUXR plan when its FG masks and payloads stay identical.
 * r25:r24=278-byte scratch, r22=new ctrl,r20=new mask; own SPI, blank scanout.
 * Require completed old MUXR/MFGS and native retained update whose dirty map
 * covers ALL changes since that plan. Do not discard/overwrite pending masks.
 * try: status r24=0 success,1 malformed,2 FG changed; r22=patched rows,
 * r23=header/palette changed. Rejection before commit makes no SPI writes.
 * update: full retained planner on2; status/extent as complete planner, with
 * r20=0 unchanged/1 metadata/2 BG/3 rebuilt, r21=patched rows (240 if rebuilt).
 * Preserve r2-r17/Y/r1=0. No deadline or active double-buffer publication.
 * Exact old FG bytes, pointers, cache image and refill schedule survive a patch.
 */
#include "sparse_config.h"
#include "mux_plan.h"
#include "sparse_retained.h"
.section .text.spy_mux_try_patch_retained,"ax",@progbits
.global spy_mux_try_patch_retained
spy_mux_try_patch_retained:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r30,r14
.macro PATCH_EXPECT offset,value
    ldd r18,Z+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lpatch_bad
.endm
    PATCH_EXPECT 0,'M'
    PATCH_EXPECT 1,'U'
    PATCH_EXPECT 2,'X'
    PATCH_EXPECT 3,'R'
    PATCH_EXPECT 4,2
    PATCH_EXPECT 8,240
    PATCH_EXPECT 9,0
    PATCH_EXPECT 10,92
    PATCH_EXPECT 11,0
    PATCH_EXPECT 12,0
    PATCH_EXPECT 13,6
    PATCH_EXPECT 14,0
    PATCH_EXPECT 15,4
    ldd r6,Z+5
    ldd r7,Z+6
    mov r17,r6
    eor r17,r3
    mov r18,r7
    eor r18,r4
    or r17,r18
    breq .Lpatch_controls_same
    ldi r17,1
.Lpatch_controls_same:
    MUX_PLAN_PTR SPY_MUX_FG_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r30,r14
    PATCH_EXPECT 0,'M'
    PATCH_EXPECT 1,'F'
    PATCH_EXPECT 2,'G'
    PATCH_EXPECT 3,'S'
    PATCH_EXPECT 4,1
    PATCH_EXPECT 8,240
    PATCH_EXPECT 9,0
    PATCH_EXPECT 12,lo8(SPY_MUX_FG_PIXELS)
    PATCH_EXPECT 13,hi8(SPY_MUX_FG_PIXELS)
    ldd r18,Z+5
    cp r18,r6
    SPARSE_FAR_NE .Lpatch_bad
    ldd r18,Z+6
    cp r18,r7
    SPARSE_FAR_NE .Lpatch_bad
    ldd r12,Z+10
    ldd r13,Z+11
    mov r18,r12
    andi r18,3
    SPARSE_FAR_NE .Lpatch_bad
    ldi r18,lo8(SPY_MUX_FG_MAX_PIXELS)
    ldi r19,hi8(SPY_MUX_FG_MAX_PIXELS)
    cp r18,r12
    cpc r19,r13
    SPARSE_FAR_HS .Lpatch_total_valid
    rjmp .Lpatch_bad
.Lpatch_total_valid:
    /* Validate a retained row even for an empty dirty map. */
    clr r2
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_sparse_retained_packet
    tst r24
    SPARSE_FAR_NE .Lpatch_bad
    clr r16
.Lpatch_preflight_row:
    rcall .Lpatch_dirty
    tst r18
    SPARSE_FAR_EQ .Lpatch_preflight_next
    inc r16
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_mux_retained_background_row
    tst r24
    SPARSE_FAR_NE .Lpatch_bad
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_MASKS)
    rcall .Lpatch_add_y4
    SPARSE_PTR r20,r21,132
    ldi r18,4
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r26,r27,128
    SPARSE_PTR r28,r29,132
    ldi r20,4
.Lpatch_compare_mask:
    ld r18,X+
    ld r19,Y+
    cp r18,r19
    SPARSE_FAR_NE .Lpatch_changed
    dec r20
    brne .Lpatch_compare_mask
    /* Compact at most64 FG bytes, then read the old compact row at64. */
    SPARSE_PTR r30,r31,128
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z
    movw r26,r14
    movw r28,r14
    ldi r22,32
    clr r5
.Lpatch_compact:
    lsr r21
    ror r20
    ror r19
    ror r18
    brcc .Lpatch_compact_bg
    .rept 4
    ld r24,X+
    st Y+,r24
    .endr
    ldi r24,4
    add r5,r24
    rjmp .Lpatch_compact_next
.Lpatch_compact_bg:
    adiw r26,4
.Lpatch_compact_next:
    dec r22
    brne .Lpatch_compact
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_OFFSETS)
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    movw r10,r24
    movw r6,r10
    add r6,r5
    adc r7,r1
    cp r12,r6
    cpc r13,r7
    SPARSE_FAR_HS .Lpatch_offset_valid
    rjmp .Lpatch_bad
.Lpatch_offset_valid:
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_OFFSETS+2)
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    cp r24,r6
    cpc r25,r7
    SPARSE_FAR_NE .Lpatch_bad
    tst r5
    breq .Lpatch_preflight_next
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS)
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
.Lpatch_compare_fg:
    ld r18,X+
    ld r19,Y+
    cp r18,r19
    SPARSE_FAR_NE .Lpatch_changed
    dec r20
    brne .Lpatch_compare_fg
.Lpatch_preflight_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lpatch_preflight_row
    /* Compare current palette, allowing a true no-write identical plan. */
    MUX_PLAN_PTR SPY_PPU_PALETTE
    movw r20,r14
    ldi r18,32
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+16)
    SPARSE_PTR r20,r21,32
    ldi r18,32
    clr r19
    call SpiRamReadInto
    movw r26,r14
    SPARSE_PTR r28,r29,32
    ldi r20,32
.Lpatch_compare_palette:
    ld r18,X+
    ld r19,Y+
    cp r18,r19
    breq .Lpatch_palette_same
    ldi r17,1
.Lpatch_palette_same:
    dec r20
    brne .Lpatch_compare_palette
    tst r16
    brne .Lpatch_prepare_bands
    tst r17
    SPARSE_FAR_EQ .Lpatch_success
    rjmp .Lpatch_commit
.Lpatch_prepare_bands:
    rcall .Lpatch_bands
    tst r24
    SPARSE_FAR_NE .Lpatch_bad
.Lpatch_commit:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    clr r20
    call SpiRamWriteU8
    MUX_PLAN_PTR SPY_MUX_FG_BASE
    clr r20
    call SpiRamWriteU8
    tst r16
    SPARSE_FAR_EQ .Lpatch_headers
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_PALETTES)
    SPARSE_PTR r20,r21,192
    ldi r18,60
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+64)
    SPARSE_PTR r20,r21,192
    ldi r18,60
    clr r19
    call SpiRamWriteFrom
    clr r2
    ldi r18,lo8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r10,r18
    ldi r18,hi8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r11,r18
.Lpatch_write_row:
    rcall .Lpatch_dirty
    tst r18
    breq .Lpatch_write_next
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_mux_retained_background_row
    tst r24
    SPARSE_FAR_NE .Lpatch_bad
    movw r22,r10
    ldi r24,1
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamReadInto
    rcall .Lpatch_refills
    movw r24,r14
    call spy_mux_interleave
    tst r24
    SPARSE_FAR_NE .Lpatch_bad
    movw r22,r10
    subi r22,lo8(-8)
    sbci r23,hi8(-8)
    ldi r24,1
    movw r20,r14
    ldi r18,84
    clr r19
    call SpiRamWriteFrom
.Lpatch_write_next:
    ldi r18,92
    add r10,r18
    adc r11,r1
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lpatch_write_row
.Lpatch_headers:
    movw r30,r14
    st Z+,r3
    st Z,r4
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+5)
    movw r20,r14
    ldi r18,2
    clr r19
    call SpiRamWriteFrom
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
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+16)
    movw r20,r14
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+16)
    movw r20,r14
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    movw r30,r14
    ldi r18,'M'
    st Z+,r18
    ldi r18,'F'
    st Z+,r18
    ldi r18,'G'
    st Z+,r18
    ldi r18,'S'
    st Z,r18
    MUX_PLAN_PTR SPY_MUX_FG_BASE
    movw r20,r14
    ldi r18,4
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
.global spy_mux_patch_retained_publish
spy_mux_patch_retained_publish:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
.Lpatch_success:
    mov r22,r16
    mov r23,r17
    clr r24
    SPARSE_LEAVE
.Lpatch_changed:
    ldi r24,2
    clr r22
    clr r23
    SPARSE_LEAVE
.Lpatch_bad:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
.Lpatch_dirty:
    MUX_PLAN_PTR SPY_RETAIN_DIRTY_BASE
    rcall .Lpatch_add_y4
    SPARSE_PTR r20,r21,168
    ldi r18,4
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,168
    ld r6,Z+
    ld r7,Z+
    ld r8,Z+
    ld r9,Z
    mov r18,r6
    or r18,r7
    or r18,r8
    or r18,r9
    ret
.Lpatch_add_y4:
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    adc r24,r1
    ret
.Lpatch_bands:
    clr r2
    SPARSE_PTR r18,r19,192
    movw r10,r18
    ldi r18,15
    mov r5,r18
.Lpatch_band:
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
.Lpatch_pack_selector:
    ld r18,X+
    cpi r18,4
    brsh .Lpatch_band_bad
    mov r20,r18
    ld r18,X+
    cpi r18,4
    brsh .Lpatch_band_bad
    lsl r18
    lsl r18
    or r20,r18
    ld r18,X+
    cpi r18,4
    brsh .Lpatch_band_bad
    swap r18
    or r20,r18
    ld r18,X+
    cpi r18,4
    brsh .Lpatch_band_bad
    swap r18
    lsl r18
    lsl r18
    or r20,r18
    st Y+,r20
    dec r21
    brne .Lpatch_pack_selector
    movw r10,r28
    ldi r18,16
    add r2,r18
    dec r5
    brne .Lpatch_band
    clr r24
    ret
.Lpatch_band_bad:
    ldi r24,1
    ret
.Lpatch_refills:
    SPARSE_PTR r30,r31,128
    ld r6,Z+
    ld r7,Z+
    ld r8,Z+
    ld r9,Z
    SPARSE_PTR r26,r27,8
    SPARSE_PTR r28,r29,132
    clr r5
.Lpatch_refill_cell:
    lsr r9
    ror r8
    ror r7
    ror r6
    brcc .Lpatch_refill_skip
    tst r5
    breq .Lpatch_refill_skip
    sbrc r5,0
    rjmp .Lpatch_refill_skip
    ld r18,X+
    st Y+,r18
    adiw r26,1
    rjmp .Lpatch_refill_next
.Lpatch_refill_skip:
    adiw r26,2
    sbrs r5,0
    rjmp .Lpatch_refill_next
    ld r18,X+
    st Y+,r18
.Lpatch_refill_next:
    inc r5
    ldi r18,32
    cp r5,r18
    brlo .Lpatch_refill_cell
    .rept 4
    ld r18,X+
    st Y+,r18
    .endr
    mov r22,r28
    sub r22,r14
    subi r22,132
    ret
.section .text.spy_mux_update_retained_field,"ax",@progbits
.global spy_mux_update_retained_field
spy_mux_update_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    call spy_mux_try_patch_retained
    cpi r24,2
    breq .Lpatch_fallback
    tst r24
    brne .Lpatch_update_error
    mov r21,r22
    clr r20
    tst r23
    breq .Lpatch_mode_rows
    ldi r20,1
.Lpatch_mode_rows:
    tst r22
    breq .Lpatch_update_extent
    ldi r20,2
    rjmp .Lpatch_update_extent
.Lpatch_fallback:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_retained_field
    tst r24
    brne .Lpatch_update_error
    ldi r20,3
    ldi r21,240
.Lpatch_update_extent:
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    clr r24
    SPARSE_LEAVE
.Lpatch_update_error:
    clr r20
    clr r21
    clr r22
    clr r23
    SPARSE_LEAVE
