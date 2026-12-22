#include "amoebax_uart.h"

#ifdef __AVR__
#include <avr/io.h>

/* F_CPU = 28.636360 MHz. Double-speed mode gives very small baud error:
 * 9600: UBRR=372, 115200: UBRR=30, 149148: UBRR=23. */
#define AX_UBRR_9600    372u
#define AX_UBRR_115200   30u
#define AX_UBRR_149148   23u
#define AX_UBRR_57600    61u

static void AX_UartApplyUbrr(u16 ubrr, u8 enable_rxtx)
{
	/* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
	 * observes a low break while switching baud or waiting for PA7 entry. */
	PORTD |= _BV(PD1);
	DDRD |= _BV(PD1);
	UCSR0B = 0u;
	UCSR0A = _BV(U2X0);
	UBRR0H = (u8)(ubrr >> 8);
	UBRR0L = (u8)ubrr;
	UCSR0C = _BV(UCSZ01) | _BV(UCSZ00); /* 8-N-1 */
	if (enable_rxtx) UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}
#endif

void AX_UartFlush(void)
{
	InitUartRxBuffer();
	InitUartTxBuffer();
}

u8 AX_UartTxIdle(void)
{
#ifdef __AVR__
    return (u8)(IsUartTxBufferEmpty() && (UCSR0A & _BV(TXC0)));
#else
    return 1u;
#endif
}

void AX_UartSet9600(void)
{
#ifdef __AVR__
	AX_UartApplyUbrr(AX_UBRR_9600, 1u);
#endif
	AX_UartFlush();
}

void AX_UartSet9600Idle(void)
{
#ifdef __AVR__
	AX_UartApplyUbrr(AX_UBRR_9600, 0u);
#endif
	AX_UartFlush();
}

void AX_UartSet115200(void)
{
#ifdef __AVR__
	AX_UartApplyUbrr(AX_UBRR_115200, 1u);
#endif
	AX_UartFlush();
}

void AX_UartSet149148(void)
{
#ifdef __AVR__
	AX_UartApplyUbrr(AX_UBRR_149148, 1u);
#endif
	AX_UartFlush();
}

void AX_UartInit(void)
{
	AX_UartSet9600();
}

void AX_UartSet57600(void)
{
#ifdef __AVR__
	AX_UartApplyUbrr(AX_UBRR_57600, 1u);
#endif
	AX_UartFlush();
}
