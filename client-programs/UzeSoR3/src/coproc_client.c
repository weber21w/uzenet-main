/*
 * coproc_client.c - UzeNet PA7 Online Mux + ESP8266 Coprocessor + 128 KiB SPI RAM
 *                   + Packrom SD->Flash Cache + 10-Slot Sprite Cache + APU Driver.
 *
 * Online-Safe ESP8266 Memory Budget (fits strictly within 28 KiB PA7 online DRAM!):
 *   - Context + RX buffer  :  2,816 B
 *   - Online Arena         : 12,288 B (6,016 B static stage + 4,760 B 10-slot sprite cache)
 *   - 128x96 4bpp FB       :  6,144 B (PACKED_4BPP, no KEEP_PREV -> 6 KiB saved!)
 *   - 8-voice APU + UZM1   : ~4,800 B (4 music + 4 Flash PCM8 SFX voices)
 *   - Total ESP8266 DRAM   : ~26.0 KiB < 28.0 KiB real ESP8266 PA7 online cap!
 *
 * Boot flow (single-file STOFRAGE.UZE with Packrom dependency=SOR3DATA.BIN):
 *   1. Enter PA7 UzeNet session (50 ms PA7 low pulse -> 40 ms ACK -> UN_CAPS ->
 *      UN_SET_BAUD 1,789,772 bps + LINK_START -> short 0xA6 PING auto-allocating 12 KiB
 *      online arena). Falls back cleanly to standalone binary PING if PA7 is absent.
 *   2. Query COPROC_CMD_FLASH_SLOT OPEN("UZSOR301", SOR3_PACK_BYTES, SOR3_PACK_CRC32):
 *      - ST_HIT:  Pack already cached in ESP8266 Flash -> instant boot, 0 SD reads!
 *      - ST_MISS: Read 153 sectors from STOFRAGE.UZE (offset 61,952 / sector 121) on SD
 *                 via bootlib.s, stream via FLASH_WRITE, verify CRC32 with COMMIT!
 *   3. Configure 128x96 PACKED_4BPP FB + 8-voice ADPCM4_FAST16 APU + Flash SFX & UZM1.
 */
#include "coproc_client.h"
#include "sor3_pack_meta.h"
#include "bootlib.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <string.h>
#include "un_coproc_boot.h"

#define SPIRAM_CS_PORT   PORTA
#define SPIRAM_CS_DDR    DDRA
#define SPIRAM_CS_BIT    4
#define SD_CS_PORT       PORTD
#define SD_CS_DDR        DDRD
#define SD_CS_BIT        6

#define UCP_SYNC         0xA5u
#define UCP_SHORT        0xA6u
#define UCP_FLAG_NO_ACK  0x01u
#define UCP_FLAG_NO_CRC  0x04u

#define UN_DELIM         0x7Eu
#define UN_ESCAPE        0x7Du
#define UN_CAPS          0x01u
#define UN_SET_BAUD      0x09u
#define UN_SET_BAUD_REP  0x89u
#define UN_SET_BAUD_FLAG_LINK_START 0x01u

#define CMD_PING            0x01u
#define CMD_ARENA_RESET     0x02u
#define CMD_ARENA_LOAD      0x03u
#define CMD_FB_CONFIG       0x20u
#define CMD_FB_DRAW         0x21u
#define CMD_FB_READ_LINES   0x22u
#define CMD_FLASH_WRITE     0x51u
#define CMD_FLASH_LOAD      0x52u
#define CMD_FLASH_SLOT      0x53u
#define CMD_APU_CONFIG      0x78u
#define CMD_APU_WRITE       0x79u
#define CMD_APU_RENDER      0x7Au
#define CMD_APU_SAMPLE_MAP  0x7Bu

#define RSP_PONG            0x81u
#define RSP_ACK             0x82u
#define RSP_FB_LINES        0xA0u
#define RSP_FLASH_SLOT      0xD1u
#define RSP_APU_PCM         0xF0u

#define FB_FMT_4BPP         0x03u
#define FB_PACK_RLE         0x01u
#define FB_FLAG_PACK4       (1u << 6)

/* ---- Shared ISR globals (256B aligned tables for video_4bpp.S) ---- */
volatile uint16_t g_scanline = 0;
volatile uint8_t  g_video_enable = 0;
volatile uint8_t  g_audio_enable = 0;
volatile uint8_t  g_sd_pacing = 0;
uint8_t           g_jitter_base = 255;
volatile uint8_t  g_fb_front_idx = 0;
volatile uint8_t  g_wr_row_ready = 0;
volatile uint8_t  g_wr_row_y = 0;
volatile uint8_t  g_uart_rx_head = 0;
volatile uint16_t g_audio_rpos = 0;
volatile uint16_t g_audio_wpos = 0;
volatile uint8_t  g_vblank_flag = 0;
volatile uint8_t  g_vb_start_cnt = 0;
volatile uint16_t g_frame_counter = 0;

uint8_t g_pal_hi[256]      __attribute__((aligned(256)));
uint8_t g_uart_rx_buf[256] __attribute__((aligned(256)));
uint8_t g_row_io[128];
uint8_t g_audio_ring[AUDIO_RING_SIZE];

uint8_t g_uart_rx_tail = 0;
uint8_t g_boot_err = 0;
uint8_t g_pa7_online = 0;

extern uint8_t rle_decode_row_asm(uint8_t *dst_stride2, uint16_t *rem_ptr);
extern uint8_t rle_decode_to_spiram_asm(uint8_t y, uint16_t *rem_ptr);

static uint8_t  g_seq = 1;
static uint32_t g_flash_base = 0xFFFFFFFFUL;
static uint8_t  g_adpcm_state = 0;
static uint8_t  g_adpcm_accum = 128;
static uint8_t  g_sfx_rr = 0;
static uint8_t  g_fb_resync_frames = 2u;
static uint8_t  g_hud_stream_frames = 2u;

/* ---- 10-slot Flash-backed dynamic sprite frame cache (4,760 B in ESP Arena) ---- */
static uint16_t g_spr_key[SPR_CACHE_SLOTS];
static uint16_t g_spr_used_mask = 0u;
static uint8_t  g_spr_rr = 0u;

/* ---- Inline 0x7E UzeNet Room frame demuxer (coexists with 0xA5/0xA6 on UART) ---- */
static uint8_t g_net_rx_buf[28];
static uint8_t g_net_rx_count = 0u;
static uint8_t g_net_rx_flags = 0u; /* bit0=in_frame, bit1=escaped, bit2=bad */

static inline void cp_pa7_set_low(uint8_t low) {
    if (low) {
        PORTA &= (uint8_t)~_BV(PA7);
        DDRA  |= (uint8_t)_BV(PA7);
    } else {
        /* Open-drain release without pull-up (NEVER drive 5V into 3.3V ESP GPIO0!) */
        DDRA  &= (uint8_t)~_BV(PA7);
        PORTA &= (uint8_t)~_BV(PA7);
    }
}

static uint8_t un_crc8_byte(uint8_t crc, uint8_t b) {
    crc ^= b;
    for (uint8_t i = 0u; i < 8u; i++) {
        crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u) : (uint8_t)(crc << 1);
    }
    return crc;
}

