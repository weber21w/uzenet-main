#pragma once
#include <stdint.h>
#include "videoMode2600.def.h"

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

#define UNES_PAL_MENU   0u
#define UNES_PAL_DEFAULT 1u

void unes_video_set_palette(uint8_t idx);
void unes_video_set_custom_palette(const uint8_t pal16[16]);
void InitializeVideoMode(void);
void DisplayLogo(void);
void VideoModeVsync(void);
void ProcessMouseMovement(void);
