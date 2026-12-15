.macro CK reg,value
    ldi r18,\value
    cp \reg,r18
    breq 1f
    rjmp .Lcollect_abi_bad
1:
.endm
.text
.global CheckCollectAbi
CheckCollectAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    mov \reg,r18
    inc r18
 .endr
    ldi r24,lo8(collect_sprites)
    ldi r25,hi8(collect_sprites)
    ldi r22,4
    ldi r20,1
    clr r18
    ldi r16,8
    ldi r26,7
    mov r14,r26
    ldi r26,lo8(collect_active+1)
    ldi r27,hi8(collect_active+1)
    movw r12,r26
    ldi r26,lo8(collect_columns+1)
    ldi r27,hi8(collect_columns+1)
    movw r10,r26
    call M18CollectSpriteColumns
    CK r24,12
    CK r25,4
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9
    cp \reg,r18
    breq 1f
    rjmp .Lcollect_abi_bad
1:  inc r18
 .endr
    CK r10,lo8(collect_columns+1)
    CK r11,hi8(collect_columns+1)
    CK r12,lo8(collect_active+1)
    CK r13,hi8(collect_active+1)
    CK r14,7
    CK r15,0x4f
    CK r16,8
    CK r17,0x51
    CK r28,0x52
    CK r29,0x53
    tst r1
    breq 1f
    rjmp .Lcollect_abi_bad
1:  ldi r24,1
    rjmp .Lcollect_abi_done
.Lcollect_abi_bad:
    clr r24
.Lcollect_abi_done:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
