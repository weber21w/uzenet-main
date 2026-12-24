/*
 * ag_config.h - ArduGolf 16-Color 4bpp Coprocessor Edition hardware pinout,
 *               160x112 4bpp SPI-RAM layout, curated 16-color palette indices,
 *               and 128 KiB SPI RAM memory map.
 */
#ifndef AG_CONFIG_H
#define AG_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636360UL
#endif

#ifndef AG_ROM_BUILD
#define AG_ROM_BUILD 2026122401UL
#endif

/* ==================== Standard Uzebox Pinout ==================== */
#define VIDEO_PORT      PORTC
#define VIDEO_DDR       DDRC

#define SYNC_PORT       PORTB
#define SYNC_DDR        DDRB
#define SYNC_PIN_BIT    0

#define AUDIO_PWM_REG   OCR2A
#define AUDIO_DDR       DDRD
#define AUDIO_PIN_BIT   7

/* 23LC1024 128 KiB SPI RAM Chip Select: PA4 (active low) */
#define SPIRAM_CS_PORT  PORTA
#define SPIRAM_CS_DDR   DDRA
#define SPIRAM_CS_BIT   4

/* SD Card Chip Select: PD6 (active low) */
#define SD_CS_PORT      PORTD
#define SD_CS_DDR       DDRD
#define SD_CS_BIT       6

/* ==================== Clock-Matched UART0 Presets (U2X0 = 1) ==================== */
#define UBRR_9600       372u /* 9,609 baud     - ESP8266 saved UART_DEF */
#define UBRR_115200     30u  /* 115,469 baud   - legacy AT / fallback */
#define UBRR_149148     23u  /* 149,148 baud   - standard UzeNet v4 */
#define UBRR_895K       3u   /* 894,886 baud   - high-speed online coproc */
#define UBRR_1790K      1u   /* 1,789,773 baud - fallback standalone coproc */
#define UBRR_3580K      0u   /* 3,579,545 baud - max U2X0 standalone coproc */

/* ==================== 160x112 Pixel-Exact 16-Color 4bpp Layout ==================== */
#define VIDEO_W         160u
#define VIDEO_H         112u
#define ROW_BYTES       80u     /* 160 pixels @ 4bpp (high nibble = left px, low nibble = right px) */
#define FRAME_BYTES     8960u   /* 112 * 80 B */
#define TEXT_COLS       40u     /* 40 crisp 4x8 characters per line */
#define TEXT_ROWS       14u     /* 14 8-pixel text rows (y = 0..111) */

/* NTSC scanline window (exact match to video_ccc.S) */
#define NTSC_CYCLES_PER_LINE  1820u
#define PREFETCH_LINE         61u   /* Opens SPI RAM sequential read at g_front_fb */
#define ACTIVE_START_LINE     62u
#define ACTIVE_END_LINE       174u  /* 112 active scanlines: 62..173 */
#define VBLANK_LINE           174u
#define TOTAL_LINES           262u

/* Screen bands (in scanlines):
 *   y =  0..  7 ( 8 px): Top course/hole/par/strokes/turn banner
 *   y =  8.. 95 (88 px): 160x88 pixel-exact 16-color 3D viewport
 *   y = 96..111 (16 px): Bottom Clubhouse HUD (power bar + controls/online status) */
#define VIEW_W          160u
#define VIEW_H          88u
#define VIEW_Y_START    8u
#define HUD_Y_START     96u
#define HUD_H           16u

/* ==================== 128 KiB SPI RAM Layout ==================== */
#define SPIRAM_RAW_MASK     0x1FFFFUL
#define SPIRAM_FB0_BASE     0x00000UL  /* 8,960 B double buffer A (0x00000..0x022FF) */
#define SPIRAM_FB1_BASE     0x02400UL  /* 8,960 B double buffer B (0x02400..0x046FF) */
#define SPIRAM_COURSES_BASE 0x04800UL  /* 21,024 B ArduGolfCourses.dat (0x04800..0x09A1F) */
#define SPIRAM_HOLE_BASE    0x09C00UL  /* 2,048 B active hole geometry (0x09C00..0x0A3FF) */
#define SPIRAM_MUSIC_BASE   0x0A400UL  /* 89,088 B active IMA ADPCM music track (0x0A400..0x1FFFF) */
#define SPIRAM_MUSIC_MAX    (0x20000UL - SPIRAM_MUSIC_BASE)

/* ==================== Audio PCM Ring Buffer (15,734 Hz, 32.5 ms) ==================== */
#define AUDIO_RING_SIZE 512u
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1u)

/* ==================== Curated 16-Color Semantic Palette Indices ==================== */
#define COL_BLACK       0u   /* Pure black: cup interior, shadows, dark chrome */
#define COL_WATER_DEEP  1u   /* Deep ocean / twilight indigo / HUD navy */
#define COL_SKY_TOP     2u   /* Upper sky / ocean surface / HUD teal */
#define COL_SKY_MID     3u   /* Mid sky azure / twilight plum */
#define COL_SKY_HORIZ   4u   /* Pale horizon sky / sunset coral */
#define COL_GOLD        5u   /* Orbiting sun, bounce diamonds, gold HUD headings */
#define COL_HILL        6u   /* Distant horizon hills / subtle mid-tone */
#define COL_GRASS_LIT   7u   /* Sunlit fairway turf / green badges */
#define COL_GRASS_MID   8u   /* Mid fairway / mowed stripe / shaded ramp */
#define COL_GRASS_DARK  9u   /* Deep rough / dark HUD grass bar */
#define COL_WALL_LIT    10u  /* Sunlit sandstone / terracotta wall */
#define COL_WALL_MID    11u  /* Mid terracotta / warm cedar */
#define COL_WALL_DARK   12u  /* Shaded wall / wood border / brown rail */
#define COL_RED         13u  /* Waving crimson flag / alerts / errors */
#define COL_CYAN        14u  /* Glowing shot guide / cyan UI highlights */
#define COL_WHITE       15u  /* Golf ball, flagpole, crisp HUD text */

/* Uzebox RGB332 helper: BBGGGRRR (used to build 16-color palette LUTs) */
#define RGB332(r3, g3, b2) ((uint8_t)(((r3) & 7u) | (((g3) & 7u) << 3) | (((b2) & 3u) << 6)))

#endif /* AG_CONFIG_H */
