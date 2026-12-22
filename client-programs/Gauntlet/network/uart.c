#include "uart.h"
#include <avr/io.h>
#include <avr/interrupt.h>

/* Names/layout are shared with the cycle-counted audio porch. In this mode
 * head/tail are modulo 32; the old large-ring snapshot mode is never used. */
volatile uint8_t link_rx[32],link_rx_head,link_rx_large;
volatile uint8_t link_tx[1],link_tx_left;
static uint8_t tail;

void GnUartInit(uint16_t divider){
    PORTD|=_BV(PD1);DDRD|=_BV(PD1);
    UCSR0B=0;DDRA&=(uint8_t)~_BV(PA7);PORTA&=(uint8_t)~_BV(PA7);
    link_rx_head=tail=link_rx_large=link_tx_left=0;
    UCSR0A=_BV(U2X0);UBRR0H=divider>>8;UBRR0L=divider;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
void GnUartStop(void){
    PORTD|=_BV(PD1);DDRD|=_BV(PD1);
    UCSR0B=0;DDRA&=(uint8_t)~_BV(PA7);PORTA&=(uint8_t)~_BV(PA7);
    link_tx_left=0;
}
uint8_t um_write(uint8_t byte){
    /* The porch drains a reverse queue. Publish one byte only when empty;
     * never prepend bytes while the interrupt owns its count. */
    if(link_tx_left)return 0;
    UCSR0A|=_BV(TXC0);
    link_tx[0]=byte;link_tx_left=1;return 1;
}
uint8_t GnUartTxIdle(void){return !link_tx_left && (UCSR0A&_BV(TXC0));}
int16_t GnUartRead(void){
    uint8_t flags=SREG;cli();int16_t byte=-1;
    if(tail!=link_rx_head){byte=link_rx[tail];tail=(tail+1)&31;}
    else if(UCSR0A&_BV(RXC0)){
        byte=UDR0;DDRA&=(uint8_t)~_BV(PA7);
    }
    SREG=flags;return byte;
}
void GnUartFlow(UnMinimal *serial){
    uint8_t flags=SREG;cli();
    /* Stock Room beacons must not let the RX porch release the GPIO entry
     * pulse early. No protocol reply is sent before LOW_ACK; resume reception
     * there, before the module's 40 ms acknowledgement finishes. UART IRQs
     * remain disabled: this board's raster owns the byte queues. */
    UCSR0B=_BV(TXEN0)|(serial->phase>=UM_LOW_ACK?_BV(RXEN0):0);
    /* The raster released PA7 without touching protocol memory. Force a
     * fresh free-space decision, including the one-slot hysteresis reserve. */
    serial->ready=0;
    um_flow(serial,(tail-link_rx_head-1)&31);
    SREG=flags;
}
