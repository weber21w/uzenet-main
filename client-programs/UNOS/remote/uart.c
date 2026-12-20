#include <avr/io.h>
#include "uart.h"
/* Pair pages retain atomic 8-bit indices: first bytes in page 0, second
 * bytes in page 1. rx_half exposes an odd final byte without waiting. */
volatile uint8_t uos_uart_rx[512] __attribute__((aligned(256)));
volatile uint8_t uos_uart_head,uos_uart_tail,uos_uart_faults;
volatile uint8_t uos_uart_half;
static uint8_t tail_half;
volatile uint8_t uos_uart_tx[64] __attribute__((aligned(64)));
volatile uint8_t uos_uart_tx_head,uos_uart_tx_tail;
uint16_t uos_uart_peak;
void UosUartInit(uint32_t baud){
    uint16_t divisor=(uint16_t)((F_CPU+4UL*baud)/(8UL*baud)-1UL);
    UCSR0B=0;
    UCSR0A=_BV(U2X0);
    UBRR0H=(uint8_t)(divisor>>8); UBRR0L=(uint8_t)divisor;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    uos_uart_head=uos_uart_tail=uos_uart_faults=0;
    uos_uart_half=tail_half=0;
    uos_uart_tx_head=uos_uart_tx_tail=0;
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
uint16_t UosUartAvailable(void){
    uint8_t head,half;
    do{head=uos_uart_head;half=uos_uart_half;}while(head!=uos_uart_head);
    return (uint16_t)(uint8_t)(head-uos_uart_tail)*2u+half-tail_half;
}
uint8_t UosUartRead(uint8_t *v){
    uint8_t t=uos_uart_tail;uint16_t n=UosUartAvailable();
    if(n>uos_uart_peak)uos_uart_peak=n;
    if(!n)return 0;
    *v=uos_uart_rx[(uint16_t)tail_half*256u+t];
    if(tail_half){tail_half=0;uos_uart_tail=(uint8_t)(t+1u);}
    else tail_half=1;
    return 1;
}
uint8_t UosUartWrite(uint8_t v){
    uint8_t h=uos_uart_tx_head,n=(uint8_t)((h+1u)&63u);
    if(n==uos_uart_tx_tail) return 0;
    uos_uart_tx[h]=v; uos_uart_tx_head=n; return 1;
}

