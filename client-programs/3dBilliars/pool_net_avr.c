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
void um_drive(uint8_t low){
    PORTA&=(uint8_t)~_BV(PA7);
    if(low)DDRA|=_BV(PA7);else DDRA&=(uint8_t)~_BV(PA7);
}
uint8_t um_pin(void){return (PINA&_BV(PA7))!=0;}
uint8_t um_write(uint8_t byte){return UartSendChar(byte)==0;}
int16_t PoolNet_Read(void){return UartReadChar();}
uint8_t PoolNet_Free(void){return (UART_RX_BUFFER_SIZE-1)-UartUnreadCount();}
uint8_t PoolNet_IoError(void){return uart_rx_faults;}
void PoolNet_Uart(uint8_t enabled){
    if(enabled){UCSR0B=_BV(RXEN0)|_BV(TXEN0);return;}
    UCSR0B=0;
    while(UCSR0A&_BV(RXC0)){uint8_t b=UDR0;(void)b;}
    InitUartRxBuffer();InitUartTxBuffer();
    UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30; /* 115200, UART v4 custom mode */
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
}
void PoolNet_Reset(void){
    um_drive(0);PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
    WaitVsync(2);DDRD&=(uint8_t)~_BV(PD3);
}
#endif
