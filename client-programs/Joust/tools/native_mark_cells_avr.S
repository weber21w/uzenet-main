/* Admission bitmap: commands (x,y,tile,flags), count, bitmap in r24,r22,r20.
 * Count new destination cells and all quadrant blits in one walk.
 * The original u8 entry retains its ABI; the u16 entry returns blits in r25.
 * r16 and Y are preserved; the local helper never calls external code. */
#if JOUST_DIRECT_OBJECTS && FRAME_LINES > 200
#error Nine-bit cell deltas require a viewport of at most 200 lines
#endif
.section .text.JoustMarkCells,"ax",@progbits
.global JoustMarkCells
.global JoustMarkCellsAndBlits
.type JoustMarkCells,@function
JoustMarkCells:
JoustMarkCellsAndBlits:
    push r16
#if JOUST_DIRECT_OBJECTS
    push r28
    push r29
    lds r28,joust_native_admitted_birds
    lds r29,joust_native_admitted_birds+1
#endif
    clr r16
    movw r26,r24
    clr r24
    tst r22
    breq .Ldone
.Lcommand:
    ld r23,X+
    ld r18,X+
    lsr r18
    lsr r18
    lsr r18
    ldi r19,20
    mul r18,r19
    movw r18,r0
    clr r1
    cpi r23,248
    brlo 1f
    subi r18,32
    sbci r19,0
1:  lsr r23
    lsr r23
    lsr r23
    add r18,r23
    adc r19,r1
    adiw r26,1
    ld r23,X+
    sbrc r23,2
    rcall .Lmark
    subi r18,255
    sbci r19,255
    sbrc r23,3
    rcall .Lmark
    subi r18,237
    sbci r19,255
    sbrc r23,4
    rcall .Lmark
    subi r18,255
    sbci r19,255
    sbrc r23,5
    rcall .Lmark
    dec r22
    brne .Lcommand
.Ldone:
    mov r25,r16
#if JOUST_DIRECT_OBJECTS
    pop r29
    pop r28
#endif
    pop r16
    ret
.Lmark:
    inc r16
    mov r30,r18
    andi r30,7
    clr r31
    subi r30,lo8(-(JoustCellBits))
    sbci r31,hi8(-(JoustCellBits))
    lpm r0,Z
    movw r30,r18
    lsr r31
    ror r30
    lsr r31
    ror r30
    lsr r31
    ror r30
    add r30,r20
    adc r31,r21
    ld r25,Z
    or r0,r25
    cp r0,r25
    breq 4f
#if JOUST_DIRECT_OBJECTS
    /* The admitted-bird word temporarily points to the current object's
     * 15-byte stack delta: count, twelve low cell bytes and a high-bit word.
     * The viewport has 460 cells, so IDs use nine bits; newest high bit is 15.
     * Refuse an unrecordable fresh bit so rollback always remains exact. */
    /* Y keeps the delta base across quadrants. Preserve X (command cursor)
     * and Z (bitmap address) without pushing either per fresh cell. */
    ld r25,Y
    cpi r25,12
    brsh .Ldelta_full
    inc r25
    st Y,r25
    add r28,r25
    adc r29,r1
    st Y,r18
    sub r28,r25
    sbc r29,r1
    ldd r25,Y+14
    lsr r25
    sbrc r19,0
    ori r25,128
    std Y+14,r25
    ldd r25,Y+13
    ror r25
    std Y+13,r25
#endif
    st Z,r0
    inc r24
4:  ret
#if JOUST_DIRECT_OBJECTS
.Ldelta_full:
    ldi r25,255
    st Y,r25
    ret
#endif
.size JoustMarkCells,.-JoustMarkCells


/* Shared by the bitmap insertion, rollback, and accepted-object paths. */
.section .progmem.data.JoustCellBits,"a",@progbits
.global JoustCellBits
.type JoustCellBits,@object
JoustCellBits:
    .byte 1,2,4,8,16,32,64,128
.size JoustCellBits,.-JoustCellBits
