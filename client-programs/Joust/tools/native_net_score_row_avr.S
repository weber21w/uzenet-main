#include "native_net_queries_avr.h"
#if WITH_UZENET
/* ROW uses the fixed RX reply, a 13-byte displayed row, a captured request
 * key, and metadata at workspace+104. r24 is the validated reply length. */
.section .text.JoustNet_ScoreRowReply,"ax",@progbits
.global JoustNet_ScoreRowReply
.type JoustNet_ScoreRowReply,@function
JoustNet_ScoreRowReply:
    push r16
    push r28
    push r29
    mov r16,r24
    call JoustNet_Workspace
    movw r28,r24
    movw r30,r24
    subi r30,lo8(-104)
    sbci r31,hi8(-104)
    movw r26,r30
    adiw r26,12
    ldi r18,4
.Lrow_key:
    ld r19,X+
    ld r20,Z+
    cp r19,r20
    breq .Lrow_key_match
    rjmp .Lrow_stale
.Lrow_key_match:
    dec r18
    brne .Lrow_key
    sbiw r30,4
    lds r18,net+3
    cpi r16,4
    brlo .Lrow_bad_early
    cpi r18,JN_USCORE_PENDING
    brne .Lrow_not_pending
    rjmp .Lrow_next
.Lrow_not_pending:
    cpi r16,6
    brne .Lrow_validate
    cpi r18,JN_USCORE_EMPTY
    brne .Lrow_bad_early
    lds r19,net+4
    std Z+4,r19
    rjmp .Lrow_result
.Lrow_bad_early:
    rjmp .Lrow_bad
.Lrow_validate:
    cpi r16,12
    brlo .Lrow_bad_early
    tst r18
    brne .Lrow_bad_early
    lds r19,net+4
    cpi r19,9
    brsh .Lrow_bad
    lds r20,net+5
    ldd r21,Z+5
    cp r20,r21
    brne .Lrow_bad
    lds r21,net+11
    cpi r21,14
    brsh .Lrow_bad
    mov r22,r21
    subi r22,-12
    cp r16,r22
    brne .Lrow_bad
    ldi r22,13
    mul r20,r22
    movw r26,r28
    add r26,r0
    adc r27,r1
    clr r1
    lds r22,net+6
    st X+,r22
    ldi r22,' '
    ldi r20,8
.Lrow_pad:
    st X+,r22
    dec r20
    brne .Lrow_pad
    movw r22,r26
    sbiw r26,8
    cpi r21,9
    brlo .Lrow_name
    ldi r21,8
.Lrow_name:
    ldi r28,lo8(net+12)
    ldi r29,hi8(net+12)
    tst r21
    breq .Lrow_score
.Lrow_copy_name:
    ld r20,Y+
    st X+,r20
    dec r21
    brne .Lrow_copy_name
.Lrow_score:
    movw r26,r22
    lds r20,net+7
    st X+,r20
    lds r20,net+8
    st X+,r20
    lds r20,net+9
    st X+,r20
    lds r20,net+10
    st X,r20
    std Z+4,r19
    std Z+6,r1
    ldd r20,Z+5
    inc r20
    std Z+5,r20
    cp r20,r19
    brlo .Lrow_next
    rjmp .Lrow_clear
.Lrow_bad:
    cpi r16,4
    brsh .Lrow_result
    ldi r18,JN_USCORE_ERROR
.Lrow_result:
    std Z+6,r18
.Lrow_clear:
    lds r18,net+JN_SCORE_FLAGS
    andi r18,255-JN_SCORE_QUERY
    sts net+JN_SCORE_FLAGS,r18
.Lrow_stale:
    ldi r18,JN_SCORE_IDLE
    rjmp .Lrow_phase
.Lrow_next:
    ldi r18,JN_SCORE_ROW_NEXT
.Lrow_phase:
    sts joust_network_phase,r18
    pop r29
    pop r28
    pop r16
    ret
.size JoustNet_ScoreRowReply,.-JoustNet_ScoreRowReply
#endif
