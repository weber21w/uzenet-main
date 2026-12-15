.text
.global CheckOpaqueAbi
CheckOpaqueAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    mov \reg,r18
    inc r18
 .endr
    ldi r24,lo8(opaque_sprites)
    ldi r25,hi8(opaque_sprites)
    lds r22,parameters
    lds r20,parameters+1
    lds r18,parameters+2
    lds r16,parameters+3
    lds r14,parameters+4
    ldi r26,lo8(opaque_active+1)
    ldi r27,hi8(opaque_active+1)
    movw r12,r26
    ldi r26,lo8(opaque_columns+1)
    ldi r27,hi8(opaque_columns+1)
    movw r10,r26
    ldi r26,lo8(opaque_map+1)
    ldi r27,hi8(opaque_map+1)
    movw r8,r26
    .set .Loff,0
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    sts abi_before+.Loff,\reg
    .set .Loff,.Loff+1
 .endr
    call M18CollectSpriteColumns
    sts returned,r24
    sts returned+1,r25
    .set .Loff,0
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    lds r18,abi_before+.Loff
    cp \reg,r18
    breq 1f
    rjmp .Lopaque_bad
1:  .set .Loff,.Loff+1
 .endr
    tst r1
    breq 1f
    rjmp .Lopaque_bad
1:  ldi r24,1
    rjmp .Lopaque_end
.Lopaque_bad:
    clr r24
.Lopaque_end:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
