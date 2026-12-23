#pragma once
#include <stdint.h>

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];
extern const uint8_t a2600_tia_palette[16];

void InitializeVideoMode(void);
void a2600_video_init_palette(void);
