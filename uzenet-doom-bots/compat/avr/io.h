#ifndef DOOM_HOST_AVR_IO_H
#define DOOM_HOST_AVR_IO_H
#include <stdint.h>
extern uint8_t SREG,DDRC,DDRA,DDRB,DDRD,PORTA,PORTB,PORTC,PORTD,SPCR,SPSR,SPDR;
enum {PA4=4,PD6=6,PB7=7,PB5=5,SPE=6,MSTR=4,SPI2X=0,SPIF=7};
#define _BV(v) (1u<<(v))
#define cli() ((void)0)
#define sei() ((void)0)
#endif
