/*
 * pool_ccc_config.h - ATmega644 pinout, 192x112 256-color 4x4 CCC geometry,
 *                     SPI RAM double-buffer layout, and ESP8266 arena slots
 *                     for 3D Billiards Coprocessor Edition.
 */
#ifndef POOL_CCC_CONFIG_H
#define POOL_CCC_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636360UL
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

/* SD Card Chip Select: PD6 (kept HIGH / deselected) */
#define SD_CS_PORT      PORTD
#define SD_CS_DDR       DDRD
#define SD_CS_BIT       6

/* ==================== Clock-Matched UART0 Presets (U2X0 = 1) ==================== */
#define UBRR_9600       372u  /*   9,597 baud (-0.03% err) - factory UzeNet PA7 boot */
#define UBRR_115200     30u   /* 115,469 baud (+0.23% err) - legacy AT / fallback */
#define UBRR_149148     23u   /* 149,148 baud (0.00% err)  - standard v4 fallback */
#define UBRR_895K       3u    /* 894,886 baud (0.00% err)  - mid-speed fallback */
#define UBRR_1790K      1u    /* 1,789,772 baud (0.00% err)- PA7+coproc default */
#define UBRR_3580K      0u    /* 3,579,545 baud (0.00% err)- standalone turbo */

/* ==================== 192x112 256-Color 4x4 CCC Layout ==================== */
#define VIDEO_W         192u
#define VIDEO_H         112u
#define BLOCKS_X        48u
#define BLOCKS_Y        28u
#define ROW_BYTES       192u    /* 96 B fg/bg + 48 B pat_hi + 48 B pat_lo */
#define FRAME_BYTES     5376u   /* 28 * 192 B */

/* NTSC scanline window (112 active lines centered in 262-line NTSC frame ->
 * 88 bottom VBLANK lines [174..261] + 47 top blank lines [9..55] = 135 blank lines) */
#define NTSC_CYCLES_PER_LINE  1820u
#define PREFETCH_ROW0_START   56u
#define ACTIVE_START_LINE     62u
#define ACTIVE_END_LINE       174u   /* last active line is 173 */
#define VBLANK_LINE           174u
#define TOTAL_LINES           262u

/* Screen band partitioning (in 4-pixel CCC block rows):
 *   Rows  0.. 1 (y =  0..  7,  8 px): Top scoreboard (P1/P2 names, ball dots, turn)
 *   Rows  2..22 (y =  8.. 91, 84 px): 192x84 256-color ESP8266 3D viewport (16,128 px)
 *   Rows 23..27 (y = 92..111, 20 px): Bottom dashboard (power bar, spin, hints & chat) */
#define VIEW_W          192u
#define VIEW_H          84u
#define VIEW_ROW_START  2u
#define VIEW_ROW_COUNT  21u     /* 21 * 4 = 84 scanlines */
#define HUD_ROW_START   23u
#define HUD_ROW_COUNT   5u      /* 5 * 4 = 20 scanlines */

/* ==================== 128 KiB SPI RAM Layout ==================== */
#define SPIRAM_RAW_MASK     0x1FFFFUL
#define SPIRAM_FB0_BASE     0x00000UL  /* Front/back buffer A: 0x00000..0x014FF (5,376 B) */
#define SPIRAM_FB1_BASE     0x02000UL  /* Front/back buffer B: 0x02000..0x034FF (5,376 B) */
#define SPIRAM_SNAP_BASE    0x04000UL  /* Practice pre-shot snapshot buffer */

/* ==================== Audio PCM Ring Buffer (15,734 Hz) ==================== */
#define AUDIO_RING_SIZE 512u
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1u)

/* ==================== ESP8266 Coprocessor Arena Slots (<= 2 KiB!) ==================== */
#define UCP_SLOT_WOOD   0u  /* 16x16 8bpp RGB332 mahogany wood grain (256 B) */
#define UCP_SLOT_FELT   1u  /* 16x16 8bpp RGB332 woven tournament green baize (256 B) */
#define UCP_SLOT_FONT   2u  /* 64x8 1bpp 4x8 HUD font for ESP-side banners (512 B) */

/* Uzebox RGB332 helper: BBGGGRRR */
#define RGB332(r3, g3, b2) ((uint8_t)(((r3) & 7u) | (((g3) & 7u) << 3) | (((b2) & 3u) << 6)))

#endif /* POOL_CCC_CONFIG_H */
