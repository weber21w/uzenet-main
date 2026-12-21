#ifndef GAUNTLET_NET_UART_H
#define GAUNTLET_NET_UART_H
#include "un_minimal.h"
void GnUartInit(uint16_t divider);
void GnUartStop(void);
/* No parsing or callbacks in the raster; all protocol work stays foreground. */
int16_t GnUartRead(void);
void GnUartFlow(UnMinimal *serial);
uint8_t GnUartTxIdle(void);
#endif
