/* Exact native complete-FG-row dictionary from a stable MFGS snapshot.
 * r25:r24=278-byte workspace. Return status r24=0, used bytes r23:r22 and
 * unique rows r20; invalid snapshot1 or immutable-cache overflow2 returns
 * zero counts. Preserve r2-r17/Y/r1=0. Caller blanks scanout and owns SPI.
 * Output initial cache and 240 cache pointers; descriptor5 = source offset2,
 * cache offset2, length1. No field is published here. MUXR and dictionary
 * magic are invalidated first; dictionary magic is written last on success.
 * Cache overflow requests the future streaming allocator, never drops pixels.
 */
#include "sparse_config.h"
#include "mux_plan.h"
.section .text.spy_mux_dictionary,"ax",@progbits
.global spy_mux_dictionary
spy_mux_dictionary:
    SPARSE_ENTER
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    clr r20
    call SpiRamWriteU8
    MUX_PLAN_PTR SPY_MUX_DICT_BASE
    call SpiRamWriteU8
    MUX_PLAN_PTR SPY_MUX_FG_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r28,r14
.macro MUX_DICT_EXPECT offset,value
    ldd r18,Y+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lmux_dict_bad
.endm
    MUX_DICT_EXPECT 0,'M'
    MUX_DICT_EXPECT 1,'F'
    MUX_DICT_EXPECT 2,'G'
    MUX_DICT_EXPECT 3,'S'
    MUX_DICT_EXPECT 4,1
    MUX_DICT_EXPECT 8,240
    MUX_DICT_EXPECT 9,0
    MUX_DICT_EXPECT 12,lo8(SPY_MUX_FG_PIXELS)
    MUX_DICT_EXPECT 13,hi8(SPY_MUX_FG_PIXELS)
    ldd r18,Y+10
    ldd r19,Y+11
    mov r20,r18
    andi r20,3
    SPARSE_FAR_NE .Lmux_dict_bad
    ldi r20,lo8(SPY_MUX_FG_MAX_PIXELS)
    ldi r21,hi8(SPY_MUX_FG_MAX_PIXELS)
    cp r20,r18
    cpc r21,r19
    SPARSE_FAR_EQ .Lmux_dict_total_ok
    SPARSE_FAR_HS .Lmux_dict_total_ok
    rjmp .Lmux_dict_bad
