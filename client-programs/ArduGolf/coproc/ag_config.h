/*
 * ag_config.h - ArduGolf Coprocessor Edition hardware pinout, 192x112 256-color
 *               4x4 CCC layout, 128 KiB SPI RAM map, and ESP8266 arena slots.
 */
#ifndef AG_CONFIG_H
#define AG_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636360UL
#endif

#ifndef AG_ROM_BUILD
#define AG_ROM_BUILD 2026122301UL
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
#define UBRR_9600       372u /* 9,609 baud   - ESP8266 saved UART_DEF */
#define UBRR_115200     30u  /* 115,469 baud - legacy AT / fallback */
#define UBRR_149148     23u  /* 149,148 baud - standard UzeNet v4 */
#define UBRR_895K       3u   /* 894,886 baud - high-speed online coproc */
#define UBRR_1790K      1u   /* 1,789,773 baud - default standalone coproc */

/* ==================== 192x112 256-Color 4x4 CCC Layout ==================== */
#define VIDEO_W         192u
#define VIDEO_H         112u
#define BLOCKS_X        48u
#define BLOCKS_Y        28u
#define ROW_BYTES       192u    /* 96 B fg/bg + 48 B pat_hi + 48 B pat_lo */
#define FRAME_BYTES     5376u   /* 28 * 192 B */

/* NTSC scanline window (exact match to video_ccc.S) */
#define NTSC_CYCLES_PER_LINE  1820u
#define PREFETCH_ROW0_START   56u
#define ACTIVE_START_LINE     62u
#define ACTIVE_END_LINE       174u
#define VBLANK_LINE           174u
#define TOTAL_LINES           262u

/* Screen bands (in 4-pixel CCC block rows):
 *   Rows  0.. 1 (y =  0..  7,  8 px): Top course/hole/par/strokes/turn banner
 *   Rows  2..22 (y =  8.. 91, 84 px): 192x84 256-color Z-buffered 3D viewport (16,128 px <= 16,384)
 *   Rows 23..27 (y = 92..111, 20 px): Clubhouse HUD (power bar, badges, online status) */
#define VIEW_W          192u
#define VIEW_H          84u
#define VIEW_ROW_START  2u
#define VIEW_ROW_COUNT  21u
#define HUD_ROW_START   23u
#define HUD_ROW_COUNT   5u

/* ==================== 128 KiB SPI RAM Layout ==================== */
#define SPIRAM_RAW_MASK     0x1FFFFUL
#define SPIRAM_FB0_BASE     0x00000UL  /* 5,376 B front/back buffer A */
#define SPIRAM_FB1_BASE     0x02000UL  /* 5,376 B front/back buffer B */
#define SPIRAM_COURSES_BASE 0x04000UL  /* 21,024 B ArduGolfCourses.dat (0x04000..0x0921F) */
#define SPIRAM_HOLE_BASE    0x09800UL  /* 2,048 B active hole geometry + preview path */
#define SPIRAM_MUSIC_BASE   0x0A000UL  /* 88 KiB active IMA ADPCM music track (0x0A000..0x1FFFF) */
#define SPIRAM_MUSIC_MAX    (0x20000UL - SPIRAM_MUSIC_BASE)

/* ==================== Audio PCM Ring Buffer (15,734 Hz) ==================== */
#define AUDIO_RING_SIZE 1024u
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1u)

/* ==================== ESP8266 Coprocessor Arena Slots (5,120 B total) ==================== */
#define UCP_SLOT_TEX_GRASS_CLASSIC 0u  /* 32x32 8bpp = 1,024 B */
#define UCP_SLOT_TEX_GRASS_DARK    1u  /* 32x32 8bpp = 1,024 B */
#define UCP_SLOT_TEX_WOOD_TOP      2u  /* 32x32 8bpp = 1,024 B */
#define UCP_SLOT_TEX_BRICK_WALL    3u  /* 32x32 8bpp = 1,024 B */
#define UCP_SLOT_TEX_GRASS_SERENE  4u  /* 32x32 8bpp = 1,024 B */

/* Uzebox RGB332 helper: BBGGGRRR */
#define RGB332(r3, g3, b2) ((uint8_t)(((r3) & 7u) | (((g3) & 7u) << 3) | (((b2) & 3u) << 6)))

#endif /* AG_CONFIG_H */
