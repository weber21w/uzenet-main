/* Optional size helpers for generated native AVR sources. No 6502 opcodes
 * are fetched. Source-state address arithmetic is kept instruction-identical
 * in each pooled pointer helper, including every SREG bit.
 *
 * The two data helpers skip an inline native address word at their return PC.
 * Parameters and Z survive; X is already call-clobbered by spy_data_*.
 * This is only for blanked source work, never cycle-timed raster/SPI objects.
 */
.macro COMPACT_FRAME count,first
.section .text.spy_compact_enter_\count,"ax",@progbits
.global spy_compact_enter_\count
spy_compact_enter_\count:
    pop r0
    pop r1
    .if \first == 10
    push r10
    push r11
    .endif
    .if \first <= 12
    push r12
    push r13
    .endif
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
.section .text.spy_compact_leave_\count,"ax",@progbits
.global spy_compact_leave_\count
spy_compact_leave_\count:
    .irp n,29,28,17,16
    pop r\n
    .endr
#ifndef SPY_IMPLICIT_SOURCE_CONTEXT
    pop r15
    pop r14
#endif
    .if \first <= 12
    pop r13
    pop r12
    .endif
    .if \first == 10
    pop r11
    pop r10
    .endif
    ret
.endm
COMPACT_FRAME 6,14
COMPACT_FRAME 10,10

.macro COMPACT_DATA operation
.section .text.spy_compact_data_\operation,"ax",@progbits
.global spy_compact_data_\operation
spy_compact_data_\operation:
    pop r27
    pop r26
    push r30
    push r31
    movw r30,r26
    lsl r30
    rol r31
    lpm r22,Z+
    lpm r23,Z
    adiw r26,1
    pop r31
    pop r30
    push r26
    push r27
    jmp spy_data_\operation
.endm
COMPACT_DATA read
COMPACT_DATA write
