#ifndef AVR_IO_H
#define AVR_IO_H

#include <stdint.h>

#define _BV(bit) (1u << (bit))

enum {
	U2X0=1,
	TXC0=6,
	UCSZ00=1,
	UCSZ01=2,
	RXEN0=4,
	TXEN0=3,
	RXCIE0=7,
	PA4=4,
	PA7=7,
	PD3=3,
	PD6=6,
	PD7=7
};

extern uint8_t UCSR0A;
extern uint8_t UBRR0H;
extern uint8_t UBRR0L;
extern uint8_t UCSR0C;
extern uint8_t UCSR0B;
extern uint8_t PORTA, DDRA;
extern uint8_t PORTD;
extern uint8_t DDRD;

#endif
