/* One native streaming-credit row from a stable initialized MFGS snapshot.
 * r25:r24=278-byte workspace, r22=y0..239. Preserve BG64 at192 and r2-r17/Y.
 * Return r24=status0, r22=20..35 refill bytes, r23=0. Outputs: FG mask128,
 * refill132, MUXR header168. Status1 invalid call/state; status2 missing FG.
 * Fixed unused slots echo the simulated destination byte. Complete future
 * rows are reserved contiguously, including partial rows, and current/future
 * live rows cannot be overwritten. SPI holds all simulation state/cache.
 * Caller owns SPI, blanks scanout and keeps source inputs stable. No deadline
 * for active production or game scheduling is established by this cold pass.
 */
#include "sparse_config.h"
#include "mux_stream_plan.h"
.section .text.spy_mux_stream_row,"ax",@progbits
.global spy_mux_stream_row
spy_mux_stream_row:
    cpi r22,240
    brlo .Lmux_stream_row_argument
    ldi r24,1
    clr r22
    clr r23
    ret
.Lmux_stream_row_argument:
    SPARSE_ENTER
    mov r2,r22
    MUX_PLAN_PTR SPY_MUX_STREAM_STATE
    SPARSE_PTR r20,r21,MUX_STREAM_SCRATCH_STATE
    ldi r18,32
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r28,r29,MUX_STREAM_SCRATCH_STATE
.macro MUX_STREAM_ROW_EXPECT offset,value
    ldd r18,Y+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lmux_stream_row_bad
.endm
    MUX_STREAM_ROW_EXPECT 0,'M'
    MUX_STREAM_ROW_EXPECT 1,'C'
    MUX_STREAM_ROW_EXPECT 2,'S'
    MUX_STREAM_ROW_EXPECT 3,'T'
    MUX_STREAM_ROW_EXPECT 4,1
    ldd r18,Y+MUX_STREAM_Y
    cp r18,r2
    SPARSE_FAR_NE .Lmux_stream_row_bad
    ldd r3,Y+MUX_STREAM_NEXT
    ldd r4,Y+MUX_STREAM_PENDING
    ldd r5,Y+MUX_STREAM_FILLED
    ldd r6,Y+MUX_STREAM_CURSOR
    ldd r7,Y+MUX_STREAM_CURSOR+1
    ldd r8,Y+MUX_STREAM_NEW
    ldd r9,Y+MUX_STREAM_NEW+1
    ldi r18,241
    cp r3,r18
    SPARSE_FAR_HS .Lmux_stream_row_bad
    ldi r18,2
    cp r4,r18
    SPARSE_FAR_HS .Lmux_stream_row_bad
    ldi r18,65
    cp r5,r18
    SPARSE_FAR_HS .Lmux_stream_row_bad
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r18,r6
    cpc r19,r7
    SPARSE_FAR_HS .Lmux_stream_row_cursor_ok
    rjmp .Lmux_stream_row_bad
.Lmux_stream_row_cursor_ok:
    MUX_PLAN_PTR SPY_MUX_STREAM_LENGTHS
    add r22,r2
    adc r23,r1
    call SpiRamReadU8
    mov r12,r24
    tst r12
    breq .Lmux_stream_row_bg
    cp r2,r3
    SPARSE_FAR_HS .Lmux_stream_row_missing
    MUX_PLAN_PTR SPY_MUX_STREAM_POINTERS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    movw r18,r24
    add r18,r12
    adc r19,r1
    ldi r20,lo8(SPY_MUX_CACHE_BYTES)
    ldi r21,hi8(SPY_MUX_CACHE_BYTES)
    cp r20,r18
    cpc r21,r19
    SPARSE_FAR_HS .Lmux_stream_row_pointer_ok
    rjmp .Lmux_stream_row_bad
.Lmux_stream_row_bg:
    clr r24
    clr r25
.Lmux_stream_row_pointer_ok:
    subi r24,lo8(-(SPY_MUX_CACHE_BASE))
    sbci r25,hi8(-(SPY_MUX_CACHE_BASE))
    SPARSE_PTR r28,r29,168
    st Y,r24
    std Y+1,r25
    rcall .Lmux_stream_target_length
    tst r4
    breq .Lmux_stream_row_not_pending
    tst r17
    SPARSE_FAR_EQ .Lmux_stream_row_bad
    cp r5,r17
    SPARSE_FAR_HS .Lmux_stream_row_bad
    rjmp .Lmux_stream_row_destination
