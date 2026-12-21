/*
 * stream_decoder.c - 160x88 SPI-RAM-backed CCC framebuffer & AvTick decoder.
 *
 * Framebuffer (3,520 B = 22 block-rows x 160 B) lives at SPIRAM_FB_BASE (0x1F000)
 * in the 128 KiB 23LC1024 SPI RAM, freeing ~2 KiB of ATmega644 internal SRAM!
 * During active video, video_ccc.S streams rows directly from SPI RAM into the
 * 320-byte ping-pong `ccc_row_buf[2][160]`.
 *
 * Keyframes (3,520 B, pre-packed in exact row layout) split across 2 VBLANK fields
 * (1,760 B = 11 rows each) with CMD_HOLD so VBLANK NEVER overruns -> zero audio pops!
 */
#include "stream_decoder.h"
#include <string.h>
#ifdef __AVR__
#include <avr/interrupt.h>
#endif

uint8_t ccc_row_buf[2][ROW_BYTES];

volatile uint8_t  g_audio_ring[AUDIO_RING_SIZE];
volatile uint16_t g_audio_rpos = 0;
volatile uint16_t g_audio_wpos = 0;

/* VBLANK scratch buffers (only ~430 B total — huge SRAM savings vs 2,304 B!) */
static uint8_t g_delta_mask[MASK_BYTES]; /* 110 B */
static uint8_t g_row_tmp[ROW_BYTES];     /* 160 B */
static uint8_t g_blk_tmp[ROW_BYTES];     /* 160 B */
static uint16_t g_f0_staged_bytes = 0;
static uint8_t  g_f0_staged_sync  = 0;

#ifdef __AVR__
/* Zero-overhead inline SPI byte transfer for fast VBLANK framebuffer updates (~18 cyc/byte!) */
static inline __attribute__((always_inline)) void spi_tx_fast(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
}
static inline __attribute__((always_inline)) uint8_t spi_rx_fast(void) {
    SPDR = 0xFF;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}
static inline __attribute__((always_inline)) void fb_cs_low(void) {
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
}
static inline __attribute__((always_inline)) void fb_cs_high(void) {
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    (void)SPSR;
    (void)SPDR;
}
/* Fast 17-bit FB write helper (SPIRAM_FB_BASE = 0x1E000 -> high byte is ALWAYS 0x01!) */
static inline __attribute__((always_inline)) void fb_begin_wr16(uint16_t off) {
    uint16_t addr = (uint16_t)(SPIRAM_FB_ADDR16 + off);
    fb_cs_low();
    spi_tx_fast(SPIRAM_CMD_WRITE);
    spi_tx_fast(0x01);
    spi_tx_fast((uint8_t)(addr >> 8));
    spi_tx_fast((uint8_t)(addr & 0xFFu));
}
static inline __attribute__((always_inline)) void fb_begin_rd16(uint16_t off) {
    uint16_t addr = (uint16_t)(SPIRAM_FB_ADDR16 + off);
    fb_cs_low();
    spi_tx_fast(SPIRAM_CMD_READ);
    spi_tx_fast(0x01);
    spi_tx_fast((uint8_t)(addr >> 8));
    spi_tx_fast((uint8_t)(addr & 0xFFu));
}
extern volatile uint16_t g_scanline;
static inline void fb_wait_safe(void) {
    for (;;) {
        uint8_t sreg = SREG;
        cli();
        uint16_t sl = g_scanline;
        SREG = sreg;
        if (sl < 38u || sl >= 192u) return;
    }
}

void fb_write_row(uint8_t by, const uint8_t *row160) {
    if (by >= BLOCKS_Y) return;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_wr16((uint16_t)by * ROW_BYTES);
    for (uint8_t i = 0; i < ROW_BYTES; i++) spi_tx_fast(row160[i]);
    fb_cs_high();
}

void fb_read_row(uint8_t by, uint8_t *row160) {
    if (by >= BLOCKS_Y) return;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_rd16((uint16_t)by * ROW_BYTES);
    for (uint8_t i = 0; i < ROW_BYTES; i++) row160[i] = spi_rx_fast();
    fb_cs_high();
}

