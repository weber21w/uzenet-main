#ifndef DEMO_H
#define DEMO_H

#include "Defines.h"

typedef struct DemoStartInfo{
	uint16_t seed;
}DemoStartInfo;

bool Demo_StartRandom(uint16_t randomValue, DemoStartInfo *info);
bool Demo_HasAny(void);
void Demo_Stop(void);
bool Demo_IsActive(void);
bool Demo_ReadInputs(uint8_t *input0, int8_t *turn0,
		uint8_t *input1, int8_t *turn1);

#endif
