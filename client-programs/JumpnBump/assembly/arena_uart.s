/* Native 64-byte UART receive/count/reset ABI formerly inlined by support LTO.
 * Foreground owns tail, interrupt owns head; zero register stays untouched. */
.text
.global UartUnreadCount
UartUnreadCount:
    lds r24,uart_rx_head
    lds r18,uart_rx_tail
    sub r24,r18
    andi r24,63
    ret
.global UartReadChar
UartReadChar:
    lds r18,uart_rx_head
    lds r19,uart_rx_tail
    cp r18,r19
    breq 1f
    mov r30,r19
    clr r31
    subi r30,lo8(-(uart_rx_buf))
    sbci r31,hi8(-(uart_rx_buf))
    ld r24,Z
    inc r19
    andi r19,63
    sts uart_rx_tail,r19
    clr r25
    ret
1:  ldi r24,255
    ldi r25,255
    ret
.global InitUartRxBuffer
InitUartRxBuffer:
    sts uart_rx_tail,r1
    sts uart_rx_head,r1
    ret
.global InitUartTxBuffer
InitUartTxBuffer:
    sts uart_tx_tail,r1
    sts uart_tx_head,r1
    ret
