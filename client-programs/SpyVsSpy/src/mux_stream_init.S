/* Native streaming-credit initialization from a stable native MFGS snapshot.
 * r25:r24=278-byte workspace; return r24=status0/1, r23:r22=initial FG bytes.
 * Preserve r2-r17/Y/r1=0. Own SPI and blank scanout throughout preparation.
 * Validate every offset/mask, seed initial and simulated cache, then preload
 * complete FG rows in order. State magic published last; MUXR stays invalid.
 * No pixel reduction or fixed scene/tile admission limit is introduced.
 */
#include "sparse_config.h"
#include "mux_stream_plan.h"
.section .text.spy_mux_stream_init,"ax",@progbits
.global spy_mux_stream_init
spy_mux_stream_init:
    SPARSE_ENTER
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    clr r20
    call SpiRamWriteU8
    MUX_PLAN_PTR SPY_MUX_STREAM_STATE
    call SpiRamWriteU8
    MUX_PLAN_PTR SPY_MUX_FG_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r28,r14
.macro MUX_STREAM_EXPECT offset,value
    ldd r18,Y+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lmux_stream_init_bad
.endm
    MUX_STREAM_EXPECT 0,'M'
    MUX_STREAM_EXPECT 1,'F'
    MUX_STREAM_EXPECT 2,'G'
    MUX_STREAM_EXPECT 3,'S'
    MUX_STREAM_EXPECT 4,1
    MUX_STREAM_EXPECT 8,240
    MUX_STREAM_EXPECT 9,0
    MUX_STREAM_EXPECT 12,lo8(SPY_MUX_FG_PIXELS)
    MUX_STREAM_EXPECT 13,hi8(SPY_MUX_FG_PIXELS)
    ldd r16,Y+10
    ldd r17,Y+11
    mov r18,r16
    andi r18,3
    SPARSE_FAR_NE .Lmux_stream_init_bad
    ldi r18,lo8(SPY_MUX_FG_MAX_PIXELS)
    ldi r19,hi8(SPY_MUX_FG_MAX_PIXELS)
    cp r18,r16
    cpc r19,r17
    SPARSE_FAR_HS .Lmux_stream_init_total_ok
    rjmp .Lmux_stream_init_bad
.Lmux_stream_init_total_ok:
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_OFFSETS
    call SpiRamReadU16
    or r24,r25
    SPARSE_FAR_NE .Lmux_stream_init_bad
    clr r2
    clr r8
    clr r9
.Lmux_stream_validate_row:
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
    SPARSE_FAR_NE .Lmux_stream_init_bad
    cpi r24,65
    SPARSE_FAR_HS .Lmux_stream_init_bad
    mov r4,r24
    andi r24,3
    SPARSE_FAR_NE .Lmux_stream_init_bad
    cp r16,r10
    cpc r17,r11
    SPARSE_FAR_HS .Lmux_stream_validate_offset
    rjmp .Lmux_stream_init_bad
.Lmux_stream_validate_offset:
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
    SPARSE_PTR r30,r31,128
    clr r20
    ldi r21,4
.Lmux_stream_validate_mask_byte:
    ld r18,Z+
    ldi r19,8
.Lmux_stream_validate_mask_bit:
    lsr r18
    adc r20,r1
    dec r19
    brne .Lmux_stream_validate_mask_bit
    dec r21
    brne .Lmux_stream_validate_mask_byte
    lsl r20
    lsl r20
    cp r20,r4
    SPARSE_FAR_NE .Lmux_stream_init_bad
    MUX_PLAN_PTR SPY_MUX_STREAM_LENGTHS
    add r22,r2
    adc r23,r1
    mov r20,r4
    call SpiRamWriteU8
    MUX_PLAN_PTR SPY_MUX_STREAM_POINTERS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    clr r20
    clr r21
    call SpiRamWriteU16
    movw r8,r10
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lmux_stream_validate_row
    cp r16,r8
    cpc r17,r9
    SPARSE_FAR_NE .Lmux_stream_init_bad
    /* State buffer is disjoint from the 64-byte cache/FG transfer buffer. */
    SPARSE_PTR r28,r29,MUX_STREAM_SCRATCH_STATE
    ldi r18,32
