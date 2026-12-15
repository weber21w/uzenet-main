.text
.global CheckSetupAbi
CheckSetupAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 mov \reg,r18
 inc r18
 .endr
 lds r24,setup_parameters
 lds r25,setup_parameters+1
 lds r22,setup_parameters+2
 lds r23,setup_parameters+3
 lds r20,setup_parameters+4
 lds r18,setup_parameters+6
 lds r16,setup_parameters+8
 lds r17,setup_parameters+9
 lds r14,setup_parameters+10
 lds r12,setup_parameters+12
 /* Snapshot the argument-bearing callee-saved registers as well as canaries. */
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 lds r0,setup_known
 tst r0
 breq .Lchecked_setup
 call M18FetchBackgroundSpanKnown
 rjmp .Lsetup_return
.Lchecked_setup:
 call M18TryBackgroundSpan
.Lsetup_return:
 sts setup_return,r24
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
