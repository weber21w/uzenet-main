/* Cold native MFGS -> exact shared-cache MUXR2 preparation from live original
 * CPU/PPU/CHR/OAM. r25:r24=278-byte workspace, r22=PPUCTRL, r20=PPUMASK.
 * Return r24=status0, r23:r22=plan extent; status1 malformed/composition,
 * status2 immutable dictionary overflow, extent0. Preserve r2-r17/Y/r1=0.
 * Caller blanks scanout, owns SPI, holds inputs stable and supplies local OAM.
 * No host rows, masks, pointers, cache data or plan are runtime inputs.
 * The streaming allocator for nonfitting dictionaries remains unfinished;
 * errors retain invalid plan magic rather than publish reduced graphics.
 * This full cold rebuild takes multiple fields. No gameplay deadline claimed.
 */
#include "sparse_config.h"
#include "mux_plan.h"
.section .text.spy_mux_native_field,"ax",@progbits
.global spy_mux_native_field
spy_mux_native_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    /* Invalidate even when the foreground stage itself fails. */
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    clr r20
    call SpiRamWriteU8
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_foreground
    tst r24
    SPARSE_FAR_NE .Lmux_native_error
    movw r24,r14
    call spy_mux_dictionary
    tst r24
    SPARSE_FAR_NE .Lmux_native_error
    /* Fixed echo destination matches the host immutable-cache contract. */
    movw r6,r22
    cpi r23,hi8(SPY_MUX_CACHE_BYTES)
    brne .Lmux_native_echo_ready
    cpi r22,lo8(SPY_MUX_CACHE_BYTES)
    brne .Lmux_native_echo_ready
    clr r6
    clr r7
.Lmux_native_echo_ready:
    ldi r18,lo8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r10,r18
    ldi r18,hi8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r11,r18
    clr r2
.Lmux_native_row:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    call spy_mux_background_row
    tst r24
    SPARSE_FAR_NE .Lmux_native_error
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_MASKS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    SPARSE_PTR r20,r21,128
    ldi r18,4
    clr r19
    call SpiRamReadInto
    /* Count exactly the extra even-cell refill slots, excluding cell0. */
    SPARSE_PTR r30,r31,128
    ldi r20,20
    ldi r21,4
    ldi r22,0x54
.Lmux_native_count_byte:
    ld r18,Z+
    and r18,r22
    ldi r22,0x55
    ldi r19,8
.Lmux_native_count_bit:
    lsr r18
    adc r20,r1
    dec r19
    brne .Lmux_native_count_bit
    dec r21
    brne .Lmux_native_count_byte
    mov r16,r20
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL
    add r22,r6
    adc r23,r7
    SPARSE_PTR r20,r21,132
    mov r18,r16
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR SPY_MUX_DICT_ROWS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    SPARSE_PTR r28,r29,168
    st Y,r24
    std Y+1,r25
    SPARSE_PTR r30,r31,128
    ld r18,Z+
    std Y+2,r18
    ld r18,Z+
    std Y+3,r18
    ld r18,Z+
    std Y+4,r18
    ld r18,Z
    std Y+5,r18
    movw r18,r6
    subi r18,lo8(-(SPY_MUX_CACHE_BASE))
    sbci r19,hi8(-(SPY_MUX_CACHE_BASE))
    std Y+6,r18
    std Y+7,r19
    movw r24,r14
    mov r22,r16
    call spy_mux_interleave
    tst r24
    SPARSE_FAR_NE .Lmux_native_error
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
    SPARSE_FAR_NE .Lmux_native_row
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
.Lmux_native_clear_header:
    st Y+,r1
    dec r18
    brne .Lmux_native_clear_header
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
.global spy_mux_native_field_publish
spy_mux_native_field_publish:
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
.Lmux_native_error:
    clr r22
    clr r23
    SPARSE_LEAVE
