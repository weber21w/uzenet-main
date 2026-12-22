#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Preserve sequential if-block semantics: request callbacks may change phase
 * or pending/TX state, so reload both before considering each following block. */
.macro poll_busy dest
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    brne \dest
.endm
.section .text.JoustNet_PollRequests,"ax",@progbits
.global JoustNet_PollRequests
.type JoustNet_PollRequests,@function
JoustNet_PollRequests:
    push r16
    push r17
    lds r24,joust_network_phase
    cpi r24,JN_STATUS_LOBBY
    breq 1f
    cpi r24,JN_STATUS_INPUT
    brne .Lpoll_retry
1:  poll_busy .Lpoll_retry
    ldi r22,JN_OP_COMPACT_STATUS
    clr r20
    rcall .Lpoll_preserve_time
.Lpoll_retry:
    lds r24,joust_network_phase
    cpi r24,JN_POLL
    breq 2f
    cpi r24,JN_RETRY_INPUT
    brne .Lpoll_name
2:  poll_busy .Lpoll_name
    lds r18,net+JN_CURSOR
    sts net+JN_REQUEST_ARG3,r18
    cpi r24,JN_POLL
    brne 3f
    ldi r24,JN_WAITING
    ldi r22,JN_OP_POLL
    clr r20
    rjmp 4f
3:  ldi r24,JN_WAIT
    ldi r22,JN_OP_EXCHANGE
    ldi r20,1
4:  rcall .Lpoll_preserve_time
.Lpoll_name:
    lds r24,joust_network_phase
    cpi r24,JN_NAME_NEXT
    brne .Lpoll_finish
    poll_busy .Lpoll_finish
    lds r18,net+JN_REQUEST_ARG3
    ldi r19,1
    tst r18
    breq 5f
    clr r19
5:  sts net+JN_REQUEST_ARG3,r19
    ldi r18,8
    sts net+JN_REQUEST_ARG3+1,r18
    ldi r24,JN_NAME0
    add r24,r19
    ldi r22,JN_OP_DISPLAY_NAME
    ldi r20,2
    call JoustNet_Request
.Lpoll_finish:
    lds r24,joust_network_phase
    cpi r24,JN_FINISH_NEXT
    brne .Lpoll_barrier
    poll_busy .Lpoll_barrier
    ldi r24,JN_END
    ldi r22,JN_OP_END
    clr r20
    call JoustNet_Request
.Lpoll_barrier:
    lds r24,joust_network_phase
    cpi r24,JN_BARRIER
    breq 6f
    cpi r24,JN_FINISH
    breq 6f
    cpi r24,JN_END
    brne .Lpoll_done
6:  poll_busy .Lpoll_done
    ldi r18,2
    cpi r24,JN_BARRIER
    brne 7f
    ldi r18,1
7:  sts net+JN_REQUEST_ARG3,r18
    ldi r22,JN_OP_BARRIER
    ldi r20,1
    cpi r24,JN_END
    brne 8f
    ldi r22,JN_OP_END
    clr r20
8:  rcall .Lpoll_preserve_time
.Lpoll_done:
    pop r17
    pop r16
    ret
.Lpoll_preserve_time:
    lds r16,net+JN_STARTED
    lds r17,net+JN_STARTED+1
    call JoustNet_Request
    sts net+JN_STARTED+1,r17
    sts net+JN_STARTED,r16
    ret
.size JoustNet_PollRequests,.-JoustNet_PollRequests
#endif
