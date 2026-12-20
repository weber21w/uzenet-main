#ifndef MEGABOMBER_UART_RING_H
#define MEGABOMBER_UART_RING_H

#include <stdint.h>
#include "defines.h"

#if UART
extern volatile uint8_t uart_rx_buf[UART_RX_BUFFER_SIZE];
extern volatile uint8_t uart_rx_head;
extern volatile uint8_t uart_rx_tail;
extern volatile uint8_t uart_tx_buf[UART_TX_BUFFER_SIZE];
extern volatile uint8_t uart_tx_head;
extern volatile uint8_t uart_tx_tail;

/* Polling is performed inside the fixed-cycle scanline mixer.  No USART
 * interrupts are enabled, so UART traffic cannot jitter video timing. */
void UartInit(void);
uint8_t UartUnreadCount(void);
uint8_t UartReadChar(void);
uint8_t UartTxFree(void);
uint8_t UartWriteChar(uint8_t value);
#endif

#endif
