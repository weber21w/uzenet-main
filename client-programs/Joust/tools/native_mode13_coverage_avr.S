/* AVR ABI: row indices r25:r24, dx r22, dy r20, flip r18,
 * opacity table r17:r16 (read-only), result r24.
 * Only call-clobbered registers; r1 and the caller's stack stay untouched. */
.section .text.JoustCoverageMask,"ax",@progbits
.global JoustCoverageMask
.type JoustCoverageMask,@function
JoustCoverageMask:
    ldi r19,255
    mov r21,r22
    tst r21
    breq 3f
    tst r18
    breq 2f
1:  lsl r19
    dec r21
    brne 1b
    rjmp 3f
2:  lsr r19
    dec r21
    brne 2b
3:  mov r21,r19
    com r21
    movw r22,r24
    clr r24
    ldi r25,4
    ldi r18,8
    ldi r26,8
4:  movw r30,r22
    lpm r27,Z
    subi r22,255
    sbci r23,255
    movw r30,r16
    add r30,r27
    adc r31,r1
    lpm r27,Z
    mov r0,r27
    and r0,r19
    breq 5f
    or r24,r25
5:  and r27,r21
    breq 6f
    or r24,r18
6:  inc r20
    cpi r20,8
    brne 7f
    ldi r25,16
    ldi r18,32
7:  dec r26
    brne 4b
    ret
.size JoustCoverageMask,.-JoustCoverageMask
