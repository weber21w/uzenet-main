#include "pool_net.h"
#if POOL_UZENET && defined(__AVR__)
#include <avr/io.h>
#include <uzebox.h>
#include "pool_clock.h"

void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
uint8_t UartUnreadCount(void);
int8_t UartSendChar(uint8_t byte);
int16_t UartReadChar(void);
extern volatile uint8_t uart_rx_faults;

uint16_t PoolNet_Now(void){return Pool_VideoClock()*17u;}
uint8_t um_write(uint8_t byte){return UartSendChar(byte)==0;}
int16_t PoolNet_Read(void){return UartReadChar();}
uint8_t PoolNet_Free(void){return (UART_RX_BUFFER_SIZE-1)-UartUnreadCount();}
uint8_t PoolNet_IoError(void){return uart_rx_faults;}
void PoolNet_UartConfig(uint16_t ubrr, uint8_t enabled){
    /* Hold TX (PD1) idle-high before disabling TXEN0 so the ESP never sees a break byte. */
    PORTD|=_BV(PD1);DDRD|=_BV(PD1);
    UCSR0B=0;
    while(UCSR0A&_BV(RXC0)){uint8_t b=UDR0;(void)b;}
    InitUartRxBuffer();InitUartTxBuffer();
    uart_rx_faults=0;
    UCSR0A=_BV(U2X0);
    UBRR0H=(uint8_t)(ubrr>>8);
    UBRR0L=(uint8_t)ubrr;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    if(enabled)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
void PoolNet_Reset(void){
    PORTA&=(uint8_t)~_BV(PA7);DDRA&=(uint8_t)~_BV(PA7);
    PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
    WaitVsync(2);DDRD&=(uint8_t)~_BV(PD3);
}
#endif
