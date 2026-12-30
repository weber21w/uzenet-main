/*
 * stream_decoder.c - Dual-mode 192x144 (4x4) / 224x144 (8x4) SPI-RAM-backed CCC
 *                    framebuffer & AvTick decoder with self-healing audio phase guard.
 *
 * Framebuffer (<=6,912 B) lives at SPIRAM_FB_BASE (0x1E000) in 128 KiB 23LC1024 SPI RAM.
 *   - Mode 0 (Color 4x4):   48x36 = 1,728 blocks, 192 B/row, 6,912 B KF, 216 B mask
 *   - Mode 1 (Hi-Res 8x4):  28x36 = 1,008 blocks, 168 B/row, 6,048 B KF, 126 B mask
 * Mode switches occur atomically on keyframes (FLAG_MODE_HIRES = 0x20).
 */
#include "stream_decoder.h"
#include <string.h>
#ifdef __AVR__
#include <avr/interrupt.h>
#else
volatile uint8_t g_video_mode = 0;
#endif

uint8_t ccc_row_buf[2][ROW_BYTES];

volatile uint8_t  g_audio_ring[AUDIO_RING_SIZE];
volatile uint16_t g_audio_rpos = 0;
volatile uint16_t g_audio_wpos = 0;

/* VBLANK scratch buffers (216 + 192 + 192 = 600 B total) */
static uint8_t  g_delta_mask[MASK_BYTES]; /* 216 B (Mode 0) or 126 B (Mode 1) */
static uint8_t  g_row_tmp[ROW_BYTES];     /* 192 B (Mode 0) or 168 B (Mode 1) */
static uint8_t  g_blk_tmp[ROW_BYTES];     /* 192 B (>= 48*4 and >= 28*6 = 168) */
static uint16_t g_f0_staged_bytes = 0;
static uint8_t  g_f0_staged_sync  = 0;

#ifdef __AVR__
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
/* Fast 17-bit FB access (SPIRAM_FB_BASE = 0x1E000 -> high byte is ALWAYS 0x01!) */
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
extern volatile uint8_t  g_video_spi_enable;
static inline void fb_wait_safe(void) {
    if (!g_video_spi_enable) return;
    for (;;) {
        uint8_t sreg = SREG;
        cli();
        uint16_t sl = g_scanline;
        SREG = sreg;
        if (sl < 37u || sl >= 192u) return;
    }
}

static void fb_write_row_len(uint8_t by, const uint8_t *row, uint8_t row_bytes) {
    if (by >= BLOCKS_Y) return;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_wr16((uint16_t)by * (uint16_t)row_bytes);
    for (uint8_t i = 0; i < row_bytes; i++) spi_tx_fast(row[i]);
    fb_cs_high();
}

static void fb_read_row_len(uint8_t by, uint8_t *row, uint8_t row_bytes) {
    if (by >= BLOCKS_Y) return;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_rd16((uint16_t)by * (uint16_t)row_bytes);
    for (uint8_t i = 0; i < row_bytes; i++) row[i] = spi_rx_fast();
    fb_cs_high();
}

void fb_write_row(uint8_t by, const uint8_t *row192) {
    fb_write_row_len(by, row192, ROW_BYTES);
}

void fb_read_row(uint8_t by, uint8_t *row192) {
    fb_read_row_len(by, row192, ROW_BYTES);
}

void fb_write_row_m1(uint8_t by, const uint8_t *row168) {
    fb_write_row_len(by, row168, HIRES_ROW_BYTES);
}