.Lmux_stream_row_not_pending:
    tst r5
    SPARSE_FAR_NE .Lmux_stream_row_bad
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r6,r18
    cpc r7,r19
    breq .Lmux_stream_row_wrap
    tst r17
    breq .Lmux_stream_row_destination
    movw r18,r6
    add r18,r17
    adc r19,r1
    ldi r20,lo8(SPY_MUX_CACHE_BYTES)
    ldi r21,hi8(SPY_MUX_CACHE_BYTES)
    cp r20,r18
    cpc r21,r19
    brsh .Lmux_stream_row_destination
.Lmux_stream_row_wrap:
    clr r6
    clr r7
.Lmux_stream_row_destination:
    movw r10,r6
    movw r18,r6
    subi r18,lo8(-(SPY_MUX_CACHE_BASE))
    sbci r19,hi8(-(SPY_MUX_CACHE_BASE))
    std Y+6,r18
    std Y+7,r19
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
    ldi r20,20
    ldi r21,4
    ldi r22,0x54
.Lmux_stream_row_mask_byte:
    ld r18,Z+
    std Y+2,r18
    adiw r28,1
    and r18,r22
    ldi r22,0x55
    ldi r19,8
.Lmux_stream_row_mask_bit:
    lsr r18
    adc r20,r1
    dec r19
    brne .Lmux_stream_row_mask_bit
    dec r21
    brne .Lmux_stream_row_mask_byte
    mov r12,r20
    MUX_PLAN_PTR SPY_MUX_STREAM_CACHE
    add r22,r10
    adc r23,r11
    SPARSE_PTR r20,r21,132
    mov r18,r12
    clr r19
    call SpiRamReadInto
    tst r4
    breq .Lmux_stream_row_slots
    rcall .Lmux_stream_load_target
.Lmux_stream_row_slots:
    clr r13
    clr r16
.Lmux_stream_row_slot:
    tst r13
    SPARSE_FAR_NE .Lmux_stream_row_slot_done
    tst r4
    SPARSE_FAR_NE .Lmux_stream_row_produce
    tst r17
    SPARSE_FAR_EQ .Lmux_stream_row_stop
    movw r18,r6
    add r18,r17
    adc r19,r1
    ldi r20,lo8(SPY_MUX_CACHE_BYTES)
    ldi r21,hi8(SPY_MUX_CACHE_BYTES)
    cp r20,r18
    cpc r21,r19
    SPARSE_FAR_HS .Lmux_stream_row_capacity_ok
    rjmp .Lmux_stream_row_stop
.Lmux_stream_row_capacity_ok:
    movw r24,r14
    movw r22,r6
    mov r20,r17
    mov r18,r2
    mov r19,r3
    call spy_mux_stream_overlaps
    tst r24
    SPARSE_FAR_NE .Lmux_stream_row_stop
    MUX_PLAN_PTR SPY_MUX_STREAM_POINTERS
    mov r18,r3
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    movw r20,r6
    call SpiRamWriteU16
    ldi r18,1
    mov r4,r18
    clr r5
    rcall .Lmux_stream_load_target
.Lmux_stream_row_produce:
    movw r30,r14
    add r30,r5
    adc r31,r1
    ld r20,Z
    SPARSE_PTR r30,r31,132
    add r30,r16
    adc r31,r1
    st Z,r20
    inc r5
    ldi r18,1
    add r6,r18
    adc r7,r1
    add r8,r18
    adc r9,r1
    cp r5,r17
    brne .Lmux_stream_row_slot_done
    clr r4
    clr r5
    rcall .Lmux_stream_advance_target
    rjmp .Lmux_stream_row_slot_done
.Lmux_stream_row_stop:
    ldi r18,1
    mov r13,r18
