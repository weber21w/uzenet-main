/* Native zero-dirty-row MUXR service, independent of the compact MFGS snapshot.
 * try: r25:r24=216 disposable scratch,r22=ctrl,r20=mask. Own blanked SPI, stable
 * completed source/retained data and dirty masks covering ALL changes since
 * the published plan. try: r24=0 handled,1 invalid,2 dirty (no SPI writes).
 * Success r20=0 true no-write no-op,1 metadata-only commit; r22:r23=0.
 * service: r25:r24=278 cold workspace; use the measured alignment gap for
 * the warm try, and fall back to indexed update on2; r24=status,r23:r22=plan extent,
 * r20=0 no-op/1 metadata/2 indexed/3 rebuild,r21=rows (0 for idle).
 * Preserve r2-r17/Y/r1=0. No active publication or full-game deadline claim.
 */
#include "sparse_config.h"
#include "mux_warm_retained.h"
.section .text.spy_mux_try_warm_retained_field,"ax",@progbits
.global spy_mux_try_warm_retained_field
spy_mux_try_warm_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    clr r8
    clr r9
    ldi r17,8
.Lwarm_scan_chunk:
    ldi r16,128
    cpi r17,1
    brne .Lwarm_scan_count
    ldi r16,64
.Lwarm_scan_count:
    MUX_PLAN_PTR SPY_RETAIN_DIRTY_BASE
    add r22,r8
    adc r23,r9
    adc r24,r1
    movw r20,r14
    mov r18,r16
    clr r19
    call SpiRamReadInto
    movw r26,r14
    mov r18,r16
    clr r19
.Lwarm_scan_byte:
    ld r20,X+
    or r19,r20
    dec r18
    brne .Lwarm_scan_byte
    tst r19
    SPARSE_FAR_NE .Lwarm_dirty
    add r8,r16
    adc r9,r1
    dec r17
    brne .Lwarm_scan_chunk
    /* Validate the same retained header/row0 metadata without loading a
     * disposable packet over the live cache. Payload bytes are unchanged
     * under the complete zero-dirty-map contract. */
    MUX_PLAN_PTR SPY_RETAIN_BASE
    movw r20,r14
    ldi r18,12
    clr r19
    call SpiRamReadInto
    movw r30,r14
.macro WARM_RETAIN_EXPECT offset,value
    ldd r18,Z+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lwarm_bad
.endm
    WARM_RETAIN_EXPECT 0,'S'
    WARM_RETAIN_EXPECT 1,'R'
    WARM_RETAIN_EXPECT 2,'T'
    WARM_RETAIN_EXPECT 3,'P'
    WARM_RETAIN_EXPECT 4,1
    ldd r18,Z+5
    cp r18,r3
    SPARSE_FAR_NE .Lwarm_bad
    ldd r18,Z+6
    cp r18,r4
    SPARSE_FAR_NE .Lwarm_bad
    WARM_RETAIN_EXPECT 8,240
    WARM_RETAIN_EXPECT 9,0
    WARM_RETAIN_EXPECT 10,128
    WARM_RETAIN_EXPECT 11,0
    MUX_PLAN_PTR (SPY_RETAIN_SLOTS+SPY_RETAIN_SELECTOR)
    SPARSE_PTR r20,r21,156
    ldi r18,18
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,156
    ldi r19,16
.Lwarm_row0_selector:
    ld r18,Z+
    cpi r18,4
    SPARSE_FAR_HS .Lwarm_bad
    dec r19
    brne .Lwarm_row0_selector
    ld r18,Z+
    cpi r18,9
    SPARSE_FAR_HS .Lwarm_bad
    ld r18,Z
    cpi r18,68
    brlo .Lwarm_row0_bad
    cpi r18,101
    brsh .Lwarm_row0_bad
    andi r18,1
    breq .Lwarm_row0_valid
.Lwarm_row0_bad:
    rjmp .Lwarm_bad
.Lwarm_row0_valid:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r30,r14
.macro WARM_EXPECT offset,value
    ldd r18,Z+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lwarm_bad
.endm
    WARM_EXPECT 0,'M'
    WARM_EXPECT 1,'U'
    WARM_EXPECT 2,'X'
    WARM_EXPECT 3,'R'
    WARM_EXPECT 4,2
    WARM_EXPECT 8,240
    WARM_EXPECT 9,0
    WARM_EXPECT 10,92
    WARM_EXPECT 11,0
    WARM_EXPECT 12,lo8(SPY_MUX_CACHE_BYTES)
    WARM_EXPECT 13,hi8(SPY_MUX_CACHE_BYTES)
    WARM_EXPECT 14,lo8(SPY_MUX_CACHE_BASE)
    WARM_EXPECT 15,hi8(SPY_MUX_CACHE_BASE)
    WARM_EXPECT 48,lo8(SPY_MUX_INITIAL)
    WARM_EXPECT 49,hi8(SPY_MUX_INITIAL)
    WARM_EXPECT 50,lo8(SPY_MUX_RECORDS)
    WARM_EXPECT 51,hi8(SPY_MUX_RECORDS)
    WARM_EXPECT 52,lo8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    WARM_EXPECT 53,hi8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    ldd r18,Z+54
    cpi r18,2
    SPARSE_FAR_HS .Lwarm_bad
    ldd r19,Z+55
    tst r18
    breq .Lwarm_immutable
    cpi r19,1
    SPARSE_FAR_EQ .Lwarm_bad
    cpi r19,3
    SPARSE_FAR_HS .Lwarm_bad
    rjmp .Lwarm_protocol_ok
