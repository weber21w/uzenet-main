#ifndef UN_LZ4_8_AVR_H
#define UN_LZ4_8_AVR_H
/* COPROC_FB_PACK_LZ4_8 / COPROC_FB_PACK_DIRTY_LZ4_8 streaming decoder for
 * ATmega644 (Uzebox).
 *
 * Uses a 256-byte sliding ring buffer (uint8_t ring[256]): 8-bit wraparound
 * (uint8_t)(w - off) requires zero masking and zero 16-bit math, while giving
 * 3+ scanlines of 2D lookback (4bpp 160px = 80 B/row) and up to 11x smaller
 * UART frames on dithered 3D / Portal / Mode 7 / 2D tilemap scenes.
 *
 * Two entry points are provided:
 *   1) ucp_lz4_8_decode_spi(): streams decoded bytes straight into SPI RAM
 *      using the same sequential-write SPI overlap pattern as un_run4_avr.h
 *      (18-24 AVR cycles/byte while SPIF shifts at F_CPU/2).
 *   2) ucp_lz4_8_decode_ram(): decodes directly into SRAM (0 extra ring RAM
 *      needed when dst holds the output buffer; optional xor_mode for
 *      COPROC_FB_READ_DELTA inter-frame XOR updates).
 */
#include <stdint.h>

#ifdef __AVR__
#include <avr/io.h>

static inline void ucp_lz4_8_spi_begin(uint8_t last_address_byte) {
    SPDR = last_address_byte;
}

static inline void ucp_lz4_8_spi_end(void) {
    while (!(SPSR & _BV(SPIF))) {}
    (void)SPDR;
}

/* Stream an entire LZ4-8 payload (src[0..src_len-1]) directly to an active
 * sequential SPI RAM write. ring[256] holds the 256-byte sliding history
 * (aligning ring to 256 bytes lets the compiler keep the high byte constant).
 * Returns total bytes emitted to SPI RAM. */
static __attribute__((noinline, unused))
uint16_t ucp_lz4_8_decode_spi(const uint8_t *src, uint16_t src_len,
                              uint8_t ring[256]) {
    const uint8_t *end = src + src_len;
    uint8_t w = 0u;
    uint16_t out_n = 0u;

    while (src < end) {
        uint8_t tok = *src++;
        uint16_t ll = (uint8_t)(tok >> 4);
        if (ll == 15u) {
            uint8_t s;
            do {
                if (src >= end) return out_n;
                s = *src++;
                ll += s;
            } while (s == 255u);
        }
        while (ll--) {
            if (src >= end) return out_n;
            uint8_t b = *src++;
            ring[w++] = b;
            while (!(SPSR & _BV(SPIF))) {}
            SPDR = b;
            out_n++;
        }
        if (src >= end) break;
        uint8_t offm1 = *src++;
        uint16_t ml = (uint8_t)(tok & 0x0Fu) + 4u;
        if ((tok & 0x0Fu) == 15u) {
            uint8_t s;
            do {
                if (src >= end) return out_n;
                s = *src++;
                ml += s;
            } while (s == 255u);
        }
        uint8_t r = (uint8_t)(w - offm1 - 1u); /* offm1=255 -> dist=256 -> r==w, read before write! */
        while (ml--) {
            uint8_t b = ring[r++];
            ring[w++] = b;
            while (!(SPSR & _BV(SPIF))) {}
            SPDR = b;
            out_n++;
        }
    }
    return out_n;
}
#endif /* __AVR__ */

/* Decode an LZ4-8 payload into SRAM (dst[0..dst_cap-1]).
 * If xor_mode == 0, overwrites dst directly (0 extra ring RAM needed!).
 * If xor_mode != 0 (for COPROC_FB_READ_DELTA frames), uses ring[256] for the
 * decoded XOR stream and XORs each byte into dst[op].
 * Returns decoded byte count, or 0xFFFF on truncated/corrupt input. */
static inline uint16_t ucp_lz4_8_decode_ram(const uint8_t *src, uint16_t src_len,
                                            uint8_t *dst, uint16_t dst_cap,
                                            uint8_t xor_mode, uint8_t *ring256) {
    uint16_t ip = 0u, op = 0u;
    uint8_t w = 0u;
    while (ip < src_len) {
        uint8_t tok = src[ip++];
        uint16_t ll = (uint8_t)(tok >> 4);
        if (ll == 15u) {
            uint8_t s;
            do {
                if (ip >= src_len) return 0xFFFFu;
                s = src[ip++];
                ll = (uint16_t)(ll + s);
            } while (s == 255u);
        }
        if ((uint32_t)ip + ll > src_len || (uint32_t)op + ll > dst_cap) return 0xFFFFu;
        if (!xor_mode) {
            while (ll--) dst[op++] = src[ip++];
        } else {
            while (ll--) {
                uint8_t b = src[ip++];
                ring256[w++] = b;
                dst[op++] ^= b;
            }
        }
        if (ip >= src_len) break;
        uint16_t off = (uint16_t)src[ip++] + 1u; /* 1..256 */
        if (off > op) return 0xFFFFu;
        uint16_t ml = (uint8_t)(tok & 0x0Fu) + 4u;
        if ((tok & 0x0Fu) == 15u) {
            uint8_t s;
            do {
                if (ip >= src_len) return 0xFFFFu;
                s = src[ip++];
                ml = (uint16_t)(ml + s);
            } while (s == 255u);
        }
        if ((uint32_t)op + ml > dst_cap) return 0xFFFFu;
        if (!xor_mode) {
            uint16_t r = (uint16_t)(op - off);
            while (ml--) dst[op++] = dst[r++];
        } else {
            uint8_t r = (uint8_t)(w - (uint8_t)off); /* off==256 wraps to (uint8_t)0 -> r==w */
            while (ml--) {
                uint8_t b = ring256[r++];
                ring256[w++] = b;
                dst[op++] ^= b;
            }
        }
    }
    return op;
}

#endif /* UN_LZ4_8_AVR_H */
