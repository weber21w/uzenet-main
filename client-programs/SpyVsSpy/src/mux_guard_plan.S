/* Convert a completed immutable MUXR2 plan to isolated zero-guard refills.
 * r25:r24=278 scratch. status r24=0,2 streaming (no writes),1 malformed.
 * Preserve r2-r17/Y/r1=0. Own blanked SPI; input is a native complete plan.
 * FG pixels/pointers stay unchanged. Every refill writes zero at cache+1536,
 * in the existing35-byte guard, never into FG storage. Header55=1 identifies
 * this protocol, header56..57 records allocated FG bytes for later appends.
 * This is cold preparation, not a live publication/deadline qualification.
 */
#include "sparse_config.h"
#include "mux_plan.h"
.section .text.spy_mux_guard_plan,"ax",@progbits
.global spy_mux_guard_plan
spy_mux_guard_plan:
    SPARSE_ENTER
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r30,r14
.macro GUARD_EXPECT offset,value
    ldd r18,Z+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lguard_bad
.endm
    GUARD_EXPECT 0,'M'
    GUARD_EXPECT 1,'U'
    GUARD_EXPECT 2,'X'
    GUARD_EXPECT 3,'R'
    GUARD_EXPECT 4,2
    GUARD_EXPECT 8,240
    GUARD_EXPECT 9,0
    GUARD_EXPECT 10,92
    GUARD_EXPECT 11,0
    GUARD_EXPECT 12,0
    GUARD_EXPECT 13,6
    GUARD_EXPECT 14,0
    GUARD_EXPECT 15,4
    ldd r18,Z+54
    cpi r18,1
    SPARSE_FAR_EQ .Lguard_stream
    tst r18
    SPARSE_FAR_NE .Lguard_bad
    ldd r18,Z+55
    cpi r18,1
    SPARSE_FAR_EQ .Lguard_success
    tst r18
    SPARSE_FAR_NE .Lguard_bad
    MUX_PLAN_PTR SPY_MUX_DICT_BASE
    movw r20,r14
    ldi r18,16
    clr r19
    call SpiRamReadInto
    movw r30,r14
    GUARD_EXPECT 0,'M'
    GUARD_EXPECT 1,'C'
    GUARD_EXPECT 2,'D'
    GUARD_EXPECT 3,'I'
    GUARD_EXPECT 4,1
    ldd r12,Z+6
    ldd r13,Z+7
    mov r18,r12
    andi r18,3
    SPARSE_FAR_NE .Lguard_bad
    ldi r18,lo8(SPY_MUX_CACHE_BYTES)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES)
    cp r18,r12
    cpc r19,r13
    SPARSE_FAR_HS .Lguard_capacity_ok
    rjmp .Lguard_bad
.Lguard_capacity_ok:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    clr r20
    call SpiRamWriteU8
    movw r30,r14
    ldi r18,35
.Lguard_clear:
    st Z+,r1
    dec r18
    brne .Lguard_clear
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL+SPY_MUX_CACHE_BYTES)
    movw r20,r14
    ldi r18,35
    clr r19
    call SpiRamWriteFrom
    ldi r18,lo8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r10,r18
    ldi r18,hi8(SPY_MUX_PLAN_BASE+SPY_MUX_RECORDS)
    mov r11,r18
    clr r2
.Lguard_row:
    movw r22,r10
    ldi r24,1
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamReadInto
    movw r30,r14
    ldd r6,Z+2
    ldd r7,Z+3
    ldd r8,Z+4
    ldd r9,Z+5
    std Z+6,r1
    ldi r18,hi8(SPY_MUX_CACHE_BASE+SPY_MUX_CACHE_BYTES)
    std Z+7,r18
    SPARSE_PTR r26,r27,8
    clr r5
.Lguard_cell:
    lsr r9
    ror r8
    ror r7
    ror r6
    brcc .Lguard_skip
    tst r5
    breq .Lguard_skip
    sbrc r5,0
    rjmp .Lguard_skip
    st X+,r1
    adiw r26,1
    rjmp .Lguard_next
.Lguard_skip:
    adiw r26,2
    sbrs r5,0
    rjmp .Lguard_next
    st X+,r1
.Lguard_next:
    inc r5
    ldi r18,32
    cp r5,r18
    brlo .Lguard_cell
    .rept 4
    st X+,r1
    .endr
    movw r22,r10
    ldi r24,1
    movw r20,r14
    ldi r18,92
    clr r19
    call SpiRamWriteFrom
    ldi r18,92
    add r10,r18
    adc r11,r1
    inc r2
    ldi r18,240
    cp r2,r18
    brlo .Lguard_row
    movw r30,r14
    ldi r18,1
    st Z+,r18
    st Z+,r12
    st Z,r13
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+55)
    movw r20,r14
    ldi r18,3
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
.global spy_mux_guard_plan_publish
spy_mux_guard_plan_publish:
    MUX_PLAN_PTR SPY_MUX_PLAN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
.Lguard_success:
    clr r24
    SPARSE_LEAVE
.Lguard_stream:
    ldi r24,2
    SPARSE_LEAVE
.Lguard_bad:
    ldi r24,1
    SPARSE_LEAVE
