#ifndef COLUMNS_UART_H
#define COLUMNS_UART_H
#include <uzebox.h>
#define COLUMNS_UART_UBRR_9600   0u
#define COLUMNS_UART_UBRR_149148 23u
#define COLUMNS_UART_UBRR_115200 30u
void ColumnsUartInit(void);
void ColumnsUartConfigure(u8 ubrr, u8 enable_rxtx);
void ColumnsUartSet115200(void);
#endif