.Lmux_stream_row_slot_done:
    inc r16
    cp r16,r12
    SPARSE_FAR_NE .Lmux_stream_row_slot
    /* Echo and real bytes commit together. No slot reads a byte previously
     * changed in this row, so this is identical to bytewise cache simulation.
     */
    MUX_PLAN_PTR SPY_MUX_STREAM_CACHE
    add r22,r10
    adc r23,r11
    SPARSE_PTR r20,r21,132
    mov r18,r12
    clr r19
    call SpiRamWriteFrom
    SPARSE_PTR r28,r29,MUX_STREAM_SCRATCH_STATE
    inc r2
    std Y+MUX_STREAM_Y,r2
    std Y+MUX_STREAM_NEXT,r3
    std Y+MUX_STREAM_PENDING,r4
    std Y+MUX_STREAM_FILLED,r5
    std Y+MUX_STREAM_CURSOR,r6
    std Y+MUX_STREAM_CURSOR+1,r7
    std Y+MUX_STREAM_NEW,r8
    std Y+MUX_STREAM_NEW+1,r9
    ldi r18,240
    cp r2,r18
    brne .Lmux_stream_row_commit
    cp r3,r18
    SPARSE_FAR_NE .Lmux_stream_row_bad
    tst r4
    SPARSE_FAR_NE .Lmux_stream_row_bad
    ldd r18,Y+MUX_STREAM_INITIAL
    ldd r19,Y+MUX_STREAM_INITIAL+1
    add r18,r8
    adc r19,r9
    ldd r20,Y+MUX_STREAM_TOTAL
    ldd r21,Y+MUX_STREAM_TOTAL+1
    cp r18,r20
    cpc r19,r21
    SPARSE_FAR_NE .Lmux_stream_row_bad
.Lmux_stream_row_commit:
    rcall .Lmux_stream_store_state
    mov r22,r12
    clr r23
    clr r24
    SPARSE_LEAVE
.Lmux_stream_row_missing:
    SPARSE_PTR r28,r29,MUX_STREAM_SCRATCH_STATE
    std Y+MUX_STREAM_MISSING,r2
    rcall .Lmux_stream_store_state
    ldi r24,2
    clr r22
    clr r23
    SPARSE_LEAVE
.Lmux_stream_row_bad:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
.Lmux_stream_store_state:
    MUX_PLAN_PTR SPY_MUX_STREAM_STATE
    SPARSE_PTR r20,r21,MUX_STREAM_SCRATCH_STATE
    ldi r18,32
    clr r19
    call SpiRamWriteFrom
    ret
.Lmux_stream_advance_target:
    inc r3
    rcall .Lmux_stream_target_length
    tst r17
    brne .Lmux_stream_target_done
    ldi r18,240
    cp r3,r18
    brlo .Lmux_stream_advance_target
.Lmux_stream_target_done:
    ret
.Lmux_stream_target_length:
    clr r17
    ldi r18,240
    cp r3,r18
    breq .Lmux_stream_target_return
    MUX_PLAN_PTR SPY_MUX_STREAM_LENGTHS
    add r22,r3
    adc r23,r1
    call SpiRamReadU8
    mov r17,r24
.Lmux_stream_target_return:
    ret
.Lmux_stream_load_target:
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_OFFSETS
    mov r18,r3
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    movw r18,r24
    MUX_PLAN_PTR SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS
    add r22,r18
    adc r23,r19
    movw r20,r14
    mov r18,r17
    clr r19
    call SpiRamReadInto
    ret

/* Check allocation [cursor,cursor+length) against live rows y..next-1.
 * r25:r24 workspace, r23:r22 cursor, r20 length, r18 y, r19 next.
 * Return r24=1 on overlap,0 otherwise; preserve r2-r17/Y/r1=0. Future and
 * current rows both remain protected until the next row advances y.
 */
.section .text.spy_mux_stream_overlaps,"ax",@progbits
.global spy_mux_stream_overlaps
spy_mux_stream_overlaps:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r19
    mov r4,r20
    movw r6,r22
    movw r8,r22
    add r8,r4
    adc r9,r1
.Lmux_stream_overlap_row:
    cp r2,r3
    breq .Lmux_stream_no_overlap
    MUX_PLAN_PTR SPY_MUX_STREAM_LENGTHS
    add r22,r2
    adc r23,r1
    call SpiRamReadU8
    mov r5,r24
    tst r5
    breq .Lmux_stream_overlap_next
    MUX_PLAN_PTR SPY_MUX_STREAM_POINTERS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    movw r10,r24
    movw r12,r24
    add r12,r5
    adc r13,r1
    cp r6,r12
    cpc r7,r13
    brsh .Lmux_stream_overlap_next
    cp r10,r8
    cpc r11,r9
    brsh .Lmux_stream_overlap_next
    ldi r24,1
    SPARSE_LEAVE
.Lmux_stream_overlap_next:
    inc r2
    rjmp .Lmux_stream_overlap_row
.Lmux_stream_no_overlap:
    clr r24
    SPARSE_LEAVE
