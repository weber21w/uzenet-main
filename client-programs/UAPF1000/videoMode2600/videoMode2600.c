#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

#define UZE_RGB(r, g, b) ((uint8_t)(((b) & 0xC0u) | (((g) >> 2) & 0x38u) | ((r) >> 5)))

static const uint8_t k_uapf_palettes[2][16] PROGMEM = {
    /* 0: Authentic Motorola MC6847 8-Color VDG Palette + 1978 APF Woodgrain Bezel */
    {
        UZE_RGB(0x18, 0xE8, 0x38), /*  0: MC6847 Green */
        UZE_RGB(0xFF, 0xF0, 0x20), /*  1: MC6847 Yellow */
        UZE_RGB(0x30, 0x58, 0xF0), /*  2: MC6847 Blue */
        UZE_RGB(0xF0, 0x28, 0x28), /*  3: MC6847 Red */
        UZE_RGB(0xF8, 0xF8, 0xF0), /*  4: MC6847 Buff (White) */
        UZE_RGB(0x28, 0xE8, 0xF0), /*  5: MC6847 Cyan */
        UZE_RGB(0xE8, 0x40, 0xE8), /*  6: MC6847 Magenta */
        UZE_RGB(0xFF, 0x88, 0x20), /*  7: MC6847 Orange */
        UZE_RGB(0x00, 0x00, 0x00), /*  8: CRT Black */
        UZE_RGB(0x08, 0x38, 0x10), /*  9: MC6847 Dark Green BG */
        UZE_RGB(0x60, 0x34, 0x18), /* 10: 1978 APF Woodgrain Brown */
        UZE_RGB(0xD8, 0x60, 0x18), /* 11: 1978 APF Burnt Orange Trim */
        0xFF, 0xAD, 0x52, 0x00
    },
    /* 1: Browser / Party Lobby UI Palette */
    {
        0x00, 0x52, 0xAD, 0xFF, 0x14, 0x3F, 0x27, 0x0E,
        0x97, 0xCC, 0xC0, 0xE4, 0xFA, 0x18, 0x72, 0x75
    }
};

void uapf_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UAPF_PAL_VDG;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&k_uapf_palettes[idx][i]);
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uapf_video_set_palette(UAPF_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
