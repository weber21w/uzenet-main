#pragma once
#include <stdint.h>

extern unsigned char vram[];
extern uint8_t coleco_pal_hi[256];
extern uint8_t coleco_pal_lo[256];
extern volatile uint8_t gw_cam_x_bytes;
extern volatile uint8_t gw_cam_y;
extern volatile uint8_t gw_cam_addr_lo;
extern volatile uint8_t gw_cam_addr_hi;

void InitializeVideoMode(void);
void gw_video_set_cam(int16_t cam_x_px, int16_t cam_y_px);
void gw_video_set_theme(uint8_t theme_id);
void gw_video_set_color(uint8_t idx, uint8_t bbgggrrr);
