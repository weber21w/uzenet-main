#include "Demo.h"

#include "Generated/DemoData.inc"

static const uint8_t *Demo_data;
static uint8_t Demo_runLeft;
static uint8_t Demo_input0;
static bool Demo_active;

static uint8_t Demo_ReadByte(void){
	uint8_t value = pgm_read_byte(Demo_data);
	Demo_data++;
	return value;
}

bool Demo_IsActive(void){
	return Demo_active;
}

bool Demo_HasAny(void){
#if WITH_ATTRACT_DEMOS && (DEMO_COUNT > 0)
	return true;
#else
	return false;
#endif
}

void Demo_Stop(void){
	Demo_active = false;
	Demo_runLeft = 0;
	Demo_input0 = 0;
}

bool Demo_StartRandom(uint16_t randomValue, DemoStartInfo *info){
#if WITH_ATTRACT_DEMOS && (DEMO_COUNT > 0)
	const uint8_t *data;
	uint8_t index;
	uint16_t seed;

	index = (uint8_t)(randomValue % DEMO_COUNT);
	data = (const uint8_t *)pgm_read_word(&Demo_list[index]);
	seed = pgm_read_byte(data++);
	seed |= (uint16_t)pgm_read_byte(data++) << 8;
	if(seed == 0)
		seed = 0xace1;

	Demo_data = data;
	Demo_runLeft = 0;
	Demo_input0 = 0;
	Demo_active = true;
	info->seed = seed;
	return true;
#else
	(void)randomValue;
	(void)info;
	return false;
#endif
}

bool Demo_ReadInputs(uint8_t *input0, int8_t *turn0,
		uint8_t *input1, int8_t *turn1){
	uint8_t token;
	uint8_t inputCode;

	if(!Demo_active)
		return false;

	if(Demo_runLeft == 0){
		token = Demo_ReadByte();
		if(token == 0){
			Demo_Stop();
			return false;
		}
		Demo_runLeft = token & 0x1f;
		inputCode = token >> 5;
		Demo_input0 = inputCode < 7 ?
			pgm_read_byte(&Demo_inputDictionary[inputCode]) : Demo_ReadByte();
	}

	Demo_runLeft--;
	*input0 = Demo_input0;
	*turn0 = 0;
	*input1 = 0;
	*turn1 = 0;
	return true;
}