void fb_set_block(uint8_t bx, uint8_t by, uint8_t fg, uint8_t bg, uint8_t hi, uint8_t lo) {
    uint16_t base = (uint16_t)by * ROW_BYTES;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_wr16((uint16_t)(base + (uint16_t)bx * 2u));
    spi_tx_fast(fg);
    spi_tx_fast(bg);
    fb_cs_high();

    fb_begin_wr16((uint16_t)(base + (2u * BLOCKS_X) + bx));
    spi_tx_fast(hi);
    fb_cs_high();

    fb_begin_wr16((uint16_t)(base + (3u * BLOCKS_X) + bx));
    spi_tx_fast(lo);
    fb_cs_high();
}
#else
void fb_write_row(uint8_t by, const uint8_t *row160) {
    if (by >= BLOCKS_Y) return;
    spiram_raw_write(SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES, row160, ROW_BYTES);
}

void fb_read_row(uint8_t by, uint8_t *row160) {
    if (by >= BLOCKS_Y) return;
    spiram_raw_read(SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES, row160, ROW_BYTES);
}

void fb_set_block(uint8_t bx, uint8_t by, uint8_t fg, uint8_t bg, uint8_t hi, uint8_t lo) {
    uint32_t base = SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES;
    uint8_t fg_bg[2] = { fg, bg };
    spiram_raw_write(base + (uint32_t)bx * 2u, fg_bg, 2);
    spiram_raw_write(base + (2u * BLOCKS_X) + bx, &hi, 1);
    spiram_raw_write(base + (3u * BLOCKS_X) + bx, &lo, 1);
}
#endif

void fb_clear(uint8_t bg_col) {
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        g_row_tmp[bx * 2u + 0] = 0;      /* diff = bg ^ bg = 0 */
        g_row_tmp[bx * 2u + 1] = bg_col;
    }
    memset(g_row_tmp + 2u * BLOCKS_X, 0, 2u * BLOCKS_X);
    for (uint8_t by = 0; by < BLOCKS_Y; by++) {
        fb_write_row(by, g_row_tmp);
    }
}

void stream_player_init(StreamPlayer *pl) {
    memset(ccc_row_buf, 0, sizeof(ccc_row_buf));
    memset((void *)g_audio_ring, 128, sizeof(g_audio_ring));

    g_audio_rpos = 0;
    g_audio_wpos = 262; /* 1 field lead-in of silence */

    pl->state = PLAYER_PREBUFFER;
    adpcm_avr_reset(&pl->adpcm);
    pl->field_in_tick = 0;
    pl->kf_half_pending = 0;
    pl->pending_audio_bytes = 0;
    pl->pending_video_bytes = 0;
    pl->pending_flags = 0;
    pl->ticks_decoded = 0;
    pl->underruns = 0;
    pl->stall_fields = 0;
}

/* Copy `nrows` contiguous 160-byte rows from ring -> SPI RAM framebuffer starting at `start_by` */
static void copy_kf_rows_from_ring(SpiRamRing *ring, uint8_t start_by, uint8_t nrows) {
    for (uint8_t r = 0; r < nrows; r++) {
        spiram_ring_read(ring, g_row_tmp, ROW_BYTES);
        fb_write_row((uint8_t)(start_by + r), g_row_tmp);
    }
}

