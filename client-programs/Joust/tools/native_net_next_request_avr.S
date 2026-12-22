#include "native_net_queries_avr.h"
#if WITH_UZENET
/* true means the chat branch consumed this pump invocation, even if its
 * request was rejected. Input requests append preview only after acceptance. */
.section .text.JoustNet_NextRequest,"ax",@progbits
.global JoustNet_NextRequest
.type JoustNet_NextRequest,@function
JoustNet_NextRequest:
    lds r24,joust_network_phase
    cpi r24,JN_NEXT
    brne .Lnext_guard_done
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    breq .Lnext_chat
.Lnext_guard_done:
    clr r24
    ret
.Lnext_chat:
    call JoustChat_Op
    tst r24
    breq .Lnext_input
    mov r22,r24
    ldi r24,JN_CHAT_READ
    clr r20
    call JoustNet_Request
    ldi r24,1
    ret
.Lnext_input:
    push r16
    call UzeboxInput_ReadRaw
    mov r16,r22
    sts net+JN_CURSOR,r22
    sts net+JN_CURSOR+1,r1
    sts net+JN_REQUEST_ARG3,r22
    ldi r24,JN_WAIT
    ldi r22,JN_OP_EXCHANGE
    ldi r20,1
    call JoustNet_Request
    tst r24
    breq .Lnext_input_done
    lds r24,net+JN_PREVIEW
    lds r25,net+JN_PREVIEW+1
    mov r20,r25
    andi r20,48
    cpi r20,48
    breq .Lnext_preview_disable
    mov r18,r25
    andi r18,192
    cpi r18,192
    breq .Lnext_preview_disable
    mov r18,r16
    lsr r18
    lsr r18
    andi r18,3
    mov r19,r16
    andi r19,48
    breq 1f
    ori r18,4
1:  mov r19,r16
    andi r19,192
    breq 2f
    ori r18,8
2:  subi r25,-16
    tst r20
    breq .Lnext_preview_low
    cpi r20,16
    breq .Lnext_preview_middle
    or r25,r18
    rjmp .Lnext_preview_store
.Lnext_preview_middle:
    swap r18
.Lnext_preview_low:
    or r24,r18
    rjmp .Lnext_preview_store
.Lnext_preview_disable:
    ori r25,192
.Lnext_preview_store:
    sts net+JN_PREVIEW+1,r25
    sts net+JN_PREVIEW,r24
.Lnext_input_done:
    pop r16
.Lnext_no_return:
    clr r24
    ret
.size JoustNet_NextRequest,.-JoustNet_NextRequest
#endif
