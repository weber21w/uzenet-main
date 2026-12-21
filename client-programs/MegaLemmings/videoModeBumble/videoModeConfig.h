#ifndef __BUMBLE_VIDEO_MODE_CONFIG_INCLUDED
#define __BUMBLE_VIDEO_MODE_CONFIG_INCLUDED

/*
 * SPI-RAM front framebuffer used by the custom video mode.
 * 96 x 64 indexed pixels, 4 bits per pixel = 3072 bytes.
 */
#define DISPLAY_BUFFER_BANK   0
#define DISPLAY_BUFFER_ADDR   0x0000
#define DISPLAY_WIDTH         96
#define DISPLAY_HEIGHT        64
#define DISPLAY_STRIDE        (DISPLAY_WIDTH / 2)
#define DISPLAY_BYTES         (DISPLAY_STRIDE * DISPLAY_HEIGHT)
#define DISPLAY_SCANLINES     (DISPLAY_HEIGHT * 2)

/* High-resolution ROM-tile status strip rendered above the framebuffer. */
#define HUD_COLS              28
#define HUD_ROWS               2
#define HUD_SCANLINES         (HUD_ROWS * 8)
#define HUD_PAGE_BYTES        (HUD_COLS * HUD_ROWS + 1)

/* Horizontal placement in AVR clocks. Pass 19 keeps the first-pixel phase established by the hardware-tested mode.
 * A packed pixel pair now takes 27 clocks: the high nibble is held 13 clocks
 * and the low nibble 14. Thus 96 pixels span 48*27 = 1296 clocks, only eight
 * clocks wider than Pass 18's 92*14 = 1288. The scanline tail is shortened by
 * the same eight clocks, preserving the established 1820-cycle line cadence. */
#ifndef DISPLAY_HCENTER_CYCLES
#define DISPLAY_HCENTER_CYCLES 112
#endif

#ifndef HUD_HCENTER_CYCLES
#define HUD_HCENTER_CYCLES 112
#endif

#endif
