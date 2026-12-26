/*
 * stream_decoder.c - Per-row Dual-Mode 192x144 (4x4) / 224x144 (8x4) SPI-RAM-backed CCC
 *                    framebuffer, Compact Delta + Global Pan decoder, and dynamic audio
 *                    (15.7 kHz / 7.87 kHz 2x-interpolated / Silence) AvTick decoder.
 *
 * Framebuffer (6,912 B = 36 rows x 192 B uniform stride) lives at SPIRAM_FB_BASE (0x1E000):
 *   - Mode 0 row (g_row_mode[by] == 0): 48 blocks (192x4 px) = 96B fg/bg + 48B pat_hi + 48B pat_lo
 *   - Mode 1 row (g_row_mode[by] == 1): 28 blocks (224x4 px) = 56B fg/bg + 4x28B pat_r0..3 (+24B pad)
 */
#include "stream_decoder.h"
#include <string.h>
#ifdef __AVR__
#include <avr/interrupt.h>
#else
volatile uint8_t g_row_mode[BLOCKS_Y];
#endif

uint8_t ccc_row_buf[2][ROW_BYTES];

volatile uint8_t  g_audio_ring[AUDIO_RING_SIZE];
volatile uint16_t g_audio_rpos = 0;
volatile uint16_t g_audio_wpos = 0;

/* VBLANK scratch buffers (192 + 192 = 384 B total; saved 216 B by dropping g_delta_mask!) */
static uint8_t  g_row_tmp[ROW_BYTES];
static uint8_t  g_blk_tmp[ROW_BYTES];
static uint16_t g_f0_staged_bytes = 0;
static uint8_t  g_f0_staged_sync  = 0;
static uint8_t  g_f0_staged_atype = ATYPE_ADPCM4_15734;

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
static inline void fb_wait_safe(void) {
    for (;;) {
        uint8_t sreg = SREG;
        cli();
        uint16_t sl = g_scanline;
        SREG = sreg;
        if (sl < 34u || sl >= 192u) return;
    }
}

void fb_write_row(uint8_t by, const uint8_t *row192) {
    if (by >= BLOCKS_Y) return;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_wr16((uint16_t)by * ROW_BYTES);
    for (uint8_t i = 0; i < ROW_BYTES; i++) spi_tx_fast(row192[i]);
    fb_cs_high();
}

