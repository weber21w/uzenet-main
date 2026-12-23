#pragma once
#include <stdint.h>
#include "uos_display.h"

/* Generic uzeboxVideoEngine.c still compiles DrawMap2(), even though UNOS does
 * not use tile VRAM. The assembly mode exports a one-byte compatibility
 * symbol; declaring it here keeps that dead generic helper compilable and lets
 * --gc-sections discard it at link time. */
extern unsigned char vram[];

extern volatile uint8_t uzos_video_prearm_enable;

/* Indexed colors. Palette entries are raw Uzebox BBGGGRRR port values.
 * Set from foreground only; the SPI guard provides a bounded setup window. */
#if UZEOS_BPP == 2
extern uint8_t uzos_palette_lut[256];
extern uint8_t uzos_palette[4];
uint8_t UosVideoSetPalette(uint8_t index,uint8_t port_color);
#if UZEOS_COLOR5
extern uint8_t uzos_palette_lut_lo[256];
extern uint8_t uzos_palette_tb_lut[256];
extern uint8_t uzos_palette_tb_lut_lo[256];
extern uint8_t uzos_palette_tb[4];
uint8_t UosVideoSetPaletteBank(uint8_t bank,uint8_t index,uint8_t port_color);
#endif
#endif
void InitializeVideoMode(void);
void VideoModeVsync(void);
