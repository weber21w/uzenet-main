/* Native zero-dirty-row MUXR service, independent of the compact MFGS snapshot.
 * r25:r24=278 disposable scratch,r22=ctrl,r20=mask. Own blanked SPI, stable
 * completed source/retained data and dirty masks covering ALL changes since
 * the published plan. try: r24=0 handled,1 invalid,2 dirty (no SPI writes).
 * Success r20=0 true no-write no-op,1 metadata-only commit; r22:r23=0.
 * service: fall back to indexed update on2; r24=status,r23:r22=plan extent,
 * r20=0 no-op/1 metadata/2 indexed/3 rebuild,r21=rows (0 for idle).
 * Preserve r2-r17/Y/r1=0. No active publication or full-game deadline claim.
 */
#include "sparse_config.h"
#include "mux_indexed_retained.h"
.section .text.spy_mux_try_idle_retained_field,"ax",@progbits
.global spy_mux_try_idle_retained_field
spy_mux_try_idle_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    clr r8
    clr r9
    ldi r17,8
.Lidle_scan_chunk:
    ldi r16,128
    cpi r17,1
    brne .Lidle_scan_count
    ldi r16,64
.Lidle_scan_count:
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
.Lidle_scan_byte:
    ld r20,X+
    or r19,r20
    dec r18
    brne .Lidle_scan_byte
    tst r19
    SPARSE_FAR_NE .Lidle_dirty
    add r8,r16
    adc r9,r1
    dec r17
    brne .Lidle_scan_chunk
    /* Keep the existing retained row0/header checks even for a true no-op. */
    movw r24,r14
    mov r22,r3
    mov r20,r4
    clr r18
    call spy_sparse_retained_packet
    tst r24
    SPARSE_FAR_NE .Lidle_bad
    MUX_PLAN_PTR SPY_RETAIN_BASE
    SPARSE_PTR r20,r21,96
    ldi r18,12
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,96
    ldd r18,Z+9
    ldd r19,Z+11
    or r18,r19
    SPARSE_FAR_NE .Lidle_bad
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r30,r14
.macro IDLE_EXPECT offset,value
    ldd r18,Z+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lidle_bad
.endm
    IDLE_EXPECT 0,'M'
    IDLE_EXPECT 1,'U'
    IDLE_EXPECT 2,'X'
    IDLE_EXPECT 3,'R'
    IDLE_EXPECT 4,2
    IDLE_EXPECT 8,240
    IDLE_EXPECT 9,0
    IDLE_EXPECT 10,92
    IDLE_EXPECT 11,0
    IDLE_EXPECT 12,lo8(SPY_MUX_CACHE_BYTES)
    IDLE_EXPECT 13,hi8(SPY_MUX_CACHE_BYTES)
    IDLE_EXPECT 14,lo8(SPY_MUX_CACHE_BASE)
    IDLE_EXPECT 15,hi8(SPY_MUX_CACHE_BASE)
    IDLE_EXPECT 48,lo8(SPY_MUX_INITIAL)
    IDLE_EXPECT 49,hi8(SPY_MUX_INITIAL)
    IDLE_EXPECT 50,lo8(SPY_MUX_RECORDS)
    IDLE_EXPECT 51,hi8(SPY_MUX_RECORDS)
    IDLE_EXPECT 52,lo8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    IDLE_EXPECT 53,hi8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    ldd r18,Z+54
    cpi r18,2
    SPARSE_FAR_HS .Lidle_bad
    ldd r19,Z+55
    tst r18
    breq .Lidle_immutable
    cpi r19,1
    SPARSE_FAR_EQ .Lidle_bad
    cpi r19,3
    SPARSE_FAR_HS .Lidle_bad
    rjmp .Lidle_protocol_ok
.Lidle_immutable:
    cpi r19,2
    SPARSE_FAR_HS .Lidle_bad
    tst r19
    breq .Lidle_protocol_ok
    ldd r18,Z+56
    ldd r19,Z+57
    mov r20,r18
    andi r20,3
    SPARSE_FAR_NE .Lidle_bad
    subi r18,lo8(SPY_MUX_CACHE_BYTES+1)
    sbci r19,hi8(SPY_MUX_CACHE_BYTES+1)
    SPARSE_FAR_HS .Lidle_bad
