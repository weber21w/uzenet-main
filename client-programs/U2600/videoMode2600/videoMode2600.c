#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Authentic 16-color Atari 2600 NTSC master palette mapped to Uzebox BBGGGRRR DAC
 * Matches k_a2600_ntsc128_to_16[] in uzenet_coproc_cpu.c 1:1. */
const uint8_t a2600_tia_palette[16] PROGMEM = {
    0x00, /*  0: Black         (#000000) */
    0x52, /*  1: Dark Gray     (#494955) */
    0xAD, /*  2: Light Gray    (#B6B6AA) */
    0xFF, /*  3: White         (#FFFFFF) */
    0x14, /*  4: Brown         (#924900) */
    0x3F, /*  5: Yellow        (#FFFF00) */
    0x27, /*  6: Orange        (#FF9200) */
    0x0E, /*  7: Red           (#DB2400) */
    0x97, /*  8: Pink/Magenta  (#FF49AA) */
    0xCC, /*  9: Purple        (#9224FF) */
    0x88, /* 10: Dark Blue     (#0024AA) */
    0xEA, /* 11: Sky Blue      (#49B6FF) */
    0xF1, /* 12: Cyan          (#24DBFF) */
    0x18, /* 13: Dark Green    (#006D00) */
    0x72, /* 14: Bright Green  (#49DB55) */
    0x75  /* 15: Olive/Tan     (#B6DB55) */
};

void a2600_video_init_palette(void) {
    uint8_t p[16];
    for (uint8_t i = 0; i < 16; i++) {
        p[i] = pgm_read_byte(&a2600_tia_palette[i]);
    }
    for (uint16_t b = 0; b < 256; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    a2600_video_init_palette();
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
