#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

#define UZE_RGB(r, g, b) ((uint8_t)(((b) & 0xC0u) | (((g) >> 2) & 0x38u) | ((r) >> 5)))

static const uint8_t k_ucreati_palettes[2][16] PROGMEM = {
    /* 0: Authentic Texas Instruments TMS9918A 16-Color Palette */
    {
        UZE_RGB(0x00, 0x00, 0x00), /*  0 Transparent / Black */
        UZE_RGB(0x00, 0x00, 0x00), /*  1 Black */
        UZE_RGB(0x20, 0xC8, 0x40), /*  2 Medium Green */
        UZE_RGB(0x58, 0xDC, 0x78), /*  3 Light Green */
        UZE_RGB(0x50, 0x54, 0xE8), /*  4 Dark Blue */
        UZE_RGB(0x78, 0x74, 0xFF), /*  5 Light Blue */
        UZE_RGB(0xD4, 0x50, 0x48), /*  6 Dark Red */
        UZE_RGB(0x40, 0xE8, 0xF0), /*  7 Cyan */
        UZE_RGB(0xF8, 0x54, 0x50), /*  8 Medium Red */
        UZE_RGB(0xFF, 0x78, 0x78), /*  9 Light Red */
        UZE_RGB(0xD4, 0xC0, 0x50), /* 10 Dark Yellow */
        UZE_RGB(0xE8, 0xD0, 0x80), /* 11 Light Yellow */
        UZE_RGB(0x20, 0xB0, 0x38), /* 12 Dark Green */
        UZE_RGB(0xC8, 0x58, 0xB8), /* 13 Magenta */
        UZE_RGB(0xCC, 0xCC, 0xCC), /* 14 Gray */
        UZE_RGB(0xFF, 0xFF, 0xFF), /* 15 White */
    },
    /* 1: Browser / Party Lobby UI Palette */
    {
        0x00, 0x52, 0xAD, 0xFF, 0x14, 0x3F, 0x27, 0x0E,
        0x97, 0xCC, 0xC0, 0xE4, 0xFA, 0x18, 0x72, 0x75
    }
};

void ucreati_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UCREATI_PAL_TMS;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&k_ucreati_palettes[idx][i]);
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    ucreati_video_set_palette(UCREATI_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
