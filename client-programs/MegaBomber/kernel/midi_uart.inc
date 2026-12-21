/* Same balanced RX/TX paths as EX: 26/30 cycles including RCALL.
 * RX clobbers r0,r18,Z; TX also clobbers r16. The caller saves live regs.
 * USART interrupts stay disabled. Do not change padding without rerunning
 * tools/test_midi_mixer_timing.py. */
mb_uart_rx:
    lds r18,uart_rx_head
    mov ZL,r18
    andi ZL,(UART_RX_BUFFER_SIZE-1)
    ldi ZH,0
    subi ZL,lo8(-(uart_rx_buf))
    sbci ZH,hi8(-(uart_rx_buf))
    inc r18
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    sbrc r0,RXC0
    rjmp 90f
    .rept 5
    nop
    .endr
    rjmp 91f
90:
    lds r0,_SFR_MEM_ADDR(UDR0)
    st Z,r0
    sts uart_rx_head,r18
91:
    ret

mb_uart_tx:
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    lds r16,uart_tx_head
    lds r18,uart_tx_tail
    cp r16,r18
    sbrs r0,UDRE0
    rjmp 92f
    brne 93f
92:
    .rept 11
    nop
    .endr
    rjmp 94f
93:
    mov ZL,r18
    andi ZL,(UART_TX_BUFFER_SIZE-1)
    ldi ZH,0
    subi ZL,lo8(-(uart_tx_buf))
    sbci ZH,hi8(-(uart_tx_buf))
    ld r0,Z
    sts _SFR_MEM_ADDR(UDR0),r0
    inc r18
    sts uart_tx_tail,r18
94:
    ret

