#include "amoebax_uart.h"

#ifdef __AVR__
#include <avr/io.h>

/* F_CPU = 28.636360 MHz. Double-speed mode gives very small baud error:
 * 9600: UBRR=372, 115200: UBRR=30. */
#define AX_UBRR_9600    372u
#define AX_UBRR_115200   30u
#define AX_UBRR_57600    61u

static void AX_UartApplyUbrr(u16 ubrr)
{
	/* Stop RX/TX while changing the divider. */
	UCSR0B = 0u;
	UCSR0A = _BV(U2X0);
	UBRR0H = (u8)(ubrr >> 8);
	UBRR0L = (u8)ubrr;
	UCSR0C = _BV(UCSZ01) | _BV(UCSZ00); /* 8-N-1 */
	UCSR0B = _BV(RXEN0) | _BV(TXEN0);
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
	AX_UartApplyUbrr(AX_UBRR_9600);
#endif
	AX_UartFlush();
}

void AX_UartSet115200(void)
{
#ifdef __AVR__
	AX_UartApplyUbrr(AX_UBRR_115200);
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
	AX_UartApplyUbrr(AX_UBRR_57600);
#endif
	AX_UartFlush();
}
