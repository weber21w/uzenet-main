/* Shift an extended-palette RAM tile by one pixel using a neighboring edge.
 * dst r25:r24, edge r23:r22, flags r20: bit0=edge SRAM, bit1=right.
 * Two saved pointer registers, no temporary row buffer or tile allocation. */
.section .text.JoustShiftTile,"ax",@progbits
.global JoustShiftTile
.type JoustShiftTile,@function
JoustShiftTile:
    push r28
    push r29
    movw r26,r24
    movw r28,r22
    ldi r18,8
1:  movw r30,r28
    sbrs r20,0
    lpm r21,Z
    sbrc r20,0
    ld r21,Z
    mov r30,r21
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r21,Z
    ldi r19,4
    sbrs r20,1
    rjmp 3f
    swap r21
    andi r21,15
2:  ld r22,X
    mov r30,r22
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r22,Z
    mov r30,r22
    andi r30,15
    swap r30
    or r30,r21
    swap r22
    andi r22,15
    mov r21,r22
    ldi r31,hi8(PaletteStandardToExtendedTable)
    lpm r30,Z
    st X+,r30
    dec r19
    brne 2b
    rjmp 6f
3:  ld r22,X+
    mov r30,r22
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r22,Z
    mov r23,r21
    cpi r19,1
    breq 4f
    ld r30,X
    lpm r23,Z
4:  andi r23,15
    swap r23
    swap r22
    andi r22,15
    mov r30,r22
    or r30,r23
    ldi r31,hi8(PaletteStandardToExtendedTable)
    lpm r30,Z
    st -X,r30
    adiw r26,1
    dec r19
    brne 3b
6:  adiw r28,4
    dec r18
    brne 1b
    pop r29
    pop r28
    ret
.size JoustShiftTile,.-JoustShiftTile
