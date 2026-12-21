/* Unaligned 8x8 piece. Source: eight rows of opacity + four raw nibble pairs.
 * C ABI source r24:r25, four-slot array r22:r23 (TL,TR,BL,BR), fine X r20,
 * fine Y r18 (both 0..7). Palette indices already remapped; zero may be opaque.
 * No extra SRAM. Destination slots must be allocated and backgrounds ready.
 */
.global FullColorPieceBlend
FullColorPieceBlend:
    .irp n,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    movw r28,r24
    movw r12,r22
    mov r16,r20
    mov r17,r18
    clr r14
1:  ld r10,Y+
    tst r10
    brne .Lpiece_nonempty_row
    adiw r28,4
    rjmp 9f
.Lpiece_nonempty_row:
    mov r19,r14
    add r19,r17
    mov r22,r19
    andi r22,8
    lsr r22
    lsr r22
    movw r30,r12
    add r30,r22
    adc r31,r1
    ld r20,Z+
    ld r21,Z
    ldi r24,4
    mul r21,r24
    movw r8,r0
    mul r20,r24
    movw r26,r0
    clr r1
    andi r19,7
    subi r19,-6
    add r27,r19
    add r9,r19
    mov r22,r16
    lsr r22
    add r26,r22
    adc r27,r1
    mov r23,r16
    clr r15
2:  sbrc r15,0
    rjmp 3f
    ld r11,Y+
3:  sbrs r10,7
    rjmp 8f
    mov r18,r11
    sbrs r15,0
    swap r18
    andi r18,15
    ld r30,X
    ldi r31,hi8(FC_PAIR_DECODE)
    lpm r20,Z
    sbrc r23,0
    rjmp 5f
    swap r18
    andi r20,15
    rjmp 6f
5:  andi r20,240
6:  or r20,r18
    mov r30,r20
    ldi r31,hi8(FC_PAIR_ENCODE)
    lpm r20,Z
    st X,r20
8:  lsl r10
    sbrc r23,0
    adiw r26,1
    inc r23
    cpi r23,8
    brne 7f
    movw r26,r8
7:  inc r15
    mov r24,r15
    cpi r24,8
    breq 9f
    rjmp 2b
9:  inc r14
    mov r24,r14
    cpi r24,8
    breq 10f
    rjmp 1b
10:
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8
    pop r\n
    .endr
    ret
