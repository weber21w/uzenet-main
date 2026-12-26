#pragma once
#include <stdint.h>
#include "videoMode2600.def.h"

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

#define UTI89_PAL_CALC    0u    /* TI-89 Titanium dark-silver/cobalt body + 4-shade LCD */
#define UTI89_PAL_MENU    1u    /* Browser / Party Lobby UI palette */

void uti89_video_set_palette(uint8_t idx);
void uti89_video_set_custom_palette(const uint8_t pal16[16]);
void InitializeVideoMode(void);
void DisplayLogo(void);
void VideoModeVsync(void);
void ProcessMouseMovement(void);
