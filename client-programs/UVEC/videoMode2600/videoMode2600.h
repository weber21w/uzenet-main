#pragma once
#include <stdint.h>

#define UVEC_PAL_OVERLAY   0u
#define UVEC_PAL_P4_WHITE  1u
#define UVEC_PAL_P31_GREEN 2u
#define UVEC_PAL_P3_AMBER  3u
#define UVEC_PAL_MENU      4u

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

void InitializeVideoMode(void);
void uvec_video_set_palette(uint8_t idx);