void fb_read_row(uint8_t by, uint8_t *row192) {
    if (by >= BLOCKS_Y) return;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_rd16((uint16_t)by * ROW_BYTES);
    for (uint8_t i = 0; i < ROW_BYTES; i++) row192[i] = spi_rx_fast();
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
    uint16_t base = (uint16_t)by * ROW_BYTES; /* Uniform 192 B/row stride! */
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

/* Ultra-fast inline ring->FB row copy into uniform 192 B/row stride (168 B wire for Mode 1,
 * 192 B wire for Mode 0) so 18-row keyframe halves finish cleanly inside ONE VBLANK! */
static void copy_kf_rows_from_ring(
    SpiRamRing *ring,
    uint8_t start_by,
    uint8_t nrows,
    const uint8_t *row_modes
) {
    for (uint8_t r = 0; r < nrows; r++) {
        uint8_t by = (uint8_t)(start_by + r);
        uint8_t rbytes = row_modes[by] ? HIRES_ROW_BYTES : ROW_BYTES;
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
        fb_begin_wr16((uint16_t)by * ROW_BYTES);
        for (uint8_t i = 0; i < rbytes; i++) spi_tx_fast(g_row_tmp[i]);
        fb_cs_high();
    }
}
#else
void fb_write_row(uint8_t by, const uint8_t *row192) {
    if (by >= BLOCKS_Y) return;
    spiram_raw_write(SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES, row192, ROW_BYTES);
}

void fb_read_row(uint8_t by, uint8_t *row192) {
    if (by >= BLOCKS_Y) return;
    spiram_raw_read(SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES, row192, ROW_BYTES);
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
    uint32_t base = SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES;
    uint8_t fg_bg[2] = { fg, bg };
    spiram_raw_write(base + (uint32_t)bx * 2u, fg_bg, 2);
    spiram_raw_write(base + 56u + bx, &r0, 1);
    spiram_raw_write(base + 84u + bx, &r1, 1);
    spiram_raw_write(base + 112u + bx, &r2, 1);
    spiram_raw_write(base + 140u + bx, &r3, 1);
}

static void copy_kf_rows_from_ring(
    SpiRamRing *ring,
    uint8_t start_by,
    uint8_t nrows,
    const uint8_t *row_modes
) {
    for (uint8_t r = 0; r < nrows; r++) {
        uint8_t by = (uint8_t)(start_by + r);
        uint8_t rbytes = row_modes[by] ? HIRES_ROW_BYTES : ROW_BYTES;
        spiram_ring_read(ring, g_row_tmp, rbytes);
        if (rbytes < ROW_BYTES) memset(g_row_tmp + rbytes, 0, ROW_BYTES - rbytes);
        fb_write_row(by, g_row_tmp);
    }
}
#endif

static void unpack_row_modes(const uint8_t mask5[ROW_MODE_MASK_BYTES], volatile uint8_t *dst) {
    for (uint8_t by = 0; by < BLOCKS_Y; by++) {
        dst[by] = (mask5[by >> 3] & (uint8_t)(1u << (by & 7u))) ? 1u : 0u;
    }
}

void fb_clear(uint8_t bg_col) {
    for (uint8_t bx = 0; bx < BLOCKS_X; bx++) {
        g_row_tmp[bx * 2u + 0] = bg_col;
        g_row_tmp[bx * 2u + 1] = bg_col;
    }
    memset(g_row_tmp + 2u * BLOCKS_X, 0, 2u * BLOCKS_X);
    for (uint8_t by = 0; by < BLOCKS_Y; by++) {
        g_row_mode[by] = 0;
        fb_write_row(by, g_row_tmp);
    }
}

/* Write one 88-byte (22 Mode-0 blocks) inline mini-thumbnail row at block cols 2..23 */
void fb_write_mini_row(uint8_t by, const uint8_t *row88) {
    if (by >= BLOCKS_Y) return;
    g_row_mode[by] = 0;
    uint32_t base = SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES;
    spiram_raw_write(base + 4u,         row88,      44u);
    spiram_raw_write(base + 96u  + 2u,  row88 + 44u, 22u);
    spiram_raw_write(base + 144u + 2u,  row88 + 66u, 22u);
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
    pl->pan_half_pending = 0;
    pl->pan_dx = 0;
    pl->pan_dy = 0;
    pl->pan_dflags = 0;
    pl->pan_vlen_rem = 0;
    for (uint8_t i = 0; i < BLOCKS_Y; i++) {
        g_row_mode[i] = 0;
        pl->kf_row_modes[i] = 0;
    }
    pl->pending_audio_bytes = 0;
    pl->pending_video_bytes = 0;
    pl->pending_flags = 0;
    pl->ticks_decoded = 0;
    pl->underruns = 0;
    pl->stall_fields = 0;
}

/* Shift one 192 B row buffer horizontally by dx blocks (-4..+4) according to its mode.
 * Positive dx shifts content RIGHT (dst[x] = src[x - dx]); negative shifts LEFT. */
static void shift_row_horiz(uint8_t *row, uint8_t hires, int8_t dx) {
    if (dx == 0) return;
    if (!hires) {
        int8_t adx = (dx < 0) ? (int8_t)(-dx) : dx;
        if (adx >= BLOCKS_X) return;
        uint8_t cnt = (uint8_t)(BLOCKS_X - adx);
        if (dx > 0) {
            memmove(row + (uint8_t)(adx * 2u),      row,            (uint8_t)(cnt * 2u));
            memmove(row + 96u + (uint8_t)adx,       row + 96u,      cnt);
            memmove(row + 144u + (uint8_t)adx,      row + 144u,     cnt);
        } else {
            memmove(row,            row + (uint8_t)(adx * 2u),      (uint8_t)(cnt * 2u));
            memmove(row + 96u,      row + 96u + (uint8_t)adx,       cnt);
            memmove(row + 144u,     row + 144u + (uint8_t)adx,      cnt);
        }
    } else {
        int8_t adx = (dx < 0) ? (int8_t)(-dx) : dx;
        if (adx >= HIRES_BLOCKS_X) return;
        uint8_t cnt = (uint8_t)(HIRES_BLOCKS_X - adx);
        if (dx > 0) {
            memmove(row + (uint8_t)(adx * 2u),      row,            (uint8_t)(cnt * 2u));
            memmove(row + 56u  + (uint8_t)adx,      row + 56u,      cnt);
            memmove(row + 84u  + (uint8_t)adx,      row + 84u,      cnt);
            memmove(row + 112u + (uint8_t)adx,      row + 112u,     cnt);
            memmove(row + 140u + (uint8_t)adx,      row + 140u,     cnt);
        } else {
            memmove(row,            row + (uint8_t)(adx * 2u),      (uint8_t)(cnt * 2u));
            memmove(row + 56u,      row + 56u  + (uint8_t)adx,      cnt);
            memmove(row + 84u,      row + 84u  + (uint8_t)adx,      cnt);
            memmove(row + 112u,     row + 112u + (uint8_t)adx,      cnt);
            memmove(row + 140u,     row + 140u + (uint8_t)adx,      cnt);
        }
    }
}

/* Global integer block-pan (dx, dy in -4..+4): shifts existing SPI RAM FB + g_row_mode[].
 * Positive dy shifts content DOWN (dst_row = src_row + dy); negative shifts UP. */
/* Global integer block-pan (dx, dy in -4..+4) split into two <=18-row halves so
 * each half fits cleanly inside ONE VBLANK (100% real-time 30 Hz speed, zero stalls!). */
static void fb_apply_pan_half(int8_t dx, int8_t dy, uint8_t half) {
    if (dx == 0 && dy == 0) return;
    if (dy > 0) {
        /* Shift DOWN: copy bottom-up (half 0 = rows 35..18, half 1 = rows 17..dy) */
        int8_t start = (half == 0) ? (int8_t)(BLOCKS_Y - 1) : (int8_t)(BLOCKS_Y / 2 - 1);
        int8_t end   = (half == 0) ? (int8_t)(BLOCKS_Y / 2) : dy;
        if (end < dy) end = dy;
        for (int8_t dst = start; dst >= end; dst--) {
            uint8_t src = (uint8_t)(dst - dy);
            uint8_t m = g_row_mode[src];
            fb_read_row(src, g_row_tmp);
            if (dx != 0) shift_row_horiz(g_row_tmp, m, dx);
            g_row_mode[(uint8_t)dst] = m;
            fb_write_row((uint8_t)dst, g_row_tmp);
        }
    } else if (dy < 0) {
        /* Shift UP: copy top-down (half 0 = rows 0..17, half 1 = rows 18..35-|dy|) */
        uint8_t lim = (uint8_t)(BLOCKS_Y - (uint8_t)(-dy));
        uint8_t start = (half == 0) ? 0u : (uint8_t)(BLOCKS_Y / 2);
        uint8_t end   = (half == 0) ? (uint8_t)(BLOCKS_Y / 2) : lim;
        if (end > lim) end = lim;
        for (uint8_t dst = start; dst < end; dst++) {
            uint8_t src = (uint8_t)(dst + (uint8_t)(-dy));
            uint8_t m = g_row_mode[src];
            fb_read_row(src, g_row_tmp);
            if (dx != 0) shift_row_horiz(g_row_tmp, m, dx);
            g_row_mode[dst] = m;
            fb_write_row(dst, g_row_tmp);
        }
    } else {
        /* Horizontal-only pan: half 0 = rows 0..17, half 1 = rows 18..35 */
        uint8_t start = (half == 0) ? 0u : (uint8_t)(BLOCKS_Y / 2);
        uint8_t end   = (half == 0) ? (uint8_t)(BLOCKS_Y / 2) : BLOCKS_Y;
        for (uint8_t by = start; by < end; by++) {
            fb_read_row(by, g_row_tmp);
            shift_row_horiz(g_row_tmp, g_row_mode[by], dx);
            fb_write_row(by, g_row_tmp);
        }
    }
}

/* Zero-read contiguous SPI RAM plane writers for VTYPE_DELTA_COMPACT!
 * Eliminates the 384 B read-modify-write per touched row (~12x less SPI traffic!),
 * so even 250-block deltas finish in ~20 scanlines inside ONE VBLANK at 100.0% speed. */
static void fb_write_solid_run(uint8_t by, uint8_t bx, uint8_t cnt, uint8_t hires, uint8_t col) {
    if (cnt == 0 || by >= BLOCKS_Y) return;
#ifdef __AVR__
    uint16_t base = (uint16_t)by * ROW_BYTES;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_wr16((uint16_t)(base + (uint16_t)bx * 2u));
    for (uint8_t i = 0; i < cnt; i++) { spi_tx_fast(col); spi_tx_fast(col); }
    fb_cs_high();
    if (!hires) {
        fb_begin_wr16((uint16_t)(base + 96u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(0);
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 144u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(0);
        fb_cs_high();
    } else {
        fb_begin_wr16((uint16_t)(base + 56u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(0);
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 84u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(0);
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 112u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(0);
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 140u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(0);
        fb_cs_high();
    }
#else
    for (uint8_t i = 0; i < cnt; i++) {
        if (!hires) fb_set_block((uint8_t)(bx + i), by, col, col, 0, 0);
        else        fb_set_block_hires((uint8_t)(bx + i), by, col, col, 0, 0, 0, 0);
    }
#endif
}

static void fb_write_color_only(uint8_t by, uint8_t bx, uint8_t fg, uint8_t bg) {
    if (by >= BLOCKS_Y) return;
#ifdef __AVR__
    uint16_t base = (uint16_t)by * ROW_BYTES;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    fb_begin_wr16((uint16_t)(base + (uint16_t)bx * 2u));
    spi_tx_fast(fg);
    spi_tx_fast(bg);
    fb_cs_high();
#else
    uint32_t base = SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES;
    uint8_t c[2] = { fg, bg };
    spiram_raw_write(base + (uint32_t)bx * 2u, c, 2);
#endif
}

static void fb_write_pat_only(uint8_t by, uint8_t bx, uint8_t hires, const uint8_t *p) {
    if (by >= BLOCKS_Y) return;
#ifdef __AVR__
    uint16_t base = (uint16_t)by * ROW_BYTES;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    if (!hires) {
        fb_begin_wr16((uint16_t)(base + 96u + bx));  spi_tx_fast(p[0]); fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 144u + bx)); spi_tx_fast(p[1]); fb_cs_high();
    } else {
        fb_begin_wr16((uint16_t)(base + 56u + bx));  spi_tx_fast(p[0]); fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 84u + bx));  spi_tx_fast(p[1]); fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 112u + bx)); spi_tx_fast(p[2]); fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 140u + bx)); spi_tx_fast(p[3]); fb_cs_high();
    }
