#ifndef AG_HOST_PLATFORM_H
#define AG_HOST_PLATFORM_H
#include <stdint.h>
#include <stdbool.h>
#define _BV(n) (1u<<(n))
enum { PA7=7, PD1=1, PD3=3, U2X0=1, UCSZ01=2, UCSZ00=1, RXEN0=4, TXEN0=3, RXC0=7 };
extern uint8_t PORTA, DDRA, PINA, PORTD, DDRD, SREG;
extern uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,UDR0;
extern volatile uint8_t uart_rx_faults;
#define cli() ((void)0)
uint16_t GetVsyncCounter(void);
void WaitVsync(uint8_t n);
int8_t UartSendChar(uint8_t b);
int16_t UartReadChar(void);
uint8_t UartUnreadCount(void);
bool IsUartRxBufferEmpty(void);
void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
#endif
