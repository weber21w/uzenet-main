#pragma once
#include <stdint.h>
#include "videoMode2600.def.h"

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

#define UPV1000_PAL_GAME   0u    /* Authentic Casio PV-1000 RGB111 8-color palette */
#define UPV1000_PAL_MENU   1u    /* Browser / Party Lobby UI palette */

void upv1000_video_set_palette(uint8_t idx);
void upv1000_video_set_custom_palette(const uint8_t pal16[16]);
void InitializeVideoMode(void);
void DisplayLogo(void);
void VideoModeVsync(void);
void ProcessMouseMovement(void);
