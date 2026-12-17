#pragma once
#include <stdint.h>

#ifndef A2SPRITE_STRESS_COUNT
#define A2SPRITE_STRESS_COUNT 6
#endif
#if A2SPRITE_STRESS_COUNT < 1 || A2SPRITE_STRESS_COUNT > 10
#error "A2SPRITE_STRESS_COUNT must be 1..10"
#endif

void HuntingStressInit(void);
void HuntingStressFrame(void);
uint8_t HuntingStressOverruns(void);
