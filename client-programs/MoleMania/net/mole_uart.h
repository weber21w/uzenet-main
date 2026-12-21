#pragma once
#include <stdint.h>
#include <uzebox.h>
void MoleUartSet9600(void);
void MoleUartSet57600(void);
void MoleUartFlush(void);
uint8_t MoleUartTxIdle(void);
