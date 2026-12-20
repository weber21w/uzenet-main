#ifndef AVR_IO_H
#define AVR_IO_H
#include <stdint.h>
extern volatile uint8_t UBRR0H;
extern volatile uint8_t UBRR0L;
extern volatile uint8_t UCSR0A;
extern volatile uint8_t UCSR0B;
extern volatile uint8_t UCSR0C;
#define UCSZ00 1
#define UCSZ01 2
#define RXEN0 4
#define TXEN0 3
#endif
