#pragma once
#include <stdint.h>
#include "input/uos_input.h"

void UosCursorInit(int16_t x,int16_t y);
void UosCursorShow(void);
void UosCursorHide(void);
void UosCursorService(const UosPointerInput *input);
int16_t UosCursorX(void);
int16_t UosCursorY(void);
uint8_t UosCursorButtons(void);
uint8_t UosCursorPressed(void);
