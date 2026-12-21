#include <avr/io.h>

/* Continuations for GCC's shared prologues, after it computes the new Y.
 * Each PUSH/POP commits the whole stack pointer in a single instruction.
 * The game has less than 256 bytes available for the entire stack. */
.section .text.SfaStackGrow,"ax",@progbits
.global SfaStackGrow, SfaStackShrink
SfaStackGrow:
    in r0,_SFR_IO_ADDR(SPL)
    sub r0,r28
    breq 2f
1:  push r1
    dec r0
    brne 1b
2:  ijmp

SfaStackShrink:
    in r0,_SFR_IO_ADDR(SPL)
    sub r28,r0
1:  pop r0
    dec r28
    brne 1b
    movw r28,r26
    ret

.section .text.exit,"ax",@progbits
.global exit, _exit
exit:
_exit:
    rjmp .