#else
    uint32_t base = SPIRAM_FB_BASE + (uint32_t)by * ROW_BYTES;
    if (!hires) {
        spiram_raw_write(base + 96u + bx,  &p[0], 1);
        spiram_raw_write(base + 144u + bx, &p[1], 1);
    } else {
        spiram_raw_write(base + 56u + bx,  &p[0], 1);
        spiram_raw_write(base + 84u + bx,  &p[1], 1);
        spiram_raw_write(base + 112u + bx, &p[2], 1);
        spiram_raw_write(base + 140u + bx, &p[3], 1);
    }
#endif
}

static void fb_write_full_run(uint8_t by, uint8_t bx, uint8_t cnt, uint8_t hires, const uint8_t *buf) {
    if (cnt == 0 || by >= BLOCKS_Y) return;
#ifdef __AVR__
    uint16_t base = (uint16_t)by * ROW_BYTES;
    fb_wait_safe();
    (void)SPSR; (void)SPDR;
    if (!hires) {
        fb_begin_wr16((uint16_t)(base + (uint16_t)bx * 2u));
        for (uint8_t i = 0; i < cnt; i++) {
            const uint8_t *d = buf + (uint16_t)i * 4u;
            spi_tx_fast(d[0]); spi_tx_fast(d[1]);
        }
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 96u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(buf[(uint16_t)i * 4u + 2u]);
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 144u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(buf[(uint16_t)i * 4u + 3u]);
        fb_cs_high();
    } else {
        fb_begin_wr16((uint16_t)(base + (uint16_t)bx * 2u));
        for (uint8_t i = 0; i < cnt; i++) {
            const uint8_t *d = buf + (uint16_t)i * 6u;
            spi_tx_fast(d[0]); spi_tx_fast(d[1]);
        }
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 56u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(buf[(uint16_t)i * 6u + 2u]);
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 84u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(buf[(uint16_t)i * 6u + 3u]);
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 112u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(buf[(uint16_t)i * 6u + 4u]);
        fb_cs_high();
        fb_begin_wr16((uint16_t)(base + 140u + bx));
        for (uint8_t i = 0; i < cnt; i++) spi_tx_fast(buf[(uint16_t)i * 6u + 5u]);
        fb_cs_high();
    }
#else
    for (uint8_t i = 0; i < cnt; i++) {
        if (!hires) {
            const uint8_t *d = buf + (uint16_t)i * 4u;
            fb_set_block((uint8_t)(bx + i), by, d[0], d[1], d[2], d[3]);
        } else {
            const uint8_t *d = buf + (uint16_t)i * 6u;
            fb_set_block_hires((uint8_t)(bx + i), by, d[0], d[1], d[2], d[3], d[4], d[5]);
        }
    }
#endif
}

