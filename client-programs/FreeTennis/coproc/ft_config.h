/*
 * ft_config.h - FreeTennis 16-Color 4bpp Coprocessor Edition hardware pinout,
 *               160x168 4bpp SPI-RAM layout, curated 16-color palette indices,
 *               and 128 KiB SPI RAM memory map.
 */
#ifndef FT_CONFIG_H
#define FT_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636360UL
#endif

#ifndef FT_ROM_BUILD
#define FT_ROM_BUILD 2026122401UL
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

/* NTSC scanline window (exact match to video_4bpp.S, centered with 150 blank lines/field!) */
#define NTSC_CYCLES_PER_LINE  1820u
#define PA7_GUARD_LINE        42u   /* Release PA7 HIGH 19 lines before PREFETCH_LINE */
#define PREFETCH_LINE         61u   /* Opens SPI RAM sequential read at g_fb_display_base */
#define ACTIVE_START_LINE     62u
#define ACTIVE_END_LINE       174u  /* 112 active scanlines: 62..173 */
#define VBLANK_LINE           174u
#define TOTAL_LINES           262u

/* Screen bands (in scanlines):
 *   y =  0..  7 ( 8 px): Top Championship Scoreboard (Sets / Games / Points / Surface)
 *   y =  8.. 95 (88 px): 160x88 pixel-exact 16-color 3D Stadium & Court viewport
 *   y = 96..111 (16 px): Bottom HUD (P1/P2 sprint bars, callouts, controls/online) */
#define VIEW_W          160u
#define VIEW_H          88u
#define VIEW_Y_START    8u
#define HUD_Y_START     96u
#define HUD_H           16u

/* ==================== 128 KiB SPI RAM Layout ==================== */
#define SPIRAM_RAW_MASK     0x1FFFFUL
#define SPIRAM_FB0_BASE     0x00000UL  /* 13,440 B double buffer A (0x00000..0x0347F) */
#define SPIRAM_FB1_BASE     0x03800UL  /* 13,440 B double buffer B (0x03800..0x06C7F) */
#define SPIRAM_SPRITE_BASE  0x07000UL  /*  7,952 B 28-pose 16-color sprite sheet (0x07000..0x08F0F) */
#define SPIRAM_MUSIC_BASE   0x09000UL  /* 94,208 B active IMA ADPCM music track (0x09000..0x1FFFF) */
#define SPIRAM_MUSIC_MAX    (0x20000UL - SPIRAM_MUSIC_BASE)

/* ==================== Player Sprite Sheet Layout (7,952 B <= 8 KiB online arena) ==================== */
#define FT_POSE_COUNT       14u
#define FT_BACK_STAND_W     16u
#define FT_BACK_STAND_H     22u
#define FT_BACK_DIVE_W      22u
#define FT_BACK_DIVE_H      16u
#define FT_BACK_FRAME_BYTES 352u
#define FT_FRONT_STAND_W    12u
#define FT_FRONT_STAND_H    18u
#define FT_FRONT_DIVE_W     18u
#define FT_FRONT_DIVE_H     12u
#define FT_FRONT_FRAME_BYTES 216u
#define FT_FRONT_SHEET_OFS  (FT_POSE_COUNT * FT_BACK_FRAME_BYTES) /* 4,928 B */
#define FT_SPRITE_SHEET_BYTES (FT_POSE_COUNT * (FT_BACK_FRAME_BYTES + FT_FRONT_FRAME_BYTES)) /* 7,952 B */

/* ==================== Audio PCM Ring Buffer (15,734 Hz, 32.5 ms) ==================== */
#define AUDIO_RING_SIZE 512u
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1u)

/* ==================== Curated 16-Color Semantic Palette Indices ==================== */
#define COL_BLACK       0u   /* Transparent sprite key, outlines, HUD dark strip */
#define COL_SKY_TOP     1u   /* Upper sky / HUD navy header */
#define COL_SKY_MID     2u   /* Mid sky / stadium upper accent */
#define COL_SKY_HORIZ   3u   /* Horizon sky / light UI accent */
#define COL_SURROUND    4u   /* Court outer surround apron (Green / Emerald / Sienna) */
#define COL_COURT_A     5u   /* Main lit court surface (Teal / Bright Grass / Terracotta) */
#define COL_COURT_B     6u   /* Shaded court band (Dark Teal / Mowed Grass / Shaded Clay) */
#define COL_STADIUM     7u   /* Stadium wall / umpire stand / concrete / wood */
#define COL_SHADE       8u   /* Ground shadows, net mesh, dark hair/shorts/outlines */
#define COL_SKIN        9u   /* Warm peach player skin & racket grip */
#define COL_P1_MAIN     10u  /* Royal Blue: P1 jersey & HUD badge */
#define COL_P1_HI       11u  /* Bright Cyan: P1 highlight, aim marker, UI cursor */
#define COL_P2_MAIN     12u  /* Crimson Red: P2 jersey, ad trim, fault/alert */
#define COL_GOLD        13u  /* Warm Gold: sun, trophy, stamina bars, headings */
#define COL_BALL        14u  /* Optic Yellow-Green: 3D tennis ball & trail */
#define COL_WHITE       15u  /* Pure White: court lines, net tape, clouds, HUD text */

/* SNES Joypad bit definitions (compatible with original FreeTennis BTN_*) */
#define BTN_B       (1u << 0)
#define BTN_Y       (1u << 1)
#define BTN_SELECT  (1u << 2)
#define BTN_START   (1u << 3)
#define BTN_UP      (1u << 4)
#define BTN_DOWN    (1u << 5)
#define BTN_LEFT    (1u << 6)
#define BTN_RIGHT   (1u << 7)
#define BTN_A       (1u << 8)
#define BTN_X       (1u << 9)
#define BTN_SL      (1u << 10)
#define BTN_SR      (1u << 11)

#endif /* FT_CONFIG_H */
