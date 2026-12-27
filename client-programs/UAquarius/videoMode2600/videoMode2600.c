#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * Authentic 16-Color Mattel Aquarius (1983) TEA1002 Hardware Palette (Uzebox BBGGGRRR):
 *   0: Black         4: Blue          8: Light Grey    12: Light Yellow
 *   1: Red           5: Violet        9: Blue-Green    13: Light Green
 *   2: Green         6: Cyan         10: Magenta       14: Orange
 *   3: Yellow        7: White        11: Dark Blue     15: Dark Grey
 */
static const uint8_t uaq_palette[16] PROGMEM = {
    0x00, /*  0 Aquarius Black */
    0x07, /*  1 Aquarius Red */
    0x38, /*  2 Aquarius Green */
    0x3F, /*  3 Aquarius Yellow */
    0xC0, /*  4 Aquarius Blue */
    0xC7, /*  5 Aquarius Violet */
    0xF8, /*  6 Aquarius Light Blue-Green / Cyan */
    0xFF, /*  7 Aquarius White */
    0xAD, /*  8 Aquarius Light Grey */
    0xB0, /*  9 Aquarius Teal / Blue-Green */
    0xCF, /* 10 Aquarius Bright Magenta */
    0x80, /* 11 Aquarius Dark Blue */
    0x7F, /* 12 Aquarius Light Yellow / Cream */
    0x7A, /* 13 Aquarius Light Green */
    0x1F, /* 14 Aquarius Orange */
    0x52, /* 15 Aquarius Dark Grey */
};

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&uaq_palette[i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void InitMusicPlayer(const struct PatchStruct *patchPointersParam) { (void)patchPointersParam; }
void ProcessMusic(void) {}
