#include "videoMode24.h"

#ifndef JOUST_VM24_SCREEN_HEIGHT
#define JOUST_VM24_SCREEN_HEIGHT 192u
#endif

#if defined(__GNUC__) && !defined(_WIN32)
#define JOUST_WEAK_SYMBOL __attribute__((weak))
#else
#define JOUST_WEAK_SYMBOL
#endif

u8 *vram JOUST_WEAK_SYMBOL;

void JOUST_WEAK_SYMBOL SetVramPointer(u8 *ptr)
{
	vram = ptr;
}

void JOUST_WEAK_SYMBOL ClearVram(void)
{
	u16 row;

	if(vram == 0){
		return;
	}
	for(row = 0u; row < JOUST_VM24_SCREEN_HEIGHT; row++){
		vram[(u16)(row << 1u) + 0u] = 0u;
		vram[(u16)(row << 1u) + 1u] = 255u;
	}
}
