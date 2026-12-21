#include <avr/io.h>
/* WAIT and RX/TX pieces are defined in the video-engine translation unit. */
.section .text
.global NetworkUartBlank
NetworkUartBlank:
    /* Kernel has already saved r1, Z and SREG. */
    cli
    lds ZL,linkNetworkEnabled
    tst ZL
    breq .Lblank_done
    push r16
    push r17
    push r18
    push r19
    clr r1
    rcall NetworkUartLine
    NET_TX
    pop r19
    pop r18
    pop r17
    pop r16
.Lblank_done:
    ret

.section .text
.global NetworkUartLine
NetworkUartLine:
    /* r16/r17 and flags are scratch at the scanline tail; all persistent
     * framebuffer/address/palette registers survive. 88 cycles + RCALL(3). */
    push r18
    push r19
    push r20
    push r30
    push r31
    lds r16,linkNetworkEnabled
    tst r16
    brne .Lline_active
    WAIT r16,58
    rjmp .Lline_done
.Lline_active:
    NET_RX_A
    NET_RX_B
    NET_RX_C
    NET_RX_ERROR
    nop
.Lline_done:
    pop r31
    pop r30
    pop r20
    pop r19
    pop r18
    ret
