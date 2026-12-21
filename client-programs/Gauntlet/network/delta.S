#include <avr/io.h>
/* The unchanged C codec is the reference. No stack buffers: 128-byte blocks,
 * exact zero/literal XOR runs, raw XOR fallback at 128 encoded bytes. */
.section .text.GnDeltaEncode,"ax",@progbits
.global GnDeltaEncode
.type GnDeltaEncode,@function
GnDeltaEncode:
    push r28
    push r29
    movw r26,r24
    movw r28,r22
    movw r30,r20
    clr r18                       /* input cursor */
    clr r19                       /* output cursor */
.Lencode_run:
    ld r24,X
    ld r25,Y
    cp r24,r25
    ldi r22,0
    breq 1f
    ldi r22,128                    /* literal flag */
1:  clr r23                       /* run count */
.Lencode_scan:
    ld r24,X
    ld r25,Y
    cp r24,r25
    ldi r20,0
    breq 1f
    ldi r20,128
1:  cp r20,r22
    brne .Lencode_emit
    adiw r26,1
    adiw r28,1
    inc r23
    inc r18
    cpi r18,128
    brlo .Lencode_scan
.Lencode_emit:
    inc r19
    tst r22
    breq 1f
    add r19,r23
1:  cpi r19,128
    brsh .Lencode_raw
    mov r24,r23
    dec r24
    or r24,r22
    st Z+,r24
    tst r22
    breq .Lencode_next
    sub r26,r23
    sbc r27,r1
    sub r28,r23
    sbc r29,r1
1:  ld r24,X+
    ld r25,Y+
    eor r24,r25
    st Z+,r24
    dec r23
    brne 1b
.Lencode_next:
    cpi r18,128
    brlo .Lencode_run
    mov r24,r19
    rjmp .Lencode_return
.Lencode_raw:
    /* Undo the tentative encoded length; Z still points to run start. */
    dec r19
    tst r22
    breq 1f
    sub r19,r23
1:  sub r30,r19
    sbc r31,r1
    sub r26,r18
    sbc r27,r1
    sub r28,r18
    sbc r29,r1
    ldi r18,128
1:  ld r24,X+
    ld r25,Y+
    eor r24,r25
    st Z+,r24
    dec r18
    brne 1b
    clr r24
.Lencode_return:
    pop r29
    pop r28
    ret
.size GnDeltaEncode,.-GnDeltaEncode

.section .text.GnDeltaApply,"ax",@progbits
.global GnDeltaApply
.type GnDeltaApply,@function
GnDeltaApply:
    movw r26,r24
    movw r30,r22
    clr r24
    cpi r20,128
    brsh .Lapply_return
    ldi r18,128
    tst r20
    brne .Lapply_token
    ldi r20,128
    ldi r19,128
    clr r18
    rjmp .Lapply_literal
.Lapply_token:
    ld r22,Z+
    dec r20
    mov r19,r22
    andi r19,127
    inc r19
    cp r18,r19
    brlo .Lapply_return
    sub r18,r19
    sbrs r22,7
    rjmp .Lapply_skip
    cp r20,r19
    brlo .Lapply_return
.Lapply_literal:
    sub r20,r19
1:  ld r22,Z+
    ld r23,X
    eor r22,r23
    st X+,r22
    dec r19
    brne 1b
    tst r20
    brne .Lapply_token
    rjmp .Lapply_check
.Lapply_skip:
    add r26,r19
    adc r27,r1
    tst r20
    brne .Lapply_token
.Lapply_check:
    tst r18
    brne .Lapply_return
.Lapply_good:
    ldi r24,1
.Lapply_return:
    ret
.size GnDeltaApply,.-GnDeltaApply
