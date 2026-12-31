#ifndef UN_COPROC_AVR_H
#define UN_COPROC_AVR_H

#include <stddef.h>
#include <stdint.h>
#include "../include/uzenet_coproc.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#include "un_pa7.h"
#endif

/* Set to 1 to use a 256-byte PROGMEM CRC-8/MAXIM lookup table (~9 cyc/byte, 0 B SRAM). */
#ifndef UCP_AVR_RUN4
#define UCP_AVR_RUN4 0 /* 1: ucp_avr_decode_fb_lines also decodes RUN4 / DIRTY_RUN4 */
#endif
#ifndef UCP_AVR_CRC8_FAST
#define UCP_AVR_CRC8_FAST 0
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Zero-Heap ATmega644 Client Helpers for the UzeNet Coprocessor Protocol
 *
 * Streams 0xA5 frames byte-by-byte (optional NO_CRC), decodes RLE/DIRTY_XOR
 * and 4x4 BTC4 bitmaps in place, drives PA7/GPIO0 modes safely, and drains
 * MMIO register-delta logs straight into the Uzebox 4-channel mixer.
 * ========================================================================= */

typedef void (*ucp_avr_put_fn_t)(void *user, uint8_t byte);
typedef void (*ucp_avr_mmio_cb_t)(void *user, uint16_t addr, uint8_t val);

/* CRC-8/MAXIM (reflected poly 0x8C, init 0x00) — matches uzenet_coproc.c */
#if UCP_AVR_CRC8_FAST
static const uint8_t ucp_avr_crc8_lut[256]
#ifdef __AVR__
    PROGMEM
#endif
    = {
    0x00u, 0x5Eu, 0xBCu, 0xE2u, 0x61u, 0x3Fu, 0xDDu, 0x83u, 0xC2u, 0x9Cu, 0x7Eu, 0x20u, 0xA3u, 0xFDu, 0x1Fu, 0x41u,
    0x9Du, 0xC3u, 0x21u, 0x7Fu, 0xFCu, 0xA2u, 0x40u, 0x1Eu, 0x5Fu, 0x01u, 0xE3u, 0xBDu, 0x3Eu, 0x60u, 0x82u, 0xDCu,
    0x23u, 0x7Du, 0x9Fu, 0xC1u, 0x42u, 0x1Cu, 0xFEu, 0xA0u, 0xE1u, 0xBFu, 0x5Du, 0x03u, 0x80u, 0xDEu, 0x3Cu, 0x62u,
    0xBEu, 0xE0u, 0x02u, 0x5Cu, 0xDFu, 0x81u, 0x63u, 0x3Du, 0x7Cu, 0x22u, 0xC0u, 0x9Eu, 0x1Du, 0x43u, 0xA1u, 0xFFu,
    0x46u, 0x18u, 0xFAu, 0xA4u, 0x27u, 0x79u, 0x9Bu, 0xC5u, 0x84u, 0xDAu, 0x38u, 0x66u, 0xE5u, 0xBBu, 0x59u, 0x07u,
    0xDBu, 0x85u, 0x67u, 0x39u, 0xBAu, 0xE4u, 0x06u, 0x58u, 0x19u, 0x47u, 0xA5u, 0xFBu, 0x78u, 0x26u, 0xC4u, 0x9Au,
    0x65u, 0x3Bu, 0xD9u, 0x87u, 0x04u, 0x5Au, 0xB8u, 0xE6u, 0xA7u, 0xF9u, 0x1Bu, 0x45u, 0xC6u, 0x98u, 0x7Au, 0x24u,
    0xF8u, 0xA6u, 0x44u, 0x1Au, 0x99u, 0xC7u, 0x25u, 0x7Bu, 0x3Au, 0x64u, 0x86u, 0xD8u, 0x5Bu, 0x05u, 0xE7u, 0xB9u,
    0x8Cu, 0xD2u, 0x30u, 0x6Eu, 0xEDu, 0xB3u, 0x51u, 0x0Fu, 0x4Eu, 0x10u, 0xF2u, 0xACu, 0x2Fu, 0x71u, 0x93u, 0xCDu,
    0x11u, 0x4Fu, 0xADu, 0xF3u, 0x70u, 0x2Eu, 0xCCu, 0x92u, 0xD3u, 0x8Du, 0x6Fu, 0x31u, 0xB2u, 0xECu, 0x0Eu, 0x50u,
    0xAFu, 0xF1u, 0x13u, 0x4Du, 0xCEu, 0x90u, 0x72u, 0x2Cu, 0x6Du, 0x33u, 0xD1u, 0x8Fu, 0x0Cu, 0x52u, 0xB0u, 0xEEu,
    0x32u, 0x6Cu, 0x8Eu, 0xD0u, 0x53u, 0x0Du, 0xEFu, 0xB1u, 0xF0u, 0xAEu, 0x4Cu, 0x12u, 0x91u, 0xCFu, 0x2Du, 0x73u,
    0xCAu, 0x94u, 0x76u, 0x28u, 0xABu, 0xF5u, 0x17u, 0x49u, 0x08u, 0x56u, 0xB4u, 0xEAu, 0x69u, 0x37u, 0xD5u, 0x8Bu,
    0x57u, 0x09u, 0xEBu, 0xB5u, 0x36u, 0x68u, 0x8Au, 0xD4u, 0x95u, 0xCBu, 0x29u, 0x77u, 0xF4u, 0xAAu, 0x48u, 0x16u,
    0xE9u, 0xB7u, 0x55u, 0x0Bu, 0x88u, 0xD6u, 0x34u, 0x6Au, 0x2Bu, 0x75u, 0x97u, 0xC9u, 0x4Au, 0x14u, 0xF6u, 0xA8u,
    0x74u, 0x2Au, 0xC8u, 0x96u, 0x15u, 0x4Bu, 0xA9u, 0xF7u, 0xB6u, 0xE8u, 0x0Au, 0x54u, 0xD7u, 0x89u, 0x6Bu, 0x35u
};
static inline uint8_t ucp_avr_crc8_update(uint8_t crc, uint8_t byte) {
    uint8_t idx = (uint8_t)(crc ^ byte);
#ifdef __AVR__
    return pgm_read_byte(&ucp_avr_crc8_lut[idx]);
#else
    return ucp_avr_crc8_lut[idx];
#endif
}
#else
static inline uint8_t ucp_avr_crc8_update(uint8_t crc, uint8_t byte) {
    crc ^= byte;
    for (uint8_t i = 0; i < 8u; i++) {
        crc = (crc & 1u) ? (uint8_t)((crc >> 1) ^ 0x8Cu) : (uint8_t)(crc >> 1);
    }
    return crc;
}
#endif

