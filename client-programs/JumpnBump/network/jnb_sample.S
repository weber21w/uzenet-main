/* pads r24:r25, ages r22:r23, advance flags r20, physical pad r18.
 * Return compact pads in r24:r25. Advance only remote ages, saturating at
 * 120; suppress remote input at/above 120. No private stack or saved regs. */
.section .text.JnbNetSample,"ax",@progbits
.global JnbNetSample
.type JnbNetSample,@function
.macro REMOTE
    ld r19,Z
    sbrs r20,1
    rjmp 1f
    cpi r19,120
    brsh 1f
    inc r19
    st Z,r19
1:  ld r18,X+
    cpi r19,120
    brlo 2f
    clr r18
2:  andi r18,7
    adiw r30,1
.endm
JnbNetSample:
    movw r26,r24
    movw r30,r22
    clr r24
    clr r25
    sbrc r18,6
    ori r24,1
    sbrc r18,7
    ori r24,2
    andi r18,17
    breq 1f
    ori r24,4
1:  st X+,r24
    adiw r30,1
    REMOTE
    swap r18
    or r24,r18
    REMOTE
    mov r25,r18
    REMOTE
    swap r18
    or r25,r18
    ret
.size JnbNetSample,.-JnbNetSample
/* This section is independent of the sampler and is discarded if unused. */
.section .text.JnbExpandPads,"ax",@progbits
.global JnbExpandPads
.type JnbExpandPads,@function
/* r25:24 = four compact nibbles; r23:22 = four-byte output. Return 1.
 * Each source bit is assigned, so no prior nibble can leak into the next.
 * Two source bytes, two nibbles each. Leaf, no saved registers or stack. */
JnbExpandPads:
    movw r26,r22
    ldi r20,2
    clr r18
.Lexpand_pads_byte:
    bst r24,0
    bld r18,6
    bst r24,1
    bld r18,7
    bst r24,2
    bld r18,4
    st X+,r18
    bst r24,4
    bld r18,6
    bst r24,5
    bld r18,7
    bst r24,6
    bld r18,4
    st X+,r18
    mov r24,r25
    dec r20
    brne .Lexpand_pads_byte
    ldi r24,1
    ret
.size JnbExpandPads,.-JnbExpandPads
