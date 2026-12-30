/*
 * swos_config.h - UzeSWOS 16-Color 4bpp Coprocessor Edition hardware pinout,
 *                 160x112 4bpp SPI-RAM layout, 128 KiB SPI RAM map, ESP8266
 *                 16 KiB arena slot IDs, and semantic 16-color palette indices.
 */
#ifndef SWOS_CONFIG_H
#define SWOS_CONFIG_H

#include <stdint.h>

#ifndef F_CPU
#define F_CPU 28636360UL
#endif

#ifndef SWOS_ROM_BUILD
#define SWOS_ROM_BUILD 2026122401UL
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
#define UBRR_9600       372u /* 9,609 baud     - ESP8266 boot default */
#define UBRR_115200     30u  /* 115,469 baud   - legacy fallback */
#define UBRR_895K       3u   /* 894,886 baud   - safe high-speed fallback */
#define UBRR_1790K      1u   /* 1,789,773 baud - fast standalone coproc */
#define UBRR_3580K      0u   /* 3,579,545 baud - turbo blanking-burst coproc */

/* ==================== 160x112 Pixel-Exact 16-Color 4bpp Layout ==================== */
#define VIDEO_W         160u
#define VIDEO_H         112u
#define ROW_BYTES       80u     /* 160 px @ 4bpp (hi nibble = left, lo = right) */
#define FRAME_BYTES     8960u   /* 112 * 80 B */
#define TEXT_COLS       40u     /* 40 crisp 4x8 characters per HUD row */

/* NTSC scanline window (exact match to video_4bpp.S) */
#define NTSC_CYCLES_PER_LINE  1820u
#define PREFETCH_LINE         61u   /* Opens SPI RAM sequential read at g_fb_display_base */
#define ACTIVE_START_LINE     62u
#define ACTIVE_END_LINE       174u  /* 112 active scanlines: 62..173 */
#define VBLANK_LINE           174u
#define TOTAL_LINES           262u

/* Screen bands:
 *   y =  0.. 15 (16 px): Crisp 40x2 16-color Broadcast Scoreboard & Status HUD
 *   y = 16..111 (96 px): 160x96 16-color Coprocessor Pitch Viewport */
#define HUD_Y_START     0u
#define HUD_H           16u
#define VIEW_Y_START    16u
#define VIEW_W          160u
#define VIEW_H          96u

/* ==================== 128 KiB SPI RAM Memory Map ==================== */
#define SPIRAM_RAW_MASK       0x1FFFFUL
#define SPIRAM_FB0_BASE       0x00000UL /* 8,960 B double buffer A (0x00000..0x022FF) */
#define SPIRAM_FB1_BASE       0x02400UL /* 8,960 B double buffer B (0x02400..0x046FF) */
#define SPIRAM_TACTICS_BASE   0x04800UL /* 4,200 B all 12 SWOS tactics (0x04800..0x05867) */
#define SPIRAM_RAW_HOME_BASE  0x05900UL /* 684 B selected Home TeamFile record */
#define SPIRAM_RAW_AWAY_BASE  0x05C00UL /* 684 B selected Away TeamFile record */
#define SPIRAM_HOTCACHE_BASE  0x05F00UL /* 162 B compact skill + GK + order cache */
#define SPIRAM_TEAMDIR_BASE   0x06000UL /* 90,112 B team directory (up to 5,006 teams) */
#define SPIRAM_REPLAY_BASE    0x1C000UL /* 16,384 B Goal Replay ring (128 frames x 128 B = 4.27s @ 30Hz) */
#define REPLAY_CAP_FRAMES     128u
#define REPLAY_FRAME_BYTES    128u
#define SPIRAM_TEAMDIR_MAX    ((SPIRAM_REPLAY_BASE - SPIRAM_TEAMDIR_BASE) / 18UL)

/* ==================== ESP8266 12 KiB/16 KiB Arena Slot IDs ==================== */
#include "swos_vm_iface.h"

/* ==================== Audio PCM Ring Buffer (15,734 Hz) ==================== */
#define AUDIO_RING_SIZE       512u
#define AUDIO_RING_MASK       (AUDIO_RING_SIZE - 1u)

/* ==================== Semantic 16-Color SWOS Palette Indices ==================== */
#define COL_BLACK             0u  /* Outlines, boots, hair, ball shadow, HUD bg */
#define COL_GRASS_DARK        1u  /* Darker mowed turf stripe */
#define COL_GRASS_LIGHT       2u  /* Lighter mowed turf stripe */
#define COL_LINE_GREY         3u  /* Crisp pitch lines / stadium trim */
#define COL_STADIUM_DARK      4u  /* Dark stadium wall / dugout shadow */
#define COL_GRASS_SHADOW      5u  /* Player/goal ground contact shadow */
#define COL_STAND_RED         6u  /* Terracotta stadium seating */
#define COL_BOARD_BROWN       7u  /* Advertising board rail / timber */
#define COL_STAND_ORANGE      8u  /* Warm amber stadium stripe */
#define COL_KEEPER_AWAY       9u  /* Away goalkeeper cyan/mint kit */
#define COL_DEEP_SHADOW       10u /* Deep pitch-border shadow / HUD dark green */
#define COL_WHITE             11u /* Crisp white: goals, ball, home shorts, text */
#define COL_HOME_BLUE         12u /* Home team royal blue kit */
#define COL_AWAY_RED          13u /* Away team crimson red kit / red card */
#define COL_YELLOW            14u /* Home GK, selection arrow, yellow card, gold HUD */
#define COL_SKIN              15u /* Warm player skin tone */

/* Weather/Pitch palette bank indices (mapped in video_4bpp.S) */
#define PAL_PITCH_NORMAL      0u  /* Lush SWOS emerald turf (Normal / Soft) */
#define PAL_PITCH_WET         1u  /* Deep wet/muddy stadium turf (Muddy / Wet) */
#define PAL_PITCH_DRY         2u  /* Sun-baked warm pitch (Dry / Hard) */
#define PAL_PITCH_FROZEN      3u  /* Frosty winter ice pitch (Frozen) */

#endif /* SWOS_CONFIG_H */