/* Stream a 3-byte short frame [0xA6, op, len_u8, payload...] (implicitly NO_CRC). */
static inline void ucp_avr_tx_short(uint8_t opcode, const void *payload, uint8_t len,
                                    ucp_avr_put_fn_t put_fn, void *user) {
    put_fn(user, COPROC_SYNC_SHORT);
    put_fn(user, opcode);
    put_fn(user, len);
    const uint8_t *p = (const uint8_t *)payload;
    for (uint8_t i = 0; i < len; i++) {
        put_fn(user, p[i]);
    }
}

/* Stream a framed command without allocating a temporary TX buffer. */
static inline void ucp_avr_tx_frame(uint8_t opcode, uint8_t seq, uint8_t flags,
                                    const void *payload, uint16_t len,
                                    ucp_avr_put_fn_t put_fn, void *user) {
    uint8_t hdr[COPROC_HDR_SIZE];
    hdr[0] = COPROC_SYNC_MAGIC;
    hdr[1] = opcode;
    hdr[2] = seq;
    hdr[3] = flags;
    hdr[4] = (uint8_t)(len & 0xFFu);
    hdr[5] = (uint8_t)(len >> 8);
    uint8_t crc = 0;
    for (uint8_t i = 0; i < COPROC_HDR_SIZE; i++) {
        if (!(flags & COPROC_FLAG_NO_CRC)) crc = ucp_avr_crc8_update(crc, hdr[i]);
        put_fn(user, hdr[i]);
    }
    const uint8_t *p = (const uint8_t *)payload;
    for (uint16_t i = 0; i < len; i++) {
        if (!(flags & COPROC_FLAG_NO_CRC)) crc = ucp_avr_crc8_update(crc, p[i]);
        put_fn(user, p[i]);
    }
    if (!(flags & COPROC_FLAG_NO_CRC)) put_fn(user, crc);
}

