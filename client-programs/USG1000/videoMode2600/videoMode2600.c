#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/* Authentic TMS9918A 16-color palette mapped to Uzebox BBGGGRRR DAC */
static const uint8_t sg1000_tms_palette[16] PROGMEM = {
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

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&sg1000_tms_palette[i]);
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
