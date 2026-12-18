/* Source-time accounting and explicit instruction-boundary dispatch.
 * There is deliberately no guessed frame period or default event provider.
 */
#include "source_clock.h"
.section .text.spy_source_clock_reset,"ax",@progbits
.global spy_source_clock_reset
spy_source_clock_reset:
    sts SPY_SOURCE_CLOCK_CONTEXT+0,r18
    sts SPY_SOURCE_CLOCK_CONTEXT+1,r19
    sts SPY_SOURCE_CLOCK_CONTEXT+2,r20
    sts SPY_SOURCE_CLOCK_CONTEXT+3,r21
    sts SPY_SOURCE_CLOCK_CONTEXT+4,r1
    sts SPY_SOURCE_CLOCK_CONTEXT+5,r1
    sts SPY_SOURCE_CLOCK_CONTEXT+6,r1
    sts SPY_SOURCE_CLOCK_CONTEXT+7,r1
    sts SPY_SOURCE_CLOCK_CONTEXT+8,r1
    sts SPY_SOURCE_CLOCK_CONTEXT+9,r1
    sts SPY_SOURCE_CLOCK_CONTEXT+10,r1
    sts SPY_SOURCE_CLOCK_CONTEXT+11,r1
    clr r24
    ret
.section .text.spy_source_clock_arm,"ax",@progbits
.global spy_source_clock_arm
spy_source_clock_arm:
    /* Subtract now without modifying the caller's proposed timestamp. */
    lds r22,SPY_SOURCE_CLOCK_CONTEXT+0
    lds r23,SPY_SOURCE_CLOCK_CONTEXT+1
    mov r24,r18
    mov r25,r19
    sub r24,r22
    sbc r25,r23
    lds r22,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r23,SPY_SOURCE_CLOCK_CONTEXT+3
    mov r26,r20
    mov r27,r21
    sbc r26,r22
    sbc r27,r23
    sbrc r27,7
    rjmp .Lclock_arm_bad
    or r24,r25
    or r24,r26
    or r24,r27
    breq .Lclock_arm_bad
    sts SPY_SOURCE_CLOCK_CONTEXT+4,r18
    sts SPY_SOURCE_CLOCK_CONTEXT+5,r19
    sts SPY_SOURCE_CLOCK_CONTEXT+6,r20
    sts SPY_SOURCE_CLOCK_CONTEXT+7,r21
    ldi r24,1
    sts SPY_SOURCE_CLOCK_CONTEXT+8,r24
    clr r24
    ret
.Lclock_arm_bad:
    ldi r24,3
    ret
.section .text.spy_source_clock_advance,"ax",@progbits
.global spy_source_clock_advance
spy_source_clock_advance:
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+0
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r20,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+3
    add r18,r22
    adc r19,r23
    adc r20,r1
    adc r21,r1
    sts SPY_SOURCE_CLOCK_CONTEXT+0,r18
    sts SPY_SOURCE_CLOCK_CONTEXT+1,r19
    sts SPY_SOURCE_CLOCK_CONTEXT+2,r20
    sts SPY_SOURCE_CLOCK_CONTEXT+3,r21
    clr r24
    ret
.section .text.spy_source_clock_boundary,"ax",@progbits
.global spy_source_clock_boundary
spy_source_clock_boundary:
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+8
    tst r18
    breq .Lclock_boundary_ok
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+9
    tst r18
    brne .Lclock_boundary_ok
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+0
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r20,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+3
    lds r22,SPY_SOURCE_CLOCK_CONTEXT+4
    lds r23,SPY_SOURCE_CLOCK_CONTEXT+5
    sub r18,r22
    sbc r19,r23
    lds r22,SPY_SOURCE_CLOCK_CONTEXT+6
    lds r23,SPY_SOURCE_CLOCK_CONTEXT+7
    sbc r20,r22
    sbc r21,r23
    sbrc r21,7
    rjmp .Lclock_boundary_ok
    sts SPY_SOURCE_CLOCK_CONTEXT+8,r1
    ldi r18,1
    sts SPY_SOURCE_CLOCK_CONTEXT+9,r18
    push r30
    push r31
    call spy_source_clock_event
    pop r31
    pop r30
    sts SPY_SOURCE_CLOCK_CONTEXT+9,r1
    tst r24
    breq spy_source_clock_boundary
    ret
.Lclock_boundary_ok:
    clr r24
    ret
.section .text.spy_source_clock_work,"ax",@progbits
.global spy_source_clock_work
spy_source_clock_work:
    sts SPY_SOURCE_CLOCK_CONTEXT+10,r22
    sts SPY_SOURCE_CLOCK_CONTEXT+11,r23
    mov r22,r20
    clr r23
    call spy_source_clock_advance
    jmp spy_source_clock_boundary
