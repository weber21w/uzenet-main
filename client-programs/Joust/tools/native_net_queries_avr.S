#include "native_net_queries_avr.h"
#if WITH_UZENET
/* No state writes or local stack. All scratch registers are call-clobbered. */
.section .text.JoustNet_Playing,"ax",@progbits
.global JoustNet_Playing
.type JoustNet_Playing,@function
JoustNet_Playing:
    lds r24,joust_network_phase
    clr r25
    cpi r24,JN_ERROR
    breq .Lnot_playing
    subi r24,JN_BARRIER
    cpi r24,JN_JOIN_COMMIT-JN_BARRIER+1
    brlo .Lplaying
    subi r24,JN_STATUS_INPUT-JN_BARRIER
    cpi r24,JN_NAME1-JN_STATUS_INPUT+1
    brlo .Lplaying
    cpi r24,JN_NAME_NEXT-JN_STATUS_INPUT
    breq .Lplaying
    cpi r24,JN_SCORE_QUEUE-JN_STATUS_INPUT
    breq .Lplaying
    cpi r24,JN_SCORE_SEND-JN_STATUS_INPUT
    brne .Lchat_phase
    lds r24,net+JN_SCORE_FLAGS
    sbrs r24,3
    rjmp .Lplaying
.Lnot_playing:
    clr r24
    ret
.Lplaying:
    ldi r24,1
    ret
.Lchat_phase:
    cpi r24,JN_CHAT_READ-JN_STATUS_INPUT
    breq .Lplaying
    rjmp .Lnot_playing
.size JoustNet_Playing,.-JoustNet_Playing

.section .text.JoustNet_Phase,"ax",@progbits
.global JoustNet_Phase
.type JoustNet_Phase,@function
JoustNet_Phase:
    lds r24,joust_network_phase
    cpi r24,JN_ROOM
    brne .Lphase_done
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    breq .Lphase_done
    ldi r24,JN_WAITING
.Lphase_done:
    ret
.size JoustNet_Phase,.-JoustNet_Phase
#endif
