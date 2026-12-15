.text
.global CheckSampleAbi
CheckSampleAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 ldi r19,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 mov \reg,r19
 inc r19
 .endr
 call JnbNetSample
 sts sample_return,r24
 sts sample_return+1,r25
 ldi r19,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 cp \reg,r19
 brne .Lbad
 inc r19
 .endr
 tst r1
 brne .Lbad
 ldi r24,1
 rjmp .Ldone
.Lbad:
 clr r24
.Ldone:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop \reg
 .endr
 ret
