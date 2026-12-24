#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/* 6 authentic 4-shade Game Boy LCD palettes (indices 0..3, Uzebox BBGGGRRR) */
static const uint8_t ugb_lcd_pals[6][4] PROGMEM = {
    /* 0: DMG-01 Classic Olive Pea-Soup Green */
    { 0xBE, 0x6C, 0x24, 0x08 },
    /* 1: Game Boy Pocket Crisp Neutral Silver Grayscale */
    { 0xFF, 0xAD, 0x52, 0x00 },
    /* 2: Super Game Boy Warm Sepia / Amber */
    { 0xBF, 0x7F, 0x2B, 0x09 },
    /* 3: SGB Ocean / Ice Blue */
    { 0xFF, 0xF4, 0xA0, 0x40 },
    /* 4: Virtual Boy Crimson */
    { 0x3F, 0x1F, 0x06, 0x01 },
    /* 5: Midnight Mint */
    { 0xFD, 0xAC, 0x58, 0x40 },
};

/* Static DMG-01 Bezel & HUD colors (indices 4..15, exact Uzebox BBGGGRRR neutral greys!) */
static const uint8_t ugb_bezel_pal[12] PROGMEM = {
    0x00, /* 4  Black / recessed edge */
    0x52, /* 5  DMG Bezel Dark Neutral Grey (B=1/3,G=2/7,R=2/7) */
    0xAD, /* 6  DMG Shell Light Neutral Grey (B=2/3,G=5/7,R=5/7) */
    0xC5, /* 7  DMG Magenta Stripe / A-B Accent */
    0x80, /* 8  DMG Navy Stripe */
    0x07, /* 9  Glowing Red Battery LED */
    0xB6, /* 10 Crisp Silver Bezel Text */
    0x3F, /* 11 Yellow Tag */
    0xFF, /* 12 White */
    0x24, /* 13 Olive Accent */
    0x38, /* 14 Bright Green */
    0x40, /* 15 Deep Navy HUD BG */
};

/* Crisp 16-color Game Boy DMG Browser Menu Palette */
static const uint8_t ugb_pal_menu[16] PROGMEM = {
    0x00, /* 0  Black */
    0x49, /* 1  Dark Charcoal */
    0xB6, /* 2  DMG Shell Light Grey */
    0xFF, /* 3  White */
    0x24, /* 4  DMG Dark Olive */
    0x3F, /* 5  Bright Yellow */
    0x6C, /* 6  DMG Mid Olive */
    0x07, /* 7  Battery Red */
    0x85, /* 8  DMG Magenta Button */
    0xC5, /* 9  Bright Magenta */
    0x80, /* 10 DMG Navy */
    0x6D, /* 11 DMG Bezel Grey */
    0xBE, /* 12 DMG Bright LCD Olive */
    0x18, /* 13 Medium Green */
    0x38, /* 14 Bright Green */
    0x40, /* 15 Deep Slate Blue */
};

void ugb_video_set_palette(uint8_t idx) {
    uint8_t p[16];
    if (idx == UGB_PAL_MENU) {
        for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&ugb_pal_menu[i]);
    } else {
        if (idx >= UGB_PAL_COUNT) idx = 0u;
        for (uint8_t i = 0u; i < 4u; i++)  p[i]      = pgm_read_byte(&ugb_lcd_pals[idx][i]);
        for (uint8_t i = 0u; i < 12u; i++) p[4u + i] = pgm_read_byte(&ugb_bezel_pal[i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    ugb_video_set_palette(UGB_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void InitMusicPlayer(const struct PatchStruct *patchPointersParam) { (void)patchPointersParam; }
void ProcessMusic(void) {}
