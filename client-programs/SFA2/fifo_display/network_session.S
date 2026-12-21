/* SFA2 foreground session orchestration, hand-written normal AVR ABI.
 * Video owns PA7/READY while UCSR0B enables UART service. Foreground only
 * publishes network_pause_rx; shutdown clears it to receive the peer reply,
 * and disables UART before um_abort touches PA7/READY for final teardown.
 * Every pump remains interruptible. No waits for an HSYNC edge or pulse.
 */
#include <avr/io.h>
#include "network_layout.h"
#include "network_protocol.h"
#include "network_compat.h"
#if SFA2_NET
.macro SERIAL
    ldi r24,lo8(un_uart)
    ldi r25,hi8(un_uart)
.endm
.macro REQUEST
    ldi r22,lo8(un_uart+NU_REQUEST)
    ldi r23,hi8(un_uart+NU_REQUEST)
.endm
.section .bss.sfa_network_session,"aw",@nobits
.global network,game_net_hold,network_pause_rx,um_session_reusable
.type network,@object
network:
#if SFA2_ROLLBACK
    .space 6
#else
    .space 4
#endif
.size network,.-network
game_net_hold: .space 1
network_pause_rx: .space 1
um_session_reusable: .space 1
.section .progmem.sfa_network_config,"a",@progbits
.type network_config,@object
network_config:
    .byte 0,0,NW_START,'S','F','A','2','N','E','T','1'
    .byte SFA2_NET_COMPAT_BYTES,0,0,0,0,1,2,0xc2,(NW_AUTO_DELAY|4)
#if SFA2_ROLLBACK
    .byte 4
#else
    .byte 0
#endif
    .byte 0
.size network_config,.-network_config

.section .text.NetworkRequest,"ax",@progbits
.global NetworkRequest
.type NetworkRequest,@function
NetworkRequest:
    push r17
    mov r17,r24
    mov r20,r22
    REQUEST
    SERIAL
    call um_request
    tst r24
    breq 1f
    sts network+NS_PHASE,r17
1:  pop r17
    ret
.size NetworkRequest,.-NetworkRequest

.section .text.NetworkBegin,"ax",@progbits
.global NetworkBegin
.type NetworkBegin,@function
NetworkBegin:
    push r17
    push r28
    push r29
    movw r28,r24
    sts _SFR_MEM_ADDR(UCSR0B),r1
    sts network_pause_rx,r1
    ldi r18,NP_ENTER
    sts network+NS_PHASE,r18
    ldi r30,lo8(un_uart)
    ldi r31,hi8(un_uart)
    ldi r18,98
1:  st Z+,r1
    dec r18
    brne 1b
    movw r26,r28
    ldi r30,lo8(network_config)
    ldi r31,hi8(network_config)
    ldi r18,25
1:  lpm r19,Z+
    st X+,r19
    dec r18
    brne 1b
    ldi r18,(1<<U2X0)
    sts _SFR_MEM_ADDR(UCSR0A),r18
    sts _SFR_MEM_ADDR(UBRR0H),r1
    ldi r18,30
    sts _SFR_MEM_ADDR(UBRR0L),r18
    ldi r18,(1<<UCSZ01)|(1<<UCSZ00)
    sts _SFR_MEM_ADDR(UCSR0C),r18
    sts network+NS_COUNT,r1
    sts network+NS_ERROR,r1
#if SFA2_ROLLBACK
    sts network+NS_FRAME,r1
#endif
    lds r17,um_session_reusable
    sts um_session_reusable,r1
    call GetVsyncCounter
    ldi r18,17
    mul r24,r18
    movw r22,r0
    mul r25,r18
    add r23,r0
    clr r1
    SERIAL
    ldi r20,13
    ldi r18,2
    call um_start
    tst r17
    breq 1f
    ldi r18,NW_READY
    sts un_uart+NU_PHASE,r18
1:  sts un_uart+NU_TX,r28
    sts un_uart+NU_TX+1,r29
    pop r29
    pop r28
    pop r17
    ret
.size NetworkBegin,.-NetworkBegin

#if SFA2_ROLLBACK
.section .text.NetworkTransaction,"ax",@progbits
.type NetworkTransaction,@function
NetworkTransaction:
    push r16
    push r17
    mov r16,r24
    mov r17,r22
.Ltransaction_drain:
    lds r18,un_uart+NU_LENGTH
    tst r18
    breq .Ltransaction_ready
    lds r18,network+NS_PHASE
    cpi r18,NP_FAILED
    breq .Ltransaction_done
    call NetworkPoll
    rjmp .Ltransaction_drain
