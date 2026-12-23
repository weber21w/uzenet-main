#pragma once
#include <stdint.h>
#include "videoMode2600.def.h"

#define UAPPLE2_PAL_A2   0u
#define UAPPLE2_PAL_MENU 1u

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

void InitializeVideoMode(void);
void uapple2_video_set_palette(uint8_t idx);
