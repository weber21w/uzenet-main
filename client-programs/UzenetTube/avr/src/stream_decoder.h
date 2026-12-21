/*
 * stream_decoder.h - 160x88 SPI-RAM-backed CCC framebuffer (320 B SRAM ping-pong),
 *                    audio PWM ring, and AvTick decoder.
 */
#ifndef STREAM_DECODER_H
#define STREAM_DECODER_H

#include <stdint.h>
#include "adpcm_avr.h"
#include "spiram_ring.h"
#include "uzenettube_config.h"

/* Ping-pong 2-row SRAM buffer for 160x88 SPI-RAM-pipelined rendering (ONLY 320 B!)
 * Each 160-byte row is laid out as: [fg0,bg0,...,fg39,bg39 (80B), pat_hi (40B), pat_lo (40B)] */
extern uint8_t ccc_row_buf[2][ROW_BYTES];

/* Circular 8-bit unsigned PWM audio ring (512 bytes) */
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
    uint8_t         kf_half_pending; /* 1 = second half of 3,520 B keyframe pending */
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
/* Split Field-0 helpers: prep reads <=140 B from SPI RAM in ~3 lines before UART burst;
 * finish decodes purely in SRAM with ZERO SPI access so Field 0 never stalls on line 14! */
uint8_t stream_player_f0_prep_spi(StreamPlayer *pl, SpiRamRing *ring);
void stream_player_f0_decode_sram(StreamPlayer *pl);
uint8_t stream_player_next_burst_cmd(const StreamPlayer *pl);
uint32_t stream_player_rebuffer_target(const StreamPlayer *pl);

/* SPI RAM 160x88 framebuffer helpers (call during VBLANK / when video SPI is idle) */
void fb_clear(uint8_t bg_col);
void fb_write_row(uint8_t by, const uint8_t *row160);
void fb_read_row(uint8_t by, uint8_t *row160);
void fb_set_block(uint8_t bx, uint8_t by, uint8_t fg, uint8_t bg, uint8_t hi, uint8_t lo);

#endif /* STREAM_DECODER_H */
