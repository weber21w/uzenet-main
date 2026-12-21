/* Foreground networking only. No new SRAM, interrupt masking, or SPI owner.
 * The C fallbacks and layout assertions live in network.c. */
#include <avr/io.h>
#include "network_layout.h"
#if SFA2_NET && SFA2_ASM_NETWORK
.section .text.NetworkPoll,"ax",@progbits
.global NetworkPoll
.type NetworkPoll,@function
NetworkPoll:
    lds r24,network+NS_PHASE
    tst r24
    brne 1f
    ret
1:  push r28
    push r29
    lds r24,game_net_hold
    tst r24
    breq .Lpoll_clock
    clr r24
    call ReadJoypad
    andi r24,12
    cpi r24,12
    brne .Lpoll_clock
#if SAMSHO4_BUILD
    ldi r24,1
    sts network_pause_rx,r24
#else
    ldi r24,lo8(un_uart)
    ldi r25,hi8(un_uart)
    clr r22
    call um_flow
#endif
    ldi r24,NP_FAILED
    sts network+NS_PHASE,r24
    rjmp .Lpoll_return
.Lpoll_clock:
    call GetVsyncCounter
    ldi r18,17
    mul r18,r24
    movw r28,r0
    mul r18,r25
    add r29,r0
    clr r1
    movw r22,r28
    ldi r24,lo8(un_uart)
    ldi r25,hi8(un_uart)
    ldi r20,7
    call um_poll
    lds r18,un_uart+NU_PHASE
    cpi r18,7
    brne 1f
    ldi r24,NP_FAILED
    sts network+NS_PHASE,r24
1:  cpi r18,6
    brne .Lpoll_enable
    lds r18,network+NS_PHASE
    cpi r18,1
    brne .Lpoll_next
    lds r22,un_uart+NU_TX
    lds r23,un_uart+NU_TX+1
    ldi r24,lo8(un_uart)
    ldi r25,hi8(un_uart)
    ldi r20,21
    call um_request
    ldi r18,2
    sts network+NS_PHASE,r18
    rjmp .Lpoll_retry
.Lpoll_next:
    cpi r18,10
    brne 1f
    call NetworkNext
    rjmp .Lpoll_retry
1:  cpi r18,NP_RECHECK
    brne .Lpoll_retry
    ldi r24,NP_CHECK
    ldi r22,4
    call NetworkRequest
.Lpoll_retry:
    lds r18,un_uart+NU_PENDING
    tst r18
    breq .Lpoll_since
    lds r18,un_uart+NU_SINCE
    lds r19,un_uart+NU_SINCE+1
    movw r24,r28
    sub r24,r18
    sbc r25,r19
    cpi r24,250
    cpc r25,r1
    brlo .Lpoll_enable
    ldi r24,lo8(un_uart)
    ldi r25,hi8(un_uart)
    call um_retry
.Lpoll_since:
    sts un_uart+NU_SINCE,r28
    sts un_uart+NU_SINCE+1,r29
.Lpoll_enable:
    lds r18,un_uart+NU_PHASE
    subi r18,5
    cpi r18,2
    brsh 1f
    ldi r18,(1<<RXEN0)|(1<<TXEN0)
    sts UCSR0B,r18
1:  ldi r28,32
.Lpoll_receive:
    lds r18,network+NS_PHASE
    cpi r18,NP_FAILED
    breq .Lpoll_flow
    cpi r18,1
    breq .Lpoll_budget
    lds r18,un_uart+NU_PENDING
    tst r18
    breq .Lpoll_flow
.Lpoll_budget:
    tst r28
    breq .Lpoll_flow
    dec r28
    lds r18,un_uart+43
    lds r19,un_uart+42
    cp r18,r19
    breq .Lpoll_flow
    call um_uart_read
    tst r24
    breq .Lpoll_receive
    call NetworkAccept
    rjmp .Lpoll_receive
.Lpoll_flow:
    pop r29
    pop r28
#if SAMSHO4_BUILD
    ret
#else
    jmp um_uart_flow
#endif
.Lpoll_return:
    pop r29
    pop r28
    ret
.size NetworkPoll,.-NetworkPoll

.section .text.NetworkAccept,"ax",@progbits
.global NetworkAccept
.type NetworkAccept,@function
NetworkAccept:
    lds r19,un_uart
    cpi r19,0xb1
    breq 1f
    ret
1:  lds r18,network+NS_PHASE
    lds r19,un_uart+2
#if SFA2_ROLLBACK
    cpi r18,NP_WAIT
    breq .Laccept_repair
    cpi r18,NP_SETTLE
    brne .Laccept_status
.Laccept_repair:
    cpi r19,0x20
    brne .Laccept_status
    cpi r24,5
    brne .Laccept_status
    lds r20,un_uart+4
    mov r21,r20
    dec r21
    cpi r21,4
    brsh .Laccept_status
    lds r21,network+NS_FRAME
    lds r22,un_uart+3
    sub r21,r22
    cp r21,r20
    brne .Laccept_status
    sts network+NS_RESUME,r18
    ldi r18,NP_REPAIR
    rjmp .Laccept_phase
