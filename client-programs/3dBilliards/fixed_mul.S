/* Exact floor((signed32 value * unsigned16 coefficient * sign) / 65536).
 * Inputs: value r25:r22, coefficient r21:r20, negate r18. Return r25:r22.
 * Accumulate the full signed 48-bit product, optionally negate before the
 * arithmetic truncation, then return its upper 32 bits. AVR ABI only. */
#include <avr/io.h>
.section .text.Pool_MulQ16U16,"ax",@progbits
.global Pool_MulQ16U16
.type Pool_MulQ16U16,@function
Pool_MulQ16U16:
 clr r19
 mul r22,r20
 movw r26,r0
 mul r23,r21
 movw r30,r0
 mul r22,r21
 add r27,r0
 adc r30,r1
 adc r31,r19
 mul r23,r20
 add r27,r0
 adc r30,r1
 adc r31,r19
 clr r22
 clr r23
 mul r24,r20
 add r30,r0
 adc r31,r1
 adc r22,r19
 adc r23,r19
 mul r24,r21
 add r31,r0
 adc r22,r1
 adc r23,r19
 mul r25,r20
 add r31,r0
 adc r22,r1
 adc r23,r19
 mul r25,r21
 add r22,r0
 adc r23,r1
 sbrs r25,7
 rjmp .Lvalue_positive
 sub r22,r20
 sbc r23,r21
.Lvalue_positive:
 tst r18
 breq .Lreturn
 com r26
 com r27
 com r30
 com r31
 com r22
 com r23
 subi r26,0xff
 sbci r27,0xff
 sbci r30,0xff
 sbci r31,0xff
 sbci r22,0xff
 sbci r23,0xff
.Lreturn:
 movw r24,r22
 movw r22,r30
 clr r1
 ret
.size Pool_MulQ16U16,.-Pool_MulQ16U16

/* Exact low 16 bits of floor((signed16 a * signed16 b) / 8192).
 * Inputs a r25:r24, b r23:r22; output r25:r24. Full signed product
 * precedes extraction, preserving arithmetic-shift rounding and wrap. */
.section .text.Pool_MulQ13,"ax",@progbits
.global Pool_MulQ13
.type Pool_MulQ13,@function
Pool_MulQ13:
 movw r18,r24
 clr r26
 mul r18,r22
 movw r24,r0
 muls r19,r23
 movw r20,r0
 mulsu r19,r22
 sbc r21,r26
 add r25,r0
 adc r20,r1
 adc r21,r26
 mulsu r23,r18
 sbc r21,r26
 add r25,r0
 adc r20,r1
 adc r21,r26
 mov r18,r25
 movw r24,r20
 lsl r18
 rol r24
 rol r25
 lsl r18
 rol r24
 rol r25
 lsl r18
 rol r24
 rol r25
 clr r1
 ret
.size Pool_MulQ13,.-Pool_MulQ13
