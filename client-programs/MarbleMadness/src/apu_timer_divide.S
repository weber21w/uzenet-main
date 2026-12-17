/* Keep the complete libgcc unsigned16 division ABI and instruction sequence.
 * Ordinary callers still enter with a zero remainder. The APU alone enters
 * after initialization, with a proved remainder smaller than its divisor.
 * Quotient returns in r22:r23, remainder in r24:r25, r21/X clobbered.
 * The APU C caller supplies low numerator r24:r25, divisor r22:r23 and
 * initial remainder X, with carry clear. Its rounded high word is <=7 and
 * its11-bit timer yields a divisor>=9, so the16-bit quotient is exact.
 */
#ifdef MM_DEFERRED_FRONT_CODE
.section .progmem.gcc.mm_divide,"ax",@progbits
#else
.section .text.__udivmodhi4,"ax",@progbits
#endif
.global __udivmodhi4,MmDivideWithRemainder
.type __udivmodhi4,@function
__udivmodhi4:
    sub r26,r26
    sub r27,r27
MmDivideWithRemainder:
    ldi r21,17
    rjmp .Ldivide_shift
.Ldivide_loop:
    adc r26,r26
    adc r27,r27
    cp r26,r22
    cpc r27,r23
    brcs .Ldivide_shift
    sub r26,r22
    sbc r27,r23
.Ldivide_shift:
    adc r24,r24
    adc r25,r25
    dec r21
    brne .Ldivide_loop
    com r24
    com r25
    movw r22,r24
    movw r24,r26
    ret
.size __udivmodhi4,.-__udivmodhi4
