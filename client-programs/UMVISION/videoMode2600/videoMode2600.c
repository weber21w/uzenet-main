#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic 1979 Milton Bradley Microvision (Retro Beige/Charcoal, Red/Orange badge, 16x16 Silver-Green LCD)
 *   1: Browser / Party Lobby UI Palette */
static const uint8_t k_umv_palettes[2][16] PROGMEM = {
    /* 0: 1979 Microvision Shell + 16x16 Reflective LCD */
    {
        0x00, /*  0: Black */
        0xD6, /*  1: 1979 Retro Warm Beige Body */
        0x52, /*  2: Charcoal Panel */
        0xFF, /*  3: Pure White */
        0x0E, /*  4: Classic MB Red */
        0x27, /*  5: 1979 Orange Accent */
        0x3F, /*  6: Bright Yellow */
        0x49, /*  7: Recessed Dark Bezel */
        0x49, /*  8: Rotary Knob Charcoal */
        0x27, /*  9: Knob Indicator Orange */
        0x92, /* 10: Membrane Key Slate */
        0x3F, /* 11: Key Active Yellow */
        0xB6, /* 12: C_LCD_BG — Reflective 1979 silver-sage LCD off */
        0x94, /* 13: C_LCD_GR — Subtle 1px segment gridline */
        0x52, /* 14: C_LCD_DIM */
        0x00  /* 15: C_LCD_ON — Crisp Pitch-Black 16x16 LCD segment! */
    },
    /* 1: Browser / Party Lobby UI Palette */
    {
        0x00, 0x52, 0xAD, 0xFF, 0x14, 0x3F, 0x27, 0x0E,
        0x97, 0xCC, 0xC0, 0xE4, 0xFA, 0x18, 0x72, 0x75
    }
};

void umv_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void umv_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UMVISION_PAL_SHELL;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&k_umv_palettes[idx][i]);
    umv_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    umv_video_set_palette(UMVISION_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
