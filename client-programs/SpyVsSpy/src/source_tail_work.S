/* Batch only spans proven unable to cross a PPU line/event boundary.
 * r13=pending CPU clocks, r16=quiet budget (0..112); preserved by the native
 * helper ABI and saved separately by NMI entry. Original bus accesses and
 * instruction-end eligibility always flush first. No supplied frame deadline.
 */
#include "timed_world.h"
#include "source_abi.h"
.section .text.spy_fast_instruction,"ax",@progbits
.global spy_fast_instruction
spy_fast_instruction:
    sub r20,r11
    clr r11
    add r13,r20
    sub r16,r20
    brcs .Lfast_work_flush
    tst r16
    breq .Lfast_work_flush
    clr r24
    ret
.Lfast_work_flush:
    mov r20,r13
    clr r13
    lds r18,SPY_TIMED_NMI_CONTEXT+2
    tst r18
    breq .Lfast_work_foreground
    mov r22,r20
    clr r23
    call spy_source_clock_advance
    rjmp .Lfast_work_clocked
.Lfast_work_foreground:
    clr r22
    clr r23
    call spy_work_instruction
.Lfast_work_clocked:
    tst r24
    brne .Lfast_work_return
    /* Stable phase only: dirty/render transitions and IRQ edge/ack latches
     * require the exact original single-instruction event path. */
    clr r16
    lds r18,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_ACK
    lds r19,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_DIRTY
    or r18,r19
    brne .Lfast_work_return
    lds r18,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_LINE
    lds r19,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_PREV_LINE
    cp r18,r19
    brne .Lfast_work_return
    lds r18,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_NEED
    lds r19,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_PREV_NEED
    cp r18,r19
    brne .Lfast_work_return
    lds r18,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_DOT
    lds r19,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_DOT+1
    mov r22,r18
    or r22,r19
    brne .Lfast_work_distance
    lds r22,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_SCANLINE
    lds r23,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_SCANLINE+1
    cpi r22,255
    brne .Lfast_work_vblank
    cpi r23,255
    breq .Lfast_work_return
.Lfast_work_vblank:
    cpi r22,241
    brne .Lfast_work_distance
    tst r23
    breq .Lfast_work_return
.Lfast_work_distance:
    /* Ordinary scanlines may cross two lines without an edge.224 plus one
     * source instruction still fits the8-bit pending-clock accumulator. */
    lds r22,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_SCANLINE
    lds r23,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_SCANLINE+1
    tst r23
    brne .Lfast_work_small_budget
    cpi r22,239
    brlo .Lfast_work_wide_budget
    cpi r22,242
    brlo .Lfast_work_small_budget
.Lfast_work_wide_budget:
    ldi r16,224
    ret
.Lfast_work_small_budget:
    ldi r22,lo8(338)
    ldi r23,hi8(338)
    sub r22,r18
    sbc r23,r19
    brcs .Lfast_work_return
    ldi r18,171
    mul r22,r18
    mov r19,r1
    mul r23,r18
    add r19,r0
    clr r1
    lsr r19
    mov r16,r19
.Lfast_work_return:
    tst r24
    breq .Ltail_work_good
    jmp spy_owned_source_abort
.Ltail_work_good:
    ret
.section .text.spy_fast_flush,"ax",@progbits
.global spy_fast_flush
spy_fast_flush:
    mov r22,r13
    clr r23
    clr r13
    jmp spy_source_clock_advance
