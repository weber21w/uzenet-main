#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Uzebox BBGGGRRR DAC helper */
#define UZE_RGB(r, g, b) ((uint8_t)(((b) & 0xC0u) | (((g) >> 2) & 0x38u) | ((r) >> 5)))

static const uint8_t k_uadvvis_palettes[2][16] PROGMEM = {
    /* 0: 1982 Entex Adventure Vision Charcoal Cabinet + Glowing Crimson Red LEDs */
    {
        UZE_RGB(0x00, 0x00, 0x00), /*  0 C_BLACK  : Deep visor black */
        UZE_RGB(0x28, 0x28, 0x30), /*  1 C_CAB    : Charcoal cabinet body */
        UZE_RGB(0x50, 0x50, 0x58), /*  2 C_CAB_HI : Molded plastic trim */
        UZE_RGB(0xB8, 0xC0, 0xC8), /*  3 C_SILVER : Brushed aluminum trim */
        UZE_RGB(0xC0, 0x18, 0x18), /*  4 C_BEZEL  : Entex red stripe */
        UZE_RGB(0xFF, 0xFF, 0xFF), /*  5 C_WHITE  : Crisp lettering */
        UZE_RGB(0xFF, 0xE0, 0x20), /*  6 C_YELLOW : Accent yellow */
        UZE_RGB(0x88, 0x10, 0x10), /*  7 C_BTN_OFF: Arcade button off */
        UZE_RGB(0xFF, 0x50, 0x20), /*  8 C_BTN_ON : Arcade button lit */
        UZE_RGB(0x90, 0x98, 0xA0), /*  9 C_STICK  : Chrome stick */
        UZE_RGB(0x20, 0x00, 0x00), /* 10 C_LED_0  : Unlit dark red visor */
        UZE_RGB(0x50, 0x00, 0x00), /* 11 C_LED_1  : Dim LED trail */
        UZE_RGB(0xA0, 0x00, 0x00), /* 12 C_LED_2  : Scanline crimson glow */
        UZE_RGB(0xFF, 0x18, 0x00), /* 13 C_LED_3  : Bright spinning-mirror LED */
        UZE_RGB(0xFF, 0x60, 0x20), /* 14 C_LED_4  : Hot LED peak */
        UZE_RGB(0x20, 0xE0, 0x40), /* 15 C_GREEN  : Power indicator */
    },
    /* 1: Browser / Party Lobby UI Palette */
    {
        0x00, 0x52, 0xAD, 0xFF, 0x14, 0x3F, 0x27, 0x0E,
        0x97, 0xCC, 0xC0, 0xE4, 0xFA, 0x18, 0x72, 0x75
    }
};

void uadvvis_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UADVVIS_PAL_SHELL;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&k_uadvvis_palettes[idx][i]);
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uadvvis_video_set_palette(UADVVIS_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
