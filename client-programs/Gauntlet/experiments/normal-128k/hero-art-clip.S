/* Feasibility prototype, not linked into the game.
 * Bank-one source r25:r24, destination r23:r22, fine Y r20 (0..7).
 * Fixed normal hero slot list at s240_pair_lut+144, height sixteen.
 * Read the contiguous source span whose rows have any drawable slot.
 * Ordinary AVR ABI; skips a zero-length transfer. */
.section .text.HeroArtReadClipped,"ax",@progbits
.global HeroArtReadClipped
.type HeroArtReadClipped,@function
HeroArtReadClipped:
    movw r26,r24
    ldi r30,lo8(s240_pair_lut+144)
    ldi r31,hi8(s240_pair_lut+144)
    clr r21
    ldi r19,1
.Lclip_band:
    ld r24,Z+
    ld r25,Z+
    and r24,r25
    ld r25,Z+
    and r24,r25
    cpi r24,254
    brsh 1f
    or r21,r19
1:  lsl r19
    cpi r19,8
    brlo .Lclip_band
    tst r20
    brne 1f
    andi r21,3
1:  tst r21
    breq .Lclip_done
    clr r18
    sbrc r21,0
    rjmp .Lclip_start
    ldi r18,8
    sbrs r21,1
    ldi r18,16
    sub r18,r20
.Lclip_start:
    ldi r19,16
    sbrc r21,2
    rjmp .Lclip_end
    sub r19,r20
    sbrs r21,1
    subi r19,8
.Lclip_end:
    sub r19,r18
    breq .Lclip_done
    lsl r18
    lsl r18
    lsl r18
    add r26,r18
    adc r27,r1
    add r22,r18
    adc r23,r1
    movw r24,r26
    mov r20,r19
    lsl r20
    lsl r20
    lsl r20
    jmp SpiReadSmall1
.Lclip_done:
    ret
.size HeroArtReadClipped,.-HeroArtReadClipped
