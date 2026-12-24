#pragma once
#include <stdint.h>
#include "a2600_display.h"

#define UMSX_PAL_MENU 0u
#define UMSX_PAL_TMS  1u

extern uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
extern uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

void InitializeVideoMode(void);
void umsx_video_set_palette(uint8_t idx);
