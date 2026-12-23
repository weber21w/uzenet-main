#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoModeColeco.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Authentic TMS9918A 16-color palette mapped to Uzebox BBGGGRRR DAC */
const uint8_t coleco_tms_palette[16] PROGMEM = {
    0x00, /*  0: Transparent / Black   */
    0x00, /*  1: Black                 */
    0x71, /*  2: Medium Green          */
    0x7A, /*  3: Light Green           */
    0xC9, /*  4: Dark Blue             */
    0xDB, /*  5: Light Blue            */
    0x4E, /*  6: Dark Red              */
    0xF9, /*  7: Cyan                  */
    0x57, /*  8: Medium Red            */
    0x9F, /*  9: Light Red             */
    0x6E, /* 10: Dark Yellow           */
    0xB7, /* 11: Light Yellow          */
    0x21, /* 12: Dark Green            */
    0xD5, /* 13: Magenta               */
    0xAD, /* 14: Gray                  */
    0xFF  /* 15: White                 */
};

void coleco_video_init_palette(void) {
    uint8_t p[16];
    for (uint8_t i = 0; i < 16; i++) {
        p[i] = pgm_read_byte(&coleco_tms_palette[i]);
    }
    for (uint16_t b = 0; b < 256; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void coleco_video_set_color(uint8_t idx, uint8_t bbgggrrr) {
    idx &= 0x0Fu;
    for (uint8_t other = 0; other < 16; other++) {
        coleco_pal_hi[(uint8_t)((idx << 4) | other)] = bbgggrrr;
        coleco_pal_lo[(uint8_t)((other << 4) | idx)] = bbgggrrr;
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    coleco_video_init_palette();
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
