/* Background visitor ABI: ignored context r25:r24; x r22, y r20, tile r18.
 * Span ABI: left r22, right r20, row r18, tile r16 (preserved).
 * Inclusive in-row spans; zero length (right==left-1) is a no-op.
 * The shared mapper touches only r24, Z and arithmetic flags. The visitors
 * rely on that local clobber contract. No persistent scratch allocation.
 */
#if VRAM_TILES_H != 20
#error Background visitors require twenty columns
#endif
.section .text.JoustMapBackground,"ax",@progbits
.global JoustMapBackground
.type JoustMapBackground,@function
JoustMapBackground:
    cpi r24,160
    brlo 1f
    subi r24,128
    rjmp 2f
1:  cpi r24,23
    brlo 2f
    subi r24,-64
2:  mov r30,r24
    ldi r31,0
    subi r30,lo8(-(JoustUzeboxTileBankBgRemap))
    sbci r31,hi8(-(JoustUzeboxTileBankBgRemap))
    lpm r24,Z
    ret
.size JoustMapBackground,.-JoustMapBackground

.section .text.JoustPutBackgroundSpan,"ax",@progbits
.global JoustPutBackgroundSpan
.type JoustPutBackgroundSpan,@function
JoustPutBackgroundSpan:
    cpi r18,SCREEN_TILES_V
    brsh .Lspan_done
    sub r20,r22
    inc r20
    breq .Lspan_done
    mov r24,r16
    rcall JoustMapBackground
    ori r24,128
    ldi r19,20
    mul r18,r19
    movw r30,r0
    clr r1
    add r30,r22
    adc r31,r1
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
.Lspan_byte:
    st Z+,r24
    dec r20
    brne .Lspan_byte
.Lspan_done:
    ret
.size JoustPutBackgroundSpan,.-JoustPutBackgroundSpan

.section .text.JoustMarkBackgroundTile,"ax",@progbits
.global JoustMarkBackgroundTile
.type JoustMarkBackgroundTile,@function
JoustMarkBackgroundTile:
    cpi r20,SCREEN_TILES_V
    brsh .Lmark_done
    cpi r18,224
    brsh .Lmark_cell
    mov r24,r18
    rcall JoustMapBackground
    sbrs r24,7
    ret
.Lmark_cell:
    ldi r19,20
    mul r20,r19
    movw r30,r0
    clr r1
    add r30,r22
    adc r31,r1
    mov r18,r30
    andi r18,7
    ldi r19,1
    rjmp .Lmark_test
.Lmark_shift:
    lsl r19
.Lmark_test:
    dec r18
    brpl .Lmark_shift
    ldi r18,3
.Lmark_index:
    lsr r31
    ror r30
    dec r18
    brne .Lmark_index
    subi r30,lo8(-(joust_native_tile_scratch))
    sbci r31,hi8(-(joust_native_tile_scratch))
    ld r24,Z
    or r24,r19
    st Z,r24
.Lmark_done:
    ret
.size JoustMarkBackgroundTile,.-JoustMarkBackgroundTile

.section .text.JoustPutBackgroundTile,"ax",@progbits
.global JoustPutBackgroundTile
.type JoustPutBackgroundTile,@function
JoustPutBackgroundTile:
    cpi r20,SCREEN_TILES_V
    brsh .Ltile_return
    cpi r18,224
    brlo .Ltile_regular
    mov r24,r22
    mov r22,r20
    mov r20,r18
    andi r20,7
    jmp JoustLavaEdge
.Ltile_regular:
    push r28
    push r29
    ldi r19,20
    mul r20,r19
    movw r28,r0
    clr r1
    add r28,r22
    adc r29,r1
    subi r28,lo8(-(vram))
    sbci r29,hi8(-(vram))
    mov r24,r18
    rcall JoustMapBackground
    sbrc r24,7
    rjmp .Ltile_patch
    ori r24,128
    st Y,r24
    rjmp .Ltile_done
.Ltile_patch:
    push r16
    andi r24,127
    ldi r19,4
    mul r24,r19
    movw r22,r0
    clr r1
    subi r22,lo8(-(JoustNativeBgPatches))
    sbci r23,hi8(-(JoustNativeBgPatches))
    lds r16,free_tile_index
    mov r24,r16
    mov r18,r16
    inc r18
    sts free_tile_index,r18
    call JoustPatchBackground
    st Y,r16
    pop r16
.Ltile_done:
    pop r29
    pop r28
.Ltile_return:
    ret
.size JoustPutBackgroundTile,.-JoustPutBackgroundTile
