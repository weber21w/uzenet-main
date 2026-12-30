#include <avr/io.h>
/* Kernel has already saved r1, Z and SREG. Do not use from ordinary C. */
.section .text.NetworkUartBlank,"ax",@progbits
.global NetworkUartBlank
NetworkUartBlank:
#ifdef PRIMAL_RAGE
    lds ZL,_SFR_MEM_ADDR(UCSR0B)
    sbrs ZL,RXEN0
    ret
    lds ZL,_SFR_MEM_ADDR(TIMSK1)
    sbrc ZL,OCIE1B
    ret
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
    lds r16,_SFR_MEM_ADDR(UCSR0A)
    sbrs r16,RXC0
    rjmp .Luart_tx
    lds r17,_SFR_MEM_ADDR(UDR0)
    lds r18,un_uart+42
    lds r19,un_uart+43
    mov r20,r18
    inc r20
    andi r20,31
    cp r20,r19
    breq .Luart_fault
    mov ZL,r18
    ldi ZH,0
    subi ZL,lo8(-(un_uart+46))
    sbci ZH,hi8(-(un_uart+46))
    st Z,r17
    sts un_uart+42,r20
    andi r16,(1<<FE0)|(1<<DOR0)|(1<<UPE0)
    breq .Luart_tx
.Luart_fault:
    ldi r16,7
    sts un_uart+34,r16

.Luart_tx:
    lds r16,_SFR_MEM_ADDR(UCSR0A)
    sbrs r16,UDRE0
    rjmp .Luart_flow
    lds r18,un_uart+44
    lds r19,un_uart+45
    cp r18,r19
    breq .Luart_flow
    mov ZL,r19
    ldi ZH,0
    subi ZL,lo8(-(un_uart+78))
    sbci ZH,hi8(-(un_uart+78))
    ld r17,Z
    sts _SFR_MEM_ADDR(UDR0),r17
    inc r19
    andi r19,7
    sts un_uart+45,r19

.Luart_flow:
    lds r16,network_pause_rx
    lds r17,un_uart+34
    subi r17,5
    cpi r17,2
    brsh .Luart_pause
    tst r16
    brne .Luart_pause
    lds r16,un_uart+35
    lds r18,un_uart+43
    lds r19,un_uart+42
    sub r18,r19
    dec r18
    andi r18,31
    lds r19,un_uart+37
    subi r16,1
    adc r19,r1
    cp r19,r18
    brsh .Luart_pause
    ldi r16,1
    sts un_uart+35,r16
    sbi _SFR_IO_ADDR(DDRA),7
    rjmp .Luart_restore
.Luart_pause:
    cbi _SFR_IO_ADDR(DDRA),7
    sts un_uart+35,r1
.Luart_restore:
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
#else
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
    NET_TX
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
#endif
