#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Authentic 16-Color Magnavox Odyssey2 / Intel 8244 NTSC Palette (Uzebox BBGGGRRR):
 *   Bit 0 = Blue, Bit 1 = Green, Bit 2 = Red, Bit 3 = Luminance (0=dim, 1=bright) */
static const uint8_t k_o2_8244_pal[16] PROGMEM = {
    0x00, /*  0: Black */
    0x88, /*  1: Dark Blue */
    0x18, /*  2: Dark Green */
    0x98, /*  3: Dark Cyan / Teal */
    0x05, /*  4: Dark Red */
    0x85, /*  5: Dark Violet / Purple */
    0x1D, /*  6: Olive / Orange-Brown */
    0xAD, /*  7: Light Gray */
    0x52, /*  8: Dark Gray (High-Lum Black) */
    0xEA, /*  9: Bright Sky Blue */
    0x38, /* 10: Bright Green */
    0xF1, /* 11: Bright Cyan */
    0x0E, /* 12: Bright Red */
    0xCF, /* 13: Bright Magenta / Violet */
    0x3F, /* 14: Bright Yellow */
    0xFF  /* 15: Bright White */
};

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&k_o2_8244_pal[i]);
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
