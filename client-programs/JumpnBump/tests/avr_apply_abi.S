.text
.global CheckApplyAbi
CheckApplyAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    mov \reg,r18
    inc r18
 .endr
    lds r24,apply_parameters
    lds r25,apply_parameters+1
    lds r22,apply_parameters+2
    lds r23,apply_parameters+3
    lds r20,apply_parameters+4
    lds r21,apply_parameters+5
    lds r18,apply_parameters+6
    call JnbApplyWorld
    sts apply_return,r24
    ldi r18,0x42
    ldi r24,1
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    cp \reg,r18
    breq 1f
    clr r24
1:  inc r18
 .endr
    tst r1
    breq 1f
    clr r24
1:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret

/* Deliberately destroy every caller-scratch register after recording the
 * callback. Both C and assembly must retain all live state across this. */
.global JnbAudioSfx
JnbAudioSfx:
    call RecordSfx
 .irp reg,r18,r19,r20,r21,r22,r23,r24,r25,r26,r27,r30,r31
    ldi \reg,0xa5
 .endr
    mov r0,r18
    ret