void fb_get_block(uint8_t bx, uint8_t by, uint8_t *fg, uint8_t *bg, uint8_t *hi, uint8_t *lo) {
    uint16_t base = (uint16_t)by * ROW_BYTES;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_rd16((uint16_t)(base + (uint16_t)bx * 2u));
    *fg = spi_rx_fast();
    *bg = spi_rx_fast();
    fb_cs_high();

    fb_begin_rd16((uint16_t)(base + (2u * BLOCKS_X) + bx));
    *hi = spi_rx_fast();
    fb_cs_high();

    fb_begin_rd16((uint16_t)(base + (3u * BLOCKS_X) + bx));
    *lo = spi_rx_fast();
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

static void fb_set_block_hires(
    uint8_t bx, uint8_t by,
    uint8_t fg, uint8_t bg,
    uint8_t r0, uint8_t r1, uint8_t r2, uint8_t r3
) {
    uint16_t base = (uint16_t)by * HIRES_ROW_BYTES;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_wr16((uint16_t)(base + (uint16_t)bx * 2u));
    spi_tx_fast(fg);
    spi_tx_fast(bg);
    fb_cs_high();

    fb_begin_wr16((uint16_t)(base + 56u + bx));
    spi_tx_fast(r0);
    fb_cs_high();

    fb_begin_wr16((uint16_t)(base + 84u + bx));
    spi_tx_fast(r1);
    fb_cs_high();

    fb_begin_wr16((uint16_t)(base + 112u + bx));
    spi_tx_fast(r2);
    fb_cs_high();

    fb_begin_wr16((uint16_t)(base + 140u + bx));
    spi_tx_fast(r3);
    fb_cs_high();
}

void fb_set_block_m1(uint8_t bx, uint8_t by, uint8_t fg, uint8_t bg,
                     uint8_t r0, uint8_t r1, uint8_t r2, uint8_t r3) {
    fb_set_block_hires(bx, by, fg, bg, r0, r1, r2, r3);
}

void fb_clear_m1(uint8_t bg_col) {
    for (uint8_t i = 0; i < HIRES_BLOCKS_X; i++) {
        g_row_tmp[i * 2u + 0] = bg_col;
        g_row_tmp[i * 2u + 1] = bg_col;
    }
    memset(&g_row_tmp[56], 0, 112);
    for (uint8_t by = 0; by < BLOCKS_Y; by++) {
        fb_write_row_m1(by, g_row_tmp);
    }
}

/* Ultra-fast inline ring->FB row copy (~38 cyc/byte) so 18-row keyframe halves
 * finish well inside ONE VBLANK with zero audio glitches! */
static void copy_kf_rows_from_ring(SpiRamRing *ring, uint8_t start_by, uint8_t nrows, uint8_t hires) {
    uint8_t rbytes = hires ? HIRES_ROW_BYTES : ROW_BYTES;
    for (uint8_t r = 0; r < nrows; r++) {
        uint32_t rt = ring->read_tail;
        uint32_t first = SPIRAM_SIZE - rt;
        fb_wait_safe();
        (void)SPSR; (void)SPDR;
        if ((uint32_t)rbytes <= first) {
            fb_cs_low();
            spi_tx_fast(SPIRAM_CMD_READ);
            spi_tx_fast((uint8_t)(rt >> 16));
            spi_tx_fast((uint8_t)(rt >> 8));
            spi_tx_fast((uint8_t)(rt & 0xFFu));
            for (uint8_t i = 0; i < rbytes; i++) g_row_tmp[i] = spi_rx_fast();
            fb_cs_high();
        } else {
            uint8_t n1 = (uint8_t)first;
            fb_cs_low();
            spi_tx_fast(SPIRAM_CMD_READ);
            spi_tx_fast((uint8_t)(rt >> 16));
            spi_tx_fast((uint8_t)(rt >> 8));
            spi_tx_fast((uint8_t)(rt & 0xFFu));
            for (uint8_t i = 0; i < n1; i++) g_row_tmp[i] = spi_rx_fast();
            fb_cs_high();

            fb_cs_low();
            spi_tx_fast(SPIRAM_CMD_READ);
            spi_tx_fast(0); spi_tx_fast(0); spi_tx_fast(0);
            for (uint8_t i = n1; i < rbytes; i++) g_row_tmp[i] = spi_rx_fast();
            fb_cs_high();
        }
        ring->read_tail = spiram_ring_advance(rt, rbytes);
        ring->count -= rbytes;

        fb_wait_safe();
        (void)SPSR; (void)SPDR;
        fb_begin_wr16((uint16_t)(start_by + r) * (uint16_t)rbytes);
        for (uint8_t i = 0; i < rbytes; i++) spi_tx_fast(g_row_tmp[i]);
        fb_cs_high();
    }
}
#else
static void fb_write_row_len(uint8_t by, const uint8_t *row, uint8_t row_bytes) {
    if (by >= BLOCKS_Y) return;
    spiram_raw_write(SPIRAM_FB_BASE + (uint32_t)by * row_bytes, row, row_bytes);
}

static void fb_read_row_len(uint8_t by, uint8_t *row, uint8_t row_bytes) {
    if (by >= BLOCKS_Y) return;
    spiram_raw_read(SPIRAM_FB_BASE + (uint32_t)by * row_bytes, row, row_bytes);
}

void fb_write_row(uint8_t by, const uint8_t *row192) {
    fb_write_row_len(by, row192, ROW_BYTES);
}

void fb_read_row(uint8_t by, uint8_t *row192) {
    fb_read_row_len(by, row192, ROW_BYTES);
}

void fb_write_row_m1(uint8_t by, const uint8_t *row168) {
    fb_write_row_len(by, row168, HIRES_ROW_BYTES);
}

void fb_get_block(uint8_t bx, uint8_t by, uint8_t *fg, uint8_t *bg, uint8_t *hi, uint8_t *lo) {
    uint16_t base = (uint16_t)by * ROW_BYTES;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_rd16((uint16_t)(base + (uint16_t)bx * 2u));
    *fg = spi_rx_fast();
    *bg = spi_rx_fast();
    fb_cs_high();

    fb_begin_rd16((uint16_t)(base + (2u * BLOCKS_X) + bx));
    *hi = spi_rx_fast();
    fb_cs_high();

    fb_begin_rd16((uint16_t)(base + (3u * BLOCKS_X) + bx));
    *lo = spi_rx_fast();
    fb_cs_high();
}

void fb_set_block(uint8_t bx, uint8_t by, uint8_t fg, uint8_t bg, uint8_t hi, uint8_t lo) {
    uint32_t base = SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES;
    uint8_t fg_bg[2] = { fg, bg };
    spiram_raw_write(base + (uint32_t)bx * 2u, fg_bg, 2);
    spiram_raw_write(base + (2u * BLOCKS_X) + bx, &hi, 1);
    spiram_raw_write(base + (3u * BLOCKS_X) + bx, &lo, 1);
}

static void fb_set_block_hires(
    uint8_t bx, uint8_t by,
    uint8_t fg, uint8_t bg,
    uint8_t r0, uint8_t r1, uint8_t r2, uint8_t r3
) {
    uint32_t base = SPIRAM_FB_BASE + (uint32_t)by * HIRES_ROW_BYTES;
    uint8_t fg_bg[2] = { fg, bg };
    spiram_raw_write(base + (uint32_t)bx * 2u, fg_bg, 2);
    spiram_raw_write(base + 56u + bx, &r0, 1);
    spiram_raw_write(base + 84u + bx, &r1, 1);
    spiram_raw_write(base + 112u + bx, &r2, 1);
    spiram_raw_write(base + 140u + bx, &r3, 1);
}

static void copy_kf_rows_from_ring(SpiRamRing *ring, uint8_t start_by, uint8_t nrows, uint8_t hires) {
    uint8_t rbytes = hires ? HIRES_ROW_BYTES : ROW_BYTES;
    for (uint8_t r = 0; r < nrows; r++) {
        spiram_ring_read(ring, g_row_tmp, rbytes);
        fb_write_row_len((uint8_t)(start_by + r), g_row_tmp, rbytes);
    }
}
#endif

void fb_clear(uint8_t bg_col) {
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        g_row_tmp[bx * 2u + 0] = bg_col; /* plain fg = bg */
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
    pl->kf_hires = 0;
    pl->active_hires = 0;
    g_video_mode = 0;
    pl->pending_audio_bytes = 0;
    pl->pending_video_bytes = 0;
    pl->pending_flags = 0;
    pl->ticks_decoded = 0;
    pl->underruns = 0;
    pl->stall_fields = 0;
}

static void apply_video_from_spiram(StreamPlayer *pl, SpiRamRing *ring, uint8_t vtype, uint16_t vlen) {
    if (vtype == VTYPE_SKIP || vlen == 0) {
        if (vlen > 0) spiram_ring_skip(ring, vlen);
        return;
    }

    uint8_t hires = (pl->pending_flags & FLAG_MODE_HIRES) ? 1u : 0u;

    if (vtype == VTYPE_KEYFRAME) {
        uint16_t expected = hires ? HIRES_KEYFRAME_BYTES : KEYFRAME_BYTES;
        if (vlen != expected) {
            spiram_ring_skip(ring, vlen);
            return;
        }
        /* Split 36-row keyframe cleanly across 2 VBLANK fields (18 + 18 rows) with CMD_HOLD */
        pl->kf_hires = hires;
        copy_kf_rows_from_ring(ring, 0, BLOCKS_Y / 2, hires);
        pl->kf_half_pending = 1;
        return;
    }

    if (hires) {
        /* ==================== Mode 1 (224x144 8x4, 6 B/block) ==================== */
        if (vtype == VTYPE_DELTA_LIST) {
            uint16_t count = spiram_ring_read_u16le(ring);
            uint16_t consumed = 2;
            for (uint16_t i = 0; i < count; i++) {
                uint8_t rec[8];
                spiram_ring_read(ring, rec, 8);
                consumed += 8;
                uint16_t idx = (uint16_t)rec[0] | ((uint16_t)rec[1] << 8);
                if (idx < HIRES_NUM_BLOCKS) {
                    uint8_t by = (uint8_t)(idx / HIRES_BLOCKS_X);
                    uint8_t bx = (uint8_t)(idx - (uint16_t)by * HIRES_BLOCKS_X);
                    fb_set_block_hires(bx, by, rec[2], rec[3], rec[4], rec[5], rec[6], rec[7]);
                }
            }
            if (vlen > consumed) spiram_ring_skip(ring, (uint16_t)(vlen - consumed));
            return;
        }

        if (vtype == VTYPE_DELTA_MASK) {
            if (vlen < HIRES_MASK_BYTES) {
                spiram_ring_skip(ring, vlen);
                return;
            }
            spiram_ring_read(ring, g_delta_mask, HIRES_MASK_BYTES);
            uint16_t consumed = HIRES_MASK_BYTES;

            /* 28 blocks per row == 3.5 mask bytes/row (7 bytes per 2 rows) */
            for (uint8_t by = 0; by < BLOCKS_Y; by++) {
                uint8_t pair_off = (uint8_t)((by >> 1) * 7u);
                uint8_t rm[4];
                if ((by & 1u) == 0u) {
                    rm[0] = g_delta_mask[pair_off + 0];
                    rm[1] = g_delta_mask[pair_off + 1];
                    rm[2] = g_delta_mask[pair_off + 2];
                    rm[3] = (uint8_t)(g_delta_mask[pair_off + 3] & 0x0Fu);
                } else {
                    rm[0] = (uint8_t)((g_delta_mask[pair_off + 3] >> 4) | (g_delta_mask[pair_off + 4] << 4));
                    rm[1] = (uint8_t)((g_delta_mask[pair_off + 4] >> 4) | (g_delta_mask[pair_off + 5] << 4));
                    rm[2] = (uint8_t)((g_delta_mask[pair_off + 5] >> 4) | (g_delta_mask[pair_off + 6] << 4));
                    rm[3] = (uint8_t)(g_delta_mask[pair_off + 6] >> 4);
                }
                if ((rm[0] | rm[1] | rm[2] | rm[3]) == 0u) continue;

                uint8_t row_dirty = 0;
                for (uint8_t b = 0; b < 4; b++) {
                    uint8_t m = rm[b];
                    while (m) { row_dirty += (m & 1u); m >>= 1; }
                }

                uint16_t nbytes = (uint16_t)row_dirty * 6u;
                spiram_ring_read(ring, g_blk_tmp, nbytes);
                consumed += nbytes;

                if (row_dirty >= 10) {
                    fb_read_row_len(by, g_row_tmp, HIRES_ROW_BYTES);
                    uint8_t src_off = 0;
                    uint8_t bx = 0;
                    for (uint8_t b = 0; b < 4; b++) {
                        uint8_t m = rm[b];
                        uint8_t nbits = (b == 3) ? 4u : 8u;
                        for (uint8_t bit = 0; bit < nbits; bit++) {
                            if (m & 1u) {
                                g_row_tmp[bx * 2u + 0] = g_blk_tmp[src_off + 0];
                                g_row_tmp[bx * 2u + 1] = g_blk_tmp[src_off + 1];
                                g_row_tmp[56u  + bx]   = g_blk_tmp[src_off + 2];
                                g_row_tmp[84u  + bx]   = g_blk_tmp[src_off + 3];
                                g_row_tmp[112u + bx]   = g_blk_tmp[src_off + 4];
                                g_row_tmp[140u + bx]   = g_blk_tmp[src_off + 5];
                                src_off += 6;
                            }
                            m >>= 1;
                            bx++;
                        }
                    }
                    fb_write_row_len(by, g_row_tmp, HIRES_ROW_BYTES);
                } else {
                    uint8_t src_off = 0;
                    uint8_t bx = 0;
                    for (uint8_t b = 0; b < 4; b++) {
                        uint8_t m = rm[b];
                        uint8_t nbits = (b == 3) ? 4u : 8u;
                        if (m == 0u) { bx += nbits; continue; }
                        for (uint8_t bit = 0; bit < nbits; bit++) {
                            if (m & 1u) {
                                fb_set_block_hires(
                                    bx, by,
                                    g_blk_tmp[src_off + 0], g_blk_tmp[src_off + 1],
                                    g_blk_tmp[src_off + 2], g_blk_tmp[src_off + 3],
                                    g_blk_tmp[src_off + 4], g_blk_tmp[src_off + 5]
                                );
                                src_off += 6;
                            }
                            m >>= 1;
                            bx++;
                        }
                    }
                }
            }
            if (vlen > consumed) spiram_ring_skip(ring, (uint16_t)(vlen - consumed));
        }
        return;
    }

    /* ==================== Mode 0 (192x144 4x4, 4 B/block) ==================== */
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

        /* 48 blocks per row == EXACTLY 6 mask bytes per row! */
        for (uint8_t by = 0; by < BLOCKS_Y; by++) {
            const uint8_t *rm = &g_delta_mask[(uint16_t)by * 6u];
            if ((rm[0] | rm[1] | rm[2] | rm[3] | rm[4] | rm[5]) == 0u) continue;

            uint8_t row_dirty = 0;
            for (uint8_t b = 0; b < 6; b++) {
                uint8_t m = rm[b];
                while (m) { row_dirty += (m & 1u); m >>= 1; }
            }

            uint16_t nbytes = (uint16_t)row_dirty * 4u;
            spiram_ring_read(ring, g_blk_tmp, nbytes);
            consumed += nbytes;

            if (row_dirty >= 14) {
                fb_read_row(by, g_row_tmp);
                uint8_t src_off = 0;
                uint8_t bx = 0;
                for (uint8_t b = 0; b < 6; b++) {
                    uint8_t m = rm[b];
                    for (uint8_t bit = 0; bit < 8; bit++) {
                        if (m & 1u) {
                            g_row_tmp[bx * 2u + 0]        = g_blk_tmp[src_off + 0];
                            g_row_tmp[bx * 2u + 1]        = g_blk_tmp[src_off + 1];
                            g_row_tmp[2u * BLOCKS_X + bx] = g_blk_tmp[src_off + 2];
                            g_row_tmp[3u * BLOCKS_X + bx] = g_blk_tmp[src_off + 3];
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
                for (uint8_t b = 0; b < 6; b++) {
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
        if (pl->kf_half_pending) {
            return CMD_HOLD;
        }
        if (pl->field_in_tick == 1) {
            uint8_t vtype = (uint8_t)(pl->pending_flags & VTYPE_MASK);
            if (vtype == VTYPE_KEYFRAME) {
                return CMD_HOLD;
            }
            return CMD_BURST_512;
        }
        return CMD_BURST_640;
    }
    if (pl->state == PLAYER_PAUSED) {
        return CMD_BURST_640;
    }
    return CMD_HOLD;
}

static void resync_audio_ring_leadin(void) {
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
        if (ring->count >= target || (pl->stall_fields >= 150 && ring->count >= 6)) {
            resync_audio_ring_leadin();
            pl->state = PLAYER_PLAYING;
            pl->stall_fields = 0;
        }
        return;
    }

    /* PLAYER_PLAYING */
    if (pl->field_in_tick == 0) {
        /* Finish second half of split keyframe (rows 18..35) and atomically flip video mode! */
        if (pl->kf_half_pending) {
            copy_kf_rows_from_ring(ring, BLOCKS_Y / 2, BLOCKS_Y - (BLOCKS_Y / 2), pl->kf_hires);
            pl->active_hires = pl->kf_hires;
            g_video_mode = pl->kf_hires;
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

        spiram_ring_skip(ring, 6);

        uint8_t has_sync = (flags & FLAG_ADPCM_SYNC) ? 1 : 0;
        uint16_t sync_hdr = has_sync ? 3 : 0;
        uint16_t audio_data_bytes = (alen >= sync_hdr) ? (alen - sync_hdr) : 0;
        uint16_t first_half = (audio_data_bytes + 1) / 2;
        uint16_t second_half = audio_data_bytes - first_half;

        guard_audio_ring_phase();
        adpcm_avr_decode_from_spiram(
            &pl->adpcm, ring, first_half + sync_hdr, has_sync, g_audio_ring, &g_audio_wpos
        );

        pl->pending_audio_bytes = second_half;
        pl->pending_video_bytes = vlen;
        pl->pending_flags = flags;
        pl->field_in_tick = 1;
    } else {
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
