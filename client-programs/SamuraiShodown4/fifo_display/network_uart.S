#include <avr/io.h>
/* Kernel has already saved r1, Z and SREG. Do not use from ordinary C. */
.section .text.NetworkUartBlank,"ax",@progbits
.global NetworkUartBlank
NetworkUartBlank:
#if !SAMSHO4_BUILD
    cli
#endif
    lds ZL,_SFR_MEM_ADDR(UCSR0B)
    sbrs ZL,RXEN0
    ret
#if SAMSHO4_BUILD
    /* Leave room for the next compare even during the 910-cycle half-lines. */
    lds ZL,_SFR_MEM_ADDR(TCNT1L)
    lds ZH,_SFR_MEM_ADDR(TCNT1H)
    cpi ZH,2
    brlo .Luart_check
    ret
.Luart_check:
    lds ZL,network_pause_rx
    tst ZL
    breq .Luart_check_io
    clr ZL
    sts un_uart+35,ZL
    cbi _SFR_IO_ADDR(DDRA),7
.Luart_check_io:
#endif
    lds ZL,_SFR_MEM_ADDR(UCSR0A)
    sbrc ZL,RXC0
    rjmp .Luart_work
    lds ZL,un_uart+44
    lds ZH,un_uart+45
    cp ZL,ZH
    brne .Luart_work
#if SAMSHO4_BUILD
    lds ZL,un_uart+35
    tst ZL
    breq .Luart_work
#endif
    ret
.Luart_work:
    push r16
    push r17
    push r18
    push r19
    push r20
    clr r1
    NET_RX_A
    NET_RX_B
    NET_RX_C
    NET_RX_ERROR
    NET_TX
#if SAMSHO4_BUILD
    /* Resume only in the receive phases, with the same hysteresis as um_flow. */
    lds r16,network_pause_rx
    tst r16
    brne .Luart_restore
    lds r16,un_uart+35
    tst r16
    brne .Luart_restore
    lds r16,un_uart+34
    subi r16,5
    cpi r16,2
    brsh .Luart_restore
    lds r16,un_uart+43
    lds r17,un_uart+42
    sub r16,r17
    dec r16
    andi r16,31
    lds r17,un_uart+37
    inc r17
    cp r17,r16
    brsh .Luart_restore
    ldi r16,1
    sts un_uart+35,r16
    cbi _SFR_IO_ADDR(PORTA),7
    sbi _SFR_IO_ADDR(DDRA),7
.Luart_restore:
#endif
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
