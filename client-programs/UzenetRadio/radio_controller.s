/* Hyperkin controller timing primitives. Interrupts remain enabled throughout.
 * Timer 2 is the kernel's unprescaled, 8-bit audio PWM counter; never alter it.
 * Timer 1 belongs to video and cannot serve as a stable foreground clock.
 */
#include <avr/io.h>
#include "defines.h"

.section .text.radio_controller_wait,"ax",@progbits
.global radio_controller_wait
.type radio_controller_wait, @function
radio_controller_wait:
    /* AVR ABI: cycles in r25:r24. Preserve state across the bounded C task. */
    push r16
    push r28
    push r29
    movw r28, r24
    lds r16, _SFR_MEM_ADDR(TCNT2)
    call radio_controller_idle
1:
    lds r18, _SFR_MEM_ADDR(TCNT2)
    mov r19, r18
    sub r18, r16
    mov r16, r19
    /* At least 8 foreground cycles separate counter samples, including
     * CALL/RET on the first pass. A conservative floor also guarantees
     * progress in emulators which do not implement the PWM counter. */
    cpi r18, 8
    brsh 3f
    ldi r18, 8
3:
    clr r19
    cp r18, r28
    cpc r19, r29
    brsh 2f
    sub r28, r18
    sbc r29, r19
    rjmp 1b
2:
    pop r29
    pop r28
    pop r16
    ret
.size radio_controller_wait, .-radio_controller_wait

.section .text.radio_controller_sample,"ax",@progbits
.global radio_controller_sample
.type radio_controller_sample, @function
radio_controller_sample:
    cbi _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
    /* 29 explicit cycles before sampling, plus GPIO instruction overhead.
     * No foreground work in the short low phase. ISRs may only extend it. */
    .rept 14
    rjmp 1f
1:
    .endr
    nop
    in r24, _SFR_IO_ADDR(JOYPAD_IN_PORT)
    sbi _SFR_IO_ADDR(JOYPAD_OUT_PORT), JOYPAD_CLOCK_PIN
    ret
.size radio_controller_sample, .-radio_controller_sample
