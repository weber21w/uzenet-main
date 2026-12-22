/* Whole candidate admission: type r24, object r22, end r20, old work r19:r18.
 * Candidate command generation precedes this call. Rejection restores work
 * and occupancy without touching the accepted command count. No scratch RAM.
 * Bird object indices are 0..9. Bitmap length matches twenty-column viewport.
 */
.section .text.JoustAdmitSprite,"ax",@progbits
.global JoustAdmitSprite
.type JoustAdmitSprite,@function
JoustAdmitSprite:
#if JOUST_DIRECT_OBJECTS
    sts joust_native_candidate_end,r20
    ret
#else
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r12,r18
    mov r14,r24
    mov r15,r22
    mov r16,r20
    cpi r16,255
    brne 1f
    clr r28
    rjmp .Ladmit_reject
1:  lds r18,joust_native_cell_count
    cp r16,r18
    brne 2f
    rjmp .Ladmit_done
2:  mov r22,r16
    sub r22,r18
    ldi r19,4
    mul r18,r19
    movw r24,r0
    clr r1
    subi r24,lo8(-(sprites))
    sbci r25,hi8(-(sprites))
    ldi r20,lo8(joust_native_tile_scratch)
    ldi r21,hi8(joust_native_tile_scratch)
    call JoustMarkCellsAndBlits
    mov r17,r24
    lds r29,planned_blits
    add r29,r25
    lds r18,joust_native_sprite_overflow
    andi r18,127
    clr r19
    add r18,r17
    adc r19,r1
    ldi r28,1
    tst r19
    brne .Ladmit_reject
    cpi r18,RAM_TILES_COUNT+1
    brsh .Ladmit_reject
    lds r22,joust_native_sprite_overflow
    andi r22,127
    add r22,r17
    lds r24,planned_work
    lds r25,planned_work+1
    mov r20,r29
    call JoustCompositorLines
    cpi r24,262-FRAME_LINES-23+1
    brlo .Ladmit_accept
    ldi r28,2
.Ladmit_reject:
    sts planned_work,r12
    sts planned_work+1,r13
    ldi r30,lo8(joust_native_rejected)
    ldi r31,hi8(joust_native_rejected)
    add r30,r28
    adc r31,r1
    ld r18,Z
    inc r18
    st Z,r18
    tst r28
    breq .Ladmit_done
    ldi r26,lo8(joust_native_tile_scratch)
    ldi r27,hi8(joust_native_tile_scratch)
    ldi r18,(20*SCREEN_TILES_V+7)/8
.Ladmit_clear:
    st X+,r1
    dec r18
    brne .Ladmit_clear
    call JoustSeedBackground
    ldi r24,lo8(sprites)
    ldi r25,hi8(sprites)
    lds r22,joust_native_cell_count
    ldi r20,lo8(joust_native_tile_scratch)
    ldi r21,hi8(joust_native_tile_scratch)
    call JoustMarkCellsAndBlits
    cpi r28,2
    brne .Ladmit_done
    lds r18,joust_native_sprite_overflow
    ori r18,128
    sts joust_native_sprite_overflow,r18
    rjmp .Ladmit_done
.Ladmit_accept:
    sts joust_native_cell_count,r16
    lds r18,joust_native_sprite_overflow
    andi r18,127
    add r18,r17
    lds r19,joust_native_sprite_overflow
    andi r19,128
    or r18,r19
    sts joust_native_sprite_overflow,r18
    sts planned_blits,r29
    tst r14
    brne .Ladmit_done
    ldi r24,1
    clr r25
    mov r18,r15
    rjmp .Ladmit_bit_test
.Ladmit_bit:
    lsl r24
    rol r25
.Ladmit_bit_test:
    dec r18
    brpl .Ladmit_bit
    lds r18,joust_native_admitted_birds
    lds r19,joust_native_admitted_birds+1
    or r24,r18
    or r25,r19
    sts joust_native_admitted_birds,r24
    sts joust_native_admitted_birds+1,r25
.Ladmit_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
#endif
.size JoustAdmitSprite,.-JoustAdmitSprite
