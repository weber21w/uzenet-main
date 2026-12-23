#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoModeIntv.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Authentic Mattel Intellivision 16-color palette mapped to Uzebox BBGGGRRR DAC */
const uint8_t intv_stic_palette[16] PROGMEM = {
    0x00, /*  0: Black         (#0C0005) */
    0xC8, /*  1: Blue          (#002DFF) */
    0x17, /*  2: Red           (#FF3E00) */
    0x76, /*  3: Tan           (#C9D464) */
    0x20, /*  4: Dark Green    (#00780F) */
    0x28, /*  5: Green         (#00A720) */
    0x3F, /*  6: Yellow        (#FAEA27) */
    0xFF, /*  7: White         (#FFFCFF) */
    0xAD, /*  8: Gray          (#A7A8A8) */
    0xF2, /*  9: Cyan          (#5ACBFF) */
    0x2F, /* 10: Orange        (#FFA600) */
    0x1A, /* 11: Brown         (#3C5800) */
    0x97, /* 12: Pink          (#FF3276) */
    0xED, /* 13: Light Blue    (#BD95FF) */
    0x73, /* 14: Yellow-Green  (#6CCD30) */
    0x8D  /* 15: Purple        (#C81A7D) */
};

void intv_video_init_palette(void) {
    uint8_t p[16];
    for (uint8_t i = 0; i < 16; i++) {
        p[i] = pgm_read_byte(&intv_stic_palette[i]);
    }
    for (uint16_t b = 0; b < 256; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    intv_video_init_palette();
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
