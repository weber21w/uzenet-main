#include <avr/io.h>
#include "uart_rx.inc"
.section .text.UosUartBlank,"ax",@progbits
.global UosUartBlank
UosUartBlank:
    /* Skip the outer VSync callback, which permits nested HSync interrupts.
     * A single non-nestable producer owns each ring. */
    in ZL,_SFR_IO_ADDR(SREG)
    sbrc ZL,SREG_I
    ret
    push r18
    push r19
    push r20
    UOS_UART_RX_32
    UOS_UART_RX_32
    UOS_UART_TX_24
    pop r20
    pop r19
    pop r18
    ret
