.text
.global CheckBulkAbi
CheckBulkAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 mov \reg,r18
 inc r18
 .endr
 lds r24,parameters
 lds r22,parameters+2
 lds r23,parameters+3
 lds r20,parameters+4
 lds r21,parameters+5
 lds r18,parameters+6
 lds r19,parameters+7
 ldi r30,0x5a
 ldi r31,0xa5
 lds r25,bulk_write
 tst r25
 breq 1f
 call SpiRamWriteFrom
 rjmp 2f
1: call SpiRamReadInto
2: lds r18,bulk_write
 tst r18
 breq 1f
 lds r18,parameters
 cp r24,r18
 breq 1f
 rjmp .Lbulk_bad
1:
 .irp pair,20,21,22,23
 .if \pair == 20
 lds r18,parameters+4
 .elseif \pair == 21
 lds r18,parameters+5
 .elseif \pair == 22
 lds r18,parameters+2
 .else
 lds r18,parameters+3
 .endif
 cp r\pair,r18
 breq 1f
 rjmp .Lbulk_bad
1:
 .endr
 cpi r30,0x5a
 breq 1f
 rjmp .Lbulk_bad
1: cpi r31,0xa5
 breq 1f
 rjmp .Lbulk_bad
1: ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 cp \reg,r18
 breq 1f
 rjmp .Lbulk_bad
1: inc r18
 .endr
 tst r1
 breq 1f
 rjmp .Lbulk_bad
1: ldi r24,1
 rjmp .Lbulk_restore
.Lbulk_bad:
 clr r24
.Lbulk_restore:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop \reg
 .endr
 ret