static void apply_video_from_spiram(StreamPlayer *pl, SpiRamRing *ring, uint8_t vtype, uint16_t vlen) {
    if (vtype == VTYPE_SKIP || vlen == 0) {
        if (vlen > 0) spiram_ring_skip(ring, vlen);
        return;
    }

    if (vtype == VTYPE_KEYFRAME) {
        if (vlen != KEYFRAME_BYTES) {
            spiram_ring_skip(ring, vlen);
            return;
        }
        /* Split 3,520 B (22-row) keyframe cleanly across 2 fields (11 + 11 rows = 1,760 B each)
         * with CMD_HOLD so both halves fit comfortably inside 78 VBLANK scanlines! */
        copy_kf_rows_from_ring(ring, 0, BLOCKS_Y / 2);
        pl->kf_half_pending = 1;
        return;
    }

    if (vtype == VTYPE_DELTA_LIST) {
        uint16_t count = spiram_ring_read_u16le(ring);
        uint16_t consumed = 2;
        for (uint16_t i = 0; i < count; i++) {
            uint8_t rec[6];
            spiram_ring_read(ring, rec, 6);
            consumed += 6;
            uint16_t idx = (uint16_t)rec[0] | ((uint16_t)rec[1] << 8);
            if (idx < NUM_BLOCKS) {
                uint8_t by = (uint8_t)(idx / BLOCKS_X);
                uint8_t bx = (uint8_t)(idx - (uint16_t)by * BLOCKS_X);
                fb_set_block(bx, by, rec[2], rec[3], rec[4], rec[5]);
            }
        }
        if (vlen > consumed) spiram_ring_skip(ring, (uint16_t)(vlen - consumed));
        return;
    }

    if (vtype == VTYPE_DELTA_MASK) {
        if (vlen < MASK_BYTES) {
            spiram_ring_skip(ring, vlen);
            return;
        }
        spiram_ring_read(ring, g_delta_mask, MASK_BYTES);
        uint16_t consumed = MASK_BYTES;

        /* 40 blocks per row == EXACTLY 5 mask bytes per row! */
        for (uint8_t by = 0; by < BLOCKS_Y; by++) {
            const uint8_t *rm = &g_delta_mask[(uint16_t)by * 5u];
            if ((rm[0] | rm[1] | rm[2] | rm[3] | rm[4]) == 0u) continue;

            /* Count dirty blocks in this row */
            uint8_t row_dirty = 0;
            for (uint8_t b = 0; b < 5; b++) {
                uint8_t m = rm[b];
                while (m) {
                    row_dirty += (m & 1u);
                    m >>= 1;
                }
            }

            /* Read all dirty blocks for this row in one sequential SPI burst */
            uint16_t nbytes = (uint16_t)row_dirty * 4u;
            spiram_ring_read(ring, g_blk_tmp, nbytes);
            consumed += nbytes;

            if (row_dirty >= 14) {
                /* Faster sequential row RMW above 14 blocks (2 CS cycles vs 42+) */
                fb_read_row(by, g_row_tmp);
                uint8_t src_off = 0;
                uint8_t bx = 0;
                for (uint8_t b = 0; b < 5; b++) {
                    uint8_t m = rm[b];
                    for (uint8_t bit = 0; bit < 8; bit++) {
                        if (m & 1u) {
                            g_row_tmp[bx * 2u + 0]         = g_blk_tmp[src_off + 0];
                            g_row_tmp[bx * 2u + 1]         = g_blk_tmp[src_off + 1];
                            g_row_tmp[2u * BLOCKS_X + bx]  = g_blk_tmp[src_off + 2];
                            g_row_tmp[3u * BLOCKS_X + bx]  = g_blk_tmp[src_off + 3];
                            src_off += 4;
                        }
                        m >>= 1;
                        bx++;
                    }
                }
                fb_write_row(by, g_row_tmp);
            } else {
                uint8_t src_off = 0;
                uint8_t bx = 0;
                for (uint8_t b = 0; b < 5; b++) {
                    uint8_t m = rm[b];
                    if (m == 0u) { bx += 8; continue; }
                    for (uint8_t bit = 0; bit < 8; bit++) {
                        if (m & 1u) {
                            fb_set_block(bx, by,
                                         g_blk_tmp[src_off + 0], g_blk_tmp[src_off + 1],
                                         g_blk_tmp[src_off + 2], g_blk_tmp[src_off + 3]);
                            src_off += 4;
                        }
                        m >>= 1;
                        bx++;
                    }
                }
            }
        }
        if (vlen > consumed) spiram_ring_skip(ring, (uint16_t)(vlen - consumed));
    }
}

static void push_silence_field(void) {
    uint16_t wp = g_audio_wpos;
    for (uint16_t i = 0; i < 262; i++) {
        g_audio_ring[wp] = 128;
        wp = (wp + 1) & AUDIO_RING_MASK;
    }
    g_audio_wpos = wp;
}

void stream_player_toggle_pause(StreamPlayer *pl) {
    if (pl->state == PLAYER_PLAYING) {
        pl->state = PLAYER_PAUSED;
    } else if (pl->state == PLAYER_PAUSED) {
        pl->state = PLAYER_PLAYING;
    }
}

uint32_t stream_player_rebuffer_target(const StreamPlayer *pl) {
    if (pl->state == PLAYER_PREBUFFER) return SPIRAM_PREBUFFER_READY;
    if (pl->underruns <= 1) return SPIRAM_REBUFFER_L1;
    if (pl->underruns == 2) return SPIRAM_REBUFFER_L2;
    return SPIRAM_REBUFFER_L3;
}

