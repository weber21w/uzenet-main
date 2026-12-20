/* Isolated native AVR oracle fixture; no game or kernel behavior is stubbed
 * inside the helpers. Compare their actual CPU execution to 6502-derived data.
 */
.section .bss
.global oracle_status,oracle_remaining
oracle_status: .skip 1
oracle_remaining: .skip 2
oracle_xy: .skip 2
.section .progmem.oracle,"a",@progbits
oracle_vectors:
    .incbin "../data/tests/direction-vectors.bin"
.section .text.main,"ax",@progbits
.global main,oracle_done
main:
    cli
    clr r1
    ldi r28,lo8(oracle_vectors)
    ldi r29,hi8(oracle_vectors)
    ldi r16,lo8(1280)
    ldi r17,hi8(1280)
.Lcase:
    movw r30,r28
    lpm r14,Z+                 /* kind */
    lpm r18,Z+                 /* input X or lookup input */
    lpm r19,Z+                 /* input Y */
    lpm r22,Z+                 /* direction */
    lpm r12,Z+                 /* expected X/lookup result */
    lpm r13,Z+                 /* expected Y */
    movw r28,r30
    tst r14
    brne .Lstep
    mov r24,r18
    call spy_direction_8990
    cp r24,r12
    brne .Lfail
    rjmp .Lnext
.Lstep:
    sts oracle_xy,r18
    sts oracle_xy+1,r19
    ldi r24,lo8(oracle_xy)
    ldi r25,hi8(oracle_xy)
    call spy_step_899b
    lds r18,oracle_xy
    lds r19,oracle_xy+1
    cp r18,r12
    brne .Lfail
    cp r19,r13
    brne .Lfail
.Lnext:
    subi r16,1
    sbci r17,0
    brne .Lcase
    ldi r18,1
    sts oracle_status,r18
    rjmp oracle_done
.Lfail:
    ldi r18,2
    sts oracle_status,r18
    sts oracle_remaining,r16
    sts oracle_remaining+1,r17
oracle_done:
    rjmp oracle_done
