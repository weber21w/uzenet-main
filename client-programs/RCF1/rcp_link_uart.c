#include <avr/io.h>
#include <avr/interrupt.h>
#include <uzebox.h>
#include "rcp_link.h"
#include "rcproam_spimap.h"

void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
int16_t UartReadChar(void);
int8_t UartSendChar(uint8_t byte);
bool IsUartTxBufferFull(void);

void RcpLinkUartStop(void){
#if UART
    RcpWaitHsyncWindow(160u);
    uint8_t saved=SREG; cli();
    UCSR0B=0;
    InitUartRxBuffer(); InitUartTxBuffer();
    while(UCSR0A&_BV(RXC0)) (void)UDR0;
    SREG=saved;
#endif
}

void RcpLinkUartStart(void){
#if UART
    RcpLinkUartStop();
    /* Catacombs' direct cable setup: silence an installed ESP8266. */
    PORTD&=(uint8_t)~_BV(PD3); DDRD|=_BV(PD3);
    uint16_t ubrr=(uint16_t)(F_CPU/(16UL*RCP_LINK_BAUD)-1UL);
    UBRR0H=(uint8_t)(ubrr>>8); UBRR0L=(uint8_t)ubrr;
    UCSR0A=0; UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#endif
}

void RcpLinkUartReceive(RcpLink *s){
#if UART
    /* A bounded drain keeps render preparation ahead of networking. */
    for(uint8_t n=0;n<UART_RX_BUFFER_SIZE;n++){
        int16_t b=UartReadChar();
        if(b<0) break;
        RcpLinkFeed(s,(uint8_t)b);
    }
#else
    (void)s;
#endif
}

void RcpLinkUartTransmit(RcpLink *s){
#if UART
    uint8_t b;
    while(!IsUartTxBufferFull() && RcpLinkTxByte(s,&b)) UartSendChar(b);
#else
    (void)s;
#endif
}
