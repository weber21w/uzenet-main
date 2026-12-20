#include <avr/io.h>
#include <uzebox.h>
#include "rcp_online.h"
#include "rcp_link.h"
#include "rcproam_spimap.h"
int16_t UartReadChar(void);
int8_t UartSendChar(uint8_t byte);
uint8_t UartUnreadCount(void);
uint8_t um_write(uint8_t byte){return UartSendChar(byte)==0;}
int16_t RcpOnlineRead(void){return UartReadChar();}
uint8_t RcpOnlineFree(void){return UART_RX_BUFFER_SIZE-1u-UartUnreadCount();}
uint16_t RcpOnlineTime(void){return GetVsyncCounter()*17u;}
void RcpOnlineUartStart(void){
    RcpLinkUartStop();
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=61; /* 57600, 8N1 */
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    PORTD|=_BV(PD3);DDRD&=(uint8_t)~_BV(PD3);
}
void RcpOnlineUartReset(void){
    RcpLinkUartStop();
    PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
}
void RcpOnlineLeave(RcpOnline *s){
    if(RcpOnlineCancel(s)){UCSR0B=0;s->stage=RCP_NET_ERROR;return;}
    um_abort(&s->serial);s->stage=RCP_NET_ERROR;
    RcpOnlineUartReset();WaitVsync(2);DDRD&=(uint8_t)~_BV(PD3);
}
