#pragma once
#include <stdint.h>

#define UCPC_PAL_CPC   0u
#define UCPC_PAL_MENU  1u

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

void InitializeVideoMode(void);
void ucpc_video_set_palette(uint8_t idx);
void ucpc_video_set_custom_palette(const uint8_t pal16[16]);
