/* Compact exact odd-X fallback. Pair-aligned gameplay keeps the fast spans.
 * Fragment setup supplies physical source start r18, dest X r20, pixel
 * width r17 and height r19. r4..r7 hold one decoded source row. */
.L_general_dispatch:
.L_odd_row:
    rcall .L_decode_odd_row
    movw r26,r14
    mov r22,r20
    lsr r22
    add r26,r22
    adc r27,r1
    mov r22,r20
    mov r16,r18
    mov r23,r17
.L_odd_pixel:
    mov r24,r16
    lsr r24
    breq .L_odd_src0
    cpi r24,1
    breq .L_odd_src1
    cpi r24,2
    breq .L_odd_src2
    mov r24,r7
    rjmp .L_odd_source
.L_odd_src0:
    mov r24,r4
    rjmp .L_odd_source
.L_odd_src1:
    mov r24,r5
    rjmp .L_odd_source
.L_odd_src2:
    mov r24,r6
.L_odd_source:
    sbrc r16,0
    swap r24
    andi r24,15
    cpi r24,15
    breq .L_odd_advance
    lds r30,arcade_coop
    sbrs r30,3
    rjmp 1f
    mov r30,r24
    dec r30
    cpi r30,2
    brsh 1f
    subi r24,lo8(-3)
1:
    ld r30,X
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r30,Z
    sbrc r22,0
    rjmp .L_odd_high
    andi r30,240
    or r24,r30
    rjmp .L_odd_encode
.L_odd_high:
    andi r30,15
    swap r24
    or r24,r30
.L_odd_encode:
    mov r30,r24
    ldi r31,hi8(PaletteStandardToExtendedTable)
    lpm r24,Z
    st X,r24
.L_odd_advance:
    sbrc r22,0
    adiw r26,1
    inc r22
    sbrc r25,0
    rjmp .L_odd_back
    inc r16
    rjmp .L_odd_next
.L_odd_back:
    dec r16
.L_odd_next:
    dec r23
    breq .L_odd_row_done
    rjmp .L_odd_pixel
.L_odd_row_done:
    sbrc r25,1
    sbiw r28,8
    ldi r24,4
    add r14,r24
    adc r15,r1
    dec r19
    breq .L_odd_done
    rjmp .L_odd_row
.L_odd_done:
    rjmp .L_restore_odd

.L_decode_odd_row:
    movw r30,r28
    lpm r24,Z+
    movw r28,r30
    rcall .L_decode_odd_code
    mov r4,r24
    movw r30,r28
    lpm r24,Z+
    movw r28,r30
    rcall .L_decode_odd_code
    mov r5,r24
    movw r30,r28
    lpm r24,Z+
    movw r28,r30
    rcall .L_decode_odd_code
    mov r6,r24
    movw r30,r28
    lpm r24,Z+
    movw r28,r30
    rcall .L_decode_odd_code
    mov r7,r24
    ret
.L_decode_odd_code:
    cpi r24,225
    brlo .L_decode_odd_opaque
    cpi r24,240
    brsh .L_decode_odd_high
    subi r24,225
    ori r24,240
    ret
.L_decode_odd_high:
    cpi r24,255
    breq .L_decode_odd_done
    subi r24,240
    swap r24
    ori r24,15
.L_decode_odd_done:
    ret
.L_decode_odd_opaque:
    mov r30,r24
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r24,Z
    ret
