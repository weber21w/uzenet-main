/* Exact source $909C..$90A5 and $908E..$9097 loop batches. Only take complete
 * nonterminal iterations strictly within the derived quiet-clock budget.
 * Source elapsed clocks, A/X/C/NZ, byte writes and wrap/exit remain unchanged.
 * DMA scratch is private while no source NMI can be recognized in the batch.
 */
#include "timed_world.h"
#include "source_abi.h"
.section .text.spy_fast_oam_copy,"ax",@progbits
.global spy_fast_oam_copy,spy_fast_oam_clear
spy_fast_oam_copy:
    mov r18,r16
    swap r18
    andi r18,15               /* floor(quiet clocks/16). */
    mov r19,r3
    com r19                  /* Leave terminal X=FF iteration unbatched. */
    cp r18,r19
    brlo .Bcopy_count
    mov r18,r19
.Bcopy_count:
    tst r18
    brne .Bcopy_active
    clr r24
    ret
.Bcopy_active:
    push r12
    mov r12,r18
    movw r26,r14
    subi r27,hi8(-0x300)
    add r26,r3
    adc r27,r1
    movw r30,r14
    subi r31,hi8(-0x200)
    add r30,r3
    adc r31,r1
    mov r18,r12
#ifdef SPY_BULK_TRACE
    push r28
    push r29
    ldi r28,lo8(spy_banked_dma_buffer)
    ldi r29,hi8(spy_banked_dma_buffer)
#endif
.Lowned_copy_bytes:
    ld r2,X+
    st Z+,r2
#ifdef SPY_BULK_TRACE
    st Y+,r2
#endif
    dec r18
    brne .Lowned_copy_bytes
#ifdef SPY_BULK_TRACE
    pop r29
    pop r28
#endif
#ifdef SPY_BULK_TRACE
    clr r24
    call spy_bulk_trace
#endif
    add r3,r12
    mov r6,r3
    ldi r18,1
    mov r5,r18
    mov r18,r12
    swap r18                 /* count<=15, exact16 clocks/iteration. */
    andi r18,240
    add r13,r18
    sub r16,r18
    pop r12
    ldi r24,1
    ret

spy_fast_oam_clear:
    /* Source valid loop X is a multiple4. Other X values stay individual. */
    ldi r18,240
    cp r2,r18
    brne .Bclear_none
    mov r18,r3
    andi r18,3
    brne .Bclear_none
    mov r19,r16
    clr r18
.Bclear_budget:
    cpi r19,20
    brlo .Bclear_limit
    subi r19,20
    inc r18
    cpi r18,4                 /* Four records fit the16-byte DMA scratch. */
    brlo .Bclear_budget
.Bclear_limit:
    mov r19,r3
    com r19
    lsr r19
    lsr r19
    cp r18,r19
    brlo .Bclear_count
    mov r18,r19
.Bclear_count:
    tst r18
    brne .Bclear_active
.Bclear_none:
    clr r24
    ret
.Bclear_active:
    push r12
    mov r12,r18
    movw r26,r14
    subi r27,hi8(-0x300)
    add r26,r3
    adc r27,r1
    mov r18,r12
.Lowned_hide_bytes:
    st X,r2
    adiw r26,4
    dec r18
    brne .Lowned_hide_bytes
#ifdef SPY_BULK_TRACE
    ldi r24,1
    call spy_bulk_trace
#endif
    mov r18,r12
    lsl r18
    lsl r18
    add r3,r18
    mov r6,r2                 /* Taken branch returns through LDA #$F0. */
    ldi r18,1
    mov r5,r18
    ldi r18,20
    mul r12,r18
    add r13,r0
    sub r16,r0
    clr r1
    pop r12
    ldi r24,1
    ret
