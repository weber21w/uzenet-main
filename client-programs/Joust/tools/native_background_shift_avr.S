/* Shake visitor: context ignored; left r22, right r20, row r18,
 * signed shift r16. Native callers supply an inclusive span in columns 0..19.
 * Traverse against movement, preserving the unmodified neighbor edge.
 * No persistent scratch, no work moved into a different field.
 */
#if VRAM_TILES_H != 20
#error Background shaking requires twenty columns
#endif
.section .text.JoustShiftBackground,"ax",@progbits
.global JoustShiftBackground
.type JoustShiftBackground,@function
JoustShiftBackground:
    sub r20,r22
    inc r20
    brne 1f
    ret
1:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r14,r20
    mov r15,r22
    cp r1,r16
    brlt .Lshake_right
    clr r16
    rjmp .Lshake_start
.Lshake_right:
    add r15,r20
    dec r15
    ldi r16,2
.Lshake_start:
    ldi r19,20
    mul r18,r19
    movw r28,r0
    clr r1
    add r28,r15
    adc r29,r1
    subi r28,lo8(-(vram))
    sbci r29,hi8(-(vram))
.Lshake_cell:
    andi r16,2
    ldi r18,128
    movw r30,r28
    sbrc r16,1
    rjmp .Lshake_neighbor_left
    mov r19,r15
    cpi r19,19
    breq .Lshake_edge
    adiw r30,1
    rjmp .Lshake_neighbor
.Lshake_neighbor_left:
    tst r15
    breq .Lshake_edge
    sbiw r30,1
.Lshake_neighbor:
    ld r18,Z
.Lshake_edge:
    mov r19,r18
    andi r19,127
    ldi r20,32
    mul r19,r20
    movw r12,r0
    clr r1
    sbrs r18,7
    rjmp .Lshake_ram_edge
    ldi r30,lo8(JoustUzeboxTileBankBg)
    ldi r31,hi8(JoustUzeboxTileBankBg)
    rjmp .Lshake_add_edge
.Lshake_ram_edge:
    ori r16,1
    ldi r30,lo8(ram_tiles)
    ldi r31,hi8(ram_tiles)
.Lshake_add_edge:
    add r12,r30
    adc r13,r31
    sbrs r16,1
    rjmp .Lshake_tile
    ldi r18,3
    add r12,r18
    adc r13,r1
.Lshake_tile:
    ld r17,Y
    sbrs r17,7
    rjmp .Lshake_shift
    mov r24,r17
    andi r24,127
    lds r17,free_tile_index
    mov r22,r17
    mov r18,r17
    inc r18
    sts free_tile_index,r18
    call CopyTileToRam
    st Y,r17
.Lshake_shift:
    ldi r18,32
    mul r17,r18
    movw r24,r0
    clr r1
    subi r24,lo8(-(ram_tiles))
    sbci r25,hi8(-(ram_tiles))
    movw r22,r12
    mov r20,r16
    call JoustShiftTile
    sbrc r16,1
    rjmp .Lshake_previous
    inc r15
    adiw r28,1
    rjmp .Lshake_next
.Lshake_previous:
    dec r15
    sbiw r28,1
.Lshake_next:
    dec r14
    breq .Lshake_done
    rjmp .Lshake_cell
.Lshake_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
.Lshake_return:
    ret
.size JoustShiftBackground,.-JoustShiftBackground
