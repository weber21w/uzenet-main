#include <avr/io.h>
#include "native_net_queries_avr.h"
#if WITH_UZENET

.section .text.JoustNet_Pump,"ax",@progbits
.global JoustNet_Pump
.type JoustNet_Pump,@function
JoustNet_Pump:
    lds r24,joust_network_phase
    tst r24
    breq .Lpump_inactive
    cpi r24,JN_ERROR
    breq .Lpump_inactive
    push r14
    push r15
    push r16
    push r17
    push r28
    call JoustNet_Now
    movw r14,r24
    movw r22,r24
    rcall .Lpump_net
    ldi r20,7
    call um_poll
    lds r24,net+JN_SERIAL_PHASE
    cpi r24,JN_UM_FAULT
    brne .Lpump_track_low
    /* Cold-boot UM_LOW_ACK retry at 9600 bps (up to 5 retries). */
    lds r18,joust_network_phase
    cpi r18,JN_CONNECT
    brne .Lpump_go_fail_final
    lds r18,JoustNet_ExtFlags
    mov r19,r18
    andi r19,JN_EXT_BAUD_MASK
    brne .Lpump_go_fail_final
    sbrs r18,3                  /* JN_EXT_LOW_ACK */
    rjmp .Lpump_go_fail_final
    andi r18,7
    cpi r18,5
    brsh .Lpump_go_fail_final
    inc r18
    sts JoustNet_ExtFlags,r18
    clr r24
    call JoustNet_UartInit
    movw r22,r14
    rcall .Lpump_net
    ldi r20,13
    ldi r18,2
    call um_start
    rjmp .Lpump_done
.Lpump_inactive:
    ret
.Lpump_go_fail_final:
    rjmp .Lpump_fail_final
.Lpump_track_low:
    lds r18,joust_network_phase
    cpi r18,JN_CONNECT
    brne .Lpump_serial
    lds r18,JoustNet_ExtFlags
    mov r19,r18
    andi r19,JN_EXT_BAUD_MASK
    brne .Lpump_serial
    andi r18,255-JN_EXT_LOW_ACK
    cpi r24,JN_UM_LOW_ACK
    brne 1f
    ori r18,JN_EXT_LOW_ACK
1:  sts JoustNet_ExtFlags,r18
.Lpump_serial:
    subi r24,JN_UM_ENTRY
    cpi r24,2
    brsh .Lpump_begin_rx
    ldi r18,(1<<RXEN0)|(1<<TXEN0)
    sts _SFR_MEM_ADDR(UCSR0B),r18
    tst r24                    /* ENTRY opens UART; READY also queues and retries. */
    breq .Lpump_begin_rx
    lds r24,joust_network_phase
    cpi r24,JN_CONNECT
    brne .Lpump_retry
    rcall .Lpump_idle
    brne .Lpump_retry
    lds r18,JoustNet_ExtFlags
    andi r18,JN_EXT_BAUD_MASK
    cpi r18,JN_EXT_BAUD_READY
    breq .Lpump_send_info
    tst r18
    brne .Lpump_retry
    clr r24
    rcall .Lpump_send_baud
    rjmp .Lpump_retry
.Lpump_send_info:
    ldi r24,JN_INFO
    ldi r22,JN_OP_SERVICE_INFO
    clr r20
    call JoustNet_Request
.Lpump_retry:
    lds r24,net+JN_SERIAL_PENDING
    tst r24
    breq .Lpump_save_since
    lds r18,net+JN_SERIAL_SINCE
    lds r19,net+JN_SERIAL_SINCE+1
    movw r24,r14
    sub r24,r18
    sbc r25,r19
    cpi r24,250
    cpc r25,r1
    brlo .Lpump_begin_rx
    rcall .Lpump_net
    call um_retry
    tst r24
    breq .Lpump_begin_rx
.Lpump_save_since:
    sts net+JN_SERIAL_SINCE+1,r15
    sts net+JN_SERIAL_SINCE,r14
.Lpump_begin_rx:
    ldi r28,32
.Lpump_receive:
    lds r24,joust_network_phase
    cpi r24,JN_ROOM
    breq .Lpump_rx_exit
    cpi r24,JN_RUN
    breq .Lpump_rx_exit
    dec r28
    brpl .Lpump_rx_byte
.Lpump_rx_exit:
    rjmp .Lpump_after_rx
.Lpump_rx_byte:
    call UartReadChar
    sbrc r25,7
    rjmp .Lpump_after_rx
    mov r22,r24
    rcall .Lpump_net
    call um_byte
    tst r24
    breq .Lpump_receive
    mov r16,r24                 /* reply length */
    /* Handle UN_SET_BAUD_REPLY / UN_ERROR while negotiating fast baud. */
    lds r24,joust_network_phase
    cpi r24,JN_CONNECT
    brne .Lpump_check_reply
    lds r18,JoustNet_ExtFlags
    andi r18,JN_EXT_BAUD_MASK
    cpi r18,JN_EXT_BAUD_WAIT1
    breq .Lpump_baud_rx
    cpi r18,JN_EXT_BAUD_WAIT2
    brne .Lpump_check_reply
