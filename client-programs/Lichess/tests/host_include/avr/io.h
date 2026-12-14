#ifndef HOST_AVR_IO_H
#define HOST_AVR_IO_H

#include <stdint.h>

extern volatile uint8_t UBRR0H;
extern volatile uint8_t UBRR0L;
extern volatile uint8_t UCSR0A;
extern volatile uint8_t UCSR0B;
extern volatile uint8_t UCSR0C;
extern volatile uint8_t DDRA;
extern volatile uint8_t DDRD;
extern volatile uint8_t PORTA;
extern volatile uint8_t PORTD;

#define U2X0 1
#define UCSZ01 2
#define UCSZ00 1
#define RXEN0 4
#define TXEN0 3
#define PA6 6
#define PA7 7
#define PD3 3

#endif
