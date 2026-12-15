.text
.global CheckRestoreAbi
CheckRestoreAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 mov \reg,r18
 inc r18
 .endr
 lds r24,restore_parameters
 lds r25,restore_parameters+1
 lds r22,restore_parameters+2
 lds r23,restore_parameters+3
 lds r20,restore_parameters+4
 lds r21,restore_parameters+5
 lds r18,restore_parameters+6
 lds r16,restore_parameters+8
 lds r17,restore_parameters+9
 lds r14,restore_parameters+10
 lds r12,restore_parameters+12
 /* Snapshot the argument-bearing callee-saved registers as well as canaries. */
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 call M18RestoreSpriteColumns
 ldi r24,1
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop r18
 cp \reg,r18
 breq 1f
 clr r24
1:
 .endr
 tst r1
 breq 1f
 clr r24
1:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop \reg
 .endr
 ret