/* Binary Coprocessor entry probe (replaces AT+COPROC): sends a CRC-8-verified
 * COPROC_CMD_PING frame with optional baud/arena/borrow_net parameters.
 * Expect COPROC_RSP_PONG (0x81) at the current baud before switching UART baud. */
static inline void ucp_avr_tx_open(uint8_t seq, uint32_t baud, uint16_t arena_bytes,
                                   uint8_t open_flags, ucp_avr_put_fn_t put_fn, void *user) {
    coproc_cmd_ping_open_t op;
    op.baud = baud;
    op.arena_bytes = arena_bytes;
    op.flags = open_flags;
    op.reserved = 0u;
    ucp_avr_tx_frame(COPROC_CMD_PING, seq, 0u, &op, (uint16_t)sizeof(op), put_fn, user);
}

/* Caller-buffered streaming RX parser (fits whatever SRAM budget the game has). */
typedef struct {
    uint8_t     *buf;
    uint16_t     cap;
    uint16_t     pos;
    uint16_t     expected;
    coproc_hdr_t hdr;
} ucp_avr_rx_t;

static inline void ucp_avr_rx_init(ucp_avr_rx_t *rx, uint8_t *buf, uint16_t cap) {
    rx->buf = buf;
    rx->cap = cap;
    rx->pos = 0;
    rx->expected = 0;
}

static inline void ucp_avr_rx_reset(ucp_avr_rx_t *rx) {
    rx->pos = 0;
    rx->expected = 0;
}

static inline uint8_t *ucp_avr_rx_payload(ucp_avr_rx_t *rx) {
    return rx->buf + COPROC_HDR_SIZE;
}

/* Returns 1 when a complete valid packet is ready in rx->hdr / ucp_avr_rx_payload(rx). */
static inline int ucp_avr_rx_feed(ucp_avr_rx_t *rx, uint8_t byte) {
    if (!rx->buf || rx->cap < COPROC_HDR_SIZE) return 0;
    if (rx->pos == 0) {
        if (byte == COPROC_SYNC_MAGIC) {
            rx->buf[0] = byte;
            rx->pos = 1;
            rx->expected = COPROC_HDR_SIZE;
        } else if (byte == COPROC_SYNC_SHORT) {
            rx->buf[0] = byte;
            rx->pos = 1;
            rx->expected = COPROC_SHORT_HDR_SIZE;
        }
        return 0;
    }
    if (rx->pos >= rx->cap) {
        ucp_avr_rx_reset(rx);
        if (byte == COPROC_SYNC_MAGIC) {
            rx->buf[0] = byte; rx->pos = 1; rx->expected = COPROC_HDR_SIZE;
        } else if (byte == COPROC_SYNC_SHORT) {
            rx->buf[0] = byte; rx->pos = 1; rx->expected = COPROC_SHORT_HDR_SIZE;
        }
        return 0;
    }
    rx->buf[rx->pos++] = byte;
    if (rx->buf[0] == COPROC_SYNC_SHORT && rx->pos == COPROC_SHORT_HDR_SIZE &&
        rx->expected == COPROC_SHORT_HDR_SIZE) {
        uint16_t plen = rx->buf[2];
        uint32_t need = (uint32_t)COPROC_HDR_SIZE + plen;
        if (need > rx->cap) {
            ucp_avr_rx_reset(rx);
            return 0;
        }
        rx->hdr.magic  = COPROC_SYNC_SHORT;
        rx->hdr.opcode = rx->buf[1];
        rx->hdr.seq    = 0u;
        rx->hdr.flags  = COPROC_FLAG_NO_CRC;
        rx->hdr.length = plen;
        /* Match uzenet_coproc.c: payload starts at rx->buf + COPROC_HDR_SIZE. */
        rx->pos = COPROC_HDR_SIZE;
        rx->expected = (uint16_t)need;
        if (rx->pos < rx->expected) return 0;
    } else if (rx->buf[0] == COPROC_SYNC_MAGIC && rx->pos == COPROC_HDR_SIZE) {
        rx->hdr.magic  = rx->buf[0];
        rx->hdr.opcode = rx->buf[1];
        rx->hdr.seq    = rx->buf[2];
        rx->hdr.flags  = rx->buf[3];
        rx->hdr.length = (uint16_t)rx->buf[4] | (uint16_t)((uint16_t)rx->buf[5] << 8);
        uint16_t ftr = (rx->hdr.flags & COPROC_FLAG_NO_CRC) ? 0u : COPROC_FTR_SIZE;
        uint32_t need = (uint32_t)COPROC_HDR_SIZE + rx->hdr.length + ftr;
        if (rx->hdr.length > COPROC_MAX_PAYLOAD || need > rx->cap) {
            ucp_avr_rx_reset(rx);
            return 0;
        }
        rx->expected = (uint16_t)need;
        if (rx->pos < rx->expected) return 0;
    }
    if (rx->expected && rx->pos >= rx->expected) {
        int ok = 1;
        if (!(rx->hdr.flags & COPROC_FLAG_NO_CRC)) {
            uint8_t crc = 0;
            uint16_t body = (uint16_t)(COPROC_HDR_SIZE + rx->hdr.length);
            for (uint16_t i = 0; i < body; i++) crc = ucp_avr_crc8_update(crc, rx->buf[i]);
            ok = (crc == rx->buf[body]);
        }
        if (ok) {
            rx->pos = 0;
            rx->expected = 0;
            return 1;
        }
        /* CRC mismatch: resync on next sync magic inside buffered bytes */
        uint16_t start = rx->pos;
        ucp_avr_rx_reset(rx);
        for (uint16_t i = 1; i < start; i++) {
            if (rx->buf[i] == COPROC_SYNC_MAGIC || rx->buf[i] == COPROC_SYNC_SHORT) {
                for (uint16_t j = i; j < start; j++) {
                    if (ucp_avr_rx_feed(rx, rx->buf[j])) return 1;
                }
                break;
            }
        }
    }
    return 0;
}

