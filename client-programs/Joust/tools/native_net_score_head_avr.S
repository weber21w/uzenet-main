#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Fill OPEN's borrowed request before tail-calling Request. offset r24.
 * Only offset 6 copies two bytes; all other offsets copy three. */
.section .text.JoustNet_ScoreOpen,"ax",@progbits
.global JoustNet_ScoreOpen
.type JoustNet_ScoreOpen,@function
JoustNet_ScoreOpen:
    mov r18,r24
    ori r18,JN_USCORE_OPEN_PART
    sts net+JN_REQUEST_ARG3,r18
    ldi r30,lo8(JoustNet_Config+3)
    ldi r31,hi8(JoustNet_Config+3)
    add r30,r24
    adc r31,r1
    ldi r20,3
    cpi r24,6
    brne .Lopen_copy
    ldi r20,2
.Lopen_copy:
    ldi r26,lo8(net+JN_REQUEST_ARG3+1)
    ldi r27,hi8(net+JN_REQUEST_ARG3+1)
    mov r18,r20
1:  lpm r19,Z+
    st X+,r19
    dec r18
    brne 1b
    inc r20
    ldi r24,JN_SCORE_OPEN
    ldi r22,JN_OP_SCORES
    jmp JoustNet_Request
.size JoustNet_ScoreOpen,.-JoustNet_ScoreOpen

/* Caller gates phase >= SCORE_CAPS. status r24, n r22, reply r20:r21.
 * True continues RX; false falls through to score ROW/default dispatch.
 * Failure still continues RX. CompleteStep and Request may clobber caller regs. */
.section .text.JoustNet_ScoreReplyHead,"ax",@progbits
.global JoustNet_ScoreReplyHead
.type JoustNet_ScoreReplyHead,@function
JoustNet_ScoreReplyHead:
    lds r18,joust_network_phase
    movw r30,r20
    cpi r18,JN_SCORE_SEND
    brne .Lhead_status
    lds r19,net+JN_SCORE_FLAGS
    sbrc r19,3
    rjmp .Lhead_status
    cpi r24,JN_UM_OK
    brne .Lhead_unavailable
    cpi r22,8
    brne .Lhead_unavailable
    ldd r20,Z+3
    cpi r20,JN_USCORE_PENDING
    breq .Lhead_complete
.Lhead_unavailable:
    ori r19,16
.Lhead_complete:
    ori r19,2
    sts net+JN_SCORE_FLAGS,r19
    call JoustNet_CompleteStep
    rjmp .Lhead_handled
.Lhead_status:
    cpi r24,JN_UM_OK
    brne .Lhead_fail
    cpi r18,JN_SCORE_CAPS
    breq .Lhead_caps
    cpi r18,JN_SCORE_OPEN
    breq .Lhead_open
    cpi r18,JN_SCORE_SEND
    breq .Lhead_idle
    cpi r18,JN_SCORE_FETCH
    brne .Lhead_unhandled
    mov r24,r22
    movw r22,r20
    jmp JoustNet_ScoreFetchReply
.Lhead_unhandled:
    clr r24
    ret
.Lhead_caps:
    cpi r22,7
    brne .Lhead_fail
    ldd r24,Z+3
    cpi r24,JN_USCORE_VERSION
    brne .Lhead_fail
    clr r24
    rjmp .Lhead_request
.Lhead_open:
    cpi r22,4
    brne .Lhead_fail
    ldd r24,Z+3
    tst r24
    brne .Lhead_fail
    lds r24,net+JN_REQUEST_ARG3
    andi r24,7
    subi r24,-3
    cpi r24,8
    brsh .Lhead_idle
.Lhead_request:
    call JoustNet_ScoreOpen
    rjmp .Lhead_handled
.Lhead_idle:
    ldi r24,JN_SCORE_IDLE
    sts joust_network_phase,r24
.Lhead_handled:
    ldi r24,1
    ret
.Lhead_fail:
    call JoustNet_Fail
    rjmp .Lhead_handled
.size JoustNet_ScoreReplyHead,.-JoustNet_ScoreReplyHead
#endif
