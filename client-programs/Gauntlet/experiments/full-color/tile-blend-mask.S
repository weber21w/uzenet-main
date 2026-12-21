/* Aligned tile: row opacity byte then four encoded pixel pairs, omitted for
 * empty rows. C ABI source r24:r25, slot r22. Palette already remapped.
 * Explicit opacity preserves opaque index zero. No additional scratch. */
#ifdef FC_OPACITY_COPY_ENTRY
.global FullColorMonsterCopy
.type FullColorMonsterCopy,@function
/* Same C ABI. Only use with a command precomposited over the validated
 * background. T is call-clobbered and preserved by kernel interrupts. */
FullColorMonsterCopy:
    set
    rjmp .Lblend_start
.size FullColorMonsterCopy,.-FullColorMonsterCopy
#endif
.global FullColorTileBlend
.type FullColorTileBlend,@function
FullColorTileBlend:
#ifdef FC_OPACITY_COPY_ENTRY
    clt
.Lblend_start:
#endif
    push r28
    push r29
    movw r28,r24
    ldi r18,4
    mul r22,r18
    mov r26,r0
    ldi r27,6
    clr r1
    ldi r25,8
1:  ld r23,Y+
#ifdef FC_OPACITY_COPY_ENTRY
    brtc .Lblend_use_opacity
    ldi r23,255
.Lblend_use_opacity:
#endif
    tst r23
#ifdef FC_FIXED_PAIR_ROWS
    brne .Lblend_visible_row
    adiw r28,4
    rjmp .Lblend_next_row
.Lblend_visible_row:
#else
    breq .Lblend_next_row
#endif
    cpi r23,255
    breq 8f
    ldi r24,4
2:  ld r18,Y+
    mov r22,r23
    andi r22,192
    lsl r23
    lsl r23
    tst r22
    breq 5f
    cpi r22,192
    breq 4f
    mov r30,r18
    ldi r31,hi8(FC_PAIR_DECODE)
    lpm r18,Z
    ld r30,X
    ldi r31,hi8(FC_PAIR_DECODE)
    lpm r19,Z
    cpi r22,128
    breq 3f
    andi r19,240
    andi r18,15
    rjmp 7f
3:  andi r19,15
    andi r18,240
7:  or r18,r19
    mov r30,r18
    ldi r31,hi8(FC_PAIR_ENCODE)
    lpm r18,Z
4:
    st X+,r18
    rjmp 6f
5:  adiw r26,1
6:  dec r24
    brne 2b
9:  sbiw r26,4
.Lblend_next_row:
    inc r27
    dec r25
    brne 1b
    pop r29
    pop r28
    ret
8:
    .rept 4
    ld r18,Y+
    st X+,r18
    .endr
    rjmp 9b
.size FullColorTileBlend,.-FullColorTileBlend
