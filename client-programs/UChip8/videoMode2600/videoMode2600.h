#pragma once
#include <stdint.h>

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

void InitializeVideoMode(void);
void uchip8_video_init_palette(void);
