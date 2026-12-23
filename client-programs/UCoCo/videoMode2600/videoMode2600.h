#pragma once
#include <stdint.h>

#define UCOCO_PAL_COCO   0u
#define UCOCO_PAL_MENU   1u

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];

void InitializeVideoMode(void);
void ucoco_video_set_palette(uint8_t idx);
