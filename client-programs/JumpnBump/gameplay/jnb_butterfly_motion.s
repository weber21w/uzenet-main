/* SDL main.c update_objects butterfly behavior, adapted to native AVR.
 * Upstream: fabiangreffrath/jumpnbump, f5e7ae9a388fd085d9277230e2f12bf9c99c5619.
 * Derived from Brainchild Design / Chuck Mason / Florian Schulze / Come Chilliet,
 * distributed under GPL-2.0-or-later, as is the upstream game.
 * Position is scaled by 256; signed velocity/acceleration by 65536.
 * Separate visual RNG. Position precision and positive speed cap are adapted.
 * State is 20 bytes at bank-zero D0B0, between chat and audio state.
 * x,y axes: {position24, velocity16, acceleration16}; rng16, phase, ticks,
 * last game frame, valid marker. No persistent AVR SRAM. */
.section .text.JnbButterflyReset,"ax",@progbits
.global JnbButterflyReset
JnbButterflyReset:
    clr r20
    ldi r22,lo8(0xd0c3)
    ldi r23,hi8(0xd0c3)
    clr r24
    jmp SpiRamWriteU8

.section .text.JnbButterflyAdvance,"ax",@progbits
.global JnbButterflyAdvance
.type JnbButterflyAdvance,@function
JnbButterflyAdvance: /* SRAM state pointer in r25:24, loaded by caller */
 .irp r,r16,r17,r28,r29
    push \r
 .endr
    movw r28,r24
    ldd r18,Y+19
    cpi r18,167
    breq .Lbm_ready
    movw r26,r28
    ldi r18,20
1:  st X+,r1
    dec r18
    brne 1b
    /* A verified void cell; avoid an unbounded random spawn search. */
    ldi r24,72
    std Y+1,r24
    ldi r24,104
    std Y+8,r24
    ldi r24,0xe1
    std Y+14,r24
    ldi r24,0xac
    std Y+15,r24
    ldi r24,0x40
    std Y+4,r24
    std Y+11,r24
    ldi r24,2
    std Y+17,r24
    ldi r24,167
    std Y+19,r24
    rjmp .Lbm_update
.Lbm_ready:
    lds r18,jnb_frame_counter
    ldd r19,Y+18
    cp r18,r19
    brne .Lbm_update
    rjmp .Lbm_done
.Lbm_update:
    clr r16
    ldi r17,127
    rcall .Lbm_axis
    ldi r16,7
    ldi r17,63
    rcall .Lbm_axis
    ldd r18,Y+4
    andi r18,128
    ldd r19,Y+16
    mov r20,r19
    andi r20,128
    cp r18,r20
    breq 1f
    mov r19,r18
    ldi r20,2
    std Y+17,r20
1:  ldd r20,Y+17
    dec r20
    brne 2f
    ldi r20,2
    inc r19
    mov r18,r19
    andi r18,127
    cpi r18,10
    brlo 2f
    subi r19,10
2:  std Y+16,r19
    std Y+17,r20
    lds r18,jnb_frame_counter
    std Y+18,r18
.Lbm_done:
 .irp r,r29,r28,r17,r16
    pop \r
 .endr
    ret
.size JnbButterflyAdvance,.-JnbButterflyAdvance

/* Internal axis helper. r16=axis byte offset, r17=random range mask.
 * Y is the state base; other call-clobbered registers are scratch. */
.Lbm_axis:
    movw r24,r28
    adiw r24,14
    call JnbRandomNext
    and r24,r17
    mov r18,r17
    inc r18
    lsr r18
    sub r24,r18
    clr r25
    sbrc r24,7
    com r25
    rcall .Lbm_pointer
    ldd r18,Z+5
    ldd r19,Z+6
    add r24,r18
    adc r25,r19
    /* Prior acceleration is bounded; only high bytes 04 and FB overflow. */
    cpi r25,4
    brne 1f
    clr r24
    rjmp 2f
1:  cpi r25,251
    brne 2f
    clr r24
    ldi r25,252
2:  std Z+5,r24
    std Z+6,r25
    ldd r20,Z+3
    ldd r21,Z+4
    add r20,r24
    adc r21,r25
    brvc 3f
    ldi r20,255
    ldi r21,127
    sbrs r25,7
    rjmp 3f
    clr r20
    ldi r21,128
3:  std Z+3,r20
    std Z+4,r21
    clr r18
    sbrc r21,7
    com r18
    ld r24,Z
    ldd r25,Z+1
    ldd r26,Z+2
    /* Position has eight fractional bits. Discard sub-1/256-pixel velocity. */
    add r24,r21
    adc r25,r18
    adc r26,r18
    mov r27,r26
    mov r26,r25
    clr r18
    tst r16
    brne 5f
    ldi r18,16
5:  cp r26,r18
    cpc r27,r1
    brge 6f
    mov r26,r18
    clr r27
    rjmp .Lbm_bound
6:  ldi r18,255
    clr r19
    tst r16
    brne 7f
    ldi r18,94
    ldi r19,1
7:  cp r18,r26
    cpc r19,r27
    brge .Lbm_position
    movw r26,r18
.Lbm_bound:
    clr r24
    mov r25,r26
    mov r26,r27
    st Z,r24
    std Z+1,r25
    std Z+2,r26
    rcall .Lbm_bounce
    rjmp .Lbm_obstacle
.Lbm_position:
    mov r25,r26
    mov r26,r27
    st Z,r24
    std Z+1,r25
    std Z+2,r26
.Lbm_obstacle:
    ldd r24,Y+1
    ldd r25,Y+2
    ldd r22,Y+8
    ldd r23,Y+9
    call JnbBanAtPixel
    tst r24
    breq .Lbm_axis_return
    rcall .Lbm_pointer
    ldd r24,Z+1
    ldd r25,Z+2
    ldd r18,Z+4
    tst r18
    brmi 8f
    sbiw r24,16
    ori r24,15
    rjmp 9f
8:  adiw r24,16
    andi r24,240
9:  st Z,r1
    std Z+1,r24
    std Z+2,r25
    rjmp .Lbm_bounce
.Lbm_axis_return:
    ret
.Lbm_pointer:
    movw r30,r28
    add r30,r16
    adc r31,r1
    ret
.Lbm_bounce:
    ldd r20,Z+3
    ldd r21,Z+4
    /* Divide before negation, with ceil correction: exact (-v)>>2,
     * including v=-32768, whose negation does not fit in 16 bits. */
    mov r18,r20
    andi r18,3
    asr r21
    ror r20
    asr r21
    ror r20
    com r20
    com r21
    subi r20,255
    sbci r21,255
    tst r18
    breq 1f
    subi r20,1
    sbci r21,0
1:  std Z+3,r20
    std Z+4,r21
    std Z+5,r1
    std Z+6,r1
    ret