uint8_t stream_player_next_burst_cmd(const StreamPlayer *pl) {
    if (pl->state == PLAYER_PREBUFFER || pl->state == PLAYER_REBUFFER) {
        return CMD_BURST_1536;
    }
    if (pl->state == PLAYER_PLAYING) {
        /* Second half of split keyframe (1,760 B) or heavy Field-1 video update:
         * skip UART pull for this single field so VBLANK NEVER overruns! */
        if (pl->kf_half_pending) {
            return CMD_HOLD;
        }
        if (pl->field_in_tick == 1) {
            uint8_t vtype = (uint8_t)(pl->pending_flags & VTYPE_MASK);
            if (vtype == VTYPE_KEYFRAME) {
                return CMD_HOLD;
            }
            /* Field 1 runs decode FIRST; opportunistically pull 1 chunk if sl <= 234! */
            return CMD_BURST_512;
        }
        /* Field 0 (audio-only, 0.35 ms): pull 2 chunks (3.28 ms) cleanly! */
        return CMD_BURST_640;
    }
    if (pl->state == PLAYER_PAUSED) {
        return CMD_BURST_640;
    }
    return CMD_HOLD;
}

static void resync_audio_ring_leadin(void) {
    /* Atomically snapshot ISR read pointer and align write pointer 640 samples (~2.44 fields)
     * ahead inside the 1,024-sample ring -> even after an initial 3,520 B split keyframe,
     * lead stays safely in ~+180..+640 (NEVER dips below 0, NEVER laps 1,024!) */
#ifdef __AVR__
    uint8_t sreg = SREG;
    cli();
    uint16_t rp = g_audio_rpos;
    SREG = sreg;
#else
    uint16_t rp = g_audio_rpos;
#endif
    for (uint16_t i = 0; i < 640; i++) {
        g_audio_ring[(rp + i) & AUDIO_RING_MASK] = 128;
    }
    g_audio_wpos = (rp + 640) & AUDIO_RING_MASK;
}

uint8_t stream_player_f0_prep_spi(StreamPlayer *pl, SpiRamRing *ring) {
    g_f0_staged_bytes = 0;
    g_f0_staged_sync = 0;

    if (ring->count < 6) {
        pl->underruns++;
        pl->state = PLAYER_REBUFFER;
        push_silence_field();
        return 0;
    }

    uint8_t hdr[6];
    spiram_ring_peek(ring, hdr, 6);
    if (hdr[0] != TICK_MAGIC) {
        pl->state = PLAYER_ERROR;
        push_silence_field();
        return 0;
    }

    uint8_t  flags = hdr[1];
    uint16_t alen  = (uint16_t)hdr[2] | ((uint16_t)hdr[3] << 8);
    uint16_t vlen  = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);

    if (flags & FLAG_EOS) {
        spiram_ring_skip(ring, 6);
        pl->state = PLAYER_EOS;
        push_silence_field();
        return 0;
    }

    uint32_t total_need = 6UL + (uint32_t)alen + (uint32_t)vlen;
    if (ring->count < total_need) {
        pl->underruns++;
        pl->state = PLAYER_REBUFFER;
        push_silence_field();
        return 0;
    }

    spiram_ring_skip(ring, 6);
    uint8_t  has_sync = (flags & FLAG_ADPCM_SYNC) ? 1 : 0;
    uint16_t sync_hdr = has_sync ? 3 : 0;
    uint16_t audio_data_bytes = (alen >= sync_hdr) ? (alen - sync_hdr) : 0;
    uint16_t first_half = (audio_data_bytes + 1) / 2;
    uint16_t second_half = audio_data_bytes - first_half;
    uint16_t take = first_half + sync_hdr;

    if (take <= sizeof(g_blk_tmp)) {
        spiram_ring_read(ring, g_blk_tmp, take);
        g_f0_staged_bytes = take;
        g_f0_staged_sync = has_sync;
    } else {
        adpcm_avr_decode_from_spiram(&pl->adpcm, ring, take, has_sync, g_audio_ring, &g_audio_wpos);
    }

    pl->pending_audio_bytes = second_half;
    pl->pending_video_bytes = vlen;
    pl->pending_flags = flags;
    pl->field_in_tick = 1;
    return (g_f0_staged_bytes > 0) ? 1 : 0;
}

static void guard_audio_ring_phase(void) {
#ifdef __AVR__
    uint8_t sreg = SREG;
    cli();
    uint16_t rp = g_audio_rpos;
    SREG = sreg;
#else
    uint16_t rp = g_audio_rpos;
#endif
    uint16_t wp = g_audio_wpos;
    uint16_t lead = (wp - rp) & AUDIO_RING_MASK;
    /* Keep write pointer safely 200..760 samples ahead inside 1,024-sample ring.
     * Prevents audio from ever getting stuck in a crackling read/write overlap rut! */
    if (lead < 200u || lead > 760u) {
        uint8_t last = g_audio_ring[(wp - 1u) & AUDIO_RING_MASK];
        uint16_t target_wp = (rp + 512u) & AUDIO_RING_MASK;
        if (lead < 200u) {
            while (wp != target_wp) {
                g_audio_ring[wp] = last;
                wp = (wp + 1u) & AUDIO_RING_MASK;
            }
        } else {
            wp = target_wp;
        }
        g_audio_wpos = wp;
    }
}