static void cur_advance(uint8_t *by_io, uint8_t *bx_io, uint16_t skip) {
    uint8_t by = *by_io;
    uint8_t bx = *bx_io;
    while (skip > 0 && by < BLOCKS_Y) {
        uint8_t rw = g_row_mode[by] ? HIRES_BLOCKS_X : BLOCKS_X;
        uint8_t rem = (uint8_t)(rw - bx);
        if (skip < rem) {
            bx = (uint8_t)(bx + skip);
            break;
        }
        skip -= rem;
        by++;
        bx = 0;
    }
    *by_io = by;
    *bx_io = bx;
}

/* Fast 144 B SRAM-buffered reader over SpiRamRing (reuses g_blk_tmp during Field 1).
 * Turns ~320 tiny 1-byte SPI transactions (~52 scanlines) into ~6 bulk refills (~11 scanlines)! */
typedef struct {
    SpiRamRing *ring;
    uint16_t    rem_ring;
    uint8_t     pos;
    uint8_t     len;
} DeltaBuf;

static void dbuf_init(DeltaBuf *db, SpiRamRing *ring, uint16_t total_len) {
    db->ring = ring;
    db->rem_ring = total_len;
    db->pos = 0;
    db->len = 0;
}

static inline uint16_t dbuf_avail_total(const DeltaBuf *db) {
    return (uint16_t)(db->len - db->pos) + db->rem_ring;
}

