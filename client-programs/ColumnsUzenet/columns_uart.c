#include "columns_uart.h"
#include <avr/io.h>
void ColumnsUartConfigure(u8 ubrr, u8 enable_rxtx) {
    /* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
     * sees a low break during PA7 entry or baud switch. */
    PORTD |= _BV(PD1);
    DDRD |= _BV(PD1);
    UCSR0B = 0;
    UCSR0A = _BV(U2X0);
    if (!ubrr) {
        UBRR0H = 1;
        UBRR0L = 116;
    } else {
        UBRR0H = 0;
        UBRR0L = ubrr;
    }
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    InitUartRxBuffer();
    InitUartTxBuffer();
    if (enable_rxtx) UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}
void ColumnsUartSet115200(void) { ColumnsUartConfigure(COLUMNS_UART_UBRR_115200, 1u); }
void ColumnsUartInit(void) { ColumnsUartConfigure(COLUMNS_UART_UBRR_9600, 0u); }
