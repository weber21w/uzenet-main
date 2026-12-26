#pragma once
#include <stdint.h>
#include "videoMode2600.def.h"

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

#define UCASIO_PAL_CALC   0u    /* Casio CFX-9850G + Iconic 3-Color Orange/Blue/Green LCD! */
#define UCASIO_PAL_MENU   1u    /* Browser / Party Lobby UI palette */

void ucasio_video_set_palette(uint8_t idx);
void ucasio_video_set_custom_palette(const uint8_t pal16[16]);
void InitializeVideoMode(void);
void DisplayLogo(void);
void VideoModeVsync(void);
void ProcessMouseMovement(void);