/* =========================================================================
 * Tiny Command Helpers (0 extra RAM)
 * ========================================================================= */
static inline void ucp_avr_ping(uint8_t seq, uint8_t flags,
                                ucp_avr_put_fn_t put_fn, void *user) {
    ucp_avr_tx_frame(COPROC_CMD_PING, seq, flags, NULL, 0, put_fn, user);
}

static inline void ucp_avr_set_baud(uint8_t seq, uint32_t baud, uint8_t flags,
                                    ucp_avr_put_fn_t put_fn, void *user) {
    uint8_t b[8] = {
        (uint8_t)(baud & 0xFFu), (uint8_t)((baud >> 8) & 0xFFu),
        (uint8_t)((baud >> 16) & 0xFFu), (uint8_t)(baud >> 24),
        0, 0, 0, 0
    };
    ucp_avr_tx_frame(COPROC_CMD_SET_BAUD, seq, flags, b, 8u, put_fn, user);
}

static inline void ucp_avr_pa7_mode(uint8_t seq, uint8_t mode, uint8_t pflags,
                                    uint16_t burst_len, uint8_t fflags,
                                    ucp_avr_put_fn_t put_fn, void *user) {
    uint8_t b[4] = {
        mode, pflags, (uint8_t)(burst_len & 0xFFu), (uint8_t)(burst_len >> 8)
    };
    ucp_avr_tx_frame(COPROC_CMD_PA7_MODE, seq, fflags, b, 4u, put_fn, user);
}

static inline void ucp_avr_mmio_log_req(uint8_t seq, uint8_t enabled, uint8_t lflags,
                                        uint16_t lo, uint16_t hi, uint8_t fflags,
                                        ucp_avr_put_fn_t put_fn, void *user) {
    uint8_t b[8] = {
        enabled, lflags,
        (uint8_t)(lo & 0xFFu), (uint8_t)(lo >> 8),
        (uint8_t)(hi & 0xFFu), (uint8_t)(hi >> 8),
        0, 0
    };
    ucp_avr_tx_frame(COPROC_CMD_CPU_MMIO_LOG, seq, fflags, b, 8u, put_fn, user);
}

