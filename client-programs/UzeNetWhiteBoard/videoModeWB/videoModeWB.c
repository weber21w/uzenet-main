#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoModeWB.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Vibrant 16-color Whiteboard palette mapped to Uzebox BBGGGRRR DAC:
 *   0=White (canvas), 1=Black (ink), 2=DarkGray, 3=LightGray,
 *   4=Red, 5=Orange, 6=Yellow, 7=Lime, 8=Green, 9=Cyan,
 *   10=SkyBlue, 11=Blue, 12=Navy, 13=Purple, 14=Pink, 15=Brown */
const uint8_t wb_palette[16] PROGMEM = {
    0xFF, /*  0: White       (7,7,3) */
    0x00, /*  1: Black       (0,0,0) */
    0x52, /*  2: Dark Gray   (2,2,1) */
    0xB6, /*  3: Light Gray  (6,6,2) */
    0x07, /*  4: Red         (7,0,0) */
    0x27, /*  5: Orange      (7,4,0) */
    0x3F, /*  6: Yellow      (7,7,0) */
    0x3A, /*  7: Lime        (2,7,0) */
    0x28, /*  8: Green       (0,5,0) */
    0xF8, /*  9: Cyan        (0,7,3) */
    0xE1, /* 10: Sky Blue    (1,4,3) */
    0xC0, /* 11: Blue        (0,0,3) */
    0x80, /* 12: Navy        (0,0,2) */
    0xC4, /* 13: Purple      (4,0,3) */
    0xDF, /* 14: Pink        (7,3,3) */
    0x14  /* 15: Brown       (4,2,0) */
};

void wb_video_init_palette(void) {
    uint8_t p[16];
    for (uint8_t i = 0; i < 16; i++) {
        p[i] = pgm_read_byte(&wb_palette[i]);
    }
    for (uint16_t b = 0; b < 256; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void wb_video_set_color(uint8_t idx, uint8_t bbgggrrr) {
    idx &= 0x0Fu;
    for (uint8_t other = 0; other < 16; other++) {
        coleco_pal_hi[(uint8_t)((idx << 4) | other)] = bbgggrrr;
        coleco_pal_lo[(uint8_t)((other << 4) | idx)] = bbgggrrr;
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    wb_video_init_palette();
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