static uint8_t dbuf_refill(DeltaBuf *db) {
    if (db->rem_ring == 0) return 0;
    uint8_t take = (db->rem_ring > sizeof(g_blk_tmp)) ? (uint8_t)sizeof(g_blk_tmp) : (uint8_t)db->rem_ring;
    spiram_ring_read(db->ring, g_blk_tmp, take);
    db->rem_ring -= take;
    db->pos = 0;
    db->len = take;
    return 1;
}

static inline uint8_t dbuf_u8(DeltaBuf *db, uint8_t *out) {
    if (db->pos >= db->len) {
        if (!dbuf_refill(db)) return 0;
    }
    *out = g_blk_tmp[db->pos++];
    return 1;
}

static uint8_t dbuf_read(DeltaBuf *db, uint8_t *dst, uint16_t n) {
    if (dbuf_avail_total(db) < n) return 0;
    while (n > 0) {
        if (db->pos >= db->len) {
            if (!dbuf_refill(db)) return 0;
        }
        uint8_t avail = (uint8_t)(db->len - db->pos);
        uint16_t take = (n < avail) ? n : avail;
        memcpy(dst, &g_blk_tmp[db->pos], take);
        db->pos = (uint8_t)(db->pos + take);
        dst += take;
        n -= take;
    }
    return 1;
}

static void dbuf_flush_rem(DeltaBuf *db) {
    if (db->rem_ring > 0) {
        spiram_ring_skip(db->ring, db->rem_ring);
        db->rem_ring = 0;
    }
    db->pos = db->len;
}

static void apply_compact_delta_ops(SpiRamRing *ring, uint8_t dflags, uint16_t vlen_rem) {
    DeltaBuf db;
    dbuf_init(&db, ring, vlen_rem);

    if (dflags & DELTA_FLAG_ROW_MODES) {
        uint8_t mask5[ROW_MODE_MASK_BYTES];
        if (!dbuf_read(&db, mask5, ROW_MODE_MASK_BYTES)) {
            dbuf_flush_rem(&db);
            return;
        }
        unpack_row_modes(mask5, g_row_mode);
    }

    uint8_t by = 0, bx = 0;
    uint8_t op = 0;

    while (dbuf_u8(&db, &op)) {
        if (op < 0x80u) {
            /* 1-byte skip: 1..128 blocks */
            cur_advance(&by, &bx, (uint16_t)op + 1u);
        } else if (op <= 0x9Fu) {
            /* Solid run: 1..32 blocks of 1 color (zero-read contiguous plane write!) */
            uint8_t col = 0;
            if (!dbuf_u8(&db, &col)) break;
            uint8_t cnt = (uint8_t)((op - 0x80u) + 1u);
            while (cnt > 0 && by < BLOCKS_Y) {
                uint8_t hires = g_row_mode[by];
                uint8_t rw = hires ? HIRES_BLOCKS_X : BLOCKS_X;
                uint8_t take = (uint8_t)(rw - bx);
                if (take > cnt) take = cnt;
                fb_write_solid_run(by, bx, take, hires, col);
                cnt = (uint8_t)(cnt - take);
                cur_advance(&by, &bx, take);
            }
        } else if (op == 0xA0u) {
            /* Color-only update (+2 B fg, bg; keeps existing pattern!) */
            uint8_t c[2];
            if (!dbuf_read(&db, c, 2u)) break;
            if (by < BLOCKS_Y) {
                fb_write_color_only(by, bx, c[0], c[1]);
                cur_advance(&by, &bx, 1u);
            }
        } else if (op == 0xA1u) {
            /* Pattern-only update (+2 B Mode 0 or +4 B Mode 1; keeps existing fg, bg!) */
            uint8_t hires = (by < BLOCKS_Y) ? g_row_mode[by] : 0u;
            uint8_t need = hires ? 4u : 2u;
            uint8_t p[4];
            if (!dbuf_read(&db, p, need)) break;
            if (by < BLOCKS_Y) {
                fb_write_pat_only(by, bx, hires, p);
                cur_advance(&by, &bx, 1u);
            }
        } else if (op <= 0xBFu) {
            /* Full block run: 1..30 consecutive full blocks (zero-copy fast path from g_blk_tmp!) */
            uint8_t cnt = (uint8_t)((op - 0xA2u) + 1u);
            while (cnt > 0 && by < BLOCKS_Y) {
                uint8_t hires = g_row_mode[by];
                uint8_t rw = hires ? HIRES_BLOCKS_X : BLOCKS_X;
                uint8_t bsz = hires ? 6u : 4u;
                uint8_t take = (uint8_t)(rw - bx);
                if (take > cnt) take = cnt;
                uint16_t nbytes = (uint16_t)take * bsz;
                uint8_t avail = (uint8_t)(db.len - db.pos);
                if (nbytes <= avail) {
                    fb_write_full_run(by, bx, take, hires, &g_blk_tmp[db.pos]);
                    db.pos = (uint8_t)(db.pos + (uint8_t)nbytes);
                } else {
                    if (!dbuf_read(&db, g_row_tmp, nbytes)) { cnt = 0; break; }
                    fb_write_full_run(by, bx, take, hires, g_row_tmp);
                }
                cnt = (uint8_t)(cnt - take);
                cur_advance(&by, &bx, take);
            }
        } else if (op <= 0xE3u) {
            /* Direct row jump: 0xC0..0xE3 -> row 0..35, bx = 0 */
            by = (uint8_t)(op - 0xC0u);
            bx = 0;
        } else {
            break;
        }
    }

    dbuf_flush_rem(&db);
}