/* Feed one byte into the 0x7E HDLC-style frame parser; returns 1 if consumed by 0x7E. */
static uint8_t cp_demux_7e_byte(uint8_t b, uint8_t dispatch) {
    if (b == UN_DELIM) {
        if ((g_net_rx_flags & 1u) && g_net_rx_count >= 2u && !(g_net_rx_flags & 6u)) {
            uint8_t crc = 0u;
            for (uint8_t i = 0u; i < g_net_rx_count; i++) {
                crc = un_crc8_byte(crc, g_net_rx_buf[i]);
            }
            uint8_t flen = (uint8_t)(g_net_rx_count - 1u);
            g_net_rx_flags = 0u;
            g_net_rx_count = 0u;
            if (crc == 0u && dispatch) {
                uzenet_coop_on_frame(g_net_rx_buf, flen);
            }
            return 1u;
        }
        /* Start of new 0x7E frame (or closing a malformed/empty frame) */
        if ((g_net_rx_flags & 1u) && g_net_rx_count > 0u) {
            g_net_rx_flags = 0u;
            g_net_rx_count = 0u;
        } else {
            g_net_rx_flags = 1u;
            g_net_rx_count = 0u;
        }
        return 1u;
    }
    if (!(g_net_rx_flags & 1u)) return 0u;
    if (g_net_rx_flags & 4u) return 1u;
    if (g_net_rx_flags & 2u) {
        g_net_rx_flags &= (uint8_t)~2u;
        if (b != 0x5Eu && b != 0x5Du) { g_net_rx_flags |= 4u; return 1u; }
        b ^= 0x20u;
    } else if (b == UN_ESCAPE) {
        g_net_rx_flags |= 2u;
        return 1u;
    }
    if (g_net_rx_count < sizeof(g_net_rx_buf)) {
        g_net_rx_buf[g_net_rx_count++] = b;
    } else {
        g_net_rx_flags |= 4u;
    }
    return 1u;
}

/* ---- ADPCM4_FAST16 zero-multiply SRAM LUT decoder ---- */
static const uint8_t k_adpcm_mag_delta[128] = {
      1,  1,  1,  1,  1,  1,  2,  2,
      1,  1,  1,  2,  2,  3,  3,  4,
      1,  1,  2,  3,  3,  4,  5,  6,
      1,  2,  3,  4,  5,  6,  7,  8,
      1,  2,  4,  5,  7,  8, 10, 11,
      1,  3,  6,  8, 10, 12, 15, 17,
      2,  5,  8, 11, 15, 18, 21, 24,
      2,  7, 11, 16, 20, 25, 29, 34,
      3,  9, 16, 22, 28, 34, 41, 47,
      4, 13, 22, 31, 39, 48, 57, 66,
      6, 18, 31, 43, 55, 67, 80, 92,
      9, 26, 43, 60, 77, 94,111,127,
     11, 33, 55, 77, 99,121,127,127,
     13, 40, 66, 93,119,127,127,127,
     15, 45, 75,105,127,127,127,127,
     16, 48, 79,111,127,127,127,127,
};
static const int8_t k_adpcm_adj[8] = { -1, -1, -1, 0, 1, 2, 3, 4 };

static inline uint8_t adpcm4_step(uint8_t code, uint8_t *st, uint8_t *acc) {
    uint8_t mag = code & 7u;
    uint8_t d = k_adpcm_mag_delta[((*st) << 3) | mag];
    uint8_t a = *acc;
    if (code & 8u) {
        a = (a > d) ? (uint8_t)(a - d) : 0u;
    } else {
        uint8_t sum = (uint8_t)(a + d);
        a = (sum < a) ? 255u : sum;
    }
    int8_t ns = (int8_t)(*st) + k_adpcm_adj[mag];
    if (ns < 0) ns = 0;
    else if (ns > 15) ns = 15;
    *st = (uint8_t)ns;
    *acc = a;
    return a;
}

static inline uint8_t spi_xfer(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

void spiram_hw_init(void) {
    SD_CS_DDR  |= (1 << SD_CS_BIT);
    SD_CS_PORT |= (1 << SD_CS_BIT);

    SPIRAM_CS_DDR  |= (1 << SPIRAM_CS_BIT);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);

    DDRB  |= (1 << PB4) | (1 << PB5) | (1 << PB7);
    DDRB  &= ~(1 << PB6);
    PORTB |= (1 << PB4);

    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);

    /* Sequential mode */
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x01u);
    spi_xfer(0x40u);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);

    /* Clear both 8 KiB SPI RAM framebuffers (0x0000..0x3FFF) */
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x02u);
    spi_xfer(0x00u);
    spi_xfer(0x00u);
    spi_xfer(0x00u);
    for (uint16_t i = 0; i < 16384u; i++) {
        spi_xfer(0x00u);
    }
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
}

void cp_set_palette_idx(uint8_t pal_idx) {
    const uint8_t *src = g_sor3_palettes + (uint16_t)(pal_idx & 3u) * 16u;
    uint8_t pal[16];
    for (uint8_t i = 0; i < 16u; i++) pal[i] = pgm_read_byte(src + i);
    for (uint16_t i = 0; i < 256u; i++) g_pal_hi[i] = pal[i >> 4];
}

void cp_force_full_redraw(void) {
    g_fb_resync_frames = 2u;
    g_hud_stream_frames = 2u;
}

void cp_mark_hud_dirty(void) {
    g_hud_stream_frames = 2u;
}

/* ---- Lock-free VBlank checks (active scanlines 40..231) ---- */
static inline uint8_t in_safe_vblank_now(void) {
    uint8_t hi = *((volatile uint8_t *)&g_scanline + 1);
    if (hi) return 1u;
    uint8_t lo = *((volatile uint8_t *)&g_scanline);
    return (lo >= 232u || lo <= 26u);
}

static inline uint8_t in_any_blank_now(void) {
    uint8_t hi = *((volatile uint8_t *)&g_scanline + 1);
    if (hi) return 1u;
    uint8_t lo = *((volatile uint8_t *)&g_scanline);
    return (lo >= 232u || lo < 40u);
}

uint8_t cp_in_safe_vblank(void) {
    return in_safe_vblank_now();
}

static inline uint8_t in_early_vblank_now(void) {
    uint8_t hi = *((volatile uint8_t *)&g_scanline + 1);
    if (hi) return 0u;
    uint8_t lo = *((volatile uint8_t *)&g_scanline);
    return (lo >= 232u && lo <= 252u);
}

static inline void uart_drain_one_main(void) {
    if (UCSR0A & (1 << RXC0)) {
        uint8_t sreg = SREG;
        cli();
        if (UCSR0A & (1 << RXC0)) {
            uint8_t h = g_uart_rx_head;
            g_uart_rx_buf[h] = UDR0;
            g_uart_rx_head = (uint8_t)(h + 1u);
        }
        SREG = sreg;
    }
}

static inline void tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) {
        if (g_video_enable) uart_drain_one_main();
    }
    if (g_video_enable) uart_drain_one_main();
    UDR0 = b;
}

static inline uint8_t fast_rx_u8(uint8_t *out) {
    uart_drain_one_main();
    uint8_t t = g_uart_rx_tail;
    if (t != g_uart_rx_head) {
        *out = g_uart_rx_buf[t];
        g_uart_rx_tail = (uint8_t)(t + 1u);
        return 1u;
    }
    uint16_t guard = 28000u;
    while (t == g_uart_rx_head) {
        if (UCSR0A & (1 << RXC0)) {
            uint8_t sreg = SREG;
            cli();
            if (t != g_uart_rx_head) {
                *out = g_uart_rx_buf[t];
                g_uart_rx_tail = (uint8_t)(t + 1u);
                SREG = sreg;
                return 1u;
            }
            if (UCSR0A & (1 << RXC0)) {
                *out = UDR0;
                SREG = sreg;
                return 1u;
            }
            SREG = sreg;
        }
        if (--guard == 0u) return 0u;
    }
    *out = g_uart_rx_buf[t];
    g_uart_rx_tail = (uint8_t)(t + 1u);
    return 1u;
}

