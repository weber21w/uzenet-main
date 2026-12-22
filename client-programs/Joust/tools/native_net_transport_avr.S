#include <avr/io.h>
#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Ordinary AVR ABI. Keep phase and deadline stores after accepted requests,
 * and inspect score/frontend state only after the flow callback returns. */
.section .text.JoustNet_Request,"ax",@progbits
.global JoustNet_Request
.type JoustNet_Request,@function
JoustNet_Request:
    ldi r18,lo8(net+42)
    ldi r19,hi8(net+42)
    rjmp JoustNet_SendRequest
.size JoustNet_Request,.-JoustNet_Request

.section .text.JoustNet_SendRequest,"ax",@progbits
.global JoustNet_SendRequest
.type JoustNet_SendRequest,@function
JoustNet_SendRequest:
    push r16
    mov r16,r24
    movw r30,r18
    std Z+2,r22
    movw r22,r18
    ldi r24,lo8(net)
    ldi r25,hi8(net)
    call um_request
    tst r24
    breq .Lrequest_done
    sts joust_network_phase,r16
    call GetVsyncCounter
    ldi r18,17
    movw r20,r24
    mul r18,r20
    movw r24,r0
    mul r18,r21
    add r25,r0
    clr r1
    sts net+JN_STARTED+1,r25
    sts net+JN_STARTED,r24
    ldi r24,1
.Lrequest_done:
    pop r16
    ret
.size JoustNet_SendRequest,.-JoustNet_SendRequest

.section .text.JoustNet_Fail,"ax",@progbits
.global JoustNet_Fail
.global JoustNet_FailFinal
.type JoustNet_Fail,@function
.type JoustNet_FailFinal,@function
JoustNet_Fail:
    lds r18,JoustNet_ExtFlags
    andi r18,255-JN_EXT_HAS_STATUS
    sts JoustNet_ExtFlags,r18
    lds r24,net+JN_SCORE_FLAGS
    sbrc r24,3
    rjmp JoustNet_FailFinal
    lds r24,net+JN_REASON
    cpi r24,255
    breq JoustNet_FailFinal
    lds r24,joust_network_phase
    cpi r24,JN_FAIL_STATUS
    breq JoustNet_FailFinal
    lds r24,net+JN_SERIAL_PHASE
    cpi r24,JN_UM_READY
    brne JoustNet_FailFinal
    lds r24,net+JN_SERIAL_PENDING
    lds r25,net+JN_SERIAL_LENGTH
    or r24,r25
    brne JoustNet_FailFinal
    /* Switch frontend to JERROR immediately so the presenter stops writing
     * sprites into the borrowed workspace while we fetch UM_STATUS_TEXT. */
    ldi r24,4
    sts joust_frontend_mode,r24
    call JoustNet_Workspace
    movw r30,r24
    std Z+(JN_STATUS_OFFSET-1),r1
    ldi r24,JN_FAIL_STATUS
    sts joust_network_phase,r24
    call JoustNet_Now
    sts net+JN_STARTED+1,r25
    sts net+JN_STARTED,r24
    ret
JoustNet_FailFinal:
    lds r24,joust_network_phase
    cpi r24,JN_FAIL_STATUS
    breq 1f
    lds r18,JoustNet_ExtFlags
    andi r18,255-JN_EXT_HAS_STATUS
    sts JoustNet_ExtFlags,r18
1:  ldi r24,lo8(net)
    ldi r25,hi8(net)
    clr r22
    call um_flow
    lds r24,net+JN_SCORE_FLAGS
    sbrs r24,3
    rjmp .Lfail_game
    sts _SFR_MEM_ADDR(UCSR0B),r1
    cbi _SFR_IO_ADDR(DDRA),7
    cbi _SFR_IO_ADDR(PORTA),7
    sts joust_network_phase,r1
    ori r24,16
    sts net+JN_SCORE_FLAGS,r24
    lds r24,joust_frontend_mode
    cpi r24,8
    brne .Lfail_done
    call JoustNet_Workspace
    movw r30,r24
    subi r30,lo8(-110)
    sbci r31,hi8(-110)
    ldi r24,4
    st Z,r24
.Lfail_done:
    ret
.Lfail_game:
    ldi r24,JN_ERROR
    sts joust_network_phase,r24
    ret
.size JoustNet_Fail,.-JoustNet_Fail
#endif