static inline void ucp_avr_apply_mmio_log(const uint8_t *rsp_data, uint16_t rsp_len,
                                          ucp_avr_mmio_cb_t cb, void *user) {
    if (!cb || rsp_len < sizeof(coproc_rsp_mmio_log_t)) return;
    uint16_t cnt = (uint16_t)rsp_data[0] | (uint16_t)((uint16_t)rsp_data[1] << 8);
    uint16_t pos = (uint16_t)sizeof(coproc_rsp_mmio_log_t);
    for (uint16_t i = 0; i < cnt && (uint32_t)pos + 4u <= rsp_len; i++, pos = (uint16_t)(pos + 4u)) {
        uint16_t addr = (uint16_t)rsp_data[pos] | (uint16_t)((uint16_t)rsp_data[pos + 1u] << 8);
        cb(user, addr, rsp_data[pos + 2u]);
    }
}

/* Decode 2-byte {off, val} compact entries from COPROC_RSP_MMIO_LOG_COMPACT. */
static inline void ucp_avr_apply_mmio_log_compact(const uint8_t *rsp_data, uint16_t rsp_len,
                                                  uint16_t base_addr,
                                                  ucp_avr_mmio_cb_t cb, void *user) {
    if (!cb || rsp_len < sizeof(coproc_rsp_mmio_log_t)) return;
    uint16_t cnt = (uint16_t)rsp_data[0] | (uint16_t)((uint16_t)rsp_data[1] << 8);
    uint16_t pos = (uint16_t)sizeof(coproc_rsp_mmio_log_t);
    for (uint16_t i = 0; i < cnt && (uint32_t)pos + 2u <= rsp_len; i++, pos = (uint16_t)(pos + 2u)) {
        cb(user, (uint16_t)(base_addr + rsp_data[pos]), rsp_data[pos + 1u]);
    }
}

/* =========================================================================
 * Bitmap Decoders (DIRTY_XOR / XOR_RLE / RLE / RUN4 and 4x4 BTC4 + Delta)
 * ========================================================================= */
/* Decode one RLE-encoded scanline (ctrl 0x81..0xFF = run, 0x01..0x7F = lit, 0x80 = EOL).
 * When xor_mode != 0, XORs decoded bytes into dst[0..stride-1]. Returns src bytes consumed. */
static inline uint16_t ucp_avr_decode_rle_line(const uint8_t *src, uint16_t src_len,
                                               uint8_t *dst, uint16_t stride,
                                               uint8_t xor_mode) {
    uint16_t ip = 0, op = 0;
    while (ip < src_len) {
        uint8_t ctrl = src[ip++];
        if (ctrl == COPROC_RLE_EOL) break;
        if (ctrl & 0x80u) {
            uint8_t cnt = (uint8_t)(ctrl & 0x7Fu);
            if (ip >= src_len) break;
            uint8_t val = src[ip++];
            while (cnt-- && op < stride) {
                dst[op] = xor_mode ? (uint8_t)(dst[op] ^ val) : val;
                op++;
            }
        } else {
            uint8_t cnt = ctrl;
            while (cnt-- && ip < src_len) {
                uint8_t val = src[ip++];
                if (op < stride) {
                    dst[op] = xor_mode ? (uint8_t)(dst[op] ^ val) : val;
                    op++;
                }
            }
        }
    }
    return ip;
}

/* Decode one COPROC_FB_PACK_RUN4 scanline (format in uzenet_coproc.h) into packed 4bpp
 * dst[0..stride-1]. Returns src bytes consumed. un_run4_avr.h writes to SPI RAM instead. */
static inline uint16_t ucp_avr_decode_run4_line(const uint8_t *src, uint16_t src_len,
                                                uint8_t *dst, uint16_t stride) {
    uint16_t ip = 0, x = 0, w = (uint16_t)(stride * 2u);
    while (x < w && ip < src_len) {
        uint8_t v = src[ip++];
        uint16_t n = v & 0x0Fu;
        v = (uint8_t)((v & 0xF0u) | (v >> 4));
        if (n == COPROC_RUN4_LONG) {
            if (ip >= src_len) break;
            n = src[ip++];
            if (n == 0u && x == 0u) {
                while (x < stride && ip < src_len) dst[x++] = src[ip++];
                break;
            }
        }
        if (n == 0u || n > (uint16_t)(w - x)) n = (uint16_t)(w - x);
        if (x & 1u) {
            dst[x >> 1] = (uint8_t)((dst[x >> 1] & 0xF0u) | (v & 0x0Fu));
            x++; n--;
        }
        for (; n >= 2u; n = (uint16_t)(n - 2u), x = (uint16_t)(x + 2u)) dst[x >> 1] = v;
        if (n) { dst[x >> 1] = v; x++; }
    }
    return ip;
}

