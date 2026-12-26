#ifndef COPROC_CLIENT_H
#define COPROC_CLIENT_H

#include <stdint.h>

#define FB_W            128u
#define FB_H            96u
#define FB_ROW_BYTES    64u   /* 128 / 2 (packed 4bpp) */

/* Arena slots (inside borrowed 7,360 B UrClient BSS -> 0 B ESP8266 heap!) */
#define SLOT_TILES      0u    /* packed-4bpp 8x8 tiles */
#define SLOT_MAPS       1u    /* clouds(160)+mtn(224)+ocean(256)+fg(1792)+over(64) = 2496 B */
#define SLOT_SPRITES    2u    /* packed-4bpp sprites */
#define SLOT_FONT       3u    /* 384 B: 4x6 1bpp HUD font */
#define SLOT_HUD_TEXT   4u    /* 36 B: 36-char top HUD string */

#define MAP_OFF_CLOUDS   0u
#define MAP_OFF_MTN      160u
#define MAP_OFF_HILLS    384u
#define MAP_OFF_FG       640u
#define MAP_OFF_OVER_TOP 2432u
#define MAP_OFF_OVER_BOT 2464u

/* Audio ring buffer (1024 B power-of-2, fed at 15,734.26 Hz by ISR) */
#define AUDIO_RING_SIZE 1024u
#define AUDIO_RING_MASK 1023u

/* Shared with video_4bpp.S */
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_enable;
extern volatile uint8_t  g_audio_enable;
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

/* Coprocessor & audio/video helpers */
uint8_t  cp_init_and_upload(void);
void     cp_set_palette(const uint8_t pal16[16]);
void     cp_set_palette_P(const uint8_t *pal16_pgm);
void     cp_load_level(const uint8_t *fg_pgm, const uint8_t *over_pgm);
void     cp_patch_fg_tile(uint8_t tx, uint8_t ty, uint8_t tid);
void     cp_update_hud_text(const char *str36);
uint8_t  cp_draw_and_stream_frame(const uint8_t *draw_ops, uint16_t draw_len);
void     cp_service_audio(void);
uint8_t  cp_in_safe_vblank(void);

/* Music & Sonic SFX on ESP8266 8-voice APU */
void     cp_music_select(uint8_t song_idx, uint8_t loop);
void     cp_sfx_jump(void);
void     cp_sfx_ring(void);
void     cp_sfx_spindash(uint8_t rev);
void     cp_sfx_dash_release(void);
void     cp_sfx_spring(void);
void     cp_sfx_badnik(void);
void     cp_sfx_scatter(void);
void     cp_sfx_boost(void);
void     cp_sfx_powerup(void);
void     cp_sfx_hurt(void);
void     cp_sfx_signpost(void);

/* Low-level SPI RAM init */
void     spiram_hw_init(void);

#endif