#endif
.Laccept_status:
    mov r20,r19
    andi r20,0xb0
    cpi r20,0x80
    breq .Laccept_ok
    tst r19
    brne .Laccept_error
    cpi r18,NP_CHECK
    brne 1f
    ldi r18,NP_RECHECK
    rjmp .Laccept_phase
1:  cpi r18,NP_NAME
    brne .Laccept_error
    clr r24
    rjmp .Laccept_name
.Laccept_error:
    ldi r19,1
    cpi r24,4
    breq 1f
    rjmp .Laccept_fail
1:
    lds r19,un_uart+3
    rjmp .Laccept_fail
.Laccept_ok:
    cpi r18,NP_NAME
    brne 1f
.Laccept_name:
    sts network+NS_COUNT,r24
    ldi r18,NP_NAME_READY
    rjmp .Laccept_phase
1:
#if SFA2_ROLLBACK
    cpi r18,NP_REPLAY
    brne .Laccept_empty
    cpi r24,9
    brlo .Laccept_empty
    lds r20,un_uart+3
    lds r21,network+NS_FRAME
    cp r20,r21
    brne .Laccept_invalid
    lds r20,un_uart+4
    mov r21,r20
    dec r21
    cpi r21,4
    brsh .Laccept_invalid
    lsl r20
    lsl r20
    subi r20,-5
    cp r24,r20
    brne .Laccept_invalid
    ldi r18,NP_REPLAY_RUN
    rjmp .Laccept_phase
#endif
.Laccept_empty:
    cpi r24,3
    brne .Laccept_run
    cpi r18,NP_FENCE
    breq .Laccept_next
    cpi r18,NP_CHECK
    breq .Laccept_next
#if SFA2_ROLLBACK
    cpi r18,NP_SETTLE
    breq .Laccept_next
    cpi r18,NP_REPLAY
    breq .Laccept_next
#endif
.Laccept_run:
    cpi r18,NP_WAIT
    brne .Laccept_room
    cpi r24,7
    brne .Laccept_invalid
    ldi r18,NP_RUN
    rjmp .Laccept_phase
.Laccept_room:
    cpi r18,2
    brne .Laccept_invalid
    cpi r24,10
    brne .Laccept_invalid
    lds r20,un_uart+3
    dec r20
    cpi r20,2
    brsh .Laccept_invalid
    lds r21,un_uart+4
    cpi r21,3
    brne .Laccept_invalid
    lds r21,un_uart+5
    cpi r21,2
    brne .Laccept_invalid
    sts network+NS_SEAT,r20
    ldi r18,NP_ROOM
    rjmp .Laccept_phase
.Laccept_next:
    inc r18
.Laccept_phase:
    sts network+NS_PHASE,r18
    ret
.Laccept_invalid:
    ldi r19,1
.Laccept_fail:
    sts network+NS_ERROR,r19
    ldi r18,NP_FAILED
    rjmp .Laccept_phase
.size NetworkAccept,.-NetworkAccept

#if SFA2_ROLLBACK
.section .text.GameRollbackTransfer,"ax",@progbits
.global GameRollbackTransfer
.type GameRollbackTransfer,@function
GameRollbackTransfer:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r12,r20
    mov r13,r18
    movw r14,r24
    movw r16,r22
.Ltransfer_loop:
    tst r12
    breq .Ltransfer_done
    mov r18,r12
    cpi r18,33
    brlo 1f
    ldi r18,32
1:  movw r20,r16
    movw r22,r14
    sub r12,r18
    add r14,r18
    adc r15,r1
    add r16,r18
    adc r17,r1
    clr r19
    ldi r24,63
    clr r25
    tst r13
    brne .Ltransfer_read
    call AudioWrite
    rjmp .Ltransfer_loop
.Ltransfer_read:
    call AudioRead
    rjmp .Ltransfer_loop
.Ltransfer_done:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size GameRollbackTransfer,.-GameRollbackTransfer

.section .text.NetworkStep,"ax",@progbits
.global NetworkStep
.type NetworkStep,@function
NetworkStep:
    push r28
    push r29
    movw r28,r24
    call GameRollbackClearEvents
    lds r24,network+NS_FRAME
    clr r22
    call GameRollbackState
    call AudioRefill
    ld r24,Y
    ldd r25,Y+1
    ldd r22,Y+2
    ldd r23,Y+3
    mov r18,r25
    or r18,r23
    swap r18
    andi r18,15
    ori r18,128
    sts game_net_hold,r18
    andi r25,15
    andi r23,15
    call GameTickPair
    lds r18,game+GAME_ROUND_DELAY
    cpi r18,1
    brne .Lstep_done
    lds r18,game_net_hold
    sbrs r18,1
    rjmp .Lstep_done
    ldi r18,2
    sts game+GAME_ROUND_DELAY,r18
.Lstep_done:
    lds r18,network+NS_FRAME
    inc r18
    sts network+NS_FRAME,r18
    pop r29
    pop r28
    ret
.size NetworkStep,.-NetworkStep
#endif
#endif