static uint8_t rx_u8(uint8_t *out, uint16_t timeout_ticks) {
    while (timeout_ticks--) {
        uint16_t inner = 260u;
        while (inner--) {
            uint8_t t = g_uart_rx_tail;
            if (t != g_uart_rx_head) {
                *out = g_uart_rx_buf[t];
                g_uart_rx_tail = (uint8_t)(t + 1u);
                return 1u;
            }
            if (UCSR0A & (1 << RXC0)) {
                uint8_t sreg = SREG;
                cli();
                if (t != g_uart_rx_head) {
                    *out = g_uart_rx_buf[t];
                    g_uart_rx_tail = (uint8_t)(t + 1u);
                    SREG = sreg;
                    return 1u;
                }
                if (UCSR0A & (1 << RXC0)) {
                    *out = UDR0;
                    SREG = sreg;
                    return 1u;
                }
                SREG = sreg;
            }
        }
    }
    return 0u;
}

/* ---- Unified 0x7E UzeNet Room TX/RX over the PA7 1.79 Mbaud link ---- */
uint8_t cp_is_pa7_online(void) {
    return g_pa7_online;
}

static void tx_7e_escaped(uint8_t b) {
    if (b == UN_DELIM || b == UN_ESCAPE) {
        tx_u8(UN_ESCAPE);
        tx_u8((uint8_t)(b ^ 0x20u));
    } else {
        tx_u8(b);
    }
}

void cp_net_send_7e(uint8_t type, const uint8_t *payload, uint8_t len) {
    if (!g_pa7_online) return;
    uint8_t crc = un_crc8_byte(0u, type);
    tx_u8(UN_DELIM);
    tx_7e_escaped(type);
    for (uint8_t i = 0u; i < len; i++) {
        uint8_t b = payload[i];
        tx_7e_escaped(b);
        crc = un_crc8_byte(crc, b);
    }
    tx_7e_escaped(crc);
    tx_u8(UN_DELIM);
}

void cp_net_poll_rx(void) {
    if (!g_pa7_online) return;
    uint8_t budget = 64u;
    while (budget--) {
        uart_drain_one_main();
        uint8_t t = g_uart_rx_tail;
        if (t == g_uart_rx_head) break;
        uint8_t b = g_uart_rx_buf[t];
        /* Never eat the start of an unexpected Coprocessor reply if not inside 0x7E */
        if (!(g_net_rx_flags & 1u) && (b == UCP_SYNC || b == UCP_SHORT)) break;
        g_uart_rx_tail = (uint8_t)(t + 1u);
        (void)cp_demux_7e_byte(b, 1u);
    }
}

void cp_net_wait_reply(const volatile uint8_t *pending_flag, uint8_t max_ms) {
    if (!g_pa7_online) return;
    while (max_ms-- && *pending_flag) {
        for (uint16_t k = 0u; k < 420u; k++) {
            cp_net_poll_rx();
            if (!(*pending_flag)) return;
            __asm__ __volatile__ ("nop\n\t nop\n\t nop\n\t nop\n\t");
        }
    }
}

/* ---- Coprocessor TX/RX framing ---- */
static void cp_send_short(uint8_t op, const uint8_t *payload, uint8_t len) {
    tx_u8(UCP_SHORT);
    tx_u8(op);
    tx_u8(len);
    for (uint8_t i = 0; i < len; i++) tx_u8(payload[i]);
}

static void cp_send_pkt(uint8_t op, uint8_t flags, const uint8_t *payload, uint16_t len) {
    tx_u8(UCP_SYNC);
    tx_u8(op);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(flags | UCP_FLAG_NO_CRC));
    tx_u8((uint8_t)(len & 0xFFu));
    tx_u8((uint8_t)(len >> 8));
    for (uint16_t i = 0; i < len; i++) tx_u8(payload[i]);
}

static void cp_send_pkt2(uint8_t op, uint8_t flags,
                         const uint8_t *h, uint8_t hlen,
                         const uint8_t *d, uint16_t dlen) {
    uint16_t total = (uint16_t)hlen + dlen;
    tx_u8(UCP_SYNC);
    tx_u8(op);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(flags | UCP_FLAG_NO_CRC));
    tx_u8((uint8_t)(total & 0xFFu));
    tx_u8((uint8_t)(total >> 8));
    for (uint8_t i = 0; i < hlen; i++) tx_u8(h[i]);
    for (uint16_t i = 0; i < dlen; i++) tx_u8(d[i]);
}

static uint8_t cp_recv_hdr(uint8_t *out_op, uint16_t *out_len, uint8_t *out_flags, uint16_t timeout) {
    uint8_t b = 0;
    for (uint16_t tries = 0; tries < 512u; tries++) {
        if (!rx_u8(&b, timeout)) return 0u;
        if (g_pa7_online && cp_demux_7e_byte(b, 1u)) continue;
        if (b == UCP_SYNC) {
            uint8_t op, seq, fl, lo, hi;
            if (!rx_u8(&op, timeout) || !rx_u8(&seq, timeout) || !rx_u8(&fl, timeout) ||
                !rx_u8(&lo, timeout) || !rx_u8(&hi, timeout)) return 0u;
            *out_op = op;
            *out_flags = fl;
            *out_len = (uint16_t)lo | ((uint16_t)hi << 8);
            return 1u;
        }
        if (b == UCP_SHORT) {
            uint8_t op, len8;
            if (!rx_u8(&op, timeout) || !rx_u8(&len8, timeout)) return 0u;
            *out_op = op;
            *out_flags = UCP_FLAG_NO_CRC;
            *out_len = len8;
            return 1u;
        }
    }
    return 0u;
}

static void cp_skip_bytes(uint16_t n, uint8_t flags) {
    uint8_t b;
    if (!(flags & UCP_FLAG_NO_CRC)) n++;
    while (n--) {
        if (!rx_u8(&b, 40u)) break;
    }
}

static uint8_t cp_recv_exact(uint8_t *dst, uint16_t n, uint8_t flags) {
    for (uint16_t i = 0; i < n; i++) {
        if (!rx_u8(&dst[i], 100u)) return 0u;
    }
    if (!(flags & UCP_FLAG_NO_CRC)) {
        uint8_t crc;
        (void)rx_u8(&crc, 40u);
    }
    return 1u;
}

static uint8_t cp_wait_ack(uint16_t timeout) {
    uint8_t op = 0, fl = 0;
    uint16_t len = 0;
    if (!cp_recv_hdr(&op, &len, &fl, timeout)) return 0u;
    cp_skip_bytes(len, fl);
    return (op == RSP_ACK) ? 1u : 0u;
}

