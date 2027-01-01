/* GPL-3.0-or-later. Optimized six-byte MKUTIL nrand, ATmega644 ABI.
 * r25:r24 -> {first,second,addend}; result r25:r24. All preserved registers
 * and r1 remain intact. Cross-checked against cpu_random.c and source oracle.
 * Standalone native-AI preparation; not linked into the current game.
 */
.text
.global umk3_nrand
.type umk3_nrand,@function
umk3_nrand:
    movw r26,r24
    ld r18,X+
    ld r19,X+
    ld r20,X+
    ld r21,X+
    ld r22,X+
    ld r23,X+
    movw r30,r20
    .rept 5
    lsl r30
    rol r31
    .endr
    movw r24,r22
    .rept 3
    lsl r24
    rol r25
    .endr
    add r30,r24
    adc r31,r25
    sbiw r30,1
    eor r30,r18
    eor r31,r19
    sub r30,r20
    sbc r31,r21
    eor r30,r22
    eor r31,r23
    subi r22,255
    sbci r23,255
    cp r20,r22
    cpc r21,r23
    brge 1f
    subi r22,255
    sbci r23,255
1:  sbiw r26,6
    st X+,r20
    st X+,r21
    st X+,r30
    st X+,r31
    st X+,r22
    st X+,r23
    movw r24,r30
    ret
.size umk3_nrand,.-umk3_nrand