.Lwarm_immutable:
    cpi r19,2
    SPARSE_FAR_HS .Lwarm_bad
    tst r19
    breq .Lwarm_protocol_ok
    ldd r18,Z+56
    ldd r19,Z+57
    mov r20,r18
    andi r20,3
    SPARSE_FAR_NE .Lwarm_bad
    subi r18,lo8(SPY_MUX_CACHE_BYTES+1)
    sbci r19,hi8(SPY_MUX_CACHE_BYTES+1)
    SPARSE_FAR_HS .Lwarm_bad
.Lwarm_protocol_ok:
    /* Relevant bank/size/enable/clip changes require dirty rows. Other
     * control bits and DAC grayscale/emphasis may change only metadata. */
    ldd r18,Z+5
    eor r18,r3
    mov r17,r18
    andi r18,0x38
    SPARSE_FAR_NE .Lwarm_bad
    ldd r18,Z+6
    eor r18,r4
    or r17,r18
    andi r18,0x1e
    SPARSE_FAR_NE .Lwarm_bad
    MUX_PLAN_PTR SPY_PPU_PALETTE
    SPARSE_PTR r20,r21,64
    ldi r18,32
    clr r19
    call SpiRamReadInto
    rcall .Lwarm_bands
    tst r24
    SPARSE_FAR_NE .Lwarm_bad
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+64)
    SPARSE_PTR r20,r21,156
    ldi r18,60
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r26,r27,16
    SPARSE_PTR r28,r29,64
    ldi r20,32
.Lwarm_compare_palette:
    ld r18,X+
    ld r19,Y+
    eor r18,r19
    or r17,r18
    dec r20
    brne .Lwarm_compare_palette
    SPARSE_PTR r26,r27,96
    SPARSE_PTR r28,r29,156
    ldi r20,60
.Lwarm_compare_bands:
    ld r18,X+
    ld r19,Y+
    eor r18,r19
    or r17,r18
    dec r20
    brne .Lwarm_compare_bands
    tst r17
    breq .Lwarm_noop
    /* All checks precede the first write. Cache, rows and allocation state
     * remain byte-identical. Publish updated metadata with magic last. */
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    clr r20
    call SpiRamWriteU8
    MUX_PLAN_PTR SPY_MUX_FG_BASE
    clr r20
    call SpiRamWriteU8
    SPARSE_PTR r30,r31,5
    st Z+,r3
    st Z,r4
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+5)
    SPARSE_PTR r20,r21,5
    ldi r18,2
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+16)
    SPARSE_PTR r20,r21,64
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+64)
    SPARSE_PTR r20,r21,96
    ldi r18,60
    clr r19
    call SpiRamWriteFrom
.global spy_mux_warm_retained_publish
spy_mux_warm_retained_publish:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    ldi r20,1
    rjmp .Lwarm_success
.Lwarm_noop:
    clr r20
.Lwarm_success:
    clr r22
    clr r23
    clr r24
    SPARSE_LEAVE
.Lwarm_dirty:
    ldi r24,2
    rjmp .Lwarm_reject
.Lwarm_bad:
    ldi r24,1
.Lwarm_reject:
    clr r20
    clr r22
    clr r23
    SPARSE_LEAVE
.Lwarm_bands:
    clr r2
    SPARSE_PTR r18,r19,96
    movw r10,r18
    ldi r16,15
.Lwarm_band:
    mov r23,r2
    clr r22
    lsr r23
    ror r22
    clr r24
    subi r22,lo8(-(SPY_RETAIN_SLOTS+SPY_RETAIN_SELECTOR))
    sbci r23,hi8(-(SPY_RETAIN_SLOTS+SPY_RETAIN_SELECTOR))
    sbci r24,hh8(-(SPY_RETAIN_SLOTS+SPY_RETAIN_SELECTOR))
    SPARSE_PTR r20,r21,156
    ldi r18,16
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r26,r27,156
    movw r28,r10
    ldi r21,4
.Lwarm_band_group:
    clr r20
    clr r22
    ldi r19,4
.Lwarm_band_selector:
    ld r18,X+
    cpi r18,4
    brsh .Lwarm_band_bad
    mov r23,r22
.Lwarm_band_shift:
    tst r23
    breq .Lwarm_band_or
    lsl r18
    dec r23
    rjmp .Lwarm_band_shift
.Lwarm_band_or:
    or r20,r18
    subi r22,lo8(-2)
    dec r19
    brne .Lwarm_band_selector
    st Y+,r20
    dec r21
    brne .Lwarm_band_group
    movw r10,r28
    ldi r18,16
    add r2,r18
    dec r16
    brne .Lwarm_band
    clr r24
    ret
.Lwarm_band_bad:
    ldi r24,1
    ret
.section .text.spy_mux_warm_service_retained_field,"ax",@progbits
.global spy_mux_warm_service_retained_field
spy_mux_warm_service_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    ldi r24,lo8(SPY_MUX_WARM_BASE)
    ldi r25,hi8(SPY_MUX_WARM_BASE)
    call spy_mux_try_warm_retained_field
    cpi r24,2
    breq .Lwarm_service_indexed
    tst r24
    brne .Lwarm_service_error
    clr r21
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    SPARSE_LEAVE
.Lwarm_service_indexed:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_indexed_increment_retained_field
    tst r24
    brne .Lwarm_service_error
    subi r20,lo8(-2)
    SPARSE_LEAVE
.Lwarm_service_error:
    clr r20
    clr r21
    clr r22
    clr r23
    SPARSE_LEAVE
