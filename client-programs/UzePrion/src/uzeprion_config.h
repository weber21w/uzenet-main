/*
 * uzeprion_config.h - ATmega644 hardware pinout, crisp 160x160 16-color 4bpp
 *                     per-pixel SPI RAM display geometry, ESP8266 coprocessor
 *                     VM arena slots, and UzeNet UMX1 netplay defaults.
 */
#ifndef UZEPRION_CONFIG_H
#define UZEPRION_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636363UL
#endif

#ifndef UZEPRION_BUILD_NUM
#define UZEPRION_BUILD_NUM 3UL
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
#define UBRR_9600       372u /* 9,597 baud - Uzebox factory ESP AT default */
#define UBRR_115200     30u  /* 115,469 baud - AT boot */
#define UBRR_895K       3u   /* 894,886 baud */
#define UBRR_1790K      1u   /* 1,789,773 baud (default coprocessor speed) */
#define UBRR_3580K      0u   /* 3,579,545 baud (turbo speed) */

/* ==================== Crisp 160x160 16-Color 4bpp Layout ==================== */
#define VIDEO_W         160u
#define VIDEO_H         160u
#define ROW_BYTES       80u     /* 2 pixels per byte (high nibble = left, low = right) */
#define FRAME_BYTES     12800u  /* 160 * 80 B */
#define TEXT_COLS       40u     /* 40 x 4px crisp characters across 160 px */

/* NTSC scanline window (160 active lines centered in 262-line NTSC frame ->
 * 52 bottom VBLANK lines [210..261] + 40 top blank lines [9..48] = 92 blank lines!) */
#define NTSC_CYCLES_PER_LINE  1820u
#define PREFETCH_ROW0_START   49u    /* Opens SPI RAM sequential read for line 50 */
#define ACTIVE_START_LINE     50u
#define ACTIVE_END_LINE       210u   /* last active line is 209 */
#define VBLANK_LINE           210u
#define TOTAL_LINES           262u

/* Screen vertical layout (160 crisp scanlines, 0 CCC blockiness!):
 *   Title mode (g_video_double_3d=0): full 160x160 1x crisp text/menu
 *   Gameplay   (g_video_double_3d=1):
 *     SPI rows  0.. 9 (10 rows -> 10 scanlines): Full-res 1x Top HUD bar
 *     SPI rows 10..73 (64 rows -> 128 scanlines, 2x line-doubled, exact square 1:1 px!):
 *       160x64 16-color crisp 3D Zarch/PRION viewport (5.0 KiB 1-band EVERYWHERE!)
 *     SPI rows 74..95 (22 rows -> 22 scanlines): Full-res 1x Bottom instrument panel */
#define VIEW_W          160u
#define VIEW_H          64u
#define VIEW_Y0         10u
#define HUD_BOT_Y0      74u

/* ==================== 128 KiB SPI RAM Double-Buffered 4bpp FB ==================== */
#define SPIRAM_RAW_MASK 0x1FFFFUL
#define SPIRAM_FB0_BASE 0x00000UL  /* Buffer A: 0x00000..0x031FF (12,800 B) */
#define SPIRAM_FB1_BASE 0x04000UL  /* Buffer B: 0x04000..0x071FF (12,800 B) */

/* ==================== Audio PCM Ring Buffer (15,734 Hz) ==================== */
#define AUDIO_RING_SIZE 1024u
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1u)

/* ==================== ESP8266 Coprocessor Arena Slots ==================== */
#define UCP_SLOT_VM_CODE 0u   /* COPROC_BUF_VM_CODE: compiled prion_vm bytecode */
#define UCP_SLOT_VM_DATA 1u   /* COPROC_BUF_VM_DATA: world/entities/models/stack */

/* ==================== UzeNet UMX1 Hub Defaults (COPROC_CMD_UMX_IO) ==================== */
#ifndef EMUNET_IP_0
#define EMUNET_IP_0     54u
#define EMUNET_IP_1     91u
#define EMUNET_IP_2     103u
#define EMUNET_IP_3     195u
#endif
#ifndef EMUNET_PORT
#define EMUNET_PORT     8448u
#endif
#define EMUNET_SID      0x55454D55UL /* "UEMU" */
#define UMX_SVC_EMUNET  0x09u

/* Uzebox RGB332 helper: BBGGGRRR */
#define RGB332(r3, g3, b2) ((uint8_t)(((r3) & 7u) | (((g3) & 7u) << 3) | (((b2) & 3u) << 6)))

/* Authentic 16-color PRION (PICO-8) palette indices (0..15) */
#define PAL_BLACK   0u
#define PAL_NAVY    1u
#define PAL_BLUE    2u
#define PAL_DGREEN  3u
#define PAL_BROWN   4u
#define PAL_DGRAY   5u
#define PAL_LGRAY   6u
#define PAL_WHITE   7u
#define PAL_RED     8u
#define PAL_ORANGE  9u
#define PAL_YELLOW  10u
#define PAL_LIME    11u
#define PAL_CYAN    12u
#define PAL_PURPLE  13u
#define PAL_PINK    14u
#define PAL_GREEN   15u

#endif /* UZEPRION_CONFIG_H */
