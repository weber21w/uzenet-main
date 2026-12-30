/* GCC -mcall-prologues ABI, with interrupt-safe hardware stack updates.
 * Keep the first eighteen save/restore instructions at their ABI offsets:
 * GCC jumps into these sequences according to the saved-register count.
 * Only PUSH/POP change SP. There are no split SP writes, SREG writes or CLI.
 * Foreground video/audio interrupts can run after every instruction.
 */
#include <avr/io.h>

.section .text.__prologue_saves__,"ax",@progbits
.global __prologue_saves__
.type __prologue_saves__,@function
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
    /* X is the local-byte count, Z the body address. Preserve both. */
    movw r28,r26
    sbiw r28,0
    breq .Lstack_allocated
.Lstack_allocate:
    push r1
    sbiw r28,1
    brne .Lstack_allocate
.Lstack_allocated:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ijmp
.size __prologue_saves__,.-__prologue_saves__

.section .text.__epilogue_restores__,"ax",@progbits
.global __epilogue_restores__
.type __epilogue_restores__,@function
__epilogue_restores__:
    ldd r2,Y+18
    ldd r3,Y+17
    ldd r4,Y+16
    ldd r5,Y+15
    ldd r6,Y+14
    ldd r7,Y+13
    ldd r8,Y+12
    ldd r9,Y+11
    ldd r10,Y+10
    ldd r11,Y+9
    ldd r12,Y+8
    ldd r13,Y+7
    ldd r14,Y+6
    ldd r15,Y+5
    ldd r16,Y+4
    ldd r17,Y+3
    ldd r26,Y+2
    ldd r27,Y+1
    /* Caller has advanced Y past locals; r30 is the saved-register count.
     * Compute the remaining stack distance once, then use atomic POPs in
     * eight-byte batches. Preserve return r18..25 and the private r31 ABI.
     * An interrupt restores SP before either foreground IN can resume. */
    add r28,r30
    adc r29,r1
    in r0,_SFR_IO_ADDR(SPL)
    in r30,_SFR_IO_ADDR(SPH)
    sub r28,r0
    sbc r29,r30
.Lstack_release:
    sbiw r28,8
    brcs .Lstack_tail
    .rept 8
    pop r0
    .endr
    rjmp .Lstack_release
.Lstack_tail:
    adiw r28,8
    breq .Lstack_released
.Lstack_tail_byte:
    pop r0
    dec r28
    brne .Lstack_tail_byte
.Lstack_released:
    movw r28,r26
    ret
.size __epilogue_restores__,.-__epilogue_restores__

/* CRT's fallback after main returns must not turn off an active video IRQ.
 * The game does not return from main; retain interrupt state if it ever does.
 */
.section .text._exit,"ax",@progbits
.global _exit
.global exit
.type _exit,@function
exit:
_exit:
    rjmp _exit
.size _exit,.-_exit
