#include "uzenet_boot_client.h"

#include <uzebox.h>
#include <avr/io.h>

#ifndef F_CPU
#define F_CPU 28636363UL
#endif

int16_t UzenetPlatformUartGet(void)
{
    if (IsUartRxBufferEmpty()) return -1;
    return (int16_t)UartReadChar();
}

void UzenetPlatformUartPut(uint8_t byte)
{
    while (IsUartTxBufferFull()) UzenetPlatformWaitFrame();
    (void)UartSendChar(byte);
}

void UzenetPlatformUartReopen(uint32_t baud)
{
    uint32_t ubrr;
    UCSR0B = 0;
    UCSR0A = _BV(U2X0) | _BV(TXC0);
    ubrr = (F_CPU + (4UL * baud)) / (8UL * baud) - 1UL;
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)ubrr;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    InitUartRxBuffer();
    InitUartTxBuffer();
}

void UzenetPlatformUartFlushRx(void)
{
    uint16_t guard = 4096u;
    while (guard-- && !IsUartRxBufferEmpty()) (void)UartReadChar();
}

void UzenetPlatformWaitFrame(void)
{
    WaitVsync(1);
}
