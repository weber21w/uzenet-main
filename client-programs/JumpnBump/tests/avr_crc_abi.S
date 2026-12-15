.macro CK reg,value
 ldi r24,\value
 cp \reg,r24
 breq 1f
 rjmp .Lcrc_bad
1:
.endm
.text
.global CheckCrcAbi
CheckCrcAbi:
 push r0
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 ldi r24,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r18,r19,r23,r25,r26,r27,r28,r29,r30,r31
 mov \reg,r24
 inc r24
 .endr
 mov r0,r24
 lds r24,crc_input
 lds r22,crc_byte
 call JnbCrc8
 sts crc_value,r24
 ldi r24,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r18,r19,r23,r25,r26,r27,r28,r29,r30,r31
 cp \reg,r24
 breq 1f
 rjmp .Lcrc_bad
1:inc r24
 .endr
 cp r0,r24
 brne .Lcrc_bad
 lds r24,crc_byte
 cp r22,r24
 brne .Lcrc_bad
 tst r1
 brne .Lcrc_bad
 ldi r24,1
 rjmp .Lcrc_done
.Lcrc_bad:
 clr r24
.Lcrc_done:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop \reg
 .endr
 pop r0
 ret
