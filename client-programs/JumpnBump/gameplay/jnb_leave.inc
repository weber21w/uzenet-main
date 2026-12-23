/* Bounded graceful room cancellation, using the existing request workspace.
 * Called only on explicit QUIT, under the SPI-free loading gate. */
.section .text.JnbUzeNet_Leave,"ax",@progbits
.global JnbUzeNet_Leave
.type JnbUzeNet_Leave,@function
JnbUzeNet_Leave:
 .irp r,r16,r17,r28,r29
    push \r
 .endr
    ldi r18,135
    clr r19
    ldi r20,lo8(RX)
    ldi r21,hi8(RX)
    ldi r22,0
    ldi r23,0xd0
    clr r24
    call SpiRamReadInto
    sts um_session_reusable,r1
    ldi r16,210
    clr r17
.Lleave_loop:
    lds r18,RX+34
    cpi r18,6
    breq 1f
    rjmp .Lleave_done
1:
    call JnbNetFree
    mov r22,r24
    ldi r24,lo8(RX)
    ldi r25,hi8(RX)
    call um_flow
    call JnbNetTime
    movw r22,r24
    ldi r20,32
    ldi r24,lo8(RX)
    ldi r25,hi8(RX)
    call um_poll
    ldi r28,64
.Lleave_rx:
    lds r18,uart_rx_tail
    lds r19,uart_rx_head
    cp r18,r19
    breq .Lleave_state
    ldi r30,lo8(uart_rx_buf)
    ldi r31,hi8(uart_rx_buf)
    add r30,r18
    adc r31,r1
    ld r22,Z
    inc r18
    andi r18,63
    sts uart_rx_tail,r18
    ldi r24,lo8(RX)
    ldi r25,hi8(RX)
    call um_byte
    cpi r24,2
    brne 1f
    lds r17,RX+1
1:  dec r28
    brne .Lleave_rx
.Lleave_state:
    cpi r17,2
    breq .Lleave_done
    lds r18,RX+40
    cpi r17,1
    brne .Lleave_send
    tst r18
    brne .Lleave_wait
    sts um_session_reusable,r17
    rjmp .Lleave_done
.Lleave_send:
    tst r18
    brne .Lleave_wait
    mov r18,r16
    andi r18,7
    cpi r18,2
    brne .Lleave_wait
    ldi r22,lo8(RX+42)
    ldi r23,hi8(RX+42)
    ldi r24,lo8(RX)
    ldi r25,hi8(RX)
    call um_cancel
.Lleave_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    dec r16
    breq .Lleave_done
    rjmp .Lleave_loop
.Lleave_done:
    sts _SFR_MEM_ADDR(UCSR0B),r1
    clr r22
    ldi r24,lo8(RX)
    ldi r25,hi8(RX)
    call um_flow
    ldi r24,lo8(RX)
    ldi r25,hi8(RX)
    call um_abort
    lds r18,um_session_reusable
    tst r18
    brne .Lleave_return
    cbi _SFR_IO_ADDR(PORTD),3
    sbi _SFR_IO_ADDR(DDRD),3
    ldi r24,2
    clr r25
    call WaitVsync
    cbi _SFR_IO_ADDR(DDRD),3
.Lleave_return:
 .irp r,r29,r28,r17,r16
    pop \r
 .endr
    ret
.size JnbUzeNet_Leave,.-JnbUzeNet_Leave
