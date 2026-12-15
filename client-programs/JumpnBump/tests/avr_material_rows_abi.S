.macro CK reg,value
    ldi r18,\value
    cp \reg,r18
    breq 1f
    rjmp .Lrows_abi_bad
1:
.endm
.macro CKPARAM reg,offset
    lds r18,parameters+\offset
    cp \reg,r18
    breq 1f
    rjmp .Lrows_abi_bad
1:
.endm
.text
.global CheckMaterialRowsAbi
CheckMaterialRowsAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    mov \reg,r18
    inc r18
 .endr
    lds r24,parameters
    lds r25,parameters+1
    lds r22,parameters+2
    lds r20,parameters+4
    lds r18,parameters+6
    lds r16,parameters+8
    lds r14,parameters+10
    lds r15,parameters+11
    lds r12,parameters+12
    call M18CompositeMaterialRows
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11
    cp \reg,r18
    breq 1f
    rjmp .Lrows_abi_bad
1:  inc r18
 .endr
    CKPARAM r12,12
    CK r13,0x4d
    CKPARAM r14,10
    CKPARAM r15,11
    CKPARAM r16,8
    CK r17,0x51
    CK r28,0x52
    CK r29,0x53
    tst r1
    breq 1f
    rjmp .Lrows_abi_bad
1:  ldi r24,1
    rjmp .Lrows_abi_done
.Lrows_abi_bad:
    clr r24
.Lrows_abi_done:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