.Lmux_stream_init_clear_state:
    st Y+,r1
    dec r18
    brne .Lmux_stream_init_clear_state
    SPARSE_PTR r28,r29,MUX_STREAM_SCRATCH_STATE
    ldi r18,1
    std Y+4,r18
    std Y+MUX_STREAM_TOTAL,r16
    std Y+MUX_STREAM_TOTAL+1,r17
    ldi r18,255
    std Y+MUX_STREAM_MISSING,r18
    clr r6
    clr r7
    ldi r18,lo8(1571)
    mov r8,r18
    ldi r18,hi8(1571)
    mov r9,r18
    ldi r17,19
.Lmux_stream_seed_chunk:
    ldi r16,64
    tst r9
    brne .Lmux_stream_seed_length
    cp r8,r16
    brsh .Lmux_stream_seed_length
    mov r16,r8
.Lmux_stream_seed_length:
    movw r26,r14
    mov r18,r16
.Lmux_stream_seed_byte:
    st X+,r17
    subi r17,lo8(-53)
    dec r18
    brne .Lmux_stream_seed_byte
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL
    add r22,r6
    adc r23,r7
    movw r20,r14
    mov r18,r16
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR SPY_MUX_STREAM_CACHE
    add r22,r6
    adc r23,r7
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
    brne .Lmux_stream_seed_chunk
    clr r2
    clr r6
    clr r7
    clr r8
    clr r9
.Lmux_stream_prefill_row:
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_EQ .Lmux_stream_init_done
    MUX_PLAN_PTR SPY_MUX_STREAM_LENGTHS
    add r22,r2
    adc r23,r1
    call SpiRamReadU8
    mov r4,r24
    tst r4
    breq .Lmux_stream_prefill_next
    movw r16,r6
    add r16,r4
    adc r17,r1
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r18,r16
    cpc r19,r17
    brlo .Lmux_stream_init_done
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS
    add r22,r8
    adc r23,r9
    movw r20,r14
    mov r18,r4
    clr r19
    call SpiRamReadInto
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL
    add r22,r6
    adc r23,r7
    movw r20,r14
    mov r18,r4
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR SPY_MUX_STREAM_CACHE
    add r22,r6
    adc r23,r7
    movw r20,r14
    mov r18,r4
    clr r19
    call SpiRamWriteFrom
    MUX_PLAN_PTR SPY_MUX_STREAM_POINTERS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    movw r20,r6
    call SpiRamWriteU16
    movw r6,r16
.Lmux_stream_prefill_next:
    add r8,r4
    adc r9,r1
    inc r2
    rjmp .Lmux_stream_prefill_row
.Lmux_stream_init_done:
    SPARSE_PTR r28,r29,MUX_STREAM_SCRATCH_STATE
    std Y+MUX_STREAM_NEXT,r2
    std Y+MUX_STREAM_CURSOR,r6
    std Y+MUX_STREAM_CURSOR+1,r7
    std Y+MUX_STREAM_INITIAL,r6
    std Y+MUX_STREAM_INITIAL+1,r7
    MUX_PLAN_PTR SPY_MUX_STREAM_STATE
    SPARSE_PTR r20,r21,MUX_STREAM_SCRATCH_STATE
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
.global spy_mux_stream_init_publish
spy_mux_stream_init_publish:
    ldi r18,'M'
    st Y,r18
    ldi r18,'C'
    std Y+1,r18
    ldi r18,'S'
    std Y+2,r18
    ldi r18,'T'
    std Y+3,r18
    MUX_PLAN_PTR SPY_MUX_STREAM_STATE
    SPARSE_PTR r20,r21,MUX_STREAM_SCRATCH_STATE
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    movw r22,r6
    clr r24
    SPARSE_LEAVE
.Lmux_stream_init_bad:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