/* ---- Boot-time PA7 UzeNet Session Entry (cli() active, 9600 -> 1.79 Mbaud) ---- */
static uint8_t boot_recv_7e(uint8_t *out, uint8_t cap, uint16_t timeout_ms) {
    uint8_t started = 0u, esc = 0u, bad = 0u, n = 0u;
    uint8_t b = 0u;
    while (timeout_ms--) {
        uint16_t spins = 1790u;
        while (spins--) {
            if (!(UCSR0A & _BV(RXC0))) continue;
            b = UDR0;
            if (b == UN_DELIM) {
                if (started && n >= 2u && !bad) {
                    uint8_t crc = 0u;
                    for (uint8_t i = 0u; i < n; i++) crc = un_crc8_byte(crc, out[i]);
                    if (crc == 0u) return (uint8_t)(n - 1u);
                }
                started = 1u; esc = 0u; bad = 0u; n = 0u;
                continue;
            }
            if (!started || bad) continue;
            if (esc) {
                esc = 0u;
                if (b != 0x5Eu && b != 0x5Du) { bad = 1u; continue; }
                b ^= 0x20u;
            } else if (b == UN_ESCAPE) {
                esc = 1u;
                continue;
            }
            if (n < cap) out[n++] = b;
            else bad = 1u;
        }
    }
    return 0u;
}

static void boot_send_7e(uint8_t type, const uint8_t *payload, uint8_t len) {
    uint8_t crc = un_crc8_byte(0u, type);
    tx_u8(UN_DELIM);
    tx_7e_escaped(type);
    for (uint8_t i = 0u; i < len; i++) {
        tx_7e_escaped(payload[i]);
        crc = un_crc8_byte(crc, payload[i]);
    }
    tx_7e_escaped(crc);
    tx_u8(UN_DELIM);
}

static uint8_t cp_try_pa7_enter(void) {
    /* 1. Reset ESP UART cleanly to 1x 9600 idle (even after warm MCU_RESET at 1.79M!) */
    ucp_boot_release_pins();
    UCSR0A = (uint8_t)_BV(U2X0);
    UCSR0A = 0u;
    ucp_boot_uart_break();
    ucp_boot_set_uart(185u, 0u); /* 9600 baud */

    /* 2. Hold PA7 released Hi-Z for 125 ms (> UN_LINK_ARM_MS=100ms), draining chatter */
    cp_pa7_set_low(0u);
    for (uint8_t ms = 0u; ms < 125u; ms++) {
        _delay_ms(1);
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
    }

    /* 3. Standard 50 ms PA7 LOW pulse -> triggers UzeNet PA7 session (and wakes TLS!) */
    cp_pa7_set_low(1u);
    _delay_ms(50);
    cp_pa7_set_low(0u);

    /* 4. Wait up to 400 ms for ESP8266's 40 ms PA7 LOW ACK */
    uint8_t saw_low = 0u;
    uint8_t got_ack = 0u;
    for (uint16_t ms = 0u; ms < 400u; ms++) {
        _delay_ms(1);
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        uint8_t hi = (PINA & _BV(PA7)) ? 1u : 0u;
        if (!hi) {
            saw_low = 1u;
        } else if (saw_low) {
            got_ack = 1u;
            break;
        }
    }
    if (!got_ack) return 0u;

    /* 5. Wait 4 ms (> 2 ms guard), then pull PA7 LOW (AVR READY) to receive replies */
    _delay_ms(4);
    cp_pa7_set_low(1u);

    uint8_t rep[28];
    /* Receive automatic UN_ENTERED (0x80 'U' 'N' ...) banner emitted by both
     * native ESP8266 firmware AND the uzenet.us browser WASM backend! */
    uint8_t rn = boot_recv_7e(rep, sizeof(rep), 120u);
    uint8_t entered_ok = (rn >= 4u && rep[0] == 0x80u && rep[1] == 'U' && rep[2] == 'N');
    if (!entered_ok) {
        /* Fallback: probe UN_CAPS (0x01 -> 0x81) if UN_ENTERED was already drained */
        for (uint8_t t = 0u; t < 2u; t++) {
            boot_send_7e(UN_CAPS, NULL, 0u);
            rn = boot_recv_7e(rep, sizeof(rep), 120u);
            if (rn >= 2u && rep[0] == (uint8_t)(UN_CAPS | 0x80u)) {
                entered_ok = 1u;
                break;
            }
        }
    }
    if (!entered_ok) { cp_pa7_set_low(0u); return 0u; }

    /* 6. Upgrade PA7 session to 1,789,772 bps + LINK_START warm-up! */
    static const uint32_t k_baud = 1789772UL;
    uint8_t breq[6] = {
        (uint8_t)(k_baud & 0xFFu),
        (uint8_t)((k_baud >> 8) & 0xFFu),
        (uint8_t)((k_baud >> 16) & 0xFFu),
        (uint8_t)((k_baud >> 24) & 0xFFu),
        0u, /* max_batch = auto */
        UN_SET_BAUD_FLAG_LINK_START
    };
    boot_send_7e(UN_SET_BAUD, breq, 6u);
    rn = boot_recv_7e(rep, sizeof(rep), 140u);
    if (!(rn >= 2u && rep[0] == UN_SET_BAUD_REP)) {
        /* Fallback to 4-byte UN_SET_BAUD payload on older firmware */
        boot_send_7e(UN_SET_BAUD, breq, 4u);
        rn = boot_recv_7e(rep, sizeof(rep), 140u);
        if (!(rn >= 2u && rep[0] == UN_SET_BAUD_REP)) {
            cp_pa7_set_low(0u);
            return 0u;
        }
    }

    /* Switch AVR UART to 1,789,772 bps (UBRR0=1, U2X0=1) after ESP drains TX */
    _delay_ms(4);
    ucp_boot_set_uart(1u, 1u);
    _delay_ms(3);

    /* 7. Trigger Coprocessor idle-boundary mux (auto-allocates 12,288 B online arena!) */
    if (!ucp_boot_verify_pong_locked(NULL)) {
        cp_pa7_set_low(0u);
        return 0u;
    }

    g_pa7_online = 1u;
    g_net_rx_flags = 0u;
    g_net_rx_count = 0u;
    return 1u;
}

/* ---- SD Card Packrom Dependency -> ESP8266 FLASH_SLOT Cache ---- */
static uint8_t sd_open_pack_at_sector121(sdc_struct_t *sds) {
    SPIRAM_CS_DDR  |= (1 << SPIRAM_CS_BIT);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);

    memset(sds, 0, sizeof(*sds));
    sds->bufp = g_audio_ring; /* Reuse 512 B of audio ring during pre-audio boot! */
    g_sd_pacing = 1u;
    sei();
    uint8_t rc = FS_Init(sds);
    cli();
    g_sd_pacing = 0u;
    if (rc != 0u) return 1u;

    /* 1. Try canonical 8.3 name STOFRAGE.UZE first */
    uint32_t clus = FS_Find(sds,
        ((uint16_t)'S' << 8) | 'T',
        ((uint16_t)'O' << 8) | 'F',
        ((uint16_t)'R' << 8) | 'A',
        ((uint16_t)'G' << 8) | 'E',
        ((uint16_t)'U' << 8) | 'Z',
        ((uint16_t)'E' << 8));

    if (clus != 0UL) {
        FS_Select_Cluster(sds, clus);
        for (uint8_t s = 0; s < 121u; s++) {
            if (FS_Next_Sector(sds) != 0u) { clus = 0UL; break; }
        }
        if (clus != 0UL && FS_Read_Sector(sds) == 0u &&
            memcmp_P(sds->bufp, PSTR("SOR3PK01"), 8) == 0) {
            return 0u;
        }
    }

    /* 2. Fallback: scan root directory for ANY .UZE file carrying SOR3PK01 at sector 121! */
    FS_Select_Root(sds);
    for (uint8_t sec = 0; sec < 32u; sec++) {
        if (sec > 0u && FS_Next_Sector(sds) != 0u) break;
        if (FS_Read_Sector(sds) != 0u) break;
        memcpy(g_audio_ring + 512u, sds->bufp, 512u);
        for (uint8_t i = 0; i < 16u; i++) {
            uint8_t *de = g_audio_ring + 512u + (uint16_t)i * 32u;
            if (de[0] == 0x00u) return 2u;
            if (de[0] == 0xE5u || (de[11] & 0x18u)) continue;
            if (de[8] != 'U' || de[9] != 'Z' || de[10] != 'E') continue;
            uint32_t c2 = FS_Get_File_Cluster(sds, de);
            if (!c2) continue;
            sdc_struct_t probe = *sds;
            FS_Select_Cluster(&probe, c2);
            uint8_t ok = 1u;
            for (uint8_t s = 0; s < 121u; s++) {
                if (FS_Next_Sector(&probe) != 0u) { ok = 0u; break; }
            }
            if (ok && FS_Read_Sector(&probe) == 0u &&
                memcmp_P(probe.bufp, PSTR("SOR3PK01"), 8) == 0) {
                *sds = probe;
                return 0u;
            }
        }
    }
    return 3u;
}

