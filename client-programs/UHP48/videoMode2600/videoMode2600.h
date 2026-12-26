#pragma once
#include <stdint.h>
#include "videoMode2600.def.h"

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

#define UHP48_PAL_CALC    0u    /* HP-48GX Dark Charcoal/Teal/Purple + 4-shade Green-Sage LCD */
#define UHP48_PAL_MENU    1u    /* Browser / Party Lobby UI palette */

void uhp48_video_set_palette(uint8_t idx);
void uhp48_video_set_custom_palette(const uint8_t pal16[16]);
void InitializeVideoMode(void);
void DisplayLogo(void);
void VideoModeVsync(void);
void ProcessMouseMovement(void);
