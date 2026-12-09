#ifndef PLATFORM_UART_H
#define PLATFORM_UART_H

#include "uzebox.h"
#include <avr/pgmspace.h>

void EspUartInit(void);
void EspUartResetRxCount(void);
u32 EspUartRxCount(void);
void EspUartReopen(u32 baud);
void EspUartPut(u8 c);
void EspUartWrite(const char* s);
void EspUartWrite_P(PGM_P s);
u8 EspUartDrain(u16 frames);
s16 EspUartGet(void);
void EspUartFlushRx(void);
u8 EspUartReadLine(char* line,u8 max,u16 frames);

#endif