static uint32_t cp_ensure_flash_pack(void) {
    uint8_t open_req[20];
    memset(open_req, 0, sizeof(open_req));
    open_req[0] = 0u; /* COPROC_FSLOT_OP_OPEN */
    memcpy_P(open_req + 4, PSTR("UZSOR301"), 8);
    uint32_t plen = SOR3_PACK_BYTES;
    uint32_t crc  = SOR3_PACK_CRC32;
    open_req[12] = (uint8_t)(plen & 0xFFu);
    open_req[13] = (uint8_t)((plen >> 8) & 0xFFu);
    open_req[14] = (uint8_t)((plen >> 16) & 0xFFu);
    open_req[15] = (uint8_t)((plen >> 24) & 0xFFu);
    open_req[16] = (uint8_t)(crc & 0xFFu);
    open_req[17] = (uint8_t)((crc >> 8) & 0xFFu);
    open_req[18] = (uint8_t)((crc >> 16) & 0xFFu);
    open_req[19] = (uint8_t)((crc >> 24) & 0xFFu);

    cp_send_pkt(CMD_FLASH_SLOT, 0, open_req, 20);
    uint8_t op = 0, fl = 0;
    uint16_t len = 0;
    uint8_t rsp[16];
    if (!cp_recv_hdr(&op, &len, &fl, 160u) || op != RSP_FLASH_SLOT || len < 16u) {
        if (len) cp_skip_bytes(len, fl);
        g_boot_err = 10u;
        return 0xFFFFFFFFUL;
    }
    if (!cp_recv_exact(rsp, 16u, fl)) { g_boot_err = 11u; return 0xFFFFFFFFUL; }

    uint8_t status = rsp[0];
    uint32_t foff = (uint32_t)rsp[4] | ((uint32_t)rsp[5] << 8) |
                    ((uint32_t)rsp[6] << 16) | ((uint32_t)rsp[7] << 24);
    if (status == 1u) {
        return foff; /* ST_HIT: already cached in ESP8266 Flash! */
    }
    if (status != 2u) {
        g_boot_err = (uint8_t)(20u + status);
        return 0xFFFFFFFFUL;
    }

    /* ST_MISS: Open Packrom dependency on SD card and stream sectors to ESP Flash! */
    sdc_struct_t sds;
    uint8_t sd_rc = sd_open_pack_at_sector121(&sds);
    if (sd_rc != 0u) {
        g_boot_err = (uint8_t)(30u + sd_rc);
        return 0xFFFFFFFFUL;
    }

    uint32_t woff = 0;
    for (uint16_t sec = 0; sec < SOR3_PACK_SECTORS; sec++) {
        if (sec > 0u) {
            if (FS_Next_Sector(&sds) != 0u || FS_Read_Sector(&sds) != 0u) {
                g_boot_err = 35u;
                return 0xFFFFFFFFUL;
            }
        }
        for (uint8_t half = 0; half < 2u; half++) {
            uint32_t waddr = foff + woff;
            uint8_t whdr[8] = {
                (uint8_t)(waddr & 0xFFu),
                (uint8_t)((waddr >> 8) & 0xFFu),
                (uint8_t)((waddr >> 16) & 0xFFu),
                (uint8_t)((waddr >> 24) & 0xFFu),
                0x00u, 0x01u,
                0u, 0u
            };
            cp_send_pkt2(CMD_FLASH_WRITE, 0, whdr, 8, sds.bufp + (uint16_t)half * 256u, 256u);
            if (!cp_wait_ack(160u)) { g_boot_err = 36u; return 0xFFFFFFFFUL; }
            woff += 256u;
        }
    }

    SD_CS_PORT |= (1 << SD_CS_BIT);
    SPI_Set_Max();

    open_req[0] = 1u; /* COPROC_FSLOT_OP_COMMIT */
    cp_send_pkt(CMD_FLASH_SLOT, 0, open_req, 20);
    if (!cp_recv_hdr(&op, &len, &fl, 240u) || op != RSP_FLASH_SLOT || len < 16u) {
        if (len) cp_skip_bytes(len, fl);
        g_boot_err = 37u;
        return 0xFFFFFFFFUL;
    }
    if (!cp_recv_exact(rsp, 16u, fl)) { g_boot_err = 38u; return 0xFFFFFFFFUL; }
    if (rsp[0] != 5u) { g_boot_err = (uint8_t)(40u + rsp[0]); return 0xFFFFFFFFUL; }
    return foff;
}

static void cp_flash_load_slot(uint8_t dst_slot, uint8_t buf_type,
                               uint32_t pack_off, uint16_t byte_len) {
    uint32_t addr = g_flash_base + pack_off;
    uint8_t req[8] = {
        (uint8_t)(addr & 0xFFu),
        (uint8_t)((addr >> 8) & 0xFFu),
        (uint8_t)((addr >> 16) & 0xFFu),
        (uint8_t)((addr >> 24) & 0xFFu),
        (uint8_t)(byte_len & 0xFFu),
        (uint8_t)(byte_len >> 8),
        dst_slot,
        buf_type
    };
    cp_send_pkt(CMD_FLASH_LOAD, UCP_FLAG_NO_ACK, req, 8);
}

static uint32_t sheet_pack_off(uint8_t sheet_id) {
    switch (sheet_id) {
        case SHEET_AXEL:  return PK_OFF_HERO_AXEL;
        case SHEET_BLAZE: return PK_OFF_HERO_BLAZE;
        case SHEET_SKATE: return PK_OFF_HERO_SKATE;
        case SHEET_ZAN:   return PK_OFF_HERO_ZAN;
        case SHEET_ENEMY: return PK_OFF_ENEMIES_STG1;
        default:          return PK_OFF_ENEMIES_BOSS;
    }
}

void cp_update_hud_slot(uint8_t row_idx, const char *str32) {
    uint16_t off = (uint16_t)(row_idx & 3u) * 32u;
    uint8_t pkt[6 + 32];
    pkt[0] = SLOT_HUD_TEXT;
    pkt[1] = 0x00u;
    pkt[2] = (uint8_t)(off & 0xFFu);
    pkt[3] = (uint8_t)(off >> 8);
    pkt[4] = 128u;
    pkt[5] = 0u;
    memcpy(pkt + 6, str32, 32);
    cp_send_pkt(CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, pkt, sizeof(pkt));
    cp_mark_hud_dirty();
}

