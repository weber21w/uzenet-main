#include <avr/io.h>
#include <defines.h>
.macro WAIT reg, clocks
    .if (\clocks)>=3
        ldi \reg,(\clocks)/3
1:      dec \reg
        brne 1b
    .endif
    .rept (\clocks)%3
        nop
    .endr
.endm
#include "network_uart.inc"
/* Kernel has already saved r1, Z and SREG. Do not use from ordinary C. */
.section .text.NetworkUartBlank,"ax",@progbits
.global NetworkUartBlank
NetworkUartBlank:
    cli
    lds ZL,_SFR_MEM_ADDR(UCSR0B)
    sbrs ZL,RXEN0
    ret
    lds ZL,_SFR_MEM_ADDR(UCSR0A)
    sbrc ZL,RXC0
    rjmp .Luart_work
    lds ZL,un_uart+44
    lds ZH,un_uart+45
    cp ZL,ZH
    brne .Luart_work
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
    /* Mode 23 serves pairs of scanlines. At 115200 baud up to two
     * bytes can be waiting in the AVR's hardware FIFO after a pair. */
    NET_RX_A
    NET_RX_B
    NET_RX_C
    NET_RX_ERROR
    NET_TX
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
