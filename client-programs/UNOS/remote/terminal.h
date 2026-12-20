#pragma once
#include <stdint.h>
#include "../input/uos_input.h"
#include "../uos_display.h"
#if UZEOS_BPP == 2
#define UOS_TERMINAL_CELLS_ADDR 0x3000u
#else
#define UOS_TERMINAL_CELLS_ADDR 0x2000u
#endif
void UosTerminalInit(void);
void UosTerminalStatus(const char *text);
void UosTerminalRow(uint8_t row,const uint8_t *text);
void UosTerminalHistory(const uint8_t *text);
void UosTerminalService(const UosPointerInput *input);
uint8_t UosTerminalTakeKey(void);
uint8_t UosTerminalBusy(void);