.Lpump_baud_rx:
    lds r24,net
    cpi r24,JN_UN_SET_BAUD_REPLY
    brne .Lpump_baud_err
    cpi r16,6
    brne .Lpump_baud_fail
    clr r22
    rcall .Lpump_net
    call um_flow
    ldi r24,2
    clr r25
    call WaitVsync
    lds r18,JoustNet_ExtFlags
    andi r18,JN_EXT_BAUD_MASK
    ldi r24,JN_FAST_UBRR
    ldi r19,JN_EXT_BAUD_READY
    cpi r18,JN_EXT_BAUD_WAIT2
    brne 1f
    ldi r24,JN_FALLBACK_UBRR
    ldi r19,JN_EXT_BAUD_READY|JN_EXT_FALLBACK
1:  sts JoustNet_ExtFlags,r19
    call JoustNet_UartInit
    call JoustNet_Now
    sts net+JN_STARTED+1,r25
    sts net+JN_STARTED,r24
    rjmp .Lpump_receive
.Lpump_baud_err:
    cpi r24,JN_UN_ERROR
    brne .Lpump_baud_fail
    lds r24,net+1
    cpi r24,JN_UN_SET_BAUD
    brne .Lpump_baud_fail
    cpi r18,JN_EXT_BAUD_WAIT1
    brne .Lpump_baud_fail
    ldi r24,1
    rcall .Lpump_send_baud
    tst r24
    breq .Lpump_baud_fail
    rjmp .Lpump_receive
.Lpump_baud_fail:
    rjmp .Lpump_fail_final
.Lpump_check_reply:
    lds r24,net
    cpi r24,JN_UM_REPLY
    breq 1f
    rjmp .Lpump_receive
1:  lds r17,net+2               /* status with out-of-band flag removed */
    andi r17,255-JN_UM_OOB
    lds r24,joust_network_phase
    cpi r24,JN_LOBBY_TEXT
    brsh .Lpump_status_text
    cpi r24,JN_CHAT_READ
    breq 2f
    rjmp .Lpump_oob
2:  rcall .Lpump_reply
    call JoustChat_Receive
    ldi r24,JN_NEXT
    sts joust_network_phase,r24
    rjmp .Lpump_receive
.Lpump_status_text:
    call JoustNet_Workspace
    movw r30,r24
    ldd r18,Z+(JN_STATUS_OFFSET-1)
    cpi r17,JN_UM_OK
    brne .Lpump_st_done_err
    cpi r16,7
    brlo .Lpump_st_done_err
    lds r19,net+6
    cp r19,r18
    brne .Lpump_st_done_err
    lds r19,net+5               /* total_len */
    cpi r19,JN_STATUS_MAX
    brlo 1f
    ldi r19,JN_STATUS_MAX
1:  mov r20,r16
    subi r20,7                  /* chunk len */
    mov r21,r20
    ldi r26,lo8(net+7)
    ldi r27,hi8(net+7)
    subi r30,lo8(-JN_STATUS_OFFSET)
    sbci r31,hi8(-JN_STATUS_OFFSET)
    add r30,r18
    adc r31,r1
.Lpump_st_copy:
    tst r21
    breq .Lpump_st_copied
    cp r18,r19
    brsh .Lpump_st_copied
    ld r22,X+
    mov r23,r22
    subi r23,97                 /* 'a' */
    cpi r23,26
    brsh 2f
    subi r22,32
2:  st Z+,r22
    inc r18
    dec r21
    rjmp .Lpump_st_copy
.Lpump_st_copied:
    st Z,r1
    call JoustNet_Workspace
    movw r30,r24
    tst r20
    breq .Lpump_st_finish
    cp r18,r19
    brsh .Lpump_st_finish
    std Z+(JN_STATUS_OFFSET-1),r18
    rjmp .Lpump_receive
.Lpump_st_finish:
    std Z+(JN_STATUS_OFFSET-1),r1
    ldd r22,Z+JN_STATUS_OFFSET
    tst r22
    breq .Lpump_st_next
    lds r22,JoustNet_ExtFlags
    ori r22,JN_EXT_HAS_STATUS
    sts JoustNet_ExtFlags,r22
    rjmp .Lpump_st_next
.Lpump_st_done_err:
    std Z+(JN_STATUS_OFFSET-1),r1
.Lpump_st_next:
    lds r24,joust_network_phase
    cpi r24,JN_FAIL_STATUS
    brne 3f
    rjmp .Lpump_fail_final
