/* AVR GCC shared frame helpers, retaining their standard offset-entry ABI.
 * The assembler wrapper gates their CLI just like compiler-generated frames.
 */
#include <avr/io.h>
.section .text.__prologue_saves__
.global __prologue_saves__
__prologue_saves__:
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    in r28, _SFR_IO_ADDR(SPL)
    in r29, _SFR_IO_ADDR(SPH)
    sub r28, r26
    sbc r29, r27
    in r0, _SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH), r29
    out _SFR_IO_ADDR(SREG), r0
    out _SFR_IO_ADDR(SPL), r28
    ijmp
.section .text.__epilogue_restores__
.global __epilogue_restores__
__epilogue_restores__:
    ldd r2, Y+18
    ldd r3, Y+17
    ldd r4, Y+16
    ldd r5, Y+15
    ldd r6, Y+14
    ldd r7, Y+13
    ldd r8, Y+12
    ldd r9, Y+11
    ldd r10, Y+10
    ldd r11, Y+9
    ldd r12, Y+8
    ldd r13, Y+7
    ldd r14, Y+6
    ldd r15, Y+5
    ldd r16, Y+4
    ldd r17, Y+3
    ldd r26, Y+2
    ldd r27, Y+1
    add r28, r30
    adc r29, r1
    in r0, _SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH), r29
    out _SFR_IO_ADDR(SREG), r0
    out _SFR_IO_ADDR(SPL), r28
    movw r28, r26
    ret
