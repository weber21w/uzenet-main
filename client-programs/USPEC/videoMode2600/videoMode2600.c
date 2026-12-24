#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/* Authentic 15-color Sinclair ZX Spectrum Palette (index = (BRIGHT<<3)|COLOR3)
 * Uzebox BBGGGRRR format:
 *   0..7:  Normal (85% luminance) Black, Blue, Red, Magenta, Green, Cyan, Yellow, White
 *   8..15: Bright (100% luminance) Black, Blue, Red, Magenta, Green, Cyan, Yellow, White */
static const uint8_t uspec_pal_spec[16] PROGMEM = {
    0x00, /* 0  Black */
    0x80, /* 1  Blue */
    0x05, /* 2  Red */
    0x85, /* 3  Magenta */
    0x28, /* 4  Green */
    0xA8, /* 5  Cyan */
    0x2D, /* 6  Yellow */
    0xAD, /* 7  White (Light Gray) */
    0x00, /* 8  Bright Black */
    0xC0, /* 9  Bright Blue */
    0x07, /* 10 Bright Red */
    0xC7, /* 11 Bright Magenta */
    0x38, /* 12 Bright Green */
    0xF8, /* 13 Bright Cyan */
    0x3F, /* 14 Bright Yellow */
    0xFF, /* 15 Bright White */
};

/* Crisp 16-color UI Browser Menu palette */
static const uint8_t uspec_pal_menu[16] PROGMEM = {
    0x00, /* 0  Black */
    0x52, /* 1  Dark Gray */
    0xAD, /* 2  Light Gray */
    0xFF, /* 3  White */
    0x14, /* 4  Brown */
    0x3F, /* 5  Yellow */
    0x27, /* 6  Orange */
    0x07, /* 7  Bright Red */
    0xCF, /* 8  Pink / Magenta */
    0xC8, /* 9  Purple */
    0x80, /* 10 Deep Blue */
    0xE9, /* 11 Sky Blue */
    0xF8, /* 12 Bright Cyan */
    0x18, /* 13 Dark Green */
    0x38, /* 14 Bright Green */
    0x75, /* 15 Olive */
};

void uspec_video_set_palette(uint8_t idx) {
    const uint8_t *src = (idx == USPEC_PAL_MENU) ? uspec_pal_menu : uspec_pal_spec;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&src[i]);
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uspec_video_set_palette(USPEC_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void InitMusicPlayer(const struct PatchStruct *patchPointersParam) { (void)patchPointersParam; }
void ProcessMusic(void) {}
