/* Unlinked feasibility prototype. Bank-one source r25:r24, destination
 * r23:r22, signed viewport-relative top in r20 (encoded byte).
 * PRECONDITION: sixteen-pixel hero already accepted by vertical bounds:
 * relative top is -15..191; the drawable viewport is192pixels high.
 * Caller reuses its existing bounds arithmetic, storing the relative byte
 * in the existing preview stack slot. It costs three setup instructions
 * plus one extra cycle replacing LDI count with LDD relative top. */
.section .text.HeroArtReadBoundary,"ax",@progbits
.global HeroArtReadBoundary
.type HeroArtReadBoundary,@function
HeroArtReadBoundary:
    cpi r20,177
    brlo .Lboundary_full
    cpi r20,192
    brsh .Lboundary_top
    subi r20,176
    rjmp .Lboundary_count
.Lboundary_top:
    neg r20
    mov r18,r20
    lsl r18
    lsl r18
    lsl r18
    add r24,r18
    adc r25,r1
    add r22,r18
    adc r23,r1
.Lboundary_count:
    ldi r18,16
    sub r18,r20
    mov r20,r18
    lsl r20
    lsl r20
    lsl r20
    jmp SpiReadSmall1
.Lboundary_full:
    ldi r20,128
    jmp SpiReadSmall1
.size HeroArtReadBoundary,.-HeroArtReadBoundary