/* Decode COPROC_RSP_FB_LINES payload (RAW / RLE / XOR_RLE / DIRTY_XOR) into dst.
 * Define UCP_AVR_RUN4=1 before including this header to add RUN4 / DIRTY_RUN4.
 * dst must hold at least fb_h * raw_stride bytes. Returns lines updated. */
static inline uint16_t ucp_avr_decode_fb_lines(const coproc_rsp_fb_lines_t *rsp,
                                               const uint8_t *src, uint16_t src_len,
                                               uint8_t *dst, uint16_t y_step) {
    uint16_t stride = rsp->raw_stride;
    uint16_t lines = rsp->line_count;
    uint16_t pos = 0, updated = 0;
    if (y_step == 0u) y_step = 1u;

#if UCP_AVR_RUN4
    if (rsp->pack_mode == COPROC_FB_PACK_RUN4 || rsp->pack_mode == COPROC_FB_PACK_DIRTY_RUN4) {
        const uint8_t *mask = (rsp->pack_mode == COPROC_FB_PACK_DIRTY_RUN4) ? src : NULL;
        if (mask) pos = (uint16_t)((lines + 7u) / 8u);
        for (uint16_t i = 0; i < lines && pos <= src_len; i++) {
            if (mask && !(mask[i >> 3] & (uint8_t)(1u << (i & 7u)))) continue;
            uint16_t y = (uint16_t)(rsp->start_line + i * y_step);
            pos = (uint16_t)(pos + ucp_avr_decode_run4_line(
                src + pos, (uint16_t)(src_len - pos), dst + (uint32_t)y * stride, stride));
            updated++;
        }
        return updated;
    }
#endif

    if (rsp->pack_mode == COPROC_FB_PACK_DIRTY_RLE ||
        rsp->pack_mode == COPROC_FB_PACK_DIRTY_XOR) {
        uint8_t xor_m = (rsp->pack_mode == COPROC_FB_PACK_DIRTY_XOR) ? 1u : 0u;
        uint16_t mask_bytes = (uint16_t)((lines + 7u) / 8u);
        if (mask_bytes > src_len) return 0;
        const uint8_t *dmask = src;
        pos = mask_bytes;
        for (uint16_t i = 0; i < lines; i++) {
            if (!(dmask[i >> 3] & (uint8_t)(1u << (i & 7u)))) continue;
            uint16_t y = (uint16_t)(rsp->start_line + i * y_step);
            pos = (uint16_t)(pos + ucp_avr_decode_rle_line(
                src + pos, (uint16_t)(src_len - pos),
                dst + (uint32_t)y * stride, stride, xor_m));
            updated++;
        }
        return updated;
    }

    for (uint16_t i = 0; i < lines; i++) {
        uint16_t y = (uint16_t)(rsp->start_line + i * y_step);
        uint8_t *row = dst + (uint32_t)y * stride;
        if (rsp->pack_mode == COPROC_FB_PACK_RAW) {
            if ((uint32_t)pos + stride > src_len) break;
            for (uint16_t x = 0; x < stride; x++) row[x] = src[pos + x];
            pos = (uint16_t)(pos + stride);
        } else {
            uint8_t xor_m = (rsp->pack_mode == COPROC_FB_PACK_XOR_RLE) ? 1u : 0u;
            pos = (uint16_t)(pos + ucp_avr_decode_rle_line(
                src + pos, (uint16_t)(src_len - pos), row, stride, xor_m));
        }
        updated++;
    }
    return updated;
}