static void apply_compact_delta(StreamPlayer *pl, SpiRamRing *ring, uint16_t vlen) {
    if (vlen < 1) return;
    uint8_t dflags = 0;
    spiram_ring_read(ring, &dflags, 1);
    uint16_t rem = (uint16_t)(vlen - 1u);

    if (dflags & DELTA_FLAG_PAN) {
        if (rem < 1) return;
        uint8_t pan_xy = 0;
        spiram_ring_read(ring, &pan_xy, 1);
        rem--;
        int8_t dx = (int8_t)((int8_t)(pan_xy << 4) >> 4);
        int8_t dy = (int8_t)((int8_t)pan_xy >> 4);
        if (dx != 0 || dy != 0) {
            /* Split 36-row pan cleanly across 2 VBLANKs (18 + 18 rows) with CMD_HOLD! */
            fb_apply_pan_half(dx, dy, 0);
            pl->pan_dx = dx;
            pl->pan_dy = dy;
            pl->pan_dflags = dflags;
            pl->pan_vlen_rem = rem;
            pl->pan_half_pending = 1;
            return;
        }
    }

    apply_compact_delta_ops(ring, dflags, rem);
}

static void apply_video_from_spiram(StreamPlayer *pl, SpiRamRing *ring, uint8_t vtype, uint16_t vlen) {
    if (vtype == VTYPE_SKIP || vlen == 0) {
        if (vlen > 0) spiram_ring_skip(ring, vlen);
        return;
    }

    if (vtype == VTYPE_KEYFRAME) {
        uint8_t has_rm = (pl->pending_flags & FLAG_ROW_MODES) ? 1u : 0u;
        uint16_t expected = 0;
        if (has_rm) {
            if (vlen < ROW_MODE_MASK_BYTES) {
                spiram_ring_skip(ring, vlen);
                return;
            }
            uint8_t mask5[ROW_MODE_MASK_BYTES];
            spiram_ring_read(ring, mask5, ROW_MODE_MASK_BYTES);
            for (uint8_t by = 0; by < BLOCKS_Y; by++) {
                uint8_t m = (mask5[by >> 3] & (uint8_t)(1u << (by & 7u))) ? 1u : 0u;
                pl->kf_row_modes[by] = m;
                expected += m ? HIRES_ROW_BYTES : ROW_BYTES;
            }
            if ((uint16_t)(ROW_MODE_MASK_BYTES + expected) != vlen) {
                spiram_ring_skip(ring, (uint16_t)(vlen - ROW_MODE_MASK_BYTES));
                return;
            }
        } else {
            uint8_t hires = (pl->pending_flags & FLAG_MODE_HIRES) ? 1u : 0u;
            expected = hires ? HIRES_KEYFRAME_BYTES : KEYFRAME_BYTES;
            if (vlen != expected) {
                spiram_ring_skip(ring, vlen);
                return;
            }
            for (uint8_t by = 0; by < BLOCKS_Y; by++) pl->kf_row_modes[by] = hires;
        }
        /* Split 36-row keyframe cleanly across 2 VBLANK fields (18 + 18 rows) with CMD_HOLD.
         * Commit g_row_mode[0..17] immediately so rows 0..17 match their new SPI RAM layout! */
        copy_kf_rows_from_ring(ring, 0, BLOCKS_Y / 2, pl->kf_row_modes);
        for (uint8_t i = 0; i < BLOCKS_Y / 2; i++) g_row_mode[i] = pl->kf_row_modes[i];
        pl->kf_half_pending = 1;
        return;
    }

    if (vtype == VTYPE_DELTA_COMPACT) {
        apply_compact_delta(pl, ring, vlen);
        return;
    }

    if (vtype == VTYPE_DELTA_LIST) {
        uint8_t hires = (pl->pending_flags & FLAG_MODE_HIRES) ? 1u : 0u;
        uint16_t count = spiram_ring_read_u16le(ring);
        uint16_t consumed = 2;
        if (hires) {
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
        } else {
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
        if (pl->kf_half_pending || pl->pan_half_pending) {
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

/* Self-healing AvTick resync if a rare WAN/Wi-Fi UDP packet drops on Stream 1:
 * scans up to 256 B/field for a double-verified TICK_MAGIC boundary (current + next tick).
 * Returns 1 if synced cleanly onto a valid tick, 0 if more scanning/buffering needed. */
static uint8_t spiram_ring_resync_tick(SpiRamRing *ring) {
    uint16_t budget = 512u;
    while (budget-- && ring->count >= 12u) {
        uint8_t hdr[6];
        spiram_ring_peek(ring, hdr, 6);
        if (hdr[0] == TICK_MAGIC) {
            uint8_t flags = hdr[1];
            uint16_t alen = (uint16_t)hdr[2] | ((uint16_t)hdr[3] << 8);
            uint16_t vlen = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);
            if ((flags & FLAG_EOS) && alen == 0u && vlen == 0u) return 1u;
            uint32_t span = 6UL + (uint32_t)alen + (uint32_t)vlen;
            if (alen <= 280u && vlen <= 7000u && span + 2UL <= ring->count) {
                uint32_t next_pos = spiram_ring_advance(ring->read_tail, span);
                spiram_seq_read_begin(next_pos);
                uint8_t nm = spiram_read_byte_fast();
                spiram_seq_end();
                if (nm == TICK_MAGIC) return 1u;
            }
        }
        spiram_ring_skip(ring, 1);
    }
    return 0u;
}

static inline uint8_t tick_hdr_valid(const uint8_t hdr[6]) {
    if (hdr[0] != TICK_MAGIC) return 0u;
    uint8_t flags = hdr[1];
    uint16_t alen = (uint16_t)hdr[2] | ((uint16_t)hdr[3] << 8);
    uint16_t vlen = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);
    if (flags & FLAG_EOS) return (alen == 0u && vlen == 0u) ? 1u : 0u;
    return (alen <= 280u && vlen <= 7000u) ? 1u : 0u;
}

uint8_t stream_player_f0_prep_spi(StreamPlayer *pl, SpiRamRing *ring) {
    g_f0_staged_bytes = 0;
    g_f0_staged_sync = 0;
    g_f0_staged_atype = ATYPE_ADPCM4_15734;

    if (ring->count < 6) {
        pl->underruns++;
        pl->state = PLAYER_REBUFFER;
        push_silence_field();
        return 0;
    }

    uint8_t hdr[6];
    spiram_ring_peek(ring, hdr, 6);
    if (!tick_hdr_valid(hdr)) {
        if (hdr[0] == TICK_MAGIC) spiram_ring_skip(ring, 1);
        if (!spiram_ring_resync_tick(ring)) {
            if (ring->count < 16u) {
                pl->underruns++;
                pl->state = PLAYER_REBUFFER;
            }
            push_silence_field();
            return 0;
        }
        spiram_ring_peek(ring, hdr, 6);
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
    uint8_t atype = (uint8_t)((flags & ATYPE_MASK) >> ATYPE_SHIFT);
    g_f0_staged_atype = atype;

    if (atype == ATYPE_SILENCE) {
        if (alen > 0) spiram_ring_skip(ring, alen);
        pl->pending_audio_bytes = 0;
        pl->pending_video_bytes = vlen;
        pl->pending_flags = flags;
        pl->field_in_tick = 1;
        g_f0_staged_bytes = 1; /* signal f0_decode_sram to emit silence field */
        return 1;
    }

    uint8_t  has_sync = (flags & FLAG_ADPCM_SYNC) ? 1 : 0;
    uint16_t sync_hdr = has_sync ? 3 : 0;
    uint16_t audio_data_bytes = (alen >= sync_hdr) ? (alen - sync_hdr) : 0;
    uint16_t first_half = (audio_data_bytes + 1) / 2;
    uint16_t second_half = audio_data_bytes - first_half;
    uint16_t take = first_half + sync_hdr;
    uint8_t  half_rate = (atype == ATYPE_ADPCM4_7867) ? 1u : 0u;

    if (take <= sizeof(g_blk_tmp)) {
        spiram_ring_read(ring, g_blk_tmp, take);
        g_f0_staged_bytes = take;
        g_f0_staged_sync = has_sync;
    } else {
        adpcm_avr_decode_from_spiram_ex(
            &pl->adpcm, ring, take, has_sync, half_rate, g_audio_ring, &g_audio_wpos
        );
    }

    pl->pending_audio_bytes = second_half;
    pl->pending_video_bytes = vlen;
    pl->pending_flags = flags;
    pl->field_in_tick = 1;
    return (g_f0_staged_bytes > 0) ? 1 : 0;
}

void stream_player_f0_decode_sram(StreamPlayer *pl) {
    if (g_f0_staged_bytes == 0) return;
    guard_audio_ring_phase();
    if (g_f0_staged_atype == ATYPE_SILENCE) {
        push_silence_field();
        pl->adpcm.prev_u8 = 128;
    } else {
        uint8_t half_rate = (g_f0_staged_atype == ATYPE_ADPCM4_7867) ? 1u : 0u;
        adpcm_avr_decode_from_mem_ex(
            &pl->adpcm, g_blk_tmp, g_f0_staged_bytes, g_f0_staged_sync, half_rate,
            g_audio_ring, &g_audio_wpos
        );
    }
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
        /* Finish second half of split keyframe (rows 18..35) and commit their row modes! */
        if (pl->kf_half_pending) {
            copy_kf_rows_from_ring(ring, BLOCKS_Y / 2, BLOCKS_Y - (BLOCKS_Y / 2), pl->kf_row_modes);
            for (uint8_t i = BLOCKS_Y / 2; i < BLOCKS_Y; i++) g_row_mode[i] = pl->kf_row_modes[i];
            pl->kf_half_pending = 0;
        }
        /* Finish second half of split global pan + residual compact delta ops! */
        if (pl->pan_half_pending) {
            fb_apply_pan_half(pl->pan_dx, pl->pan_dy, 1);
            apply_compact_delta_ops(ring, pl->pan_dflags, pl->pan_vlen_rem);
            pl->pan_half_pending = 0;
        }

        if (ring->count < 6) {
            pl->underruns++;
            pl->state = PLAYER_REBUFFER;
            push_silence_field();
            return;
        }

        uint8_t hdr[6];
        spiram_ring_peek(ring, hdr, 6);

        if (!tick_hdr_valid(hdr)) {
            if (hdr[0] == TICK_MAGIC) spiram_ring_skip(ring, 1);
            if (!spiram_ring_resync_tick(ring)) {
                if (ring->count < 16u) {
                    pl->underruns++;
                    pl->state = PLAYER_REBUFFER;
                }
                push_silence_field();
                return;
            }
            spiram_ring_peek(ring, hdr, 6);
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
        uint8_t atype = (uint8_t)((flags & ATYPE_MASK) >> ATYPE_SHIFT);
        guard_audio_ring_phase();

        if (atype == ATYPE_SILENCE) {
            if (alen > 0) spiram_ring_skip(ring, alen);
            push_silence_field();
            pl->adpcm.prev_u8 = 128;
            pl->pending_audio_bytes = 0;
        } else {
            uint8_t  has_sync = (flags & FLAG_ADPCM_SYNC) ? 1 : 0;
            uint16_t sync_hdr = has_sync ? 3 : 0;
            uint16_t audio_data_bytes = (alen >= sync_hdr) ? (alen - sync_hdr) : 0;
            uint16_t first_half = (audio_data_bytes + 1) / 2;
            uint16_t second_half = audio_data_bytes - first_half;
            uint8_t  half_rate = (atype == ATYPE_ADPCM4_7867) ? 1u : 0u;
            adpcm_avr_decode_from_spiram_ex(
                &pl->adpcm, ring, first_half + sync_hdr, has_sync, half_rate,
                g_audio_ring, &g_audio_wpos
            );
            pl->pending_audio_bytes = second_half;
        }

        pl->pending_video_bytes = vlen;
        pl->pending_flags = flags;
        pl->field_in_tick = 1;
    } else {
        uint8_t atype = (uint8_t)((pl->pending_flags & ATYPE_MASK) >> ATYPE_SHIFT);
        if (atype == ATYPE_SILENCE) {
            push_silence_field();
            pl->adpcm.prev_u8 = 128;
        } else {
            uint8_t half_rate = (atype == ATYPE_ADPCM4_7867) ? 1u : 0u;
            adpcm_avr_decode_from_spiram_ex(
                &pl->adpcm, ring, pl->pending_audio_bytes, 0, half_rate,
                g_audio_ring, &g_audio_wpos
            );
        }
        apply_video_from_spiram(
            pl, ring, (uint8_t)(pl->pending_flags & VTYPE_MASK), pl->pending_video_bytes
        );

        pl->pending_audio_bytes = 0;
        pl->pending_video_bytes = 0;
        pl->field_in_tick = 0;
        pl->ticks_decoded++;
    }
}
