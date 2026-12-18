/* Native exact shared-cache planning with streaming-credit fallback.
 * Same ABI as spy_mux_native_field: workspace r25:r24, PPUCTRL r22, PPUMASK
 * r20; status r24, complete MUXR extent r23:r22 or zero on error.
 * Preserve r2-r17/Y/r1=0. All code remains resident; source pixels and planning
 * state are SPI data. Caller blanks scanout, owns SPI and holds inputs stable.
 * A failed immutable dictionary leaves a complete native foreground snapshot;
 * use it directly, without recomposing OAM or supplying any host plan data.
 * Streaming errors keep MUXR invalid. No active production deadline claimed.
 */
#include "sparse_config.h"
#include "mux_stream_plan.h"
.section .text.spy_mux_complete_field,"ax",@progbits
.global spy_mux_complete_field
spy_mux_complete_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    call spy_mux_native_field
    cpi r24,2
    breq .Lmux_complete_stream
    SPARSE_LEAVE
.Lmux_complete_stream:
    movw r24,r14
    call spy_mux_stream_init
    tst r24
    SPARSE_FAR_NE .Lmux_complete_error
    ldi r18,lo8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r10,r18
    ldi r18,hi8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r11,r18
    clr r2
.Lmux_complete_row:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_mux_background_row
    tst r24
    SPARSE_FAR_NE .Lmux_complete_error
    movw r24,r14
    mov r22,r2
    call spy_mux_stream_row
    tst r24
    SPARSE_FAR_NE .Lmux_complete_error
    movw r24,r14
    call spy_mux_interleave
    tst r24
    SPARSE_FAR_NE .Lmux_complete_error
    movw r22,r10
    ldi r24,1
    SPARSE_PTR r20,r21,168
    ldi r18,8
    clr r19
    call SpiRamWriteFrom
    movw r22,r10
    subi r22,lo8(-8)
    sbci r23,hi8(-8)
    ldi r24,1
    movw r20,r14
    ldi r18,84
    clr r19
    call SpiRamWriteFrom
    ldi r18,92
    add r10,r18
    adc r11,r1
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lmux_complete_row
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_PALETTES
    movw r20,r14
    ldi r18,60
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE+64
    movw r20,r14
    ldi r18,60
    clr r19
    call SpiRamWriteFrom
    movw r28,r14
    ldi r18,64
.Lmux_complete_clear_header:
    st Y+,r1
    dec r18
    brne .Lmux_complete_clear_header
    movw r28,r14
    ldi r18,2
    std Y+4,r18
    std Y+5,r3
    std Y+6,r4
    ldi r18,240
    std Y+8,r18
    ldi r18,92
    std Y+10,r18
    ldi r18,hi8(SPY_MUX_CACHE_BYTES)
    std Y+13,r18
    ldi r18,hi8(SPY_MUX_CACHE_BASE)
    std Y+15,r18
    ldi r18,SPY_MUX_INITIAL
    std Y+48,r18
    ldi r18,lo8(SPY_MUX_RECORDS)
    std Y+50,r18
    ldi r18,hi8(SPY_MUX_RECORDS)
    std Y+51,r18
    ldi r18,lo8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    std Y+52,r18
    ldi r18,hi8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    std Y+53,r18
    /* A successful streaming fallback follows a dictionary overflow: the
     * complete source FG exceeds the initial cache, so real refills occurred.
     */
    ldi r18,1
    std Y+54,r18
    MUX_PLAN_PTR SPY_MUX_FG_BASE+16
    SPARSE_PTR r20,r21,16
    ldi r18,32
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
.global spy_mux_complete_field_publish
spy_mux_complete_field_publish:
    ldi r18,'M'
    st Y,r18
    ldi r18,'U'
    std Y+1,r18
    ldi r18,'X'
    std Y+2,r18
    ldi r18,'R'
    std Y+3,r18
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    clr r24
    SPARSE_LEAVE
.Lmux_complete_error:
    clr r22
    clr r23
    SPARSE_LEAVE