.Ltransaction_ready:
    lds r18,network+NS_PHASE
    cpi r18,NP_FAILED
    breq .Ltransaction_done
    clr r22
    cpi r17,NW_BURST
    brne 1f
    ldi r18,NW_BURST_REPLAY
    sts un_uart+NU_REQUEST+3,r18
    ldi r18,4
    sts un_uart+NU_REQUEST+4,r18
    ldi r18,16
    sts un_uart+NU_REQUEST+5,r18
    ldi r22,3
    rjmp 2f
1:  cpi r17,NW_BURST_ACK
    brne 2f
    lds r18,network+NS_FRAME
    sts un_uart+NU_REQUEST+3,r18
    ldi r22,1
2:  sts un_uart+NU_REQUEST+2,r17
    mov r24,r16
    rcall NetworkRequest
    tst r24
    brne .Ltransaction_pump
    ldi r18,NP_FAILED
    sts network+NS_PHASE,r18
    rjmp .Ltransaction_done
.Ltransaction_pump:
    call NetworkPoll
    call AudioRefill
    lds r18,network+NS_PHASE
    cp r18,r16
    breq .Ltransaction_pump
.Ltransaction_done:
    pop r17
    pop r16
    ret
.size NetworkTransaction,.-NetworkTransaction

.section .text.NetworkRepair,"ax",@progbits
.global NetworkRepair
.type NetworkRepair,@function
NetworkRepair:
    push r16
    push r28
    push r29
    lds r16,network+NS_FRAME
    lds r24,un_uart+3
    sts network+NS_FRAME,r24
    ldi r22,1
    call GameRollbackState
    ldi r24,NP_REPLAY
    ldi r22,NW_BURST
    rcall NetworkTransaction
    lds r18,network+NS_PHASE
    cpi r18,NP_REPLAY_RUN
    brne .Lrepair_failed
    lds r24,un_uart+4
    lds r18,network+NS_FRAME
    sub r16,r18
    cp r16,r24
    brne .Lrepair_failed
    mov r16,r24
    ldi r28,lo8(un_uart+5)
    ldi r29,hi8(un_uart+5)
.Lrepair_ticks:
    movw r24,r28
    call NetworkStep
    adiw r28,4
    dec r16
    brne .Lrepair_ticks
    ldi r24,NP_REPLAY
    ldi r22,NW_BURST_ACK
    rcall NetworkTransaction
    lds r18,network+NS_PHASE
    cpi r18,NP_REPLAY_DONE
    brne .Lrepair_failed
    ldi r18,NP_RUN
    sts network+NS_PHASE,r18
    lds r18,network+NS_RESUME
    cpi r18,NP_WAIT
    brne .Lrepair_done
    call GameRollbackClearEvents
    ldi r18,NP_NEXT
    sts network+NS_PHASE,r18
    pop r29
    pop r28
    pop r16
    jmp NetworkNext
.Lrepair_failed:
    ldi r18,NP_FAILED
    sts network+NS_PHASE,r18
.Lrepair_done:
    pop r29
    pop r28
    pop r16
    ret
.size NetworkRepair,.-NetworkRepair

.section .text.NetworkSettle,"ax",@progbits
.global NetworkSettle
.type NetworkSettle,@function
NetworkSettle:
.Lsettle_again:
    ldi r24,NP_SETTLE
    ldi r22,NW_SETTLE
    rcall NetworkTransaction
    lds r18,network+NS_PHASE
    cpi r18,NP_REPAIR
    brne 1f
    rcall NetworkRepair
1:  lds r18,network+NS_PHASE
    cpi r18,NP_RUN
    breq .Lsettle_again
    cpi r18,NP_SETTLED
    brne 1f
    ldi r18,NP_RUN
    sts network+NS_PHASE,r18
1:  ret
.size NetworkSettle,.-NetworkSettle
#endif

.section .text.NetworkFence,"ax",@progbits
.global NetworkFence
.type NetworkFence,@function
NetworkFence:
    lds r18,network+NS_PHASE
    cpi r18,NP_RUN
    breq 1f
    cpi r18,NP_ROOM
    breq 1f
    ret
1:  push r17
    push r16
    push r15
    mov r17,r18
    mov r16,r24
    mov r15,r22
.Lfence_drain:
    lds r18,un_uart+NU_LENGTH
    tst r18
    breq .Lfence_ready
    lds r18,network+NS_PHASE
    cpi r18,NP_FAILED
    breq .Lfence_abandon
    call NetworkPoll
    rjmp .Lfence_drain
.Lfence_ready:
    lds r18,network+NS_PHASE
    cpi r18,NP_FAILED
    breq .Lfence_abandon
    sts un_uart+NU_REQUEST+2,r16
    sts un_uart+NU_REQUEST+3,r15
    clr r22
    cpi r16,NW_BARRIER
    brne 1f
    inc r22
1:  pop r15
    pop r16
    ldi r24,NP_FENCE
    rcall NetworkRequest
