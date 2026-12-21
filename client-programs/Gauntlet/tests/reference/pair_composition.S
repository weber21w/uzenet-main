/* Retained pre-lookup arithmetic composition. */
.section .text.ComposeHeroRowReference,"ax",@progbits
.global ComposeHeroRowReference
ComposeHeroRowReference:
    push r14
    push r15
    push r28
    push r29
    mov r0,r14
    /* Y advances the source directly; slots remain in a preserved pair.
     * PairEncodeReferenceR22 owns Z, so source reads no longer shuttle through Z. */
    movw r28,r24
    movw r14,r22
    mov r23,r18
    andi r23,1
    lsr r18
    mov r25,r0
    add r25,r23
    clr r24
.Lhero_pair:
    tst r23
    breq .Lhero_even
    mov r19,r24
    swap r19
    andi r19,240
    cpi r25,1
    breq .Lhero_value
    ld r24,Y+
    mov r22,r24
    swap r22
    andi r22,15
    or r19,r22
    rjmp .Lhero_value
.Lhero_even:
    ld r19,Y+
.Lhero_value:
    tst r19
    brne .Lhero_nonzero
    rjmp .Lhero_next
.Lhero_nonzero:
    mov r22,r18
    lsr r22
    lsr r22
    movw r30,r14
    add r30,r22
    adc r31,r1
    ld r22,Z
    cpi r22,254
    brsh .Lhero_next
    lsl r22
    lsl r22
    /* Slot*4 and the pair offset have disjoint low bits. Combine them
     * before the sole 16-bit row addition, including unaligned row bases. */
    mov r26,r18
    andi r26,3
    or r26,r22
    mov r27,r21
    add r26,r20
    adc r27,r1
    mov r22,r19
    andi r22,15
    breq .Lhero_background
    /* With a nonzero low nibble, equality means the high pixel is clear. */
    cp r22,r19
    breq .Lhero_background
    mov r22,r19
    tst r16
    breq .Lhero_store
    mov r22,r16
    andi r22,15
    swap r22
    mov r19,r16
    andi r19,15
    or r22,r19
    rjmp .Lhero_store
.Lhero_background:
    ld r22,X
    ldi r30,lo8(pair_decode)
    ldi r31,hi8(pair_decode)
    add r30,r22
    adc r31,r1
    lpm r22,Z
    mov r0,r19
    andi r19,240
    breq .Lhero_low
    andi r22,15
    tst r16
    breq .Lhero_high_color
    mov r19,r16
    andi r19,15
    swap r19
.Lhero_high_color:
    or r22,r19
.Lhero_low:
    mov r19,r0
    andi r19,15
    breq .Lhero_store
    andi r22,240
    tst r16
    breq .Lhero_low_color
    mov r19,r16
    andi r19,15
.Lhero_low_color:
    or r22,r19
.Lhero_store:
    rcall PairEncodeReferenceR22
    st X,r22
.Lhero_next:
    inc r18
    dec r25
    breq .Lhero_done
    rjmp .Lhero_pair
.Lhero_done:
    pop r29
    pop r28
    pop r15
    pop r14
    ret

/* Foreground pair encoder: same 256-entry mapping as player_codec.h.
 * Custom ABI: r22 in/out; clobbers r0,r19,Z and flags; restores zero r1.
 * Row a starts at a*(32-a). Off-diagonal pairs alternate orientation.
 * The final row rotates its low nibble to close the palette sequence. */
.section .text.PairEncodeReference,"ax",@progbits
.global PairEncodeReference
PairEncodeReference:
    mov r22,r24
    rcall PairEncodeReferenceR22
    mov r24,r22
    ret
.section .text.PairEncodeReferenceR22,"ax",@progbits
.global PairEncodeReferenceR22
PairEncodeReferenceR22:
    mov r19,r22
    andi r19,15
    swap r22
    andi r22,15
    cpi r22,15
    brne .Lencode_normal
    subi r19,1
    brcc .Lencode_normal
    ldi r22,255
    ret
.Lencode_normal:
    cp r22,r19
    breq .Lencode_equal
    brlo .Lencode_upper
    sub r22,r19
    mov r30,r19
    lsl r22
    rjmp .Lencode_base
.Lencode_upper:
    sub r19,r22
    mov r30,r22
    lsl r19
    dec r19
    mov r22,r19
    rjmp .Lencode_base
.Lencode_equal:
    mov r30,r22
    clr r22
.Lencode_base:
    ldi r19,32
    sub r19,r30
    mul r19,r30
    add r22,r0
    clr r1
    ret

/* Triangular pair palette, with no per-entry index multiplication or SPI read. */