.Lmux_dict_total_ok:
    SPARSE_PTR r30,r31,160
    st Z+,r18
    st Z,r19
    /* Seed the complete cache/guard identically to the reference planner.
     * A 53-byte-step byte sequence permits chunked writes without MUL.
     */
    ldi r18,lo8(SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
    mov r6,r18
    ldi r18,hi8(SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
    mov r7,r18
    ldi r18,lo8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    mov r8,r18
    ldi r18,hi8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    mov r9,r18
    ldi r17,19
.Lmux_dict_seed_chunk:
    ldi r16,64
    tst r9
    brne .Lmux_dict_seed_length
    cp r8,r16
    brsh .Lmux_dict_seed_length
    mov r16,r8
.Lmux_dict_seed_length:
    movw r26,r14
    mov r18,r16
.Lmux_dict_seed_bytes:
    st X+,r17
    subi r17,lo8(-53)
    dec r18
    brne .Lmux_dict_seed_bytes
    movw r22,r6
    ldi r24,1
    movw r20,r14
    mov r18,r16
    clr r19
    call SpiRamWriteFrom
    add r6,r16
    adc r7,r1
    sub r8,r16
    sbc r9,r1
    mov r18,r8
    or r18,r9
    brne .Lmux_dict_seed_chunk
    clr r2
    clr r3
    clr r6
    clr r7
    clr r8
    clr r9
    /* Offset0 must be zero, not just internally self-consistent. */
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_OFFSETS
    call SpiRamReadU16
    or r24,r25
    SPARSE_FAR_NE .Lmux_dict_bad
.Lmux_dict_row:
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_OFFSETS+2
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    movw r10,r24
    sub r24,r8
    sbc r25,r9
    tst r25
    SPARSE_FAR_NE .Lmux_dict_bad
    cpi r24,65
    SPARSE_FAR_HS .Lmux_dict_bad
    mov r4,r24
    andi r24,3
    SPARSE_FAR_NE .Lmux_dict_bad
    SPARSE_PTR r30,r31,160
    ld r18,Z+
    ld r19,Z
    cp r18,r10
    cpc r19,r11
    SPARSE_FAR_EQ .Lmux_dict_offset_ok
    SPARSE_FAR_HS .Lmux_dict_offset_ok
    rjmp .Lmux_dict_bad
.Lmux_dict_offset_ok:
    /* Validate the source row's mask/count before assigning a pointer. */
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_MASKS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    SPARSE_PTR r20,r21,136
    ldi r18,4
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,136
    clr r20
    ldi r21,4
.Lmux_dict_mask_byte:
    ld r18,Z+
    ldi r19,8
.Lmux_dict_mask_bit:
    lsr r18
    adc r20,r1
    dec r19
    brne .Lmux_dict_mask_bit
    dec r21
    brne .Lmux_dict_mask_byte
    lsl r20
    lsl r20
    cp r20,r4
    SPARSE_FAR_NE .Lmux_dict_bad
    clr r16
    clr r17
    tst r4
    SPARSE_FAR_EQ .Lmux_dict_publish_row
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS
    add r22,r8
    adc r23,r9
    movw r20,r14
    mov r18,r4
    clr r19
    call SpiRamReadInto
    ldi r18,lo8(SPY_MUX_DICT_ENTRIES)
    mov r12,r18
    ldi r18,hi8(SPY_MUX_DICT_ENTRIES)
    mov r13,r18
    mov r5,r3
.Lmux_dict_candidate:
    tst r5
    SPARSE_FAR_EQ .Lmux_dict_new
    movw r22,r12
    ldi r24,1
    SPARSE_PTR r20,r21,128
    ldi r18,5
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r28,r29,128
    ldd r18,Y+4
    cp r18,r4
    brne .Lmux_dict_candidate_next
    ld r18,Y
    ldd r19,Y+1
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS
    add r22,r18
    adc r23,r19
    SPARSE_PTR r20,r21,64
    mov r18,r4
    clr r19
    call SpiRamReadInto
    movw r26,r14
    SPARSE_PTR r30,r31,64
    mov r18,r4
.Lmux_dict_compare:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    brne .Lmux_dict_candidate_next
    dec r18
    brne .Lmux_dict_compare
    SPARSE_PTR r28,r29,128
    ldd r16,Y+2
    ldd r17,Y+3
    rjmp .Lmux_dict_publish_row
.Lmux_dict_candidate_next:
    ldi r18,5
    add r12,r18
    adc r13,r1
    dec r5
    rjmp .Lmux_dict_candidate
.Lmux_dict_new:
    movw r16,r6
    add r16,r4
    adc r17,r1
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r18,r16
    cpc r19,r17
    brsh .Lmux_dict_capacity_ok
    ldi r24,2
    rjmp .Lmux_dict_error
.Lmux_dict_capacity_ok:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL
    add r22,r6
    adc r23,r7
    movw r20,r14
    mov r18,r4
    clr r19
    call SpiRamWriteFrom
    SPARSE_PTR r28,r29,128
    st Y,r8
    std Y+1,r9
    std Y+2,r6
    std Y+3,r7
    std Y+4,r4
    movw r22,r12
    ldi r24,1
    SPARSE_PTR r20,r21,128
    ldi r18,5
    clr r19
    call SpiRamWriteFrom
    movw r18,r16
    movw r16,r6
    movw r6,r18
    inc r3
.Lmux_dict_publish_row:
    subi r16,lo8(-(SPY_MUX_CACHE_BASE))
    sbci r17,hi8(-(SPY_MUX_CACHE_BASE))
    MUX_PLAN_PTR SPY_MUX_DICT_ROWS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    movw r20,r16
    call SpiRamWriteU16
    movw r8,r10
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lmux_dict_row
    SPARSE_PTR r30,r31,160
    ld r18,Z+
    ld r19,Z
    cp r18,r8
    cpc r19,r9
    SPARSE_FAR_NE .Lmux_dict_bad
    movw r28,r14
    ldi r18,16
.Lmux_dict_clear_header:
    st Y+,r1
    dec r18
    brne .Lmux_dict_clear_header
    movw r28,r14
    ldi r18,1
    std Y+4,r18
    std Y+5,r3
    std Y+6,r6
    std Y+7,r7
    ldi r18,240
    std Y+8,r18
    MUX_PLAN_PTR SPY_MUX_DICT_BASE
    movw r20,r14
    ldi r18,16
    clr r19
    call SpiRamWriteFrom
.global spy_mux_dictionary_publish
spy_mux_dictionary_publish:
    ldi r18,'M'
    st Y,r18
    ldi r18,'C'
    std Y+1,r18
    ldi r18,'D'
    std Y+2,r18
    ldi r18,'I'
    std Y+3,r18
    MUX_PLAN_PTR SPY_MUX_DICT_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    movw r22,r6
    mov r20,r3
    clr r24
    SPARSE_LEAVE
.Lmux_dict_bad:
    ldi r24,1
.Lmux_dict_error:
    clr r22
    clr r23
    clr r20
    SPARSE_LEAVE
