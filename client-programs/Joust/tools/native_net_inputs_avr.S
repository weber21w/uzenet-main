#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Private tick ABI: r24 = canonical bool; on success r18/r20 = P0/P1.
 * No incoming registers are needed: the public API's local byte was ignored.
 * Pump may clobber every caller register. Only its final state is inspected.
 * No local stack, temporary output buffers, or persistent storage. */
.section .text.JoustNet_ReadInputs,"ax",@progbits
.global JoustNet_ReadInputs
.type JoustNet_ReadInputs,@function
JoustNet_ReadInputs:
    call JoustNet_Pump
    lds r24,joust_network_phase
    cpi r24,JN_RUN
    brne .Linputs_stalled
    lds r18,net+JN_SERIAL_PENDING
    lds r20,net+JN_SERIAL_LENGTH
    or r18,r20
    brne .Linputs_stalled
    lds r18,net+JN_RX_INPUT0
    lds r20,net+JN_RX_INPUT1
    ldi r24,JN_STEP
    sts joust_network_phase,r24
    ldi r24,1
    ret
.Linputs_stalled:
    clr r24
    ret
.size JoustNet_ReadInputs,.-JoustNet_ReadInputs
#endif
