/* Called only after a sync pulse / completed raster. Kernel saved r0/r1/Z/SREG.
 * At the end of vertical sync, release PA7 >=24 scanlines before rendering.
 * The negotiated 13-byte tail + two UART bytes drains during those lines.
 * No USART interrupt and no work inside the mode-2 active pixel loop.
 */
.section .text.ZNetworkUartBlank,"ax",@progbits
.global ZNetworkUartBlank
ZNetworkUartBlank:
    /* The long VSync handler enables nested sync interrupts and reaches this
     * epilogue with I still set. Only the non-nestable sync pulse may service
     * UART: otherwise it can drain UDR between this reader's RXC check/read,
     * or race the ring head. Do not mask interrupts and delay a sync edge. */
    in ZL,_SFR_IO_ADDR(SREG)
    sbrc ZL,SREG_I
    ret
    lds ZL,sync_phase
    cpi ZL,1
    brne .Lzn_service
    lds ZL,sync_pulse
    cpi ZL,SYNC_HSYNC_PULSES
    brne .Lzn_service
    clr ZL
    sts znet_window,ZL
    lds ZL,un_uart+34
    cpi ZL,5
    brlo .Lzn_service
    cbi _SFR_IO_ADDR(DDRA),7
    clr ZL
    sts un_uart+35,ZL
.Lzn_service:
    lds ZL,_SFR_MEM_ADDR(UCSR0B)
    sbrs ZL,RXEN0
    ret
    push r16
    push r17
    push r18
    push r19
    push r20
    lds r16,_SFR_MEM_ADDR(UCSR0A)
    sbrs r16,RXC0
    rjmp .Lzn_tx
    lds r17,_SFR_MEM_ADDR(UDR0)
    lds r18,un_uart+42
    lds r19,un_uart+43
    mov r20,r18
    inc r20
    andi r20,31
    cp r20,r19
    breq .Lzn_error
    mov ZL,r18
    ldi ZH,0
    subi ZL,lo8(-(un_uart+46))
    sbci ZH,hi8(-(un_uart+46))
    st Z,r17
    sts un_uart+42,r20
    andi r16,(1<<FE0)|(1<<DOR0)|(1<<UPE0)
    brne .Lzn_error
    sub r19,r20
    dec r19
    andi r19,31
    lds r18,un_uart+37
    cp r18,r19
    brlo .Lzn_tx
    cbi _SFR_IO_ADDR(DDRA),7
    clr r18
    sts un_uart+35,r18
    rjmp .Lzn_tx
.Lzn_error:
    ldi r18,7
    sts un_uart+34,r18
    clr r18
    sts un_uart+35,r18
    cbi _SFR_IO_ADDR(DDRA),7
.Lzn_tx:
    lds r16,_SFR_MEM_ADDR(UCSR0A)
    sbrs r16,UDRE0
    rjmp .Lzn_done
    lds r18,un_uart+44
    lds r19,un_uart+45
    cp r18,r19
    breq .Lzn_done
    mov ZL,r19
    ldi ZH,0
    subi ZL,lo8(-(un_uart+78))
    sbci ZH,hi8(-(un_uart+78))
    ld r17,Z
    sts _SFR_MEM_ADDR(UDR0),r17
    inc r19
    andi r19,7
    sts un_uart+45,r19
.Lzn_done:
    /* Reopen readiness only after the sync edge, never in a foreground CLI
     * region. The active-raster guard above owns closure of this window. */
    lds r16,znet_window
    tst r16
    breq .Lzn_restore
    lds r16,un_uart+34
    subi r16,5
    cpi r16,2
    brsh .Lzn_restore
    lds r18,un_uart+42
    lds r19,un_uart+43
    sub r19,r18
    dec r19
    andi r19,31
    lds r18,un_uart+37
    cp r18,r19
    brsh .Lzn_restore
    ldi r18,1
    sts un_uart+35,r18
    cbi _SFR_IO_ADDR(PORTA),7
    sbi _SFR_IO_ADDR(DDRA),7
.Lzn_restore:
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
