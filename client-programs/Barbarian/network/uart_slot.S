/* Included inside stock four-channel update_sound(), before its r18 restore.
 * r16/r17 are preserved here. RX=55, TX=23, push/pop=8: exactly 86 cycles.
 * Stock four-channel audio=144, total update_sound=230 cycles, leaving four
 * cycles in Mode 748's 234-cycle HSync slot. No USART interrupt is enabled.
 * Adapter layout is the same 98-byte UnUart used by SFA2.
 */
.global barb_uart_begin,barb_uart_rx_end,barb_uart_end
barb_uart_begin:
    push r16
    push r17
    lds r16,_SFR_MEM_ADDR(UCSR0A)
    sbrs r16,RXC0
    rjmp .Lbarb_rx_none
    lds r17,_SFR_MEM_ADDR(UDR0)
    andi r16,(1<<FE0)|(1<<DOR0)|(1<<UPE0)
    brne .Lbarb_rx_uart_error
    lds r18,un_uart+42
    mov r16,r18
    inc r16
    andi r16,31
    lds ZL,un_uart+43
    cp r16,ZL
    breq .Lbarb_rx_full
    ldi ZL,lo8(un_uart+46)
    ldi ZH,hi8(un_uart+46)
    add ZL,r18
    clr r1
    adc ZH,r1
    st Z,r17
    sts un_uart+42,r16
    lds r18,un_uart+43
    sub r18,r16
    dec r18
    andi r18,31
    lds r16,un_uart+37
    cp r16,r18
    brlo .Lbarb_rx_room
    cbi _SFR_IO_ADDR(DDRA),7
    sts un_uart+35,r1
    WAIT r18,14
    rjmp barb_uart_rx_end
.Lbarb_rx_room:
    WAIT r18,17
    rjmp barb_uart_rx_end
.Lbarb_rx_uart_error:
    WAIT r18,9
    rjmp .Lbarb_rx_fault
.Lbarb_rx_full:
    rjmp .+0
.Lbarb_rx_fault:
    ldi r16,7
    sts un_uart+34,r16
    clr r1
    sts un_uart+35,r1
    cbi _SFR_IO_ADDR(DDRA),7
    WAIT r18,25
    rjmp barb_uart_rx_end
.Lbarb_rx_none:
    clr r1
    WAIT r18,47
    rjmp barb_uart_rx_end
barb_uart_rx_end:
    /* Stock 23-cycle transmit scheduler, using UnUart's eight-byte ring. */
    ldi ZL,lo8(un_uart+78)
    ldi ZH,hi8(un_uart+78)
    lds r18,un_uart+45
    add ZL,r18
    adc ZH,r1
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    lds r1,un_uart+44
    cp r1,r18
    sbrs r0,UDRE0
    rjmp .Lbarb_tx_wait
    brne .Lbarb_tx_out
.Lbarb_tx_wait:
    lpm ZL,Z
    rjmp .+0
    rjmp .+0
    rjmp .Lbarb_tx_end
.Lbarb_tx_out:
    ld r0,Z
    sts _SFR_MEM_ADDR(UDR0),r0
    inc r18
    andi r18,7
    sts un_uart+45,r18
.Lbarb_tx_end:
    pop r17
    pop r16
barb_uart_end:
