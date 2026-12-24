#pragma once
#include <stdint.h>

#define USPEC_PAL_SPEC  0u
#define USPEC_PAL_MENU  1u

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

void InitializeVideoMode(void);
void uspec_video_set_palette(uint8_t idx);
