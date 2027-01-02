#ifndef COPROC_CLIENT_H
#define COPROC_CLIENT_H

#include <stdint.h>

/* 128x96 packed 4bpp (scanline-doubled 128x192 NTSC, exact 9.000 cyc/px)
 * Fits inside 12,288 B online ESP8266 Arena + 28 KiB PA7 online DRAM cap! */
#define FB_W            128u
#define FB_H            96u
#define FB_ROW_BYTES    64u   /* 128 px * 4bpp / 8 */

/* Audio ring buffer (1024 B power-of-2, ~65 ms @ 15,734 Hz) */
#define AUDIO_RING_SIZE 1024u
#define AUDIO_RING_MASK 0x03FFu

/* 12 KiB Online-Safe Arena Slot IDs (COPROC_MAX_ARENA_SLOTS = 16) */
#define SLOT_TILES      0u    /* 2,048 B: 64 Stage 1 8x8 4bpp tiles */
#define SLOT_MAPS       1u    /* 1,408 B: BG parallax (32x4) + FG stage (128x10) */
#define SLOT_FONT       2u    /*   384 B: 4x6 monochrome HUD font (64 glyphs) */
#define SLOT_HUD_TEXT   3u    /*   128 B: 4 x 32-char dynamic text rows */
#define SLOT_PROPS      4u    /* 2,048 B: portraits, drums, crates, pickups, weapons */

/* Title Screen slots (total = 8,760 B < 12,288 B) */
#define SLOT_TITLE_LOGO 5u    /* 1,792 B: 112x32 chrome flame title logo */
#define SLOT_TITLE_AXEL 6u    /*   476 B: Axel idle pose */
#define SLOT_TITLE_BLAZ 7u    /*   476 B: Blaze idle pose */

/* Stage 1 Dynamic Flash-Backed Sprite Frame Cache (10 x 476 B = 4,760 B)
 * Static slots 0..4 (6,016 B) + 10 sprite slots (4,760 B) = 10,776 B < 12,288 B! */
#define SLOT_SPR_BASE   5u
#define SPR_CACHE_SLOTS 10u

/* Sprite sheet IDs in ESP8266 Flash pack */
#define SHEET_AXEL      0u
#define SHEET_BLAZE     1u
#define SHEET_SKATE     2u
#define SHEET_ZAN       3u
#define SHEET_ENEMY     4u
#define SHEET_BOSS      5u

/* UZM1 song IDs */
#define SONG_TITLE      0u
#define SONG_STAGE1     1u
#define SONG_BOSS       2u
#define SONG_CLEAR      3u

/* Authentic SoR3 DPCM SFX IDs (played directly from ESP8266 Flash!) */
#define SFX_PUNCH_HIT   0u
#define SFX_HEAVY_SMASH 1u
#define SFX_WHOOSH      2u
#define SFX_WEAPON_HIT  3u
#define SFX_CRATE_BREAK 4u
#define SFX_VOICE_YELL  5u
#define SFX_ENEMY_KO    6u
#define SFX_PICKUP_OK   7u

/* Shared ISR state (defined in coproc_client.c, read by video_4bpp.S & main.c) */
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

extern uint8_t g_pal_hi[256]      __attribute__((aligned(256)));
extern uint8_t g_uart_rx_buf[256] __attribute__((aligned(256)));
extern uint8_t g_row_io[128];
extern uint8_t g_audio_ring[AUDIO_RING_SIZE];
extern uint8_t g_uart_rx_tail;
extern uint8_t g_boot_err;
extern uint8_t g_pa7_online;

void    spiram_hw_init(void);
uint8_t cp_init_and_load_pack(void);
void    cp_set_palette_idx(uint8_t pal_idx);
void    cp_load_title_assets(void);
void    cp_load_stage1_assets(void);
void    cp_spr_begin_frame(void);
uint8_t cp_get_sprite_slot(uint8_t sheet_id, uint8_t frame_idx);
void    cp_update_hud_slot(uint8_t row_idx, const char *str32);
void    cp_force_full_redraw(void);
void    cp_mark_hud_dirty(void);
uint8_t cp_draw_and_stream_frame(const uint8_t *draw_ops, uint16_t draw_len,
                                 uint8_t gameplay_hud_skip);
void    cp_service_audio(void);
void    cp_music_select(uint8_t song_idx, uint8_t loop);
void    cp_sfx_play(uint8_t sfx_id, uint8_t vol);
uint8_t cp_in_safe_vblank(void);

/* Unified PA7 0x7E UzeNet Room framing over the same 1.79 Mbaud UART */
uint8_t cp_is_pa7_online(void);
uint8_t cp_upgrade_to_pa7_online(void);
uint8_t cp_reconnect_transport(uint8_t force_reopen);
void    cp_net_send_7e(uint8_t type, const uint8_t *payload, uint8_t len);
void    cp_net_poll_rx(void);
void    cp_net_wait_reply(const volatile uint8_t *pending_flag, uint8_t max_ms);

/* Callback implemented by uzenet_coop.c for every CRC-verified 0x7E frame */
extern void uzenet_coop_on_frame(const uint8_t *data, uint8_t len);

#endif
