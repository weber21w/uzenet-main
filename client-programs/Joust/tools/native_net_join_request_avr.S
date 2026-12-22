#include "joust_asm_offsets.h"
#include "native_net_queries_avr.h"
#if WITH_UZENET
/* Pump's final scheduler. The transfer deadline belongs to the whole join,
 * including rejected submissions; request storage lives through reply AND TX.
 * Reload cursor after callbacks just as the behavioral C loop does. */
.section .text.JoustNet_JoinRequest,"ax",@progbits
.global JoustNet_JoinRequest
.type JoustNet_JoinRequest,@function
JoustNet_JoinRequest:
    lds r24,joust_network_phase
    subi r24,JN_UPLOAD
    cpi r24,JN_JOIN_COMMIT-JN_UPLOAD+1
    brsh .Ljoin_done
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    brne .Ljoin_done
    push r16
    push r17
    lds r16,net+JN_STARTED
    lds r17,net+JN_STARTED+1
    lds r18,net+JN_CURSOR
    lds r19,net+JN_CURSOR+1
    cpi r18,lo8(JO_ROOM_STATE_BYTES)
    ldi r20,hi8(JO_ROOM_STATE_BYTES)
    cpc r19,r20
    brne .Ljoin_chunk
    ldi r18,255
    sts net+JN_REQUEST_ARG3,r18
    sts net+JN_REQUEST_ARG3+1,r18
    ldi r18,lo8(JO_ROOM_STATE_BYTES)
    sts net+JN_REQUEST_ARG3+2,r18
    sts net+JN_REQUEST_ARG3+3,r20
    ldi r24,JN_JOIN_COMMIT
    ldi r22,JN_OP_JOIN
    ldi r20,4
    call JoustNet_Request
    rjmp .Ljoin_restore
.Ljoin_done:
    ret
.Ljoin_chunk:
    push r15
    push r28
    push r29
    ldi r28,lo8(net+JN_REQUEST_ARG3-3)
    ldi r29,hi8(net+JN_REQUEST_ARG3-3)
    lds r24,joust_network_phase
    cpi r24,JN_UPLOAD
    brne 1f
    call JoustNet_Workspace
    movw r28,r24
1:  lds r18,net+JN_CURSOR
    lds r19,net+JN_CURSOR+1
    std Y+3,r18
    std Y+4,r19
    ldi r20,2
    lds r24,joust_network_phase
    cpi r24,JN_UPLOAD
    brne .Ljoin_send
    adiw r28,5
    clr r15
.Ljoin_byte:
    lds r18,net+JN_CURSOR
    lds r19,net+JN_CURSOR+1
    add r18,r15
    adc r19,r1
    ldi r20,hi8(JO_RAM_BYTES)
    cpi r18,lo8(JO_RAM_BYTES)
    cpc r19,r20
    brsh .Ljoin_tail
    movw r26,r18
    subi r26,lo8(-(ram))
    sbci r27,hi8(-(ram))
    ld r24,X
    rjmp .Ljoin_store
.Ljoin_tail:
    breq .Ljoin_carry
    ldi r20,hi8(JO_RAM_BYTES+3)
    cpi r18,lo8(JO_RAM_BYTES+3)
    cpc r19,r20
    brlo .Ljoin_frame
    clr r24
    rjmp .Ljoin_store
.Ljoin_frame:
    subi r18,lo8(-(joust_network_frame-(JO_RAM_BYTES+1)))
    sbci r19,hi8(-(joust_network_frame-(JO_RAM_BYTES+1)))
    movw r26,r18
    ld r24,X
    rjmp .Ljoin_store
.Ljoin_carry:
    call Cpu_GetCarry
.Ljoin_store:
    st Y+,r24
    inc r15
    ldi r18,16
    cp r15,r18
    brne .Ljoin_byte
    sbiw r28,21
    ldi r20,18
.Ljoin_send:
    movw r18,r28
    lds r24,joust_network_phase
    ldi r22,JN_OP_JOIN
    call JoustNet_SendRequest
    pop r29
    pop r28
    pop r15
.Ljoin_restore:
    sts net+JN_STARTED+1,r17
    sts net+JN_STARTED,r16
    pop r17
    pop r16
    ret
.size JoustNet_JoinRequest,.-JoustNet_JoinRequest
#endif
