/* Execute production native OAM emission against original-execution vectors. */
.section .bss
.global spy_oam,oracle_status,oracle_remaining
spy_oam: .skip 256
oracle_status: .skip 1
oracle_remaining: .skip 2
.section .progmem.oam_fixture,"a",@progbits
oracle_vectors:
    .incbin "../data/tests/oam-vectors.bin"
.section .text.main,"ax",@progbits
.global main,oracle_done
main:
    cli
    ldi r30,lo8(oracle_vectors)
    ldi r31,hi8(oracle_vectors)
    lpm r16,Z+
    lpm r17,Z+
    movw r28,r30
.Lcase:
    ldi r26,lo8(spy_oam)
    ldi r27,hi8(spy_oam)
    ldi r18,11
    clr r19
.Lseed:
    st X+,r18
    subi r18,lo8(-37)
    dec r19
    brne .Lseed
    movw r30,r28
    lpm r24,Z+
    lpm r22,Z+
    lpm r20,Z+
    lpm r18,Z+
    sts spy_oam_count,r18
    movw r28,r30
    call spy_draw_command
    tst r24
    brne .Lfail
    movw r30,r28
    lpm r19,Z+
    lds r18,spy_oam_count
    cp r18,r19
    brne .Lfail
    ldi r26,lo8(spy_oam)
    ldi r27,hi8(spy_oam)
    clr r20
.Lcompare:
    lpm r19,Z+
    ld r18,X+
    cp r18,r19
    brne .Lfail
    dec r20
    brne .Lcompare
    movw r28,r30
    subi r16,1
    sbci r17,0
    brne .Lcase
    /* Source $9085 hides Y but retains every other OAM byte. */
    call spy_begin_oam
    lds r18,spy_oam_count
    tst r18
    brne .Lfail
    ldi r26,lo8(spy_oam)
    ldi r27,hi8(spy_oam)
    ldi r20,64
.Lhidden:
    ld r18,X
    cpi r18,240
    brne .Lfail
    adiw r26,4
    dec r20
    brne .Lhidden
    ldi r18,1
    sts oracle_status,r18
    rjmp oracle_done
.Lfail:
    sts oracle_remaining,r16
    sts oracle_remaining+1,r17
    ldi r18,255
    sts oracle_status,r18
oracle_done:
    rjmp oracle_done
