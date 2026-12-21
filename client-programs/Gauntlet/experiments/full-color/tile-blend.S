/* C ABI: source 32-byte raw 4bpp tile r24:r25, RAM slot r22,
 * 16-entry flash palette remap r20:r21. Source index zero is transparent;
 * opaque colors may map to destination index zero. Aligned 8x8 only.
 * FC_PAIR_DECODE/ENCODE are page-aligned flash codec tables. No SRAM scratch.
 */
.global FullColorTileBlend
FullColorTileBlend:
    push r28
    push r29
    movw r28,r24
    ldi r18,4
    mul r22,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(0x600))
    sbci r27,hi8(-(0x600))
    ldi r25,8
1:  ldi r24,4
2:  ld r18,Y+
    tst r18
    breq 5f
    ld r30,X
    ldi r31,hi8(FC_PAIR_DECODE)
    lpm r19,Z
    mov r22,r18
    swap r22
    andi r22,15
    breq 3f
    movw r30,r20
    add r30,r22
    adc r31,r1
    lpm r22,Z
    swap r22
    andi r19,15
    or r19,r22
3:  andi r18,15
    breq 4f
    movw r30,r20
    add r30,r18
    adc r31,r1
    lpm r18,Z
    andi r19,240
    or r19,r18
4:  mov r30,r19
    ldi r31,hi8(FC_PAIR_ENCODE)
    lpm r18,Z
    st X+,r18
    rjmp 6f
5:  adiw r26,1
6:
    dec r24
    brne 2b
    sbiw r26,4
    inc r27
    dec r25
    brne 1b
    pop r29
    pop r28
    ret
