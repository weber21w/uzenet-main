/* Share source-ABI stack traffic without borrowing any input/low register or
 * changing SREG. Temporarily use r1 for the inner return PC, then load zero
 * through a saved r18 without flag changes. No SRAM initialization dependency.
 * This is AVR call handling, never 6502 dispatch.
 * The caller's return PC stays beneath the saved registers. The production
 * graph only reads its fixed r15:r14 context, as audited by the builder, so
 * that pair need not be saved by implicit-context entries.
 */
.section .text.spy_compact_source_enter,"ax",@progbits
.global spy_compact_source_enter
spy_compact_source_enter:
    pop r0
    pop r1
    push r12
    push r13
#ifndef SPY_IMPLICIT_SOURCE_CONTEXT
    push r14
    push r15
#endif
    .irp n,16,17,28,29
    push r\n
    .endr
#ifdef SPY_IMPLICIT_SOURCE_CONTEXT
    movw r24,r14
#else
    movw r14,r24
#endif
    push r1
    push r0
    push r18
    ldi r18,0
    mov r1,r18
    pop r18
    ret
.section .text.spy_compact_source_leave,"ax",@progbits
.global spy_compact_source_leave
spy_compact_source_leave:
    .irp n,29,28,17,16
    pop r\n
    .endr
#ifndef SPY_IMPLICIT_SOURCE_CONTEXT
    pop r15
    pop r14
#endif
    pop r13
    pop r12
    ret
