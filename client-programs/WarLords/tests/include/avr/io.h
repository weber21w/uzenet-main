#ifndef TEST_AVR_IO_H
#define TEST_AVR_IO_H
#include <stdint.h>
extern uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,PORTA,DDRA,PORTD,DDRD;
#define _BV(n) (1u<<(n))
#define U2X0 1
#define UCSZ01 2
#define UCSZ00 1
#define RXEN0 4
#define TXEN0 3
#define PA6 6
#define PD3 3
#endif
