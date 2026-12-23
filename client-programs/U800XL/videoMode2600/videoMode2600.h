#pragma once
#include <stdint.h>

#define U800_PAL_ATARI  0u
#define U800_PAL_MENU   1u

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

void InitializeVideoMode(void);
void u800_video_set_palette(uint8_t idx);
