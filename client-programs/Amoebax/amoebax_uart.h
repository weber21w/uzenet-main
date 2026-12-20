#ifndef AMOEBAX_UART_H
#define AMOEBAX_UART_H

#include <uzebox.h>

#define AX_UART_RX_BUFFER_SIZE 32u
#define AX_UART_TX_BUFFER_SIZE 8u
#define AX_UART_START_BAUD 9600UL
#define AX_UART_FAST_BAUD 115200UL

/* ESP8266/UzeNet foundation. The kernel owns the 32-byte RX and 8-byte TX
 * ring buffers; these functions only configure USART0's physical baud rate. */
void AX_UartInit(void);
void AX_UartSet9600(void);
void AX_UartSet115200(void);
void AX_UartSet57600(void);
void AX_UartFlush(void);
u8 AX_UartTxIdle(void);

#endif
