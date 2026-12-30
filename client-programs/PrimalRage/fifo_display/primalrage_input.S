/* Six native one-step Power commands. Three packed bytes; foreground leaf.
 * ABI: r25:r24 -> clocks, r23:r22 = native held/edge sample.
 * No callee-saved registers, SRAM temporaries, I/O or interrupt masking.
 * Match order: simultaneous P/K, quick-held fierce-edge P/K, reverse P/K.
 */
.section .text.PrimalBasicPowersStep,"ax",@progbits
.global PrimalBasicPowersStep
.type PrimalBasicPowersStep,@function
PrimalBasicPowersStep:
    movw r30,r24
    clr r18
    clr r19
    mov r20,r23
    andi r20,12
    brne .Lpower_kick_matches
    sbrs r22,0
    rjmp .Lpower_punch_second
    sbrc r22,1
    ori r18,1
    sbrc r23,1
    ori r18,4
.Lpower_punch_second:
    sbrs r22,1
    rjmp .Lpower_kick_matches
    sbrc r23,0
    ori r18,2
.Lpower_kick_matches:
    mov r20,r23
    andi r20,3
    brne .Lpower_advance
    sbrs r22,2
    rjmp .Lpower_kick_second
    sbrc r22,3
    ori r19,1
    sbrc r23,3
    ori r19,4
.Lpower_kick_second:
    sbrs r22,3
    rjmp .Lpower_advance
    sbrc r23,2
    ori r19,2
.Lpower_advance:
    ldi r20,3
.Lpower_pair:
    ld r24,Z
    mov r25,r24
    andi r25,15
    breq .Lpower_punch_empty
    dec r24
    rjmp .Lpower_punch_done
.Lpower_punch_empty:
    sbrc r18,0
    ori r24,5
.Lpower_punch_done:
    mov r25,r24
    andi r25,240
    breq .Lpower_kick_empty
    subi r24,16
    rjmp .Lpower_kick_done
.Lpower_kick_empty:
    sbrc r19,0
    ori r24,80
.Lpower_kick_done:
    st Z+,r24
    lsr r18
    lsr r19
    dec r20
    brne .Lpower_pair
    ret
.size PrimalBasicPowersStep,.-PrimalBasicPowersStep
