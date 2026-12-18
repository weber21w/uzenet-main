#include "columns_uart.h"
#include <avr/io.h>
void ColumnsUartSet115200(void) {
    UCSR0B=0;
    UCSR0A=_BV(U2X0);
    UBRR0H=0;UBRR0L=30;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    InitUartRxBuffer();InitUartTxBuffer();
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
void ColumnsUartInit(void) { ColumnsUartSet115200(); }
