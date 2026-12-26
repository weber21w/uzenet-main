#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic Casio CFX-9850G / 9850GB+ 3-Color LCD Palette:
 *      0..11  = Charcoal-navy body, Casio yellow SHIFT, red ALPHA, blue EXE, silver keypad
 *      12..15 = Iconic Casio CFX-9850G 3-Color LCD:
 *               12 = Pale off-white LCD glass
 *               13 = Casio BLUE ink
 *               14 = Casio ORANGE ink
 *               15 = Casio GREEN ink
 *   1: Browser / Party Lobby UI Palette */
static const uint8_t k_ucasio_palettes[2][16] PROGMEM = {
    /* 0: Casio CFX-9850G + 3-Color LCD */
    {
        0x00, /*  0: Pitch Black (key borders / divider) */
        0x49, /*  1: Casio Dark Slate Body */
        0x52, /*  2: Dark Keycap */
        0xFF, /*  3: Pure White */
        0xAD, /*  4: Light Silver (number keys) */
        0x3F, /*  5: Casio Yellow (SHIFT) */
        0x27, /*  6: Bright Orange (cursor highlight) */
        0x0E, /*  7: Casio Red (ALPHA / AC) */
        0xC0, /*  8: Casio Blue (EXE / F-keys) */
        0x92, /*  9: Metallic Gray Bezel */
        0xFA, /* 10: Cyan (status bar) */
        0x28, /* 11: Casio Teal Accent */
        0xF6, /* 12: LCD_BG     — Authentic Casio pale warm-white LCD glass */
        0xC0, /* 13: LCD_BLUE   — Crisp Casio Blue pixel! */
        0x27, /* 14: LCD_ORANGE — Crisp Casio Orange pixel! */
        0x28  /* 15: LCD_GREEN  — Crisp Casio Green pixel! */
    },
    /* 1: Browser / Party Lobby UI Palette */
    {
        0x00, /*  0: Black */
        0x52, /*  1: Dark Gray */
        0xAD, /*  2: Light Gray */
        0xFF, /*  3: White */
        0x14, /*  4: Brown */
        0x3F, /*  5: Yellow */
        0x27, /*  6: Orange */
        0x0E, /*  7: Red */
        0x97, /*  8: Pink */
        0xCC, /*  9: Purple */
        0xC0, /* 10: Deep Blue */
        0xE4, /* 11: Light Blue */
        0xFA, /* 12: Cyan */
        0x18, /* 13: Dark Green */
        0x72, /* 14: Bright Green */
        0x75  /* 15: Olive */
    }
};

void ucasio_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void ucasio_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UCASIO_PAL_CALC;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_ucasio_palettes[idx][i]);
    }
    ucasio_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    ucasio_video_set_palette(UCASIO_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
