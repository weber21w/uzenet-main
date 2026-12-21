#include "mole_uart.h"

#ifdef __AVR__
#include <avr/io.h>

/* F_CPU = 28.636360 MHz. Double-speed mode gives very small baud error:
 * 9600: UBRR=372, 115200: UBRR=30. */
#define MoleUBRR_9600    372u
#define MoleUBRR_115200   30u
#define MoleUBRR_57600    61u

static void MoleUartApplyUbrr(uint16_t ubrr)
{
	/* Stop RX/TX while changing the divider. */
	UCSR0B = 0u;
	UCSR0A = _BV(U2X0);
	UBRR0H = (uint8_t)(ubrr >> 8);
	UBRR0L = (uint8_t)ubrr;
	UCSR0C = _BV(UCSZ01) | _BV(UCSZ00); /* 8-N-1 */
	UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}
#endif

void MoleUartFlush(void)
{
	InitUartRxBuffer();
	InitUartTxBuffer();
}

uint8_t MoleUartTxIdle(void)
{
#ifdef __AVR__
    return (uint8_t)(IsUartTxBufferEmpty() && (UCSR0A & _BV(TXC0)));
#else
    return 1u;
#endif
}

void MoleUartSet9600(void)
{
#ifdef __AVR__
	MoleUartApplyUbrr(MoleUBRR_9600);
#endif
	MoleUartFlush();
}

void MoleUartSet115200(void)
{
#ifdef __AVR__
	MoleUartApplyUbrr(MoleUBRR_115200);
#endif
	MoleUartFlush();
}

void MoleUartInit(void)
{
	MoleUartSet9600();
}

void MoleUartSet57600(void)
{
#ifdef __AVR__
	MoleUartApplyUbrr(MoleUBRR_57600);
#endif
	MoleUartFlush();
}
