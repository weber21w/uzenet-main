/*
 * stream_decoder.h - Dual-mode 192x144 (4x4) / 224x144 (8x4) SPI-RAM-backed CCC
 *                    framebuffer (384 B SRAM ping-pong), audio PWM ring, and AvTick decoder.
 */
#ifndef STREAM_DECODER_H
#define STREAM_DECODER_H

#include <stdint.h>
#include "adpcm_avr.h"
#include "spiram_ring.h"
#include "uzenettube_config.h"

/* Ping-pong 2-row SRAM buffer for SPI-RAM-pipelined rendering (384 B SRAM!)
 * Mode 0 (192 B/row): [fg0,bg0,...,fg47,bg47 (96B), pat_hi (48B), pat_lo (48B)]
 * Mode 1 (168 B/row): [fg0,bg0,...,fg27,bg27 (56B), pat_r0..r3 (4x28B = 112B)] */
extern uint8_t ccc_row_buf[2][ROW_BYTES];

/* Active video scanline mode (0 = 192x144 4x4, 1 = 224x144 8x4) read by video_ccc.S */
extern volatile uint8_t g_video_mode;

/* Circular 8-bit unsigned PWM audio ring (1024 bytes) */
extern volatile uint8_t  g_audio_ring[AUDIO_RING_SIZE];
extern volatile uint16_t g_audio_rpos;
extern volatile uint16_t g_audio_wpos;

typedef enum {
    PLAYER_PREBUFFER = 0,
    PLAYER_PLAYING   = 1,
    PLAYER_REBUFFER  = 2,
    PLAYER_PAUSED    = 3,
    PLAYER_EOS       = 4,
    PLAYER_ERROR     = 5
} PlayerState;

typedef struct {
    PlayerState     state;
    AdpcmDecoderAvr adpcm;
    uint8_t         field_in_tick;   /* 0 or 1 (2 NTSC fields per 30.027 Hz tick) */
    uint8_t         kf_half_pending; /* 1 = second half of keyframe pending */
    uint8_t         kf_hires;        /* target mode (0/1) for in-progress split keyframe */
    uint8_t         active_hires;    /* current decoded framebuffer mode (0=192x144, 1=224x144) */
    uint16_t        pending_audio_bytes;
    uint16_t        pending_video_bytes;
    uint8_t         pending_flags;
    uint32_t        ticks_decoded;
    uint16_t        underruns;
    uint8_t         stall_fields;    /* consecutive buffering fields with 0 new bytes */
} StreamPlayer;

void stream_player_init(StreamPlayer *pl);
void stream_player_toggle_pause(StreamPlayer *pl);
void stream_player_vblank_step(StreamPlayer *pl, SpiRamRing *ring);
uint8_t stream_player_f0_prep_spi(StreamPlayer *pl, SpiRamRing *ring);
void stream_player_f0_decode_sram(StreamPlayer *pl);
uint8_t stream_player_next_burst_cmd(const StreamPlayer *pl);
uint32_t stream_player_rebuffer_target(const StreamPlayer *pl);

/* SPI RAM Mode 0 (192x144) & Mode 1 (224x144) framebuffer helpers */
void fb_clear(uint8_t bg_col);
void fb_clear_m1(uint8_t bg_col);
void fb_write_row(uint8_t by, const uint8_t *row192);
void fb_read_row(uint8_t by, uint8_t *row192);
void fb_write_row_m1(uint8_t by, const uint8_t *row168);
void fb_set_block(uint8_t bx, uint8_t by, uint8_t fg, uint8_t bg, uint8_t hi, uint8_t lo);
void fb_get_block(uint8_t bx, uint8_t by, uint8_t *fg, uint8_t *bg, uint8_t *hi, uint8_t *lo);
void fb_set_block_m1(uint8_t bx, uint8_t by, uint8_t fg, uint8_t bg, uint8_t r0, uint8_t r1, uint8_t r2, uint8_t r3);

#endif /* STREAM_DECODER_H */
