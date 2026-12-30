/*
 * uzeduke_config.h - Hardware pinout, 160x112 pixel-exact 2bpp 4-shade grayscale
 *                    (with 0-cost scanline palette bands for HUD/NV/Pain/Pickup),
 *                    128 KiB SPI RAM map, and ESP8266 coprocessor slot map.
 */
#ifndef UZEDUKE_CONFIG_H
#define UZEDUKE_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636360UL
#endif

#ifndef UZEDUKE_BUILD_NUM
#define UZEDUKE_BUILD_NUM 2026122401UL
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
#define UBRR_9600       372u /*   9,597 baud (-0.03% err) - UzeNet boot / Hayes */
#define UBRR_115200     30u  /* 115,469 baud (+0.23% err) - AT/UzeNet fallback */
#define UBRR_149148     23u  /* 149,148 baud (0.00% err)  - UzeNet fast fallback */
#define UBRR_895K       3u   /* 894,886 baud (0.00% err)  - Online PA7 + coproc mux */
#define UBRR_1790K      1u   /* 1,789,772 baud            - Standalone coproc */
#define UBRR_3580K      0u   /* 3,579,545 baud            - Standalone turbo coproc */

/* ==================== 160x112 Pixel-Exact 2bpp Grayscale Layout ==================== */
#define VIDEO_W         160u
#define VIDEO_H         112u
#define TEXT_COLS       40u     /* 160 / 4 px crisp 4x8 font */
#define ROW_BYTES       40u     /* 160 * 2bpp / 8 = 40 bytes/scanline! */
#define FRAME_BYTES     4480u   /* 112 * 40 B */

/* NTSC scanline window: 112 active lines [62..173], 1 byte setup on line 61 ->
 * 88 bottom VBLANK lines [174..261] + 52 top blank lines [9..60] = 140 blank lines! */
#define NTSC_CYCLES_PER_LINE  1820u
#define PREFETCH_LINE         61u
#define ACTIVE_START_LINE     62u
#define ACTIVE_END_LINE       174u   /* last active line is 173 */
#define VBLANK_LINE           174u
#define TOTAL_LINES           262u

/* Vertical screen band partitioning (in scanlines):
 *   Lines   0..  7 ( 8 px): Top status / FPS / toast / camera bar (Tactical HUD palette)
 *   Lines   8.. 91 (84 px): 160x84 2bpp Bayer-dithered 3D viewport (3,360 B raw -> ~700-1,300 B RLE!)
 *   Lines  92..111 (20 px): Duke steel HUD (HP/ARM/AMO/JET/MED/FRG/WPN, Tactical HUD palette) */
#define VIEW_W          160u
#define VIEW_H          84u
#define VIEW_Y_START    8u
#define HUD_Y_START     92u
#define HUD_H           20u

/* Hardware 0-cost scanline palette IDs (matches video_ccc.S pal_2bpp_table) */
#define PAL_GRAY        0u   /* Crisp 4-shade silver grayscale */
#define PAL_HUD         1u   /* Dark slate / steel / Duke amber gold / crisp white */
#define PAL_NIGHTVISION 2u   /* Security camera phosphor green */
#define PAL_PAIN        3u   /* Hit crimson flash */
#define PAL_PICKUP      4u   /* Item pickup gold flash */

/* ==================== 128 KiB SPI RAM Layout ==================== */
#define SPIRAM_RAW_MASK     0x1FFFFUL
#define SPIRAM_FB0_BASE     0x00000UL  /* Display buffer A: 0x00000..0x0117F (4,480 B) */
#define SPIRAM_FB1_BASE     0x02000UL  /* Display buffer B: 0x02000..0x0317F (4,480 B) */
#define SPIRAM_PACK_DIR     0x03800UL  /* Cached UZEDUKE.DAT directory (up to 1,024 B) */
#define SPIRAM_MAP_BASE     0x04000UL  /* Active map blob: 0x04000..0x0FFFF (48 KiB) */
#define SPIRAM_MUSIC_BASE   0x10000UL  /* Active looping 4-bit IMA ADPCM music (64 KiB) */
#define SPIRAM_MUSIC_MAX    0x10000UL

/* ==================== Audio PCM Ring Buffer (15,734 Hz) ==================== */
#define AUDIO_RING_SIZE 1024u
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1u)

/* ==================== ESP8266 Coprocessor Arena Slot Map ====================
 * 2bpp assets are 2x smaller than 4bpp:
 *   TEX (20x16x16 2bpp = 1280B) + FLATS (12x8x8 2bpp = 192B) +
 *   SKY (32x32 2bpp = 256B) + PAL (128B) + WEAPON (672B) = 2,528 B total!
 * E1L1 (11,886 B) + ALL 2bpp textures + weapon = 14,414 B <= 16,384 B! */
#define UCP_SLOT_VERTS   0u
#define UCP_SLOT_NODES   1u
#define UCP_SLOT_LEAVES  2u
#define UCP_SLOT_SEGS    3u
#define UCP_SLOT_SECTORS 4u   /* Patched live on door/elevator motion! */
#define UCP_SLOT_TEX     5u   /* 20 x 16x16 2bpp wall + billboard textures (1,280 B) */
#define UCP_SLOT_FLATS   6u   /* 12 x 8x8 2bpp floor/ceiling flats (192 B) */
#define UCP_SLOT_SKY     7u   /* 32x32 2bpp L.A. Night City parallax skybox (256 B) */
#define UCP_SLOT_PAL     8u   /* 8 x 16B solid-mode grayscale fog LUT (128 B) */
#define UCP_SLOT_WEAPON  9u   /* Active 28x24 weapon sprite (672 B, 0=trans,1..3=shade,4=black) */

/* Uzebox RGB332 helper: BBGGGRRR */
#define RGB332(r3, g3, b2) ((uint8_t)(((r3) & 7u) | (((g3) & 7u) << 3) | (((b2) & 3u) << 6)))

#endif /* UZEDUKE_CONFIG_H */