static void cp_init_hud_slot(void) {
    uint8_t blank[32];
    memset(blank, ' ', sizeof(blank));
    for (uint8_t r = 0; r < 4u; r++) cp_update_hud_slot(r, (const char *)blank);
}

static void cp_spr_cache_reset(void) {
    for (uint8_t i = 0u; i < SPR_CACHE_SLOTS; i++) g_spr_key[i] = 0xFFFFu;
    g_spr_used_mask = 0u;
    g_spr_rr = 0u;
}

void cp_spr_begin_frame(void) {
    g_spr_used_mask = 0u;
}

uint8_t cp_get_sprite_slot(uint8_t sheet_id, uint8_t frame_idx) {
    uint16_t key = ((uint16_t)sheet_id << 8) | frame_idx;
    for (uint8_t i = 0u; i < SPR_CACHE_SLOTS; i++) {
        if (g_spr_key[i] == key) {
            g_spr_used_mask |= (uint16_t)(1u << i);
            return (uint8_t)(SLOT_SPR_BASE + i);
        }
    }
    /* Evict next slot not yet referenced in the current frame */
    uint8_t pick = g_spr_rr;
    for (uint8_t tries = 0u; tries < SPR_CACHE_SLOTS; tries++) {
        uint8_t cand = (uint8_t)((g_spr_rr + tries) % SPR_CACHE_SLOTS);
        if (!(g_spr_used_mask & (uint16_t)(1u << cand))) {
            pick = cand;
            break;
        }
    }
    g_spr_rr = (uint8_t)((pick + 1u) % SPR_CACHE_SLOTS);
    g_spr_key[pick] = key;
    g_spr_used_mask |= (uint16_t)(1u << pick);

    uint32_t foff = sheet_pack_off(sheet_id) + (uint32_t)frame_idx * SPR_FRAME_BYTES;
    cp_flash_load_slot((uint8_t)(SLOT_SPR_BASE + pick), 0x06u, foff, SPR_FRAME_BYTES);
    return (uint8_t)(SLOT_SPR_BASE + pick);
}

void cp_load_title_assets(void) {
    cp_service_audio();
    cp_send_pkt(CMD_ARENA_RESET, UCP_FLAG_NO_ACK, NULL, 0);
    cp_flash_load_slot(SLOT_TILES,      0x06u, PK_OFF_TILES_STG1,  (uint16_t)PK_LEN_TILES_STG1);
    cp_flash_load_slot(SLOT_MAPS,       0x07u, PK_OFF_MAPS_STG1,   (uint16_t)PK_LEN_MAPS_STG1);
    cp_flash_load_slot(SLOT_FONT,       0x00u, PK_OFF_FONT_4X6,    (uint16_t)PK_LEN_FONT_4X6);
    cp_init_hud_slot();
    cp_flash_load_slot(SLOT_PROPS,      0x06u, PK_OFF_PROPS_SHEET, (uint16_t)PK_LEN_PROPS_SHEET);
    cp_flash_load_slot(SLOT_TITLE_LOGO, 0x06u, PK_OFF_TITLE_LOGO,  (uint16_t)PK_LEN_TITLE_LOGO);
    cp_flash_load_slot(SLOT_TITLE_AXEL, 0x06u, PK_OFF_HERO_AXEL,   SPR_FRAME_BYTES);
    cp_flash_load_slot(SLOT_TITLE_BLAZ, 0x06u, PK_OFF_HERO_BLAZE,  SPR_FRAME_BYTES);
    cp_spr_cache_reset();
    cp_force_full_redraw();
    cp_service_audio();
}

void cp_load_stage1_assets(void) {
    cp_service_audio();
    cp_send_pkt(CMD_ARENA_RESET, UCP_FLAG_NO_ACK, NULL, 0);
    cp_flash_load_slot(SLOT_TILES, 0x06u, PK_OFF_TILES_STG1,  (uint16_t)PK_LEN_TILES_STG1);
    cp_flash_load_slot(SLOT_MAPS,  0x07u, PK_OFF_MAPS_STG1,   (uint16_t)PK_LEN_MAPS_STG1);
    cp_flash_load_slot(SLOT_FONT,  0x00u, PK_OFF_FONT_4X6,    (uint16_t)PK_LEN_FONT_4X6);
    cp_init_hud_slot();
    cp_flash_load_slot(SLOT_PROPS, 0x06u, PK_OFF_PROPS_SHEET, (uint16_t)PK_LEN_PROPS_SHEET);
    /* Pre-allocate all 10 dynamic sprite frame cache slots (476 B each -> 0 fragmentation!) */
    for (uint8_t i = 0u; i < SPR_CACHE_SLOTS; i++) {
        cp_flash_load_slot((uint8_t)(SLOT_SPR_BASE + i), 0x06u, PK_OFF_HERO_AXEL, SPR_FRAME_BYTES);
    }
    cp_spr_cache_reset();
    cp_force_full_redraw();
    cp_service_audio();
}

static uint8_t cp_configure_session(void);

uint8_t cp_init_and_load_pack(void) {
    /* 1. Try unified PA7 online UzeNet + Coprocessor mux (12 KiB arena, 1.79 Mbaud).
     *    If PA7 session is unavailable (e.g. browser before clicking Connect online),
     *    fall back cleanly to standalone binary PING! */
    g_pa7_online = 0u;
    if (!cp_try_pa7_enter()) {
        uint8_t br = ucp_boot_open_exact(UCP_BAUD_1790K, 12288u, 0u, NULL);
        if (br != UCP_BOOT_OK) {
            g_boot_err = br;
            return 0u;
        }
    }
    return cp_configure_session();
}

uint8_t cp_reconnect_transport(uint8_t force_reopen) {
    if (!force_reopen && g_pa7_online) return 1u;

    /* Pause video/audio/RX ISR cleanly while re-entering PA7 online mux or offline standalone.
     * Handles uzenet.us web emulator Connect online / Play as guest / Disconnect resets cleanly! */
    cli();
    g_video_enable = 0u;
    g_audio_enable = 0u;
    UCSR0B &= (uint8_t)~(1 << RXCIE0);
    g_uart_rx_head = 0u;
    g_uart_rx_tail = 0u;
    g_wr_row_ready = 0u;
    g_pa7_online = 0u;

    /* Exit standalone coprocessor cleanly before PA7 trigger pulse (no-op if already reset) */
    cp_send_pkt(0xFFu, UCP_FLAG_NO_ACK, NULL, 0u);
    _delay_ms(6);

    if (!cp_try_pa7_enter()) {
        /* Offline -> restore standalone coprocessor session seamlessly */
        (void)ucp_boot_open_exact(UCP_BAUD_1790K, 12288u, 0u, NULL);
    }

    (void)cp_configure_session();
    g_uart_rx_head = 0u;
    g_uart_rx_tail = 0u;
    g_wr_row_ready = 0u;
    g_video_enable = 1u;
    sei();
    return g_pa7_online;
}

uint8_t cp_upgrade_to_pa7_online(void) {
    return cp_reconnect_transport(0u);
}

