/* Cold exact-row sharing with last-use-aware streaming. All data and alias
 * metadata are SPI, instructions remain AVR resident. Same field ABI and
 * stable blanked ownership as the existing complete retained planner.
 */
#include "sparse_config.h"
#include "mux_unique_stream.h"
.macro UNIQUE_PTR base,index
    MUX_PLAN_PTR \base
    add r22,\index
    adc r23,r1
    adc r24,r1
.endm
.macro UNIQUE_OFFSET index
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_OFFSETS)
    mov r18,\index
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
.endm
.section .text.spy_mux_unique_aliases,"ax",@progbits
.global spy_mux_unique_aliases
spy_mux_unique_aliases:
    SPARSE_ENTER
    clr r2
    clr r12
    clr r13
.Lunique_alias_row:
    UNIQUE_PTR SPY_MUX_STREAM_LENGTHS,r2
    call SpiRamReadU8
    mov r4,r24
    mov r6,r2
    tst r4
    SPARSE_FAR_EQ .Lunique_alias_store
    UNIQUE_OFFSET r2
    call SpiRamReadU16
    movw r8,r24
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS)
    add r22,r8
    adc r23,r9
    adc r24,r1
    movw r20,r14
    mov r18,r4
    clr r19
    call SpiRamReadInto
    clr r3
.Lunique_candidate:
    cp r3,r2
    breq .Lunique_new
    UNIQUE_PTR SPY_MUX_UNIQUE_OWNER,r3
    call SpiRamReadU8
    cp r24,r3
    brne .Lunique_candidate_next
    UNIQUE_PTR SPY_MUX_STREAM_LENGTHS,r3
    call SpiRamReadU8
    cp r24,r4
    brne .Lunique_candidate_next
    UNIQUE_OFFSET r3
    call SpiRamReadU16
    movw r10,r24
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS)
    add r22,r10
    adc r23,r11
    adc r24,r1
    SPARSE_PTR r20,r21,64
    mov r18,r4
    clr r19
    call SpiRamReadInto
    movw r26,r14
    SPARSE_PTR r30,r31,64
    mov r5,r4
.Lunique_compare:
    ld r18,X+
    ld r19,Z+
    cp r18,r19
    brne .Lunique_candidate_next
    dec r5
    brne .Lunique_compare
    mov r6,r3
    rjmp .Lunique_alias_store
.Lunique_candidate_next:
    inc r3
    rjmp .Lunique_candidate
.Lunique_new:
    add r12,r4
    adc r13,r1
.Lunique_alias_store:
    UNIQUE_PTR SPY_MUX_UNIQUE_OWNER,r2
    mov r20,r6
    call SpiRamWriteU8
    UNIQUE_PTR SPY_MUX_UNIQUE_LAST,r6
    mov r20,r2
    call SpiRamWriteU8
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lunique_alias_row
    MUX_PLAN_PTR SPY_MUX_UNIQUE_TOTAL
    movw r20,r12
    call SpiRamWriteU16
    clr r24
    SPARSE_LEAVE
.section .text.spy_mux_unique_init,"ax",@progbits
.global spy_mux_unique_init
spy_mux_unique_init:
    SPARSE_ENTER
    call spy_mux_stream_init
    tst r24
    brne .Lunique_init_return
    movw r24,r14
    call spy_mux_unique_aliases
    movw r24,r14
    call spy_mux_unique_init_core
    tst r24
    brne .Lunique_init_return
    movw r6,r22
    MUX_PLAN_PTR SPY_MUX_UNIQUE_TOTAL
    call SpiRamReadU16
    movw r20,r24
    MUX_PLAN_PTR (SPY_MUX_STREAM_STATE+MUX_STREAM_TOTAL)
    call SpiRamWriteU16
    movw r22,r6
    clr r24
.Lunique_init_return:
    SPARSE_LEAVE
/* Only first occurrences are preload/stream targets. */
.section .text.spy_mux_unique_target_length,"ax",@progbits
.global spy_mux_unique_target_length
spy_mux_unique_target_length:
    push r16
    mov r16,r22
    subi r16,lo8(SPY_MUX_STREAM_LENGTHS)
    UNIQUE_PTR SPY_MUX_UNIQUE_OWNER,r16
    call SpiRamReadU8
    cp r24,r16
    brne .Lunique_alias_length
    UNIQUE_PTR SPY_MUX_STREAM_LENGTHS,r16
    call SpiRamReadU8
    pop r16
    ret
.Lunique_alias_length:
    clr r24
    pop r16
    ret
.section .text.spy_mux_unique_pointer,"ax",@progbits
.global spy_mux_unique_pointer
spy_mux_unique_pointer:
    push r16
    push r17
    movw r16,r22
    subi r16,lo8(SPY_MUX_STREAM_POINTERS)
    sbci r17,hi8(SPY_MUX_STREAM_POINTERS)
    lsr r17
    ror r16
    UNIQUE_PTR SPY_MUX_UNIQUE_OWNER,r16
    call SpiRamReadU8
    mov r18,r24
    clr r19
    lsl r18
    rol r19
    MUX_PLAN_PTR SPY_MUX_STREAM_POINTERS
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    pop r17
    pop r16
    ret
/* Parameter-preserving read hook for the reused initializer's payload read. */
.section .text.spy_mux_unique_prefill_read,"ax",@progbits
.global spy_mux_unique_prefill_read
spy_mux_unique_prefill_read:
    push r18
    push r19
    push r20
    push r21
    cpi r24,1
    brne .Lunique_prefill_forward
    ldi r18,lo8(SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS)
    ldi r19,hi8(SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS)
    cp r22,r18
    cpc r23,r19
    brlo .Lunique_prefill_forward
    UNIQUE_OFFSET r2
    call SpiRamReadU16
    movw r18,r24
    MUX_PLAN_PTR (SPY_MUX_FG_BASE+SPY_MUX_FG_PIXELS)
    add r22,r18
    adc r23,r19
    adc r24,r1
.Lunique_prefill_forward:
    pop r21
    pop r20
    pop r19
    pop r18
    jmp SpiRamReadInto
.section .text.spy_mux_unique_overlaps,"ax",@progbits
.global spy_mux_unique_overlaps
spy_mux_unique_overlaps:
    SPARSE_ENTER
    mov r5,r18
    mov r3,r19
    mov r4,r20
    movw r6,r22
    movw r8,r22
    add r8,r4
    adc r9,r1
    clr r2
.Lunique_overlap:
    cp r2,r3
    SPARSE_FAR_EQ .Lunique_free
    UNIQUE_PTR SPY_MUX_UNIQUE_OWNER,r2
    call SpiRamReadU8
    cp r24,r2
    brne .Lunique_overlap_next
    UNIQUE_PTR SPY_MUX_UNIQUE_LAST,r2
    call SpiRamReadU8
    cp r24,r5
    brlo .Lunique_overlap_next
    UNIQUE_PTR SPY_MUX_STREAM_LENGTHS,r2
    call SpiRamReadU8
    mov r10,r24
    tst r10
    breq .Lunique_overlap_next
    MUX_PLAN_PTR SPY_MUX_STREAM_POINTERS
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    call SpiRamReadU16
    movw r12,r24
    add r12,r10
    adc r13,r1
    cp r6,r12
    cpc r7,r13
    brsh .Lunique_overlap_next
    cp r24,r8
    cpc r25,r9
    brsh .Lunique_overlap_next
    ldi r24,1
    SPARSE_LEAVE
.Lunique_overlap_next:
    inc r2
    rjmp .Lunique_overlap
.Lunique_free:
    clr r24
    SPARSE_LEAVE