void stream_player_f0_decode_sram(StreamPlayer *pl) {
    if (g_f0_staged_bytes == 0) return;
    guard_audio_ring_phase();
    adpcm_avr_decode_from_mem(
        &pl->adpcm, g_blk_tmp, g_f0_staged_bytes, g_f0_staged_sync, g_audio_ring, &g_audio_wpos
    );
    g_f0_staged_bytes = 0;
}

void stream_player_vblank_step(StreamPlayer *pl, SpiRamRing *ring) {
    if (pl->state == PLAYER_EOS || pl->state == PLAYER_ERROR || pl->state == PLAYER_PAUSED) {
        push_silence_field();
        return;
    }

    if (pl->state == PLAYER_PREBUFFER || pl->state == PLAYER_REBUFFER) {
        push_silence_field();
        uint32_t target = stream_player_rebuffer_target(pl);
        /* Drain cleanly to EOS if stream already ended and no new bytes arrive for 2.5s */
        if (ring->count >= target || (pl->stall_fields >= 150 && ring->count >= 6)) {
            resync_audio_ring_leadin();
            pl->state = PLAYER_PLAYING;
            pl->stall_fields = 0;
        }
        return;
    }

    /* PLAYER_PLAYING */
    if (pl->field_in_tick == 0) {
        /* Finish second half of split 160x88 keyframe (rows 11..21) before starting next tick */
        if (pl->kf_half_pending) {
            copy_kf_rows_from_ring(ring, BLOCKS_Y / 2, BLOCKS_Y - (BLOCKS_Y / 2));
            pl->kf_half_pending = 0;
        }

        if (ring->count < 6) {
            pl->underruns++;
            pl->state = PLAYER_REBUFFER;
            push_silence_field();
            return;
        }

        uint8_t hdr[6];
        spiram_ring_peek(ring, hdr, 6);

        if (hdr[0] != TICK_MAGIC) {
            pl->state = PLAYER_ERROR;
            push_silence_field();
            return;
        }

        uint8_t  flags = hdr[1];
        uint16_t alen  = (uint16_t)hdr[2] | ((uint16_t)hdr[3] << 8);
        uint16_t vlen  = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);

        if (flags & FLAG_EOS) {
            spiram_ring_skip(ring, 6);
            pl->state = PLAYER_EOS;
            push_silence_field();
            return;
        }

        uint32_t total_need = 6UL + (uint32_t)alen + (uint32_t)vlen;
        if (ring->count < total_need) {
            pl->underruns++;
            pl->state = PLAYER_REBUFFER;
            push_silence_field();
            return;
        }

        /* Consume header */
        spiram_ring_skip(ring, 6);

        uint8_t has_sync = (flags & FLAG_ADPCM_SYNC) ? 1 : 0;
        uint16_t sync_hdr = has_sync ? 3 : 0;
        uint16_t audio_data_bytes = (alen >= sync_hdr) ? (alen - sync_hdr) : 0;
        uint16_t first_half = (audio_data_bytes + 1) / 2;
        uint16_t second_half = audio_data_bytes - first_half;

        /* Field 0: decode first half of audio (sync header + 131 B -> 262 samples) */
        guard_audio_ring_phase();
        adpcm_avr_decode_from_spiram(
            &pl->adpcm, ring, first_half + sync_hdr, has_sync, g_audio_ring, &g_audio_wpos
        );

        pl->pending_audio_bytes = second_half;
        pl->pending_video_bytes = vlen;
        pl->pending_flags = flags;
        pl->field_in_tick = 1;
    } else {
        /* Field 1: decode second half of audio (131 B -> 262 samples), then apply video! */
        adpcm_avr_decode_from_spiram(
            &pl->adpcm, ring, pl->pending_audio_bytes, 0, g_audio_ring, &g_audio_wpos
        );
        apply_video_from_spiram(
            pl, ring, (uint8_t)(pl->pending_flags & VTYPE_MASK), pl->pending_video_bytes
        );

        pl->pending_audio_bytes = 0;
        pl->pending_video_bytes = 0;
        pl->field_in_tick = 0;
        pl->ticks_decoded++;
    }
}
