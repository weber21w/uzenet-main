#ifndef HOST_AVR_IO_H
#define HOST_AVR_IO_H
#include <stdint.h>
extern volatile uint8_t DDRA, PORTA, DDRD, PORTD;
extern volatile uint8_t UBRR0H, UBRR0L, UCSR0A, UCSR0B, UCSR0C;
#define PA6 6
#define PD3 3
#define U2X0 1
#define UCSZ01 2
#define UCSZ00 1
#define RXEN0 4
#define TXEN0 3
#define _BV(x) (1u << (x))
#endif
