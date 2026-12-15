/* Test-only wrapper: call fn(arg0,arg1), check all callee-saved registers and
 * the ABI zero register, then restore the wrapper caller's register values. */
#include <avr/io.h>
.text
.global JnbCheckCoreAbi
.type JnbCheckCoreAbi,@function
JnbCheckCoreAbi:
    clr r26
    clr r27
    rjmp .Labi_begin
.global JnbCheckCoreAbi3
JnbCheckCoreAbi3:
    movw r26,r18
.Labi_begin:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    mov \reg,r18
    inc r18
 .endr
    movw r30,r24
    movw r24,r22
    movw r22,r20
    movw r20,r26
    icall
.Labi_check:
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    cp \reg,r18
    brne .Labi_bad
    inc r18
 .endr
    tst r1
    brne .Labi_bad
    ldi r24,1
    rjmp .Labi_restore
.Labi_bad:
    clr r24
.Labi_restore:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
.size JnbCheckCoreAbi,.-JnbCheckCoreAbi

.global JnbCheckCoreAbi4
.type JnbCheckCoreAbi4,@function
JnbCheckCoreAbi4:
    movw r26,r18
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    push r16
    push r17
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    mov \reg,r18
    inc r18
 .endr
    movw r30,r24
    movw r24,r22
    movw r22,r20
    movw r20,r26
    pop r19
    pop r18
    icall
    rjmp .Labi_check
.size JnbCheckCoreAbi4,.-JnbCheckCoreAbi4

/* Same ICALL and timer-read sequence for C and assembly. Return clocks, not
 * the tested routine's result. Arguments: fn, arg0, arg1, arg2. */
.global JnbMeasureCoreCall
.type JnbMeasureCoreCall,@function
JnbMeasureCoreCall:
    push r16
    push r17
    movw r30,r24
    movw r24,r22
    movw r22,r20
    movw r20,r18
.Lmeasure_timer:
    lds r16,TCNT1L
    lds r17,TCNT1H
    icall
    lds r24,TCNT1L
    lds r25,TCNT1H
    sub r24,r16
    sbc r25,r17
    pop r17
    pop r16
    ret
.size JnbMeasureCoreCall,.-JnbMeasureCoreCall

.global JnbMeasureCoreCall4
.type JnbMeasureCoreCall4,@function
JnbMeasureCoreCall4:
    movw r26,r16
    push r16
    push r17
    movw r30,r24
    movw r24,r22
    movw r22,r20
    movw r20,r18
    movw r18,r26
    rjmp .Lmeasure_timer
.size JnbMeasureCoreCall4,.-JnbMeasureCoreCall4

.global JnbMeasureCoreCall5
.type JnbMeasureCoreCall5,@function
JnbMeasureCoreCall5:
    push r14
    push r15
    push r16
    push r17
    movw r30,r24
    movw r24,r22
    movw r22,r20
    movw r20,r18
    movw r18,r16
    movw r16,r14
    lds r14,TCNT1L
    lds r15,TCNT1H
    icall
    lds r24,TCNT1L
    lds r25,TCNT1H
    sub r24,r14
    sbc r25,r15
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size JnbMeasureCoreCall5,.-JnbMeasureCoreCall5

.global JnbCheckCoreAbi5
.type JnbCheckCoreAbi5,@function
JnbCheckCoreAbi5:
    movw r26,r18
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    push r16
    push r17
    push r14
    push r15
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    mov \reg,r18
    inc r18
 .endr
    movw r30,r24
    movw r24,r22
    movw r22,r20
    movw r20,r26
    pop r17
    pop r16
    pop r19
    pop r18
    push r16
    push r17
    icall
    pop r25
    pop r24
    cp r16,r24
    cpc r17,r25
    breq .Labi5_arguments_ok
    rjmp .Labi_bad
.Labi5_arguments_ok:
    ldi r16,0x50
    ldi r17,0x51
    rjmp .Labi_check
.size JnbCheckCoreAbi5,.-JnbCheckCoreAbi5