static uint8_t cp_configure_session(void) {
    /* 2. Ensure SOR3DATA.BIN is cached in ESP8266 4 MiB FLASH_SLOT (streaming from SD on miss) */
    g_flash_base = cp_ensure_flash_pack();
    if (g_flash_base == 0xFFFFFFFFUL) return 0u;

    /* 3. Configure 128x96 PACKED_4BPP framebuffer (6,144 B -> leaves ~7.4 KiB for APU in 28 KiB online cap!) */
    uint8_t fbcfg[20];
    memset(fbcfg, 0, sizeof(fbcfg));
    fbcfg[0] = (uint8_t)(FB_W & 0xFFu); fbcfg[1] = (uint8_t)(FB_W >> 8);
    fbcfg[2] = (uint8_t)(FB_H & 0xFFu); fbcfg[3] = (uint8_t)(FB_H >> 8);
    fbcfg[4] = FB_FMT_4BPP;
    fbcfg[5] = 0u;
    fbcfg[6] = FB_FLAG_PACK4;
    cp_send_pkt(CMD_FB_CONFIG, 0, fbcfg, sizeof(fbcfg));
    if (!cp_wait_ack(120u)) { g_boot_err = 50u; return 0u; }

    /* 4. Configure 8-voice ESP8266 APU (voices 0..3 = UZM1 music, 4..7 = SoR3 PCM8 SFX!) */
    uint8_t apucfg[24];
    memset(apucfg, 0, sizeof(apucfg));
    apucfg[0]  = 8u;     /* num_voices */
    apucfg[1]  = 0x02u;  /* COPROC_APU_FLAG_SOFT_CLIP */
    apucfg[2]  = 2u;     /* COPROC_APU_OUT_MONO_ADPCM4_FAST16 */
    apucfg[3]  = 1u;     /* oversample = 1x */
    apucfg[4]  = 0x76u; apucfg[5] = 0x3Du; /* 15,734 Hz */
    apucfg[12] = 60u;    /* tick_hz = 60 */
    apucfg[14] = 230u;   /* master_vol */
    apucfg[16] = 1u;     /* LP1 warm Genesis filter */
    apucfg[17] = 195u;
    apucfg[18] = 248u;
    cp_send_pkt(CMD_APU_CONFIG, 0, apucfg, sizeof(apucfg));
    if (!cp_wait_ack(120u)) { g_boot_err = 51u; return 0u; }

    /* 5. Register all 8 authentic extracted SoR3 DPCM SFX in ESP8266 Flash (0 B DRAM!) */
    uint8_t smap[2 + NUM_SOR3_SFX * 24];
    memset(smap, 0, sizeof(smap));
    smap[0] = NUM_SOR3_SFX;
    for (uint8_t i = 0; i < NUM_SOR3_SFX; i++) {
        uint8_t *e = smap + 2 + (uint16_t)i * 24u;
        uint32_t soff = g_flash_base + pgm_read_dword(&g_sfx_off[i]);
        uint16_t slen = pgm_read_word(&g_sfx_len[i]);
        e[0] = i;
        e[1] = 5u;              /* COPROC_APU_SRC_PCM8 */
        e[2] = (uint8_t)(0x02u | 0x04u); /* UNSIGNED | FLASH */
        e[3] = 0u;
        e[4] = (uint8_t)(soff & 0xFFu);
        e[5] = (uint8_t)((soff >> 8) & 0xFFu);
        e[6] = (uint8_t)((soff >> 16) & 0xFFu);
        e[7] = (uint8_t)((soff >> 24) & 0xFFu);
        e[8] = (uint8_t)(slen & 0xFFu);
        e[9] = (uint8_t)(slen >> 8);
        e[16] = (uint8_t)(slen & 0xFFu);
        e[17] = (uint8_t)(slen >> 8);
        e[20] = (uint8_t)(7867u & 0xFFu);
        e[21] = (uint8_t)(7867u >> 8);
    }
    cp_send_pkt(CMD_APU_SAMPLE_MAP, UCP_FLAG_NO_ACK, smap, sizeof(smap));

    /* 6. Mount 4-song UZM1 Genesis industrial-techno pack directly from ESP Flash! */
    uint32_t mod_addr = g_flash_base + PK_OFF_UZM1_MUSIC;
    uint8_t ml[12] = {
        0x11u, /* COPROC_APU_W_MOD_LOAD */
        0x07u, /* FLASH | AUTOPLAY | LOOP_SONG */
        0u,
        0u,    /* base_voice = 0 (voices 0..3) */
        (uint8_t)(mod_addr & 0xFFu),
        (uint8_t)((mod_addr >> 8) & 0xFFu),
        (uint8_t)((mod_addr >> 16) & 0xFFu),
        (uint8_t)((mod_addr >> 24) & 0xFFu),
        SONG_TITLE,
        1u,    /* INTERP_LINEAR */
        205u,  /* music_vol */
        0u
    };
    cp_send_pkt(CMD_APU_WRITE, UCP_FLAG_NO_ACK, ml, sizeof(ml));

    /* 7. Load initial Title Screen assets from ESP Flash -> 12 KiB Arena! */
    cp_load_title_assets();
    cp_set_palette_idx(0u);

    /* 8. Pre-fill audio ring buffer (2 full frames of cushion) and arm audio! */
    memset(g_audio_ring, 128, sizeof(g_audio_ring));
    g_audio_rpos = 0;
    g_audio_wpos = 0;
    g_adpcm_state = 0;
    g_adpcm_accum = 128;
    cp_service_audio();
    cp_service_audio();
    g_audio_enable = 1;

    return 1u;
}

/* ---- Fast header receiver with seamless 0x7E UzeNet Room demux ---- */
static uint8_t cp_recv_hdr_fast(uint8_t *out_op, uint16_t *out_len, uint8_t *out_flags) {
    uint8_t b = 0;
    for (uint16_t tries = 0; tries < 256u; tries++) {
        if (!fast_rx_u8(&b)) return 0u;
        if (g_pa7_online && cp_demux_7e_byte(b, 1u)) continue;
        if (b == UCP_SYNC) {
            uint8_t op, seq, fl, lo, hi;
            if (!fast_rx_u8(&op) || !fast_rx_u8(&seq) || !fast_rx_u8(&fl) ||
                !fast_rx_u8(&lo) || !fast_rx_u8(&hi)) return 0u;
            *out_op = op;
            *out_flags = fl;
            *out_len = (uint16_t)lo | ((uint16_t)hi << 8);
            return 1u;
        }
        if (b == UCP_SHORT) {
            uint8_t op, len8;
            if (!fast_rx_u8(&op) || !fast_rx_u8(&len8)) return 0u;
            *out_op = op;
            *out_flags = UCP_FLAG_NO_CRC;
            *out_len = len8;
            return 1u;
        }
    }
    return 0u;
}

