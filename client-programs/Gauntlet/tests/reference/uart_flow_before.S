/* Pre-gate UART wrapper retained for the beacon/entry regression. Appended
 * to the production UART object so both use the same RX ring and tail. */
.section .text.GnUartFlowBefore,"ax",@progbits
.global GnUartFlowBefore
.type GnUartFlowBefore,@function
GnUartFlowBefore:
    push r28
    in r28,__SREG__
    cli
    movw r30,r24
    std Z+35,__zero_reg__
    lds r18,link_rx_head
    lds r22,tail
    dec r22
    sub r22,r18
    andi r22,31
    call um_flow
    out __SREG__,r28
    pop r28
    ret
.size GnUartFlowBefore,.-GnUartFlowBefore
