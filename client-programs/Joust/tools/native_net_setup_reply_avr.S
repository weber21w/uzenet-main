/* Firmware capability/format, compact-status and profile-name replies.
 * Caller dispatches only these setup phases. true continues RX, false breaks.
 * Keep validation order, partial status updates and missing-name semantics. */
#include "joust_asm_offsets.h"
#include "native_net_queries_avr.h"
#if WITH_UZENET
.macro setup_eq dest
    brne 99f
    rjmp \dest
99:
.endm
.macro setup_ne dest
    breq 99f
    rjmp \dest
99:
.endm
.section .text.JoustNet_SetupReply,"ax",@progbits
.global JoustNet_SetupReply
.type JoustNet_SetupReply,@function
JoustNet_SetupReply:
    lds r18,joust_network_phase
    movw r30,r20
    cpi r18,JN_INFO
    breq .Lsetup_info
    cpi r18,JN_FORMAT
    breq .Lsetup_format
    cpi r18,JN_STATUS_LOBBY
    breq .Lsetup_status
    cpi r18,JN_STATUS_INPUT
    breq .Lsetup_status
    cpi r18,JN_NAME0
    setup_eq .Lsetup_name
    cpi r18,JN_NAME1
    setup_eq .Lsetup_name
    clr r24
    ret
.Lsetup_info:
    cpi r24,JN_UM_OK
    brne .Lsetup_old_firmware
    cpi r22,8
    brne .Lsetup_old_firmware
    ldd r24,Z+3
    cpi r24,3
    brlo .Lsetup_old_firmware
    ldd r24,Z+4
    andi r24,96
    cpi r24,96
    brne .Lsetup_old_firmware
    rjmp .Lsetup_next
.Lsetup_format:
    cpi r24,JN_UM_OK
    brne .Lsetup_old_firmware
    cpi r22,3
    brne .Lsetup_old_firmware
.Lsetup_next:
    ldi r24,JN_SETUP_NEXT
    sts joust_network_phase,r24
    ldi r24,1
    ret
.Lsetup_old_firmware:
    ldi r24,255
    sts net+JN_REASON,r24
    rjmp .Lsetup_fail
.Lsetup_status:
    cpi r24,JN_UM_OK
    setup_ne .Lsetup_fail
    cpi r22,7
    setup_ne .Lsetup_fail
    ldd r24,Z+3
    cpi r24,JN_STATUS_FAILED+1
    brlo 1f
    rjmp .Lsetup_fail
1:  lds r19,net+JN_STATUS
    andi r19,240
    or r19,r24
    sts net+JN_STATUS,r19
    ldd r19,Z+4
    swap r19
    andi r19,240
    ldd r25,Z+5
    andi r25,15
    or r19,r25
    sts net+JN_REASON,r19
    cpi r24,JN_STATUS_FAILED
    setup_eq .Lsetup_fail
    cpi r18,JN_STATUS_LOBBY
    brne 1f
    call JoustNet_Workspace
    movw r30,r24
    std Z+(JN_STATUS_OFFSET-1),r1
    ldi r24,JN_LOBBY_TEXT
    rjmp 2f
1:  ldi r24,JN_RETRY_INPUT
2:  sts joust_network_phase,r24
    ldi r24,1
    ret
.Lsetup_name:
    subi r18,JN_NAME0
    cpi r24,JN_UM_OK
    brne .Lsetup_missing_name
    cpi r22,5
    brsh 3f
    rjmp .Lsetup_fail
3:  ldd r19,Z+3
    cp r19,r18
    setup_ne .Lsetup_fail
    ldd r19,Z+4
    cpi r19,9
    brlo 4f
    rjmp .Lsetup_fail
4:  subi r19,-5
    cp r22,r19
    setup_ne .Lsetup_fail
    push r16
    push r28
    push r29
    mov r16,r18
    movw r28,r20
    mov r24,r16
    call JoustNet_Name
    movw r26,r24
    ldi r18,8
    ldi r19,32
5:  st X+,r19
    dec r18
    brne 5b
    sbiw r26,8
    movw r30,r28
    adiw r30,5
    ldd r19,Y+4
    tst r19
    breq .Lsetup_name_copied
6:  ld r18,Z+
    st X+,r18
    dec r19
    brne 6b
.Lsetup_name_copied:
    mov r18,r16
    rcall .Lsetup_name_next
    pop r29
    pop r28
    pop r16
    ldi r24,1
    ret
.Lsetup_missing_name:
    tst r24
    brne 7f
    cpi r22,3
    breq .Lsetup_name_accepted
7:  cpi r24,JN_UM_ERROR
    setup_ne .Lsetup_fail
    cpi r22,4
    setup_ne .Lsetup_fail
    ldd r24,Z+3
    cpi r24,3
    setup_ne .Lsetup_fail
.Lsetup_name_accepted:
    rcall .Lsetup_name_next
    ldi r24,1
    ret
.Lsetup_name_next:
    lds r24,ram+JO_PlayerCount
    cp r18,r24
    ldi r24,JN_NEXT
    breq 8f
    ldi r24,JN_NAME_NEXT
8:  sts joust_network_phase,r24
    ret
.Lsetup_fail:
    call JoustNet_Fail
    clr r24
    ret
.size JoustNet_SetupReply,.-JoustNet_SetupReply
#endif
