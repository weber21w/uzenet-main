#ifndef AMOEBAX_UART_H
#define AMOEBAX_UART_H

#include <uzebox.h>

#ifdef UART_RX_BUFFER_SIZE
#define AX_UART_RX_BUFFER_SIZE ((u8)(UART_RX_BUFFER_SIZE))
#else
#define AX_UART_RX_BUFFER_SIZE 32u
#endif
#define AX_UART_TX_BUFFER_SIZE 8u
#define AX_UART_START_BAUD 9600UL
#define AX_UART_FAST_BAUD 149148UL
#define AX_UART_FALLBACK_BAUD 115200UL

/* ESP8266/UzeNet foundation. The kernel owns the RX/TX ring buffers; these
 * functions configure USART0's physical baud rate and PD1 idle-high state. */
void AX_UartInit(void);
void AX_UartSet9600(void);
void AX_UartSet9600Idle(void);
void AX_UartSet115200(void);
void AX_UartSet149148(void);
void AX_UartSet57600(void);
void AX_UartFlush(void);
u8 AX_UartTxIdle(void);

#endif
