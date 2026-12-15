.text
/* C test loop expects the standard register contract. Its pixel calls use
 * this shim; CheckMaterialRowAbi below invokes the private entry directly. */
.global CallMaterialRowScratchMask
CallMaterialRowScratchMask:
    push r14
    push r15
    call M18BlitMaterialRowScratchMask
    pop r15
    pop r14
    ret
.global CheckMaterialRowAbi
CheckMaterialRowAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    mov \reg,r18
    inc r18
 .endr
#if M18_PACKED_SOURCE_ROWS
    ldi r24,lo8(row_pixels)
    ldi r25,hi8(row_pixels)
    lsl r24
    rol r25
    adiw r24,15
#else
    ldi r24,lo8(row_pixels+15)
    ldi r25,hi8(row_pixels+15)
#endif
    ldi r22,lo8(row_palette)
    ldi r23,hi8(row_palette)
    ldi r20,0xdc
    ldi r21,0xfe
    ldi r18,lo8(row_map)
    ldi r19,hi8(row_map)
    ldi r16,25
    ldi r26,16
    mov r14,r26
    ldi r26,1
    mov r15,r26
#if JNB_TEST_ROW_SCRATCH_MASK
    call M18BlitMaterialRowScratchMask
#else
    call M18BlitMaterialRow
#endif
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13
    cp \reg,r18
    brne .Lrow_abi_bad
    inc r18
 .endr
#if !JNB_TEST_ROW_SCRATCH_MASK
    ldi r18,16
    cp r14,r18
    brne .Lrow_abi_bad
    ldi r18,1
    cp r15,r18
    brne .Lrow_abi_bad
#endif
    cpi r16,25
    brne .Lrow_abi_bad
    cpi r17,0x51
    brne .Lrow_abi_bad
    cpi r28,0x52
    brne .Lrow_abi_bad
    cpi r29,0x53
    brne .Lrow_abi_bad
    tst r1
    brne .Lrow_abi_bad
    ldi r24,1
    rjmp .Lrow_abi_done
.Lrow_abi_bad:
    clr r24
.Lrow_abi_done:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
