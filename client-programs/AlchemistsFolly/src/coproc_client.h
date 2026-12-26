/*
 * coproc_client.h - ESP8266 Coprocessor GPU, 8-voice UZMOD/SFX APU,
 *                   128 KiB SPI RAM, and UMX1 UzeNet bridge for Alchemist's Folly.
 */
#ifndef ALCH_COPROC_CLIENT_H
#define ALCH_COPROC_CLIENT_H

#include <stdint.h>
#include "alch_config.h"
#include "../../../custom-firmware/include/uzenet_coproc.h"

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

extern uint8_t g_cp_ready;
extern uint8_t g_cp_has_umx;
extern uint8_t g_cp_use_dirty;

/* Initialization & asset upload */
void     spiram_hw_init(void);
uint8_t  cp_init_and_upload(void);
void     cp_set_palette_P(const uint8_t *pal16_pgm);
void     cp_upload_map_chunk(uint16_t off, const uint8_t *data, uint16_t len);
void     cp_patch_map_tile(uint8_t tx, uint8_t ty, uint8_t tid);
void     cp_force_full_redraw(void);

/* Port 2 UzeMic Voice Capture & 3,933 Hz IMA-ADPCM4 Audio Mixer */
uint8_t  cp_mic_probe(void);
uint8_t  cp_mic_read(uint8_t *dst, uint8_t max_len, uint8_t *flags_out);
void     cp_voice_push_rx(const uint8_t *adpcm, uint8_t len, uint8_t flags);

/* Frame submission & streaming */
void     cp_send_draw_ops(const uint8_t *draw_ops, uint16_t draw_len);
uint8_t  cp_stream_frame_to_back(void);
uint8_t  cp_stream_frame_to_back_rows(uint8_t max_rows);
void     cp_service_audio(void);
uint8_t  cp_in_safe_vblank(void);

/* UMX1 networking bridge */
uint8_t  cp_umx_io(uint8_t op, uint8_t stream_id, uint8_t arg0,
                   const void *tx_data, uint16_t tx_len,
                   coproc_rsp_umx_io_t *rsp_out,
                   uint8_t *rx_buf, uint16_t rx_cap, uint16_t *rx_len);

/* Dark Medieval Music & Grounded Alchemy/Iron SFX */
void     cp_music_select(uint8_t song_idx, uint8_t loop);
void     cp_sfx_firebomb(void);
void     cp_sfx_acid(void);
void     cp_sfx_cryo(void);
void     cp_sfx_voltaic(void);
void     cp_sfx_bolt(void);
void     cp_sfx_slash(void);
void     cp_sfx_giant_slam(void);
void     cp_sfx_loot(void);
void     cp_sfx_tonic(void);
void     cp_sfx_hurt(void);
void     cp_sfx_levelup(void);
void     cp_sfx_ui_click(void);

#endif /* ALCH_COPROC_CLIENT_H */
