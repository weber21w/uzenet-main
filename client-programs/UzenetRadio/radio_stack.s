/* AVR-GCC -mcall-prologues ABI, with interruptible PUSH/POP frame allocation.
 * Keep the 18 two-byte register entries at the compiler's expected offsets.
 * Never write SPH/SPL or SREG: an HSync interrupt may arrive at any instruction.
 */
#include <avr/io.h>
.section .text.__prologue_saves__,"ax",@progbits
.global __prologue_saves__
.type __prologue_saves__, @function
__prologue_saves__:
.irp reg,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\reg
.endr
    sbiw r26,0
    breq 2f
1:
    push r0
    sbiw r26,1
    brne 1b
2:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ijmp
.size __prologue_saves__,.-__prologue_saves__

.section .text.__epilogue_restores__,"ax",@progbits
.global __epilogue_restores__
.type __epilogue_restores__, @function
__epilogue_restores__:
/* GCC jumps to +2*(18-saved_registers). Dispatch to straight POP sequences
 * so UART/parser calls do not pay a loop for every saved register. */
.irp count,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0
    rjmp .Lrestore_\count
.endr
.Ldrop_frame:
    in r26,_SFR_IO_ADDR(SPL)
    in r27,_SFR_IO_ADDR(SPH)
    sub r28,r26
    sbc r29,r27
    breq 2f
1:
    pop r0
    sbiw r28,1
    brne 1b
2:
    ijmp

.macro RADIO_RESTORE count
.Lrestore_\count:
    ldi r30,lo8(pm(.Lpop_\count))
    ldi r31,hi8(pm(.Lpop_\count))
    rjmp .Ldrop_frame
.Lpop_\count:
    .if \count > 0
    pop r29
    .endif
    .if \count > 1
    pop r28
    .endif
    .if \count > 2
    pop r17
    .endif
    .if \count > 3
    pop r16
    .endif
    .if \count > 4
    pop r15
    .endif
    .if \count > 5
    pop r14
    .endif
    .if \count > 6
    pop r13
    .endif
    .if \count > 7
    pop r12
    .endif
    .if \count > 8
    pop r11
    .endif
    .if \count > 9
    pop r10
    .endif
    .if \count > 10
    pop r9
    .endif
    .if \count > 11
    pop r8
    .endif
    .if \count > 12
    pop r7
    .endif
    .if \count > 13
    pop r6
    .endif
    .if \count > 14
    pop r5
    .endif
    .if \count > 15
    pop r4
    .endif
    .if \count > 16
    pop r3
    .endif
    .if \count > 17
    pop r2
    .endif
    ret
.endm
.irp count,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0
    RADIO_RESTORE \count
.endr
.size __epilogue_restores__,.-__epilogue_restores__
