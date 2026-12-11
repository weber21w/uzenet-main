#include "uzenet_boot_client.h"
#include "radio_uart.h"

#include <avr/io.h>
#include <uzebox.h>

#ifndef F_CPU
#define F_CPU 28636360UL
#endif

/* Radio supplies this wrapper so bootstrap/reconnect waits continue servicing
 * the custom PCM banks instead of freezing the audio mixer for whole frames. */
extern void UzenetRadioBootWaitFrame(void);

int16_t UzenetPlatformUartGet(void)
{
    return RadioUartRead();
}

uint8_t UzenetPlatformUartTryPut(uint8_t byte)
{
    if(!(UCSR0A & _BV(UDRE0))) return 0u;
    UDR0=byte;
    return 1u;
}

void UzenetPlatformUartPut(uint8_t byte)
{
    /* Radio already uses direct polling TX for its tunnel framing. Keep the
     * common bootstrap on the same path so the pass-3 two-byte kernel TX ring
     * does not throttle 9600-baud setup commands to one byte per frame. */
    while (!(UCSR0A & _BV(UDRE0))) { }
    UDR0 = byte;
}

void UzenetPlatformUartReopen(uint32_t baud)
{
    uint32_t ubrr;
    /* Clearing RXEN also flushes the AVR hardware RX FIFO. Bytes still queued
     * on the ESP are handled by the cooperative quiet wait after reopening. */
    UCSR0B = 0;
    UCSR0A = _BV(U2X0) | _BV(TXC0);
    ubrr = (F_CPU + (4UL * baud)) / (8UL * baud) - 1UL;
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)ubrr;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    RadioUartReset();
    InitUartTxBuffer();
}

void UzenetPlatformUartFlushRx(void)
{
    uint16_t guard = 4096u;
    while (guard-- && RadioUartRead() >= 0) { }
}

void UzenetPlatformWaitFrame(void)
{
    UzenetRadioBootWaitFrame();
}
