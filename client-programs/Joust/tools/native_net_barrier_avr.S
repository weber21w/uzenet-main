#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Ordinary AVR ABI. Invalid gates tail-call Fail; valid gates publish their
 * barrier argument before tail-calling Request. No local stack or callbacks
 * intervene in the idle predicate. Keep pending OR length, including raw bytes. */
.section .text.JoustNet_BarrierGates,"ax",@progbits
.global JoustNet_Begin
.type JoustNet_Begin,@function
JoustNet_Begin:
    lds r24,joust_network_phase
    cpi r24,JN_ROOM
    brne .Lbarrier_fail
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    brne .Lbarrier_fail
    /* Clear stale lobby status text once gameplay starts. */
    lds r18,JoustNet_ExtFlags
    andi r18,255-JN_EXT_HAS_STATUS
    sts JoustNet_ExtFlags,r18
    /* Preserve the linked C chained-assignment store order. */
    sts joust_buttons+1,r1
    sts joust_buttons,r1
    ldi r24,JN_BARRIER
    ldi r18,1
    rjmp .Lbarrier_request
.size JoustNet_Begin,.-JoustNet_Begin

.global JoustNet_End
.type JoustNet_End,@function
JoustNet_End:
    /* End is gated only by idle: the terminal consumption barrier is valid
     * regardless of the current phase byte. Never substitute an END command. */
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    brne .Lbarrier_fail
    ldi r24,JN_FINISH
    ldi r18,2
.Lbarrier_request:
    sts net+JN_REQUEST_ARG3,r18
    ldi r22,JN_OP_BARRIER
    ldi r20,1
    jmp JoustNet_Request
.Lbarrier_fail:
    jmp JoustNet_Fail
.size JoustNet_End,.-JoustNet_End
#endif
