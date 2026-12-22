#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Before join and ordinary replies: status r24, n r22, reply r20:r21.
 * Return 0 unhandled, 1 continue RX, 2 return from the entire pump.
 * Only expired END/FINISH reads the reply or calls Stop. */
.section .text.JoustNet_EarlyReply,"ax",@progbits
.global JoustNet_EarlyReply
.type JoustNet_EarlyReply,@function
JoustNet_EarlyReply:
    lds r18,joust_network_phase
    cpi r24,JN_UM_ERROR
    breq .Learly_expired
    tst r24
    brne .Learly_unhandled
.Learly_zero:
    cpi r22,3
    brne .Learly_unhandled
    cpi r18,JN_WAITING
    breq .Learly_lobby
    cpi r18,JN_WAIT
    breq .Learly_input
    cpi r18,JN_BARRIER
    breq .Learly_continue
    cpi r18,JN_FINISH
    breq .Learly_continue
    cpi r18,JN_END
    breq .Learly_continue
    cpi r18,JN_CHECK
    brne .Learly_unhandled
    ldi r18,JN_HASH
    rjmp .Learly_phase
.Learly_lobby:
    ldi r18,JN_STATUS_LOBBY
    rjmp .Learly_phase
.Learly_input:
    ldi r18,JN_STATUS_INPUT
.Learly_phase:
    sts joust_network_phase,r18
.Learly_continue:
    ldi r24,1
    ret
.Learly_expired:
    cpi r22,4
    brne .Learly_unhandled
    cpi r18,JN_END
    breq .Learly_reason
    cpi r18,JN_FINISH
    brne .Learly_unhandled
.Learly_reason:
    movw r30,r20
    ldd r18,Z+3
    cpi r18,9
    brne .Learly_unhandled
    call JoustNet_Stop
    ldi r24,2
    ret
.Learly_unhandled:
    clr r24
    ret
.size JoustNet_EarlyReply,.-JoustNet_EarlyReply
#endif
