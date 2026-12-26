#pragma once
#include <stdint.h>
#include "videoMode2600.def.h"

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

#define UADVVIS_PAL_SHELL  0u
#define UADVVIS_PAL_MENU   1u

void uadvvis_video_set_palette(uint8_t idx);
void InitializeVideoMode(void);
void DisplayLogo(void);
void VideoModeVsync(void);
void ProcessMouseMovement(void);
