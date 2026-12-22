#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Keep the 64-tick hash boundary and all stores before GetVsyncCounter.
 * No local frame or saved registers; the counter follows the normal AVR ABI. */
.section .text.JoustNet_CompleteStep,"ax",@progbits
.global JoustNet_CompleteStep
.type JoustNet_CompleteStep,@function
JoustNet_CompleteStep:
    lds r24,joust_network_frame
    andi r24,63
    brne .Lstep_not_hash
    ldi r30,lo8(net+JN_SUM1)
    ldi r31,hi8(net+JN_SUM1)
    ldi r24,1
    st Z+,r24
    st Z+,r1
    st Z+,r1
    st Z+,r1
    std Z+(JN_CURSOR-JN_SUM1-4),r1
    std Z+(JN_CURSOR-JN_SUM1-3),r1
    ldi r24,JN_HASH
    sts joust_network_phase,r24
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
    ret
.Lstep_not_hash:
    lds r24,joust_frontend_mode
    andi r24,3
    cpi r24,3
    brne .Lstep_next
    ldi r24,255
    sts net+JN_REQUEST_ARG3,r24
    ldi r24,JN_NAME_NEXT
    rjmp .Lstep_store_phase
.Lstep_next:
    ldi r24,JN_NEXT
.Lstep_store_phase:
    sts joust_network_phase,r24
    ret
.size JoustNet_CompleteStep,.-JoustNet_CompleteStep
#endif
