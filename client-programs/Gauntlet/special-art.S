/* In-place expansion of packed two-bit pixels to compositor color pairs.
 * Foreground only; work backwards to avoid a second image buffer. */
.section .text.SpecialPixels,"ax",@progbits
.global SpecialPixels
.type SpecialPixels,@function
/* image r25:r24, map r23:r22, source bytes r20 (64 or 96). */
SpecialPixels:
    push r28
    push r29
    movw r26,r24
    add r26,r20
    adc r27,r1
    movw r28,r26
    add r28,r20
    adc r29,r1
1:  ld r18,-X
    ldi r21,2
2:  mov r19,r18
    andi r19,3
    movw r30,r22
    add r30,r19
    adc r31,r1
    ld r19,Z
    lsr r18
    lsr r18
    mov r24,r18
    andi r24,3
    movw r30,r22
    add r30,r24
    adc r31,r1
    ld r24,Z
    swap r24
    or r24,r19
    st -Y,r24
    lsr r18
    lsr r18
    dec r21
    brne 2b
    dec r20
    brne 1b
    pop r29
    pop r28
    ret
.size SpecialPixels,.-SpecialPixels

.section .text.SpecialMirror,"ax",@progbits
.global SpecialMirror
.type SpecialMirror,@function
/* In-place horizontal reflection of sixteen pixels per row. */
SpecialMirror:
    movw r26,r24
1:  movw r30,r26
    adiw r30,8
    ldi r20,4
2:  ld r18,X
    ld r19,-Z
    swap r18
    swap r19
    st X+,r19
    st Z,r18
    dec r20
    brne 2b
    adiw r26,4
    dec r22
    brne 1b
    ret
.size SpecialMirror,.-SpecialMirror
