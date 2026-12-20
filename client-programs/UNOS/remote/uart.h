#pragma once
#include <stdint.h>
/* The ISR owns head; foreground owns tail. No USART RX interrupt is enabled. */
extern volatile uint8_t uos_uart_head,uos_uart_tail,uos_uart_faults;
extern volatile uint8_t uos_uart_rx[512],uos_uart_half;
extern uint16_t uos_uart_peak;
void UosUartInit(uint32_t baud);
uint8_t UosUartRead(uint8_t *v);
uint8_t UosUartWrite(uint8_t v);
uint16_t UosUartAvailable(void);