3:  ldi r24,JN_POLL
    sts joust_network_phase,r24
    rjmp .Lpump_receive
.Lpump_oob:
    lds r18,net+2
    sbrs r18,6
    rjmp .Lpump_phase
    lds r18,joust_chat+23
    ori r18,128
    sts joust_chat+23,r18
.Lpump_phase:
    cpi r24,JN_SCORE_CAPS
    brlo .Lpump_setup
    rcall .Lpump_reply
    call JoustNet_ScoreReplyHead
    tst r24
    brne .Lpump_rx_cont
    lds r24,joust_network_phase
    cpi r24,JN_SCORE_ROW
    brne .Lpump_rx_cont
    mov r24,r16
    call JoustNet_ScoreRowReply
.Lpump_rx_cont:
    rjmp .Lpump_receive
.Lpump_setup:
    cpi r24,JN_INFO
    breq .Lpump_setup_reply
    cpi r24,JN_FORMAT
    breq .Lpump_setup_reply
    cpi r24,JN_STATUS_LOBBY
    breq .Lpump_setup_reply
    cpi r24,JN_STATUS_INPUT
    breq .Lpump_setup_reply
    cpi r24,JN_NAME0
    breq .Lpump_setup_reply
    cpi r24,JN_NAME1
    brne .Lpump_early
.Lpump_setup_reply:
    rcall .Lpump_reply
    call JoustNet_SetupReply
    tst r24
    breq .Lpump_after_rx
    rjmp .Lpump_receive
.Lpump_early:
    rcall .Lpump_reply
    call JoustNet_EarlyReply
    tst r24
    breq .Lpump_join_entry
    cpi r24,2
    brne .Lpump_early_continue
    rjmp .Lpump_done
.Lpump_early_continue:
    rjmp .Lpump_receive
.Lpump_join_entry:
    lds r24,joust_network_phase
    cpi r24,JN_WAIT
    brne .Lpump_join
    cpi r17,JN_UM_JOINING
    brne .Lpump_join
    mov r24,r16
    ldi r22,lo8(net)
    ldi r23,hi8(net)
    movw r20,r14
    call JoustNet_JoinEntry
    tst r24
    breq .Lpump_join
    cpi r24,2
    breq .Lpump_after_rx
    rjmp .Lpump_receive
.Lpump_join:
    lds r24,joust_network_phase
    subi r24,JN_UPLOAD
    cpi r24,JN_JOIN_COMMIT-JN_UPLOAD+1
    brsh .Lpump_room
    rcall .Lpump_reply
    call JoustNet_JoinReply
    tst r24
    breq .Lpump_after_rx
    rjmp .Lpump_receive
.Lpump_room:
    rcall .Lpump_reply
    call JoustNet_RoomReply
    tst r24
    breq .Lpump_after_rx
    cpi r24,2
    brne .Lpump_rx_cont2
    rjmp .Lpump_done
.Lpump_rx_cont2:
    rjmp .Lpump_receive

.Lpump_after_rx:
    /* Clean UM_END teardown calls JoustNet_Stop (setting phase=0, serial=FAULT). */
    lds r24,joust_network_phase
    tst r24
    brne 1f
    rjmp .Lpump_done
1:  cpi r24,JN_ERROR
    brne 2f
    rjmp .Lpump_done
2:  lds r24,net+JN_SERIAL_PHASE
    cpi r24,JN_UM_FAULT
    brne 3f
    rjmp .Lpump_fail_final
3:  /* Leave room for the ISR to enqueue a byte before um_flow changes PA7. */
    call UartUnreadCount
    ldi r22,30
    sub r22,r24
    brsh .Lpump_flow
    clr r22
.Lpump_flow:
    sts net+JN_SERIAL_READY,r1
    rcall .Lpump_net
    call um_flow
    /* RX can queue a fresh request after VSYNC, so resample before aging it. */
    call JoustNet_Now
    movw r14,r24
    lds r18,joust_network_phase
    cpi r18,JN_FAIL_STATUS
    brne .Lpump_chk_connect
    lds r20,net+JN_STARTED
    lds r21,net+JN_STARTED+1
    sub r24,r20
    sbc r25,r21
    subi r24,lo8(400)
    sbci r25,hi8(400)
    brlo .Lpump_st_req
    rjmp .Lpump_fail_final
.Lpump_chk_connect:
    cpi r18,JN_CONNECT
    brne .Lpump_chk_lobby_text
    lds r19,JoustNet_ExtFlags
    andi r19,JN_EXT_BAUD_MASK
    cpi r19,JN_EXT_BAUD_WAIT1
    breq 4f
    cpi r19,JN_EXT_BAUD_WAIT2
    breq 4f
    rjmp .Lpump_requests
