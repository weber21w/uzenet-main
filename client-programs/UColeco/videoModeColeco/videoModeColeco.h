#pragma once
#include <stdint.h>

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];
extern const uint8_t coleco_tms_palette[16];

void InitializeVideoMode(void);
void coleco_video_init_palette(void);
void coleco_video_set_color(uint8_t idx, uint8_t bbgggrrr);