void cp_service_audio(void) {
    uint16_t rp;
    uint8_t sreg = SREG;
    cli();
    rp = g_audio_rpos;
    SREG = sreg;
    uint16_t used = (g_audio_wpos - rp) & AUDIO_RING_MASK;
    uint16_t free_s = AUDIO_RING_MASK - used;
    if (free_s < 280u) return;

    uint16_t want = 262u;
    uint8_t req[4] = { (uint8_t)(want & 0xFFu), (uint8_t)(want >> 8), 0xFFu, 0u };
    cp_send_short(CMD_APU_RENDER, req, 4);

    uint8_t op = 0, fl = 0;
    uint16_t len = 0;
    if (!cp_recv_hdr_fast(&op, &len, &fl)) return;
    if (op != RSP_APU_PCM || len < 4u) {
        cp_skip_bytes(len, fl);
        return;
    }
    uint8_t rhdr[4];
    for (uint8_t i = 0; i < 4u; i++) {
        if (!fast_rx_u8(&rhdr[i])) return;
    }
    uint16_t scount = (uint16_t)rhdr[0] | ((uint16_t)rhdr[1] << 8);
    uint16_t dbytes = (uint16_t)(len - 4u);
    uint8_t raw[144];
    uint16_t take = (dbytes <= sizeof(raw)) ? dbytes : (uint16_t)sizeof(raw);
    uint16_t got = 0;
    for (uint16_t i = 0; i < take; i++) {
        if (!fast_rx_u8(&raw[i])) break;
        got++;
    }
    if (dbytes > take) {
        cp_skip_bytes((uint16_t)(dbytes - take), fl);
    } else if (!(fl & UCP_FLAG_NO_CRC)) {
        uint8_t crc;
        (void)fast_rx_u8(&crc);
    }

    uint16_t wp = g_audio_wpos;
    uint16_t out_n = 0;
    uint8_t st = g_adpcm_state;
    uint8_t acc = g_adpcm_accum;
    for (uint16_t i = 0; i < got; i++) {
        uint8_t packed = raw[i];
        if (out_n < scount) {
            g_audio_ring[wp++ & AUDIO_RING_MASK] = adpcm4_step(packed & 0x0Fu, &st, &acc);
            out_n++;
        }
        if (out_n < scount) {
            g_audio_ring[wp++ & AUDIO_RING_MASK] = adpcm4_step(packed >> 4, &st, &acc);
            out_n++;
        }
    }
    g_adpcm_state = st;
    g_adpcm_accum = acc;
    g_audio_wpos = wp & AUDIO_RING_MASK;
}

static void spiram_write_row_direct(uint8_t y) {
    uint16_t off = (uint16_t)y * FB_ROW_BYTES;
    if (!g_fb_front_idx) off |= 0x2000u;
    (void)SPSR;
    (void)SPDR;
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x02u);
    spi_xfer(0x00u);
    spi_xfer((uint8_t)(off >> 8));
    spi_xfer((uint8_t)(off & 0xFFu));
    const uint8_t *src = &g_row_io[1];
    for (uint8_t i = 0; i < FB_ROW_BYTES; i++) {
        SPDR = *src;
        src += 2;
        while (!(SPSR & (1 << SPIF))) {
            uart_drain_one_main();
        }
    }
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
}

static inline void decode_one_row_to_back(uint8_t y, uint16_t *rem) {
    if (in_safe_vblank_now()) {
        if (g_wr_row_ready) {
            uint8_t py = g_wr_row_y;
            g_wr_row_ready = 0u;
            spiram_write_row_direct(py);
        }
        rle_decode_to_spiram_asm(y, rem);
    } else {
        while (!in_safe_vblank_now() && in_any_blank_now()) {
            uart_drain_one_main();
        }
        while (g_wr_row_ready) {
            uart_drain_one_main();
            if (in_safe_vblank_now()) {
                uint8_t py = g_wr_row_y;
                g_wr_row_ready = 0u;
                spiram_write_row_direct(py);
                break;
            }
        }
        if (in_safe_vblank_now()) {
            rle_decode_to_spiram_asm(y, rem);
        } else {
            rle_decode_row_asm(&g_row_io[1], rem);
            g_wr_row_y = y;
            g_wr_row_ready = 1u;
        }
    }
}

static uint8_t stream_rle_span_to_back(uint8_t y_start, uint8_t y_end) {
    uint8_t y = y_start;
    while (y < y_end) {
        uint8_t early = in_early_vblank_now();
        uint8_t want = (uint8_t)(y_end - y);
        uint8_t maxw = early ? 10u : 4u;
        if (want > maxw) want = maxw;
        /* Keep every reply <= 256 B so g_uart_rx_buf[256] can NEVER wrap! */
        uint8_t req[6] = { y, 0u, want, 0u, FB_PACK_RLE, 0x10u };
        cp_send_short(CMD_FB_READ_LINES, req, 6);

        uint8_t op = 0, fl = 0;
        uint16_t len = 0;
        if (!cp_recv_hdr_fast(&op, &len, &fl)) return 0u;
        if (op != RSP_FB_LINES || len < 8u) {
            cp_skip_bytes(len, fl);
            return 0u;
        }
        uint8_t rhdr[8];
        for (uint8_t i = 0; i < 8u; i++) {
            if (!fast_rx_u8(&rhdr[i])) return 0u;
        }
        uint8_t lines_got = rhdr[2];
        uint16_t rem = (uint16_t)(len - 8u);
        for (uint8_t li = 0; li < lines_got && y < y_end; li++) {
            decode_one_row_to_back(y, &rem);
            y++;
        }
        if (rem || !(fl & UCP_FLAG_NO_CRC)) cp_skip_bytes(rem, fl);
        if (lines_got == 0u) break;
    }
    return 1u;
}

uint8_t cp_draw_and_stream_frame(const uint8_t *draw_ops, uint16_t draw_len,
                                 uint8_t gameplay_hud_skip) {
    cp_send_pkt(CMD_FB_DRAW, UCP_FLAG_NO_ACK, draw_ops, draw_len);

    uint8_t y0 = 0u;
    if (gameplay_hud_skip && g_fb_resync_frames == 0u && g_hud_stream_frames == 0u) {
        /* HUD rows 0..15 unchanged in both FB0 & FB1 -> stream only playfield 16..95! */
        y0 = 16u;
    }
    if (!stream_rle_span_to_back(y0, FB_H)) return 0u;

    if (g_fb_resync_frames > 0u) g_fb_resync_frames--;
    if (g_hud_stream_frames > 0u) g_hud_stream_frames--;

    /* Flush final queued row safely; caller flips g_fb_front_idx inside VBlank! */
    while (g_wr_row_ready) {
        uart_drain_one_main();
        if (in_safe_vblank_now()) {
            uint8_t py = g_wr_row_y;
            g_wr_row_ready = 0u;
            spiram_write_row_direct(py);
            break;
        }
    }

    return 1u;
}

/* ---- Audio Helpers: UZM1 Music + Authentic SoR3 PCM8 SFX from ESP Flash ---- */
void cp_music_select(uint8_t song_idx, uint8_t loop) {
    uint8_t ctl[6] = {
        0x12u,              /* COPROC_APU_W_MOD_CTL */
        1u,                 /* COPROC_APU_MOD_CTL_PLAY */
        song_idx,
        loop ? 0x04u : 0u,  /* COPROC_APU_MOD_FLAG_LOOP_SONG = (1u << 2) */
        0u, 0u
    };
    cp_send_pkt(CMD_APU_WRITE, UCP_FLAG_NO_ACK, ctl, sizeof(ctl));
}

void cp_sfx_play(uint8_t sfx_id, uint8_t vol) {
    if (sfx_id >= NUM_SOR3_SFX) return;
    uint8_t v = (uint8_t)(4u + (g_sfx_rr & 3u));
    g_sfx_rr++;
    uint8_t trig[16] = {
        0x01u,              /* COPROC_APU_W_TRIGGER */
        v,                  /* voice 4..7 */
        5u,                 /* COPROC_APU_SRC_PCM8 */
        0u,
        sfx_id,             /* sample_id in ESP Flash! */
        1u,                 /* INTERP_LINEAR */
        vol,
        0u,                 /* pan center */
        0x00u, 0x80u, 0x00u, 0x00u, /* pitch_q16 = 0x00008000 (7867 Hz / 15734 Hz) */
        0x0Du,              /* GATE_ON | RST_PHASE | RST_ENV */
        0u, 0u, 0u
    };
    cp_send_pkt(CMD_APU_WRITE, UCP_FLAG_NO_ACK, trig, sizeof(trig));
}
