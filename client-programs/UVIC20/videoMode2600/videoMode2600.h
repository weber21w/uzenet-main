#pragma once
#include <stdint.h>
#include "videoMode2600.def.h"

#define UVIC20_PAL_VIC  0u
#define UVIC20_PAL_MENU 1u

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

void InitializeVideoMode(void);
void uvic20_video_set_palette(uint8_t idx);
