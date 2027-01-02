#ifndef COPROC_CLIENT_H
#define COPROC_CLIENT_H

#include <stdint.h>

#define FB_W            128u
#define FB_H            96u
#define FB_ROW_BYTES    64u   /* 128 / 2 (packed 4bpp) */

/* ESP8266 27 KiB Offline Arena Slots (hot-loaded from ESP8266 Flash via FLASH_LOAD!) */
#define SLOT_TILES      0u    /* 2,048 B: 64 x 8x8 4bpp Stage 1 tiles */
#define SLOT_MAPS       1u    /* 1,408 B: 32x4 parallax + 128x10 Stage 1 fg map */
#define SLOT_FONT       2u    /*   384 B: 4x6 1bpp HUD font */
#define SLOT_HUD_TEXT   3u    /*   128 B: 4 rows x 32 chars HUD/UI text scratch */
#define SLOT_PROPS      4u    /* 2,048 B: 16 x 16x16 portraits, props, weapons, pickups, spark */
#define SLOT_P1_SPR     5u    /* 6,664 B: Active P1 Hero (14 frames x 28x34 4bpp) */
#define SLOT_P2_SPR     6u    /* 6,664 B: Active P2 Hero (or Title Logo on Title screen!) */
#define SLOT_ENEMY_SPR  7u    /* 7,616 B: Active Stage 1 Enemies OR Boss Shiva + Galsia! */

/* Audio ring buffer (1024 B power-of-2, fed at 15,734.26 Hz by video_4bpp.S ISR) */
#define AUDIO_RING_SIZE 1024u
#define AUDIO_RING_MASK 1023u

/* Authentic extracted SoR3 SFX IDs (mapped directly in ESP8266 Flash via APU_SAMPLE_MAP!) */
#define SFX_PUNCH_HIT   0u
#define SFX_HEAVY_SMASH 1u
#define SFX_WHOOSH      2u
#define SFX_WEAPON_HIT  3u
#define SFX_CRATE_BREAK 4u
#define SFX_VOICE_YELL  5u
#define SFX_ENEMY_KO    6u
#define SFX_PICKUP_OK   7u

/* UZM1 Songs */
#define SONG_TITLE      0u
#define SONG_STAGE1     1u
#define SONG_BOSS       2u
#define SONG_CLEAR      3u

/* Shared with video_4bpp.S */
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_enable;
extern volatile uint8_t  g_audio_enable;
extern volatile uint8_t  g_sd_pacing;
extern uint8_t           g_jitter_base;
extern volatile uint8_t  g_fb_front_idx;
extern volatile uint8_t  g_wr_row_ready;
extern volatile uint8_t  g_wr_row_y;
extern volatile uint8_t  g_uart_rx_head;
extern volatile uint16_t g_audio_rpos;
extern volatile uint16_t g_audio_wpos;
extern volatile uint8_t  g_vblank_flag;
extern volatile uint8_t  g_vb_start_cnt;
extern volatile uint16_t g_frame_counter;

extern uint8_t g_pal_hi[256];
extern uint8_t g_row_io[128];
extern uint8_t g_uart_rx_buf[256];
extern uint8_t g_audio_ring[AUDIO_RING_SIZE];

/* Boot error diagnostics (0 = OK) */
extern uint8_t g_boot_err;

/* Low-level SPI RAM init */
void     spiram_hw_init(void);

/* Coprocessor + Packrom SD -> ESP8266 FLASH_SLOT init */
uint8_t  cp_init_and_load_pack(void);
void     cp_set_palette_idx(uint8_t pal_idx);
void     cp_force_full_redraw(void);

/* Zero-UART-data hot swaps from ESP8266 Flash -> Arena slots (<1 ms!) */
void     cp_load_title_assets(void);
void     cp_load_stage1_assets(uint8_t p1_hero, uint8_t p2_hero, uint8_t boss_mode);
void     cp_swap_boss_enemies(uint8_t boss_mode);

/* HUD text slot update (up to 4 lines x 32 chars in SLOT_HUD_TEXT) */
void     cp_update_hud_slot(uint8_t row_idx, const char *str32);

/* Render frame & stream DIRTY_RLE rows into SPI RAM back buffer */
uint8_t  cp_draw_and_stream_frame(const uint8_t *draw_ops, uint16_t draw_len);
uint8_t  cp_in_safe_vblank(void);
void     cp_service_audio(void);

/* Audio controls (UZM1 music on voices 0..3 + authentic SoR3 PCM8 SFX on voices 4..7!) */
void     cp_music_select(uint8_t song_idx, uint8_t loop);
void     cp_sfx_play(uint8_t sfx_id, uint8_t vol);

#endif