4:  lds r20,net+JN_STARTED
    lds r21,net+JN_STARTED+1
    sub r24,r20
    sbc r25,r21
    subi r24,lo8(2000)
    sbci r25,hi8(2000)
    brsh 5f
    rjmp .Lpump_requests
5:  rjmp .Lpump_fail_final
.Lpump_chk_lobby_text:
    cpi r18,JN_LOBBY_TEXT
    breq .Lpump_st_req
    cpi r18,JN_WAITING
    breq .Lpump_requests
    cpi r18,JN_ROOM
    breq .Lpump_requests
    cpi r18,JN_STATUS_LOBBY
    breq .Lpump_requests
    cpi r18,JN_POLL
    breq .Lpump_requests
    cpi r18,JN_RUN
    breq .Lpump_requests
    cpi r18,JN_STEP
    breq .Lpump_requests
    cpi r18,JN_SCORE_IDLE
    breq .Lpump_requests
    lds r20,net+JN_STARTED
    lds r21,net+JN_STARTED+1
    sub r24,r20
    sbc r25,r21
    subi r24,lo8(15000)
    sbci r25,hi8(15000)
    brsh .Lpump_timeout
    cpi r18,JN_HASH
    brne .Lpump_requests
    rcall .Lpump_idle
    brne .Lpump_requests
    call JoustNet_HashBatch
    rjmp .Lpump_requests
.Lpump_st_req:
    rcall .Lpump_idle
    brne .Lpump_done
    call JoustNet_Workspace
    movw r30,r24
    ldd r19,Z+(JN_STATUS_OFFSET-1)
    ldi r20,JN_STATUS_COLS
    sts net+JN_REQUEST_ARG3,r20
    ldi r20,2
    sts net+JN_REQUEST_ARG3+1,r20
    clr r20
    lds r24,joust_network_phase
    cpi r24,JN_FAIL_STATUS
    brne 5f
    ldi r20,8                   /* UM_TXT_WAIT_PLAYER | UM_TXT_PREFER_NAME */
5:  sts net+JN_REQUEST_ARG3+2,r20
    sts net+JN_REQUEST_ARG3+3,r19
    lds r16,net+JN_STARTED
    lds r17,net+JN_STARTED+1
    ldi r22,JN_OP_STATUS_TEXT
    ldi r20,4
    call JoustNet_Request
    sts net+JN_STARTED+1,r17
    sts net+JN_STARTED,r16
    rjmp .Lpump_done
.Lpump_requests:
    movw r24,r14
    call JoustNet_ScoreRequests
    call JoustNet_NextRequest
    tst r24
    brne .Lpump_done
    call JoustNet_SetupRequest
    call JoustNet_PollRequests
    call JoustNet_JoinRequest
.Lpump_done:
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.Lpump_timeout:
    ldi r24,254
    sts net+JN_REASON,r24
    call JoustNet_Fail
    rjmp .Lpump_done
.Lpump_fail_final:
    call JoustNet_FailFinal
    rjmp .Lpump_done
.size JoustNet_Pump,.-JoustNet_Pump

/* r24=0 -> 149148 bps max_batch=12; r24=1 -> 115200 bps max_batch=0. */
.Lpump_send_baud:
    push r16
    push r17
    mov r17,r24
    tst r17
    brne 1f
    ldi r18,0x9c                /* 149148 = 0x0002469c */
    ldi r19,0x46
    ldi r20,0x02
    clr r21
    ldi r16,12
    rjmp 2f
1:  clr r18                     /* 115200 = 0x0001c200 */
    ldi r19,0xc2
    ldi r20,0x01
    clr r21
    clr r16
2:  ldi r22,lo8(net+42)
    ldi r23,hi8(net+42)
    rcall .Lpump_net
    call um_set_baud_cap
    tst r24
    breq 4f
    lds r18,JoustNet_ExtFlags
    andi r18,255-JN_EXT_BAUD_MASK
    ldi r19,JN_EXT_BAUD_WAIT1
    tst r17
    breq 3f
    ldi r19,JN_EXT_BAUD_WAIT2
3:  or r18,r19
    sts JoustNet_ExtFlags,r18
    sts net+JN_STARTED+1,r15
    sts net+JN_STARTED,r14
    sts net+JN_SERIAL_SINCE+1,r15
    sts net+JN_SERIAL_SINCE,r14
4:  pop r17
    pop r16
    ret

.Lpump_net:
    ldi r24,lo8(net)
    ldi r25,hi8(net)
    ret
.Lpump_reply:
    mov r24,r17
    mov r22,r16
    ldi r20,lo8(net)
    ldi r21,hi8(net)
    ret
.Lpump_idle:
    lds r24,net+JN_SERIAL_PENDING
    lds r25,net+JN_SERIAL_LENGTH
    or r24,r25
    ret
#endif
