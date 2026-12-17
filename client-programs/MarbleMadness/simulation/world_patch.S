/* Private versioned Patch(s:r24, offset:r22, in:r20, bytes:r18).
   r4:s, r12:offset, r13:bytes, r6:in, r14:take, r15:first,
   r16:last/length, r25:old, r8:A, r10:B, r17:index, r24:new.
   Y owns32 stack bytes; all callee-saved registers and r1 are restored. */
.section .text.Patch,"ax",@progbits
.global Patch
.type Patch,@function
Patch:
    ldi r26,32
    clr r27
    ldi r30,lo8(pm(.Lpatch_ready))
    ldi r31,hi8(pm(.Lpatch_ready))
    jmp __prologue_saves__+4
.Lpatch_ready:
    movw r4,r24
    mov r12,r22
    mov r13,r18
    movw r6,r20
.Lpatch_chunk:
    tst r13
    brne .Lpatch_read
    ldi r24,1
    rjmp .Lpatch_return
.Lpatch_read:
    mov r18,r13
    cpi r18,33
    brlo .Lpatch_take
    ldi r18,32
.Lpatch_take:
    mov r14,r18
#ifdef MM_WORLD_LOCAL_LIVE
    lds r24,vram+288
    cp r24,r12
    brne .Lpatch_read_spi
    cpi r18,32
    brne .Lpatch_read_spi
    ldi r24,255
    sts vram+288,r24
    ldi r26,lo8(vram+256)
    ldi r27,hi8(vram+256)
    rjmp .Lpatch_hash_cached
.Lpatch_read_spi:
#endif
    lds r24,mm_world_pending
    mov r22,r12
    call MmWorldImageAddress
    movw r22,r24
    clr r24
    clr r25
    movw r20,r28
    subi r20,lo8(-1)
    sbci r21,hi8(-1)
    mov r18,r14
    clr r19
    call MmWorldRead
    tst r24
    brne .Lpatch_hash
    rjmp .Lpatch_fail
.Lpatch_hash:
    movw r26,r28
    adiw r26,1
.Lpatch_hash_cached:
    movw r30,r4
    subi r30,lo8(-127)
    sbci r31,hi8(-127)
    ld r8,Z+
    ld r9,Z+
    ld r10,Z+
    ld r11,Z
    movw r30,r6
    clr r17
    clr r16
    mov r15,r12
.Lpatch_byte:
    ld r25,X+
    ld r24,Z+
    cp r24,r25
    breq .Lpatch_byte_done
    tst r16
    brne .Lpatch_last
    mov r15,r12
    add r15,r17
.Lpatch_last:
    mov r16,r17
    inc r16
    mov r18,r24
    clr r19
    sub r18,r25
    sbc r19,r1
    add r8,r18
    adc r9,r19
    ldi r20,221
    sub r20,r12
    sub r20,r17
    /* r19 retains the0/255 sign-extension byte of next-old. */
    mul r18,r20
    sbrc r19,7
    sub r1,r20
    add r10,r0
    adc r11,r1
    clr r1
    sbrc r19,7
    rjmp .Lpatch_negative_sum
    brcs .Lpatch_add_fold
    ldi r18,241
    ldi r19,255
    cp r10,r18
    cpc r11,r19
    brlo .Lpatch_byte_done
.Lpatch_add_fold:
    ldi r18,15
    add r10,r18
    adc r11,r1
    rjmp .Lpatch_byte_done
.Lpatch_negative_sum:
    /* Adding a wrapped negative product carries iff B did not underflow. */
    brcs .Lpatch_byte_done
    ldi r18,15
    sub r10,r18
    sbc r11,r1
.Lpatch_byte_done:
    inc r17
    cp r17,r14
    brlo .Lpatch_byte
.Lpatch_edited:
    tst r16
    brne .Lpatch_masks
    rjmp .Lpatch_advance
.Lpatch_masks:
    mov r18,r15
    sub r18,r12
    sub r16,r18
#ifndef MM_WORLD_LOCAL_LIVE
    /* lower = start>=194 ?128:1<<(start>>5). */
    mov r18,r15
    ldi r20,128
    cpi r18,194
    brsh .Lpatch_lower
    swap r18
    lsr r18
    andi r18,7
    ldi r20,1
    rcall .Lpatch_shift
.Lpatch_lower:
    mov r22,r20
    /* upper = last>=194 ?0:2<<(last>>5). */
    mov r18,r15
    add r18,r16
    dec r18
    ldi r20,0
    cpi r18,194
    brsh .Lpatch_upper
    swap r18
    lsr r18
    andi r18,7
    ldi r20,2
    rcall .Lpatch_shift
.Lpatch_upper:
    sub r22,r20
    dec r22
    lds r24,mm_world_pending
    mov r30,r24
    clr r31
    subi r30,lo8(-(equal_blocks))
    sbci r31,hi8(-(equal_blocks))
    ld r18,Z
    and r18,r22
    st Z,r18
#endif
    lds r24,mm_world_pending
    mov r22,r15
    call MmWorldImageAddress
    movw r22,r24
    clr r24
    clr r25
    movw r20,r6
    mov r18,r15
    sub r18,r12
    add r20,r18
    adc r21,r1
    mov r18,r16
    clr r19
    call MmWorldWrite
    tst r24
    breq .Lpatch_fail
    movw r30,r4
    subi r30,lo8(-127)
    sbci r31,hi8(-127)
    st Z+,r8
    st Z+,r9
    st Z+,r10
    st Z,r11
.Lpatch_advance:
    add r12,r14
    add r6,r14
    adc r7,r1
    sub r13,r14
    rjmp .Lpatch_chunk
.Lpatch_fail:
    clr r24
.Lpatch_return:
    adiw r28,32
    ldi r30,16
    jmp __epilogue_restores__+4
.Lpatch_shift:
    rjmp .Lpatch_shift_test
.Lpatch_shift_loop:
    lsl r20
.Lpatch_shift_test:
    dec r18
    brpl .Lpatch_shift_loop
    ret
.size Patch,.-Patch