.Lidle_protocol_ok:
    /* Relevant bank/size/enable/clip changes require dirty rows. Other
     * control bits and DAC grayscale/emphasis may change only metadata. */
    ldd r18,Z+5
    eor r18,r3
    mov r17,r18
    andi r18,0x38
    SPARSE_FAR_NE .Lidle_bad
    ldd r18,Z+6
    eor r18,r4
    or r17,r18
    andi r18,0x1e
    SPARSE_FAR_NE .Lidle_bad
    MUX_PLAN_PTR SPY_PPU_PALETTE
    SPARSE_PTR r20,r21,64
    ldi r18,32
    clr r19
    call SpiRamReadInto
    rcall .Lidle_bands
    tst r24
    SPARSE_FAR_NE .Lidle_bad
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+64)
    SPARSE_PTR r20,r21,192
    ldi r18,60
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r26,r27,16
    SPARSE_PTR r28,r29,64
    ldi r20,32
.Lidle_compare_palette:
    ld r18,X+
    ld r19,Y+
    eor r18,r19
    or r17,r18
    dec r20
    brne .Lidle_compare_palette
    SPARSE_PTR r26,r27,128
    SPARSE_PTR r28,r29,192
    ldi r20,60
.Lidle_compare_bands:
    ld r18,X+
    ld r19,Y+
    eor r18,r19
    or r17,r18
    dec r20
    brne .Lidle_compare_bands
    tst r17
    breq .Lidle_noop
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
    SPARSE_PTR r20,r21,128
    ldi r18,60
    clr r19
    call SpiRamWriteFrom
.global spy_mux_idle_retained_publish
spy_mux_idle_retained_publish:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    ldi r20,1
    rjmp .Lidle_success
.Lidle_noop:
    clr r20
.Lidle_success:
    clr r22
    clr r23
    clr r24
    SPARSE_LEAVE
.Lidle_dirty:
    ldi r24,2
    rjmp .Lidle_reject
.Lidle_bad:
    ldi r24,1
.Lidle_reject:
    clr r20
    clr r22
    clr r23
    SPARSE_LEAVE
.Lidle_bands:
    clr r2
    SPARSE_PTR r18,r19,128
    movw r10,r18
    ldi r16,15
.Lidle_band:
    mov r23,r2
    clr r22
    lsr r23
    ror r22
    clr r24
    subi r22,lo8(-(SPY_RETAIN_SLOTS+SPY_RETAIN_SELECTOR))
    sbci r23,hi8(-(SPY_RETAIN_SLOTS+SPY_RETAIN_SELECTOR))
    sbci r24,hh8(-(SPY_RETAIN_SLOTS+SPY_RETAIN_SELECTOR))
    SPARSE_PTR r20,r21,256
    ldi r18,16
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r26,r27,256
    movw r28,r10
    ldi r21,4
.Lidle_band_group:
    clr r20
    clr r22
    ldi r19,4
.Lidle_band_selector:
    ld r18,X+
    cpi r18,4
    brsh .Lidle_band_bad
    mov r23,r22
.Lidle_band_shift:
    tst r23
    breq .Lidle_band_or
    lsl r18
    dec r23
    rjmp .Lidle_band_shift
.Lidle_band_or:
    or r20,r18
    subi r22,lo8(-2)
    dec r19
    brne .Lidle_band_selector
    st Y+,r20
    dec r21
    brne .Lidle_band_group
    movw r10,r28
    ldi r18,16
    add r2,r18
    dec r16
    brne .Lidle_band
    clr r24
    ret
.Lidle_band_bad:
    ldi r24,1
    ret
.section .text.spy_mux_service_retained_field,"ax",@progbits
.global spy_mux_service_retained_field
spy_mux_service_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    call spy_mux_try_idle_retained_field
    cpi r24,2
    breq .Lidle_service_indexed
    tst r24
    brne .Lidle_service_error
    clr r21
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    SPARSE_LEAVE
.Lidle_service_indexed:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_indexed_increment_retained_field
    tst r24
    brne .Lidle_service_error
    subi r20,lo8(-2)
    SPARSE_LEAVE
.Lidle_service_error:
    clr r20
    clr r21
    clr r22
    clr r23
    SPARSE_LEAVE
