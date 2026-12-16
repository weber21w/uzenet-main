#include <avr/io.h>
/* Direct COMPA exits only. The kernel has saved r1, Z and SREG. */
.section .text.NetworkUartBlank,"ax",@progbits
.global NetworkUartBlank
.global NetworkUartVideoIdle
/* Video-disabled dispatch reaches VMODE at TCNT1=564 with all video scratch
 * saved. Its UART tail finishes before the possible COMPB edge at 797.
 * The ordinary ISR-exit hook is too late after the video register pops. */
NetworkUartVideoIdle:
    lds ZL,_SFR_MEM_ADDR(UCSR0B)
    sbrs ZL,RXEN0
    ret
    rjmp .Luart_work
NetworkUartBlank:
    lds ZL,_SFR_MEM_ADDR(UCSR0B)
    sbrs ZL,RXEN0
    ret
    /* Latest accepted sample is 511. The tail below (including RETI) is
     * under 170 cycles, ahead of COMPB at 797 and COMPA at 909 or 1819.
     * Serration COMPB can still be armed here. Its handler owns that edge. */
    lds ZL,_SFR_MEM_ADDR(TCNT1L)
    lds ZH,_SFR_MEM_ADDR(TCNT1H)
    cpi ZH,2
    brlo .Luart_work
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

    lds r16,un_uart+34
    subi r16,5
    cpi r16,2
    brsh .Lpause
    lds r16,network_pause_rx
    tst r16
    brne .Lpause
    lds r16,un_uart+35
    tst r16
    brne .Luart_restore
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
    rjmp .Luart_restore
.Lpause:
    cbi _SFR_IO_ADDR(DDRA),7
    sts un_uart+35,r1
.Luart_restore:
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
