#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Caller gates FETCH and successful status. n r24, reply r22:r23.
 * Return true to continue RX, including when tail-called by ScoreReplyHead.
 * Workspace is not pure: keep every borrow and its intervening read/store.
 * Preserve n, captured key/error, and reply pointer across those callbacks. */
.section .text.JoustNet_ScoreFetchReply,"ax",@progbits
.global JoustNet_ScoreFetchReply
.type JoustNet_ScoreFetchReply,@function
JoustNet_ScoreFetchReply:
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    movw r28,r22
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-116)
    sbci r31,hi8(-116)
    ld r17,Z
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-111)
    sbci r31,hi8(-111)
    ld r18,Z
    cp r17,r18
    brne .Lfetch_idle
    cpi r16,8
    brne .Lfetch_error
    ldd r18,Y+3
    cpi r18,JN_USCORE_PENDING
    brne .Lfetch_error
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-104)
    sbci r31,hi8(-104)
    ldd r18,Y+4
    st Z+,r18
    ldd r18,Y+5
    st Z+,r18
    ldd r18,Y+6
    st Z+,r18
    ldd r18,Y+7
    st Z,r18
    call JoustNet_Workspace
    movw r28,r24
    subi r28,lo8(-109)
    sbci r29,hi8(-109)
    st Y,r1
    call JoustNet_Workspace
    /* Match the linked C assignment value: the next borrow may change the
     * inner destination, so reload it before storing the outer result. */
    ld r18,Y
    movw r30,r24
    subi r30,lo8(-108)
    sbci r31,hi8(-108)
    st Z,r18
    ldi r18,JN_SCORE_ROW_NEXT
    rjmp .Lfetch_phase
.Lfetch_error:
    ldi r17,JN_USCORE_ERROR
    cpi r16,4
    brlo .Lfetch_error_store
    ldd r17,Y+3
.Lfetch_error_store:
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-110)
    sbci r31,hi8(-110)
    st Z,r17
    lds r18,net+JN_SCORE_FLAGS
    andi r18,191
    sts net+JN_SCORE_FLAGS,r18
.Lfetch_idle:
    ldi r18,JN_SCORE_IDLE
.Lfetch_phase:
    sts joust_network_phase,r18
    ldi r24,1
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size JoustNet_ScoreFetchReply,.-JoustNet_ScoreFetchReply
#endif