/* Decode COPROC_FB_PACK_BTC4 (4x4 [c0, c1, mask_lo, mask_hi]) into 8bpp dst[fb_w * fb_h]. */
static inline uint16_t ucp_avr_decode_btc4(const coproc_rsp_fb_lines_t *rsp,
                                           const uint8_t *src, uint16_t src_len,
                                           uint8_t *dst, uint16_t fb_w, uint16_t fb_h,
                                           uint8_t is_delta) {
    uint16_t bw = (uint16_t)((fb_w + 3u) / 4u);
    uint16_t bh = (uint16_t)((rsp->line_count + 3u) / 4u);
    uint32_t nb = (uint32_t)bw * bh;
    uint16_t mask_bytes = is_delta ? (uint16_t)((nb + 7u) / 8u) : 0u;
    if (mask_bytes > src_len) return 0;
    const uint8_t *dmask = src;
    uint16_t pos = mask_bytes, decoded = 0;
    uint32_t bi = 0;
    for (uint16_t by = 0; by < bh; by++) {
        uint16_t y0 = (uint16_t)(rsp->start_line + by * 4u);
        for (uint16_t bx = 0; bx < bw; bx++, bi++) {
            if (is_delta && !(dmask[bi >> 3] & (uint8_t)(1u << (bi & 7u)))) continue;
            if ((uint32_t)pos + 4u > src_len) return decoded;
            uint8_t c0 = src[pos], c1 = src[pos + 1u];
            uint16_t mask = (uint16_t)src[pos + 2u] | (uint16_t)((uint16_t)src[pos + 3u] << 8);
            pos = (uint16_t)(pos + 4u);
            uint16_t x0 = (uint16_t)(bx * 4u);
            for (uint8_t dy = 0; dy < 4u; dy++) {
                uint16_t py = (uint16_t)(y0 + dy);
                if (py >= fb_h) break;
                for (uint8_t dx = 0; dx < 4u; dx++) {
                    uint16_t px = (uint16_t)(x0 + dx);
                    if (px >= fb_w) break;
                    dst[(uint32_t)py * fb_w + px] =
                        (mask & (uint16_t)(1u << (dy * 4u + dx))) ? c1 : c0;
                }
            }
            decoded++;
        }
    }
    return decoded;
}

/* =========================================================================
 * ATmega644 Hardware UART & PA7 Helpers (28.63636 MHz)
 * ========================================================================= */
#ifdef __AVR__
/* Exact dividers at 28,636,360 Hz:
 *   894,886 bps: U2X0=0, UBRR0=1 (0% AVR error)
 * 1,789,772 bps: U2X0=0, UBRR0=0 (0% AVR error, -0.67% on ESP8266)
 * 3,579,545 bps: U2X0=1, UBRR0=0 (0% AVR error, +1.59% on ESP8266) */
static inline void ucp_avr_set_uart_baud_895k(void) {
    UCSR0A &= (uint8_t)~_BV(U2X0);
    UBRR0H = 0;
    UBRR0L = 1;
}
static inline void ucp_avr_set_uart_baud_1m79(void) {
    UCSR0A &= (uint8_t)~_BV(U2X0);
    UBRR0H = 0;
    UBRR0L = 0;
}
static inline void ucp_avr_set_uart_baud_3m58(void) {
    UCSR0A |= _BV(U2X0);
    UBRR0H = 0;
    UBRR0L = 0;
}
/* Open-drain trigger pulse on PA7/GPIO0 (leaves pin released/high-Z). */
static inline void ucp_avr_pa7_pulse(void) {
    UnPa7Assert();
    __asm__ __volatile__("nop\n\tnop\n\tnop\n\tnop" ::: "memory");
    UnPa7Release();
}
/* Constant-cycle (~9-cycle) branchless RXC0 poll into a 256-byte aligned ring.
 * Caller passes low byte of a 256-byte aligned ring pointer in `ring_lo` (in X). */
#define UCP_AVR_POLL_RXC0(ring_lo, st_tmp, val_tmp) do { \
    __asm__ __volatile__( \
        "lds %0, %3\n\t" \
        "lds %1, %4\n\t" \
        "st  X, %1\n\t" \
        "sbrc %0, %5\n\t" \
        "inc %2\n\t" \
        : "=&r" (st_tmp), "=&r" (val_tmp), "+x" (ring_lo) \
        : "i" (_SFR_MEM_ADDR(UCSR0A)), "i" (_SFR_MEM_ADDR(UDR0)), "I" (RXC0) \
        : "memory"); \
} while (0)

/* Cleaner standalone inline function form for C callers (constant-cycle poll): */
static inline uint8_t ucp_avr_poll_rxc0_c(uint8_t *ring256, uint8_t head) {
    uint8_t st = UCSR0A;
    uint8_t b = UDR0;
    ring256[head] = b;
    return (uint8_t)(head + ((st & _BV(RXC0)) ? 1u : 0u));
}
#endif

#ifdef __cplusplus
}
#endif

#endif /* UN_COPROC_AVR_H */
