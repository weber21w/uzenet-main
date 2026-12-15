.macro CHECK reg,value
 ldi r18,\value
 cp \reg,r18
 breq 1f
 rjmp .Lhot_abi_bad
1:
.endm
.macro PARAM reg,offset
 lds r18,parameters+\offset
 cp \reg,r18
 breq 1f
 rjmp .Lhot_abi_bad
1:
.endm
.text
.global CheckHotRunAbi
CheckHotRunAbi:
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
 lds r20,parameters+4
 lds r21,parameters+5
 lds r18,parameters+6
 lds r19,parameters+7
 lds r16,parameters+8
 lds r14,parameters+10
 lds r12,parameters+12
 lds r10,parameters+14
 call M18BuildHotRun
 ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9
 cp \reg,r18
 breq 1f
 rjmp .Lhot_abi_bad
1:inc r18
 .endr
 PARAM r10,14
 CHECK r11,0x4b
 PARAM r12,12
 CHECK r13,0x4d
 PARAM r14,10
 CHECK r15,0x4f
 PARAM r16,8
 CHECK r17,0x51
 CHECK r28,0x52
 CHECK r29,0x53
 tst r1
 brne .Lhot_abi_bad
 ldi r24,1
 rjmp .Lhot_abi_done
.Lhot_abi_bad:
 clr r24
.Lhot_abi_done:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop \reg
 .endr
 ret
