#include <avr/io.h>
#include <avr/interrupt.h>
#include <uzebox.h>
#include "net.h"
#ifdef MM_WORLD_SHARED_WORK
/* Give the ring its own aligned section so unrelated COMMON variables do
   not inherit32-byte padding. The ring itself keeps its exact UART contract. */
volatile uint8_t net_rx[32] __attribute__((aligned(32),section(".bss.net_rx")));
#else
volatile uint8_t net_rx[32] __attribute__((aligned(32)));
#endif
volatile uint8_t net_rx_tail, net_uart_error;
uint8_t um_write(uint8_t b) {
    if(!(UCSR0A&(1<<UDRE0))) return 0;
    UDR0=b; return 1;
}
int16_t NetReadByte(void) {
    uint8_t tail=net_rx_tail;
    if(tail==GPIOR0) return -1;
    uint8_t b=net_rx[tail]; net_rx_tail=(tail+1)&31; return b;
}
uint8_t NetFreeBytes(void) { return (net_rx_tail-GPIOR0-1)&31; }
uint8_t NetIoError(void) { return net_uart_error; }
void NetUartEnable(uint8_t enabled) {
    if(enabled) UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    else if(UCSR0B) {
        UCSR0B=0;
        while(UCSR0A&(1<<RXC0)) { uint8_t b=UDR0; (void)b; }
        GPIOR0=net_rx_tail=net_uart_error=0;
    }
    UCSR0A=(1<<U2X0); UBRR0H=0; UBRR0L=30;
    UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);
}

void NetResetModule(void) {
    PORTA &= ~(1<<PA7); DDRA &= ~(1<<PA7);
    PORTD &= ~(1<<PD3); DDRD |= (1<<PD3);
    WaitVsync(2); DDRD &= ~(1<<PD3);
}

void NetFlow(void) {
    /* The campaign's fixed-cycle scanline poll owns CTS, including resume
       after the consumer drains bytes. Its idle pump must never mask sync. */
#ifndef MM_CAMPAIGN_NET
    uint8_t saved=SREG; cli();
    um_flow(&net_serial,NetFreeBytes()); SREG=saved;
#endif
}