.Lfence_pump:
    call FrontendShared5
    call AudioRefill
    lds r18,network+NS_PHASE
    cpi r18,NP_FAILED
    breq .Lfence_done
    cpi r18,NP_FENCE
    breq .Lfence_pump
    lds r18,un_uart+NU_LENGTH
    tst r18
    brne .Lfence_pump
    sts network+NS_PHASE,r17
.Lfence_done:
    pop r17
    ret
.Lfence_abandon:
    pop r15
    pop r16
    pop r17
    ret
.size NetworkFence,.-NetworkFence

.section .text.NetworkNext,"ax",@progbits
.global NetworkNext
.type NetworkNext,@function
NetworkNext:
    lds r18,network+NS_PHASE
    cpi r18,NP_RUN
    breq 1f
    cpi r18,NP_ROOM
    breq 1f
    cpi r18,NP_NEXT
    breq 1f
.Lnext_no:
    clr r24
    ret
1:  lds r19,un_uart+NU_PENDING
    lds r20,un_uart+NU_LENGTH
    or r19,r20
    brne .Lnext_no
    cpi r18,NP_RUN
    brne .Lnext_input
    lds r18,network+NS_COUNT
    inc r18
    sts network+NS_COUNT,r18
    andi r18,63
    brne .Lnext_input
#if SFA2_ROLLBACK
    rcall NetworkSettle
    lds r18,network+NS_PHASE
    cpi r18,NP_FAILED
    breq .Lnext_no
    call GameRollbackClearEvents
#endif
    clr r24
    call GameNetworkState
    sts un_uart+NU_REQUEST+3,r22
    sts un_uart+NU_REQUEST+4,r23
    sts un_uart+NU_REQUEST+5,r24
    sts un_uart+NU_REQUEST+6,r25
    ldi r18,NW_CHECK
    sts un_uart+NU_REQUEST+2,r18
    ldi r24,NP_CHECK
    ldi r22,4
    rjmp NetworkRequest
.Lnext_input:
    push r16
    push r17
    clr r24
    call ReadJoypad
    call GameController
    andi r25,15
    movw r16,r24
    call AudioNetHold
    swap r24
    andi r24,240
    or r17,r24
    sts un_uart+NU_REQUEST+3,r16
    sts un_uart+NU_REQUEST+4,r17
    ldi r18,NW_EXCHANGE
    sts un_uart+NU_REQUEST+2,r18
    pop r17
    pop r16
    ldi r24,NP_WAIT
    ldi r22,2
    rjmp NetworkRequest
.size NetworkNext,.-NetworkNext

.section .text.NetworkClose,"ax",@progbits
.global NetworkClose
.type NetworkClose,@function
NetworkClose:
    push r16
    push r17
    push r28
    clr r16
    clr r17
    sts network_pause_rx,r1
.Lclose_frame:
    lds r18,un_uart+NU_PHASE
    cpi r18,NW_READY
    brne .Lclose_finish
    cpi r17,210
    brsh .Lclose_finish
    inc r17
    SERIAL
    clr r22
    clr r23
    ldi r20,32
    call um_poll
    ldi r28,64
.Lclose_rx:
    tst r28
    breq .Lclose_result
    dec r28
    lds r18,un_uart+NU_RX_TAIL
    lds r19,un_uart+NU_RX_HEAD
    cp r18,r19
    breq .Lclose_result
    call um_uart_read
    cpi r24,2
    brne .Lclose_rx
    lds r16,un_uart+1
    rjmp .Lclose_rx
.Lclose_result:
    cpi r16,2
    breq .Lclose_finish
    lds r18,un_uart+NU_LENGTH
    tst r18
    brne .Lclose_wait
    cpi r16,1
    breq .Lclose_finish
    mov r18,r17
    andi r18,7
    cpi r18,1
    brne .Lclose_wait
    SERIAL
    REQUEST
    call um_cancel
.Lclose_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lclose_frame
.Lclose_finish:
    clr r18
    cpi r16,1
    brne 1f
    lds r19,un_uart+NU_LENGTH
    tst r19
    brne 1f
    inc r18
1:  sts um_session_reusable,r18
    sts _SFR_MEM_ADDR(UCSR0B),r1
    /* Final teardown owns PA7/READY only after disabling UART service.
     * No local is needed beyond this point: release saved bytes early. */
    pop r28
    pop r17
    pop r16
    SERIAL
    call um_abort
    lds r18,um_session_reusable
    tst r18
    brne .Lclose_closed
    cbi _SFR_IO_ADDR(PORTD),PD3
    sbi _SFR_IO_ADDR(DDRD),PD3
    ldi r24,2
    clr r25
    call WaitVsync
    cbi _SFR_IO_ADDR(DDRD),PD3
.Lclose_closed:
    sts network+NS_PHASE,r1
    sts game_net_hold,r1
    ret
.size NetworkClose,.-NetworkClose
#endif
