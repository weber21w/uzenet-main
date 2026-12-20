/* Compile-time UART selection; no runtime branch or extra instruction. */
#ifndef BL6_UART_H
#define BL6_UART_H
#include <avr/io.h>

#ifndef BL_UART
#define BL_UART 0
#endif

#if BL_UART == 0
#define BL_UCSRA UCSR0A
#define BL_UCSRB UCSR0B
#define BL_UCSRC UCSR0C
#define BL_UBRRL UBRR0L
#define BL_UBRRH UBRR0H
#define BL_UDR UDR0
#define BL_RXC RXC0
#define BL_TXC TXC0
#define BL_UDRE UDRE0
#define BL_FE FE0
#define BL_DOR DOR0
#define BL_UPE UPE0
#define BL_U2X U2X0
#define BL_MPCM MPCM0
#define BL_RXEN RXEN0
#define BL_TXEN TXEN0
#define BL_UCSZ1 UCSZ01
#define BL_UCSZ0 UCSZ00
/* Official Uzenet: PD3 is ESP reset, PA7 is ESP GPIO0. Release both
 * without AVR pullups. Hold TX idle high until the USART is enabled. */
#define BL_DDRD ((1 << PD7) | (1 << PD6) | (1 << PD4) | (1 << PD1))
#define BL_PORTD ((1 << PD6) | (1 << PD4) | (1 << PD5) | (1 << PD2) | (1 << PD1) | (1 << PD0))
#define BL_PORTA 0x7B
#elif BL_UART == 1
#ifndef UCSR1A
#error "BL_UART=1 requires a device with USART1 (for example atmega644p)"
#endif
#define BL_UCSRA UCSR1A
#define BL_UCSRB UCSR1B
#define BL_UCSRC UCSR1C
#define BL_UBRRL UBRR1L
#define BL_UBRRH UBRR1H
#define BL_UDR UDR1
#define BL_RXC RXC1
#define BL_TXC TXC1
#define BL_UDRE UDRE1
#define BL_FE FE1
#define BL_DOR DOR1
#define BL_UPE UPE1
#define BL_U2X U2X1
#define BL_MPCM MPCM1
#define BL_RXEN RXEN1
#define BL_TXEN TXEN1
#define BL_UCSZ1 UCSZ11
#define BL_UCSZ0 UCSZ10
/* Preserve the experimental second-UART wiring and image. This pinout
 * cannot be used with an ESP reset line connected to PD3. */
#define BL_DDRD ((1 << PD7) | (1 << PD6) | (1 << PD4) | (1 << PD1) | (1 << PD3))
#define BL_PORTD ((1 << PD6) | (1 << PD4) | (1 << PD5) | (1 << PD3) | (1 << PD2) | (1 << PD0))
#define BL_PORTA 0xFB
#else
#error "BL_UART must be 0 or 1"
#endif
#endif
