#include "joust_asm_offsets.h"
#include "native_net_queries_avr.h"
#if WITH_UZENET
#include "joust_network_compat.h"
.section .progmem.data.JoustNet_Config,"a",@progbits
.global JoustNet_Config
.type JoustNet_Config,@object
JoustNet_Config:
    .byte 0,0,1
    .ascii "JOUST780"
    .byte JOUST_NET_COMPAT_BYTES,0,0,0,0,1,2,0x11,2,0,0
.size JoustNet_Config,.-JoustNet_Config

/* Capture the old opcode before Workspace, but inspect score flags and
 * difficulty after it. All active branches still call Workspace once. */
.section .text.JoustNet_SetupRequest,"ax",@progbits
.global JoustNet_SetupRequest
.type JoustNet_SetupRequest,@function
JoustNet_SetupRequest:
    lds r24,joust_network_phase
    cpi r24,JN_SETUP_NEXT
    breq .Lsetup_request_active
.Lsetup_request_done:
    ret
.Lsetup_request_active:
    lds r18,net+JN_SERIAL_PENDING
    lds r19,net+JN_SERIAL_LENGTH
    or r18,r19
    brne .Lsetup_request_done
    push r16
    lds r16,net+JN_REQUEST_ARG3-1
    call JoustNet_Workspace
    cpi r16,12
    breq .Lsetup_request_format
    lds r20,net+JN_SCORE_FLAGS
    sbrc r20,3
    rjmp .Lsetup_request_scores
    movw r18,r24
    movw r26,r24
    ldi r30,lo8(JoustNet_Config)
    ldi r31,hi8(JoustNet_Config)
    ldi r20,25
1:  lpm r21,Z+
    st X+,r21
    dec r20
    brne 1b
    movw r30,r18
    ldd r20,Z+14
    lds r21,ram+JO_Difficulty
    eor r20,r21
    std Z+14,r20
    ldi r24,JN_WAITING
    ldi r22,1
    ldi r20,21
    pop r16
    jmp JoustNet_SendRequest
.Lsetup_request_format:
    ldi r20,1
    sts net+JN_REQUEST_ARG3,r20
    ldi r20,32
    sts net+JN_REQUEST_ARG3+1,r20
    ldi r24,JN_FORMAT
    ldi r22,28
    ldi r20,2
    rjmp .Lsetup_request_submit
.Lsetup_request_scores:
    ldi r24,31
    ldi r22,42
    clr r20
.Lsetup_request_submit:
    pop r16
    jmp JoustNet_Request
.size JoustNet_SetupRequest,.-JoustNet_SetupRequest
#endif
