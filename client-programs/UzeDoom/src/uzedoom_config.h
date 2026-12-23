/*
 * uzedoom_config.h - ATmega644 hardware pinout, 192x144 4x4 CCC geometry,
 *                    SPI RAM double-buffer layout, and ESP8266 coprocessor slots.
 */
#ifndef UZEDOOM_CONFIG_H
#define UZEDOOM_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636363UL
#endif

#ifndef UZEDOOM_BUILD_NUM
#define UZEDOOM_BUILD_NUM 11UL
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
#define UBRR_115200     30  /* 115,469 baud - AT boot */
#define UBRR_895K       3   /* 894,886 baud */
#define UBRR_1790K      1   /* 1,789,773 baud (default coprocessor speed) */
#define UBRR_3580K      0   /* 3,579,545 baud (turbo speed) */

/* ==================== 192x112 256-Color 4x4 CCC Layout ==================== */
#define VIDEO_W         192u
#define VIDEO_H         112u
#define BLOCKS_X        48u
#define BLOCKS_Y        28u
#define ROW_BYTES       192u    /* 96 B fg/bg + 48 B pat_hi + 48 B pat_lo */
#define FRAME_BYTES     5376u   /* 28 * 192 B */

/* NTSC scanline window (112 active lines centered in 262-line NTSC frame ->
 * 88 bottom VBLANK lines [174..261] + 47 top blank lines [9..55] = 135 blank lines!) */
#define NTSC_CYCLES_PER_LINE  1820u
#define PREFETCH_ROW0_START   56u
#define ACTIVE_START_LINE     62u
#define ACTIVE_END_LINE       174u   /* last active line is 173 */
#define VBLANK_LINE           174u
#define TOTAL_LINES           262u

/* Screen band partitioning (in 4-pixel CCC block rows):
 *   Rows  0.. 1 (y =  0..  7,  8 px): Compact top status / FPS / toast bar
 *   Rows  2..22 (y =  8.. 91, 84 px): 192x84 256-color textured 3D viewport (16,128 px <= 16,384!)
 *   Rows 23..27 (y = 92..111, 20 px): Compact half-height Doom steel HUD */
#define VIEW_W          192u
#define VIEW_H          84u
#define VIEW_ROW_START  2u
#define VIEW_ROW_COUNT  21u     /* 21 * 4 = 84 scanlines */
#define HUD_ROW_START   23u
#define HUD_ROW_COUNT   5u      /* 5 * 4 = 20 scanlines (compact half-height HUD) */

/* ==================== 128 KiB SPI RAM Double-Buffered CCC FB ==================== */
#define SPIRAM_RAW_MASK 0x1FFFFUL
#define SPIRAM_FB0_BASE 0x00000UL  /* Front/back buffer A: 0x00000..0x01AFF (6,912 B) */
#define SPIRAM_FB1_BASE 0x02000UL  /* Front/back buffer B: 0x02000..0x03AFF (6,912 B) */

/* ==================== Audio PCM Ring Buffer (15,734 Hz) ==================== */
#define AUDIO_RING_SIZE 1024u
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1u)

/* ==================== ESP8266 Coprocessor Arena Slot Map (<= 16 KiB!) ==================== */
#define UCP_SLOT_VERTS   0u   /* E1M1: 1,596 B */
#define UCP_SLOT_NODES   1u   /* E1M1: 1,827 B */
#define UCP_SLOT_LEAVES  2u   /* E1M1:   410 B */
#define UCP_SLOT_SEGS    3u   /* E1M1: 3,726 B */
#define UCP_SLOT_SECTORS 4u   /* E1M1:   328 B (patched live for doors/lifts!) */
#define UCP_SLOT_TEX     5u   /* 24 x 16x16 4bpp wall + billboard textures: 3,072 B */
#define UCP_SLOT_FLATS   6u   /* 12 x 16x16 4bpp floor/ceiling flats: 1,536 B */
#define UCP_SLOT_SKY     7u   /* 64x32 4bpp cylindrical Phobos skybox: 1,024 B */
#define UCP_SLOT_PAL     8u   /* 8 x 16B distance-shaded RGB332 LUT: 128 B */
#define UCP_SLOT_WEAPON  9u   /* Active 8bpp RGB332 weapon sprite: <= 1,120 B */
/* Total: ~14,767 B <= 16,384 B ESP8266 default arena! */

/* Uzebox RGB332 helper: BBGGGRRR */
#define RGB332(r3, g3, b2) ((uint8_t)(((r3) & 7u) | (((g3) & 7u) << 3) | (((b2) & 3u) << 6)))

#endif /* UZEDOOM_CONFIG_H */
