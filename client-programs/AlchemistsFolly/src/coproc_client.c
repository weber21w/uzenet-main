/*
 * coproc_client.c - ESP8266 Coprocessor GPU + 8-Voice UZMOD/SFX APU +
 *                   128 KiB SPI RAM + UMX1 UzeNet bridge for Alchemist's Folly.
 */
#include "coproc_client.h"
#include "assets_data.h"
#ifndef COPROC_OPEN_FLAG_SHORT_ACK
#define COPROC_OPEN_FLAG_BORROW_NET  (1u << 0)
#define COPROC_OPEN_FLAG_ARENA_RANGE (1u << 1)
#define COPROC_OPEN_FLAG_AUTO_BORROW (1u << 2)
#define COPROC_OPEN_FLAG_SHORT_ACK   (1u << 3)
#define COPROC_OPEN_ARENA_RANGE(min_kb, max_kb) \
    ((uint16_t)(((uint16_t)(min_kb) & 0xFFu) | (((uint16_t)(max_kb) & 0xFFu) << 8)))
#endif
#include "un_coproc_boot.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <string.h>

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

#define FB_FMT_4BPP      0x03u
#define FB_PACK_RLE      0x01u
#define FB_PACK_DIRTY_RLE 0x05u
#define FB_FLAG_KEEP_PREV (1u << 4)
#define FB_FLAG_PACK4    (1u << 6)

/* ---- Shared ISR globals (256B aligned tables for video_4bpp.S) ---- */
volatile uint16_t g_scanline = 0;
volatile uint8_t  g_video_enable = 0;
volatile uint8_t  g_audio_enable = 0;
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
uint8_t g_cp_ready = 0;
uint8_t g_cp_has_umx = 0;
uint8_t g_cp_use_dirty = 0;

extern uint8_t rle_decode_row_asm(uint8_t *dst_stride2, uint16_t *rem_ptr);
extern uint8_t rle_decode_to_spiram_asm(uint8_t y, uint16_t *rem_ptr);

static uint8_t  g_seq = 1;
static uint8_t  g_adpcm_state = 0;
static uint8_t  g_adpcm_accum = 128;
static uint8_t  g_fb_resync_frames = 2u;
static uint8_t  g_prev_dirty[12] = {
    0xFFu,0xFFu,0xFFu,0xFFu,0xFFu,0xFFu,0xFFu,0xFFu,0xFFu,0xFFu,0xFFu,0xFFu
};

/* ---- ADPCM4_FAST16 LUT in PROGMEM (saves 128 B SRAM for 8-player Hero array!) ---- */
static const uint8_t k_adpcm_mag_delta[128] PROGMEM = {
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
    uint8_t d = pgm_read_byte(&k_adpcm_mag_delta[((*st) << 3) | mag]);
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

    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x01u);
    spi_xfer(0x40u);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);

    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x02u);
    spi_xfer(0x00u); spi_xfer(0x00u); spi_xfer(0x00u);
    for (uint16_t i = 0; i < 16384u; i++) spi_xfer(0x11u); /* dark slate */
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
}

void cp_set_palette_P(const uint8_t *pal16_pgm) {
    uint8_t pal[16];
    for (uint8_t i = 0; i < 16u; i++) pal[i] = pgm_read_byte(pal16_pgm + i);
    for (uint16_t i = 0; i < 256u; i++) g_pal_hi[i] = pal[i >> 4];
}

static inline uint8_t in_safe_vblank_now(void) {
    uint8_t hi = *((volatile uint8_t *)&g_scanline + 1);
    if (hi) return 1u;
    uint8_t lo = *((volatile uint8_t *)&g_scanline);
    return (lo >= 232u || lo <= 32u);
}

static inline uint8_t in_early_vblank_now(void) {
    /* True on scanlines 232..261 and 0..6 (>= 26 blank lines before line 32 -> 100% safe for CAP512!) */
    uint8_t hi = *((volatile uint8_t *)&g_scanline + 1);
    if (hi) return 1u;
    uint8_t lo = *((volatile uint8_t *)&g_scanline);
    return (lo >= 232u || lo <= 6u);
}

uint8_t cp_in_safe_vblank(void) {
    return in_safe_vblank_now();
}

static inline void tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

static inline uint8_t fast_rx_u8(uint8_t *out) {
    uint8_t t = g_uart_rx_tail;
    if (t != g_uart_rx_head) {
        *out = g_uart_rx_buf[t];
        g_uart_rx_tail = (uint8_t)(t + 1u);
        return 1u;
    }
    uint16_t guard = 26000u;
    while (t == g_uart_rx_head) {
        if (UCSR0A & (1 << RXC0)) {
            cli();
            if (t != g_uart_rx_head) {
                *out = g_uart_rx_buf[t];
                g_uart_rx_tail = (uint8_t)(t + 1u);
                sei();
                return 1u;
            }
            if (UCSR0A & (1 << RXC0)) {
                *out = UDR0;
                sei();
                return 1u;
            }
            sei();
        }
        if (--guard == 0u) return 0u;
    }
    *out = g_uart_rx_buf[t];
    g_uart_rx_tail = (uint8_t)(t + 1u);
    return 1u;
}

static uint8_t rx_u8(uint8_t *out, uint16_t timeout_ticks) {
    while (timeout_ticks--) {
        uint16_t inner = 240u;
        while (inner--) {
            uint8_t t = g_uart_rx_tail;
            if (t != g_uart_rx_head) {
                *out = g_uart_rx_buf[t];
                g_uart_rx_tail = (uint8_t)(t + 1u);
                return 1u;
            }
            if (UCSR0A & (1 << RXC0)) {
                cli();
                if (t != g_uart_rx_head) {
                    *out = g_uart_rx_buf[t];
                    g_uart_rx_tail = (uint8_t)(t + 1u);
                    sei();
                    return 1u;
                }
                if (UCSR0A & (1 << RXC0)) {
                    *out = UDR0;
                    sei();
                    return 1u;
                }
                sei();
            }
        }
    }
    return 0u;
}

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

static void cp_send_pkt_P(uint8_t op, uint8_t flags,
                          const uint8_t *hdr, uint8_t hdr_len,
                          const uint8_t *pgm_data, uint16_t pgm_len) {
    uint16_t total = (uint16_t)hdr_len + pgm_len;
    tx_u8(UCP_SYNC);
    tx_u8(op);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(flags | UCP_FLAG_NO_CRC));
    tx_u8((uint8_t)(total & 0xFFu));
    tx_u8((uint8_t)(total >> 8));
    for (uint8_t i = 0; i < hdr_len; i++) tx_u8(hdr[i]);
    for (uint16_t i = 0; i < pgm_len; i++) tx_u8(pgm_read_byte(pgm_data + i));
}

static uint8_t cp_recv_hdr(uint8_t *out_op, uint16_t *out_len, uint8_t *out_flags, uint16_t timeout) {
    uint8_t b = 0;
    for (uint16_t tries = 0; tries < 512u; tries++) {
        if (!rx_u8(&b, timeout)) return 0u;
        if (b == UCP_SYNC) {
            uint8_t op, seq, fl, lo, hi;
            if (!rx_u8(&op, timeout) || !rx_u8(&seq, timeout) || !rx_u8(&fl, timeout) ||
                !rx_u8(&lo, timeout) || !rx_u8(&hi, timeout)) return 0u;
            *out_op = op; *out_flags = fl;
            *out_len = (uint16_t)lo | ((uint16_t)hi << 8);
            return 1u;
        }
        if (b == UCP_SHORT) {
            uint8_t op, len8;
            if (!rx_u8(&op, timeout) || !rx_u8(&len8, timeout)) return 0u;
            *out_op = op; *out_flags = UCP_FLAG_NO_CRC; *out_len = len8;
            return 1u;
        }
    }
    return 0u;
}

static uint8_t cp_recv_hdr_fast(uint8_t *out_op, uint16_t *out_len, uint8_t *out_flags) {
    uint8_t b = 0;
    for (uint16_t tries = 0; tries < 256u; tries++) {
        if (!fast_rx_u8(&b)) return 0u;
        if (b == UCP_SYNC) {
            uint8_t op, seq, fl, lo, hi;
            if (!fast_rx_u8(&op) || !fast_rx_u8(&seq) || !fast_rx_u8(&fl) ||
                !fast_rx_u8(&lo) || !fast_rx_u8(&hi)) return 0u;
            *out_op = op; *out_flags = fl;
            *out_len = (uint16_t)lo | ((uint16_t)hi << 8);
            return 1u;
        }
        if (b == UCP_SHORT) {
            uint8_t op, len8;
            if (!fast_rx_u8(&op) || !fast_rx_u8(&len8)) return 0u;
            *out_op = op; *out_flags = UCP_FLAG_NO_CRC; *out_len = len8;
            return 1u;
        }
    }
    return 0u;
}

static void cp_skip_bytes(uint16_t n, uint8_t flags) {
    uint8_t b;
    if (!(flags & UCP_FLAG_NO_CRC)) n++;
    while (n--) { if (!rx_u8(&b, 40u)) break; }
}

static uint8_t cp_recv_exact(uint8_t *dst, uint16_t n, uint8_t flags) {
    for (uint16_t i = 0; i < n; i++) {
        if (!rx_u8(&dst[i], 80u)) return 0u;
    }
    if (!(flags & UCP_FLAG_NO_CRC)) {
        uint8_t crc; (void)rx_u8(&crc, 40u);
    }
    return 1u;
}

static void cp_arena_upload_P(uint8_t slot_id, uint8_t buf_type,
                              uint16_t total_bytes, uint16_t dst_off,
                              const uint8_t *pgm_src, uint16_t chunk_total) {
    uint16_t sent = 0;
    while (sent < chunk_total) {
        uint16_t n = chunk_total - sent;
        if (n > 240u) n = 240u;
        uint8_t hdr[6] = {
            slot_id, buf_type,
            (uint8_t)((dst_off + sent) & 0xFFu), (uint8_t)((dst_off + sent) >> 8),
            (uint8_t)(total_bytes & 0xFFu),      (uint8_t)(total_bytes >> 8)
        };
        cp_send_pkt_P(COPROC_CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, hdr, 6, pgm_src + sent, n);
        sent += n;
    }
}

/* ---- Voice Chat: 64-byte packed IMA-ADPCM4 ring (128 samples @ 3,933 Hz = 32.5 ms) ---- */
#define VOICE_RING_MASK  63u
static uint8_t g_voice_ring[64];
static uint8_t g_voice_wr = 0u, g_voice_rd = 0u;
static uint8_t g_voice_nib_hi = 0u;
static uint8_t g_voice_rep = 0u;
static int8_t  g_voice_cur = 0;
static int16_t g_vima_pred = 0;
static uint8_t g_vima_idx = 0u;

static const int8_t k_ima_idx[8] PROGMEM = { -1, -1, -1, -1, 2, 4, 6, 8 };
static const uint16_t k_ima_step[89] PROGMEM = {
    7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,
    50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,
    337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,
    2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,
    15289,16818,18500,20350,22385,24623,27086,29794,32767
};

static int8_t __attribute__((noinline)) voice_ima_next(void) {
    if (g_voice_rd == g_voice_wr) return 0;
    uint8_t byte = g_voice_ring[g_voice_rd];
    uint8_t nib = g_voice_nib_hi ? (byte >> 4) : (byte & 0x0Fu);
    if (g_voice_nib_hi) {
        g_voice_nib_hi = 0u;
        g_voice_rd = (uint8_t)((g_voice_rd + 1u) & VOICE_RING_MASK);
    } else {
        g_voice_nib_hi = 1u;
    }
    uint16_t step = pgm_read_word(&k_ima_step[g_vima_idx]);
    int32_t diff = (int32_t)(step >> 3);
    if (nib & 1u) diff += (int32_t)(step >> 2);
    if (nib & 2u) diff += (int32_t)(step >> 1);
    if (nib & 4u) diff += (int32_t)step;
    int32_t p = (int32_t)g_vima_pred + ((nib & 8u) ? -diff : diff);
    if (p > 32767) p = 32767; else if (p < -32768) p = -32768;
    g_vima_pred = (int16_t)p;
    int8_t ni = (int8_t)g_vima_idx + (int8_t)pgm_read_byte(&k_ima_idx[nib & 7u]);
    if (ni < 0) ni = 0; else if (ni > 88) ni = 88;
    g_vima_idx = (uint8_t)ni;
    return (int8_t)(g_vima_pred >> 8);
}

void cp_voice_push_rx(const uint8_t *adpcm, uint8_t len, uint8_t flags) {
    if (flags & 0x01u) {
        g_vima_pred = 0; g_vima_idx = 0u;
    }
    for (uint8_t i = 0; i < len; i++) {
        uint8_t nxt = (uint8_t)((g_voice_wr + 1u) & VOICE_RING_MASK);
        if (nxt == g_voice_rd) {
            g_voice_rd = (uint8_t)((g_voice_rd + 1u) & VOICE_RING_MASK);
            g_voice_nib_hi = 0u;
        }
        g_voice_ring[g_voice_wr] = adpcm[i];
        g_voice_wr = nxt;
    }
}

/* ---- Port 2 UzeMic UzeBus Driver (atomic sbi/cbi preserving PA4 & PA7!) ---- */
#define UBUS_LATCH _BV(PA2)
#define UBUS_CLK   _BV(PA3)
#define UBUS_P2    _BV(PA1)

static void __attribute__((noinline)) ubus_start(void) {
    PORTA |= UBUS_CLK; PORTA &= (uint8_t)~UBUS_LATCH; _delay_us(2);
    PORTA &= (uint8_t)~UBUS_CLK; PORTA |= UBUS_LATCH; _delay_us(2);
    PORTA &= (uint8_t)~UBUS_LATCH; PORTA |= UBUS_CLK; _delay_us(2);
}

static uint8_t __attribute__((noinline)) ubus_xfer_p2(uint8_t tx) {
    uint8_t rx = 0u;
    for (uint8_t b = 0u; b < 8u; b++) {
        if (tx & 0x80u) PORTA |= UBUS_LATCH;
        else            PORTA &= (uint8_t)~UBUS_LATCH;
        tx <<= 1;
        PORTA |= UBUS_CLK;
        PORTA &= (uint8_t)~UBUS_CLK;
        rx <<= 1;
        if (PINA & UBUS_P2) rx |= 1u;
        PORTA |= UBUS_CLK;
    }
    return rx;
}

static void __attribute__((noinline)) ubus_idle(void) {
    PORTA &= (uint8_t)~UBUS_LATCH;
    PORTA |= UBUS_CLK;
}

static uint8_t __attribute__((noinline)) ubus_cmd(uint8_t c, uint8_t arg) {
    ubus_start();
    (void)ubus_xfer_p2(c);
    uint8_t r = ubus_xfer_p2(arg);
    (void)ubus_xfer_p2(0u);
    ubus_idle();
    return r;
}

uint8_t cp_mic_probe(void) {
    uint8_t id = ubus_cmd(0xA0u, 0u);
    if (id != 0x4Du) id = ubus_cmd(0xA0u, 0u);
    if (id == 0x4Du) {
        (void)ubus_cmd(0xA2u, 0x21u); /* RATE_3933 | RESET_BUF */
        return 1u;
    }
    return 0u;
}

uint8_t cp_mic_read(uint8_t *dst, uint8_t max_len, uint8_t *flags_out) {
    ubus_start();
    (void)ubus_xfer_p2(0xA1u);
    uint8_t mf = ubus_xfer_p2(0u);
    uint8_t av = ubus_xfer_p2(0u);
    uint8_t n = (av > max_len) ? max_len : av;
    for (uint8_t i = 0u; i < n; i++) dst[i] = ubus_xfer_p2(0u);
    if (av > max_len) (void)ubus_xfer_p2(0xAFu);
    ubus_idle();
    if (flags_out) *flags_out = mf;
    return n;
}

static uint8_t __attribute__((noinline)) cp_flash_write_chunk(uint32_t waddr, const uint8_t *data, uint8_t clen) {
    uint8_t whdr[8] = {
        (uint8_t)(waddr & 0xFFu), (uint8_t)((waddr >> 8) & 0xFFu),
        (uint8_t)((waddr >> 16) & 0xFFu), (uint8_t)((waddr >> 24) & 0xFFu),
        clen, 0u, 0u, 0u
    };
    tx_u8(UCP_SYNC); tx_u8(COPROC_CMD_FLASH_WRITE); tx_u8(g_seq++);
    tx_u8(UCP_FLAG_NO_CRC);
    tx_u8((uint8_t)((8u + clen) & 0xFFu)); tx_u8((uint8_t)((8u + clen) >> 8));
    for (uint8_t j = 0; j < 8u; j++) tx_u8(whdr[j]);
    for (uint8_t j = 0; j < clen; j++) tx_u8(data[j]);
    uint8_t op = 0, fl = 0; uint16_t len = 0;
    if (!cp_recv_hdr(&op, &len, &fl, 120u)) return 0u;
    cp_skip_bytes(len, fl);
    return 1u;
}

static uint32_t cp_upload_uzm1_flash(void) {
    uint8_t open_req[20];
    memset(open_req, 0, sizeof(open_req));
    open_req[0] = 0u; /* OPEN */
    memcpy(open_req + 4, "ALCHEM01", 8);
    uint32_t plen = UZM1_PACK_LEN;
    uint32_t crc  = UZM1_PACK_CRC32;
    open_req[12] = (uint8_t)(plen & 0xFFu);
    open_req[13] = (uint8_t)((plen >> 8) & 0xFFu);
    open_req[14] = (uint8_t)((plen >> 16) & 0xFFu);
    open_req[15] = (uint8_t)((plen >> 24) & 0xFFu);
    open_req[16] = (uint8_t)(crc & 0xFFu);
    open_req[17] = (uint8_t)((crc >> 8) & 0xFFu);
    open_req[18] = (uint8_t)((crc >> 16) & 0xFFu);
    open_req[19] = (uint8_t)((crc >> 24) & 0xFFu);

    cp_send_pkt(COPROC_CMD_FLASH_SLOT, 0, open_req, 20);
    uint8_t op = 0, fl = 0; uint16_t len = 0; uint8_t rsp[16];
    if (!cp_recv_hdr(&op, &len, &fl, 120u) || op != COPROC_RSP_FLASH_SLOT || len < 16u) {
        if (len) cp_skip_bytes(len, fl);
        return 0xFFFFFFFFUL;
    }
    if (!cp_recv_exact(rsp, 16u, fl)) return 0xFFFFFFFFUL;

    uint8_t status = rsp[0];
    uint32_t foff = (uint32_t)rsp[4] | ((uint32_t)rsp[5] << 8) |
                    ((uint32_t)rsp[6] << 16) | ((uint32_t)rsp[7] << 24);
    if (status == 1u) return foff; /* HIT */
    if (status != 2u) return 0xFFFFFFFFUL;

    /* Stream-decompress zero-run RLE g_uzm1_rle into ESP8266 Flash cache (0 B ESP DRAM!) */
    uint8_t chunk[64];
    uint8_t clen = 0u;
    uint16_t rpos = 0u;
    uint32_t out_off = 0UL;
    while (rpos < UZM1_RLE_LEN && out_off + clen < UZM1_PACK_LEN) {
        uint8_t b = pgm_read_byte(g_uzm1_rle + rpos++);
        uint8_t rep = 1u;
        if (b == 0u && rpos < UZM1_RLE_LEN) rep = pgm_read_byte(g_uzm1_rle + rpos++);
        while (rep-- && out_off + clen < UZM1_PACK_LEN) {
            chunk[clen++] = b;
            if (clen == sizeof(chunk)) {
                if (!cp_flash_write_chunk(foff + out_off, chunk, clen)) return 0xFFFFFFFFUL;
                out_off += clen;
                clen = 0u;
            }
        }
    }
    if (clen > 0u) {
        if (!cp_flash_write_chunk(foff + out_off, chunk, clen)) return 0xFFFFFFFFUL;
    }

    open_req[0] = 1u; /* COMMIT */
    cp_send_pkt(COPROC_CMD_FLASH_SLOT, 0, open_req, 20);
    if (!cp_recv_hdr(&op, &len, &fl, 160u) || op != COPROC_RSP_FLASH_SLOT || len < 16u) {
        if (len) cp_skip_bytes(len, fl);
        return 0xFFFFFFFFUL;
    }
    if (!cp_recv_exact(rsp, 16u, fl)) return 0xFFFFFFFFUL;
    return (rsp[0] == 5u) ? foff : 0xFFFFFFFFUL;
}

uint8_t cp_init_and_upload(void) {
    /* Binary open WITHOUT BORROW_NET so live UMX1 Wi-Fi networking stays active!
     * Exact 8 KiB arena leaves >2.4 KiB free on physical ESP8266's 29,696 B heap. */
    ucp_boot_pong_t pong;
    memset(&pong, 0, sizeof(pong));
    uint8_t br = ucp_boot_open_exact(UCP_BAUD_3580K, ALCH_ARENA_REQ, 0u, &pong);
    if (br == UCP_BOOT_BAUD_FAIL) {
        br = ucp_boot_open_exact(UCP_BAUD_1790K, ALCH_ARENA_REQ, 0u, &pong);
    }
    if (br == UCP_BOOT_BAUD_FAIL) {
        br = ucp_boot_open_exact(UCP_BAUD_895K, ALCH_ARENA_REQ, 0u, &pong);
    }
    if (br != UCP_BOOT_OK) return 0u;

    cli();
    g_uart_rx_head = 0u;
    g_uart_rx_tail = 0u;
    while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
    sei();
    g_cp_ready = 1u;
    g_cp_has_umx = (pong.capabilities & COPROC_CAP_UMX_BRIDGE) ? 1u : 0u;

    cp_send_pkt(COPROC_CMD_ARENA_RESET, UCP_FLAG_NO_ACK, NULL, 0);

    /* Upload tiles, empty 32x32 map reservation, sprites, font, and text slot */
    cp_arena_upload_P(SLOT_TILES, 0x06u, sizeof(g_tiles_4bpp), 0u,
                      g_tiles_4bpp, sizeof(g_tiles_4bpp));

    {
        uint8_t mhdr[6 + 16];
        memset(mhdr, 0, sizeof(mhdr));
        mhdr[0] = SLOT_MAP; mhdr[1] = 0x07u;
        mhdr[4] = (uint8_t)(1024u & 0xFFu); mhdr[5] = (uint8_t)(1024u >> 8);
        cp_send_pkt(COPROC_CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, mhdr, sizeof(mhdr));
    }

    cp_arena_upload_P(SLOT_SPRITES, 0x06u, sizeof(g_sprites_4bpp), 0u,
                      g_sprites_4bpp, sizeof(g_sprites_4bpp));

    cp_arena_upload_P(SLOT_FONT, 0x00u, sizeof(g_font_4x6), 0u,
                      g_font_4x6, sizeof(g_font_4x6));

    /* Skip unnecessary SLOT_HUD_TEXT allocation — GLYPH_RUN renders directly from font slot */

    /* Configure 128x96 PACKED_4BPP + KEEP_PREV (auto-fallback without KEEP_PREV on tight heap) */
    uint8_t fbcfg[20];
    memset(fbcfg, 0, sizeof(fbcfg));
    fbcfg[0] = (uint8_t)(FB_W & 0xFFu); fbcfg[1] = (uint8_t)(FB_W >> 8);
    fbcfg[2] = (uint8_t)(FB_H & 0xFFu); fbcfg[3] = (uint8_t)(FB_H >> 8);
    fbcfg[4] = FB_FMT_4BPP;
    fbcfg[5] = COL_SLATE;
    fbcfg[6] = (uint8_t)(FB_FLAG_PACK4 | FB_FLAG_KEEP_PREV);
    cp_send_pkt(COPROC_CMD_FB_CONFIG, 0, fbcfg, sizeof(fbcfg));
    {
        uint8_t op = 0, fl = 0; uint16_t len = 0;
        if (cp_recv_hdr(&op, &len, &fl, 100u) && op == COPROC_RSP_ACK) {
            cp_skip_bytes(len, fl);
            g_cp_use_dirty = 1u;
        } else {
            if (len) cp_skip_bytes(len, fl);
            fbcfg[6] = FB_FLAG_PACK4;
            cp_send_pkt(COPROC_CMD_FB_CONFIG, 0, fbcfg, sizeof(fbcfg));
            if (!cp_recv_hdr(&op, &len, &fl, 100u) || op != COPROC_RSP_ACK) return 0u;
            cp_skip_bytes(len, fl);
            g_cp_use_dirty = 0u;
        }
    }

    /* Configure 8-voice APU (0..3: UZM1 dark medieval music, 4..7: alchemy/iron SFX) */
    uint8_t apucfg[24];
    memset(apucfg, 0, sizeof(apucfg));
    apucfg[0]  = 8u;
    apucfg[1]  = 0x02u; /* SOFT_CLIP */
    apucfg[2]  = 2u;    /* MONO_ADPCM4_FAST16 */
    apucfg[3]  = 1u;
    apucfg[4]  = 0x76u; apucfg[5] = 0x3Du; /* 15,734 Hz */
    apucfg[12] = 60u;
    apucfg[14] = 220u;  /* master_vol */
    apucfg[16] = 1u;    /* LP1 warm smoothing */
    apucfg[17] = 180u;
    apucfg[18] = 248u;
    cp_send_pkt(COPROC_CMD_APU_CONFIG, 0, apucfg, sizeof(apucfg));
    {
        uint8_t op = 0, fl = 0; uint16_t len = 0;
        if (cp_recv_hdr(&op, &len, &fl, 100u)) cp_skip_bytes(len, fl);
    }

    /* Cache UZM1 soundtrack in ESP8266 Flash (0 B DRAM!) & play Song 0 */
    uint32_t mod_foff = cp_upload_uzm1_flash();
    if (mod_foff != 0xFFFFFFFFUL) {
        uint8_t ml[12] = {
            0x11u, 0x07u, 0u, 0u,
            (uint8_t)(mod_foff & 0xFFu), (uint8_t)((mod_foff >> 8) & 0xFFu),
            (uint8_t)((mod_foff >> 16) & 0xFFu), (uint8_t)((mod_foff >> 24) & 0xFFu),
            0u, 1u, 195u, 0u
        };
        cp_send_pkt(COPROC_CMD_APU_WRITE, UCP_FLAG_NO_ACK, ml, sizeof(ml));
    }

    /* Probe 1-line DIRTY_RLE to trigger lazy tx_scratch + fb_prev allocation;
     * if physical ESP8266 heap is too fragmented for fb_prev, fall back cleanly to RLE! */
    if (g_cp_use_dirty) {
        uint8_t preq[6] = { 0u, 0u, 1u, 0u, FB_PACK_DIRTY_RLE, 0x10u };
        cp_send_short(COPROC_CMD_FB_READ_LINES, preq, 6);
        uint8_t op = 0, fl = 0; uint16_t len = 0;
        if (!cp_recv_hdr(&op, &len, &fl, 100u) || op != COPROC_RSP_FB_LINES) {
            if (len) cp_skip_bytes(len, fl);
            fbcfg[6] = FB_FLAG_PACK4;
            cp_send_pkt(COPROC_CMD_FB_CONFIG, 0, fbcfg, sizeof(fbcfg));
            if (cp_recv_hdr(&op, &len, &fl, 100u)) cp_skip_bytes(len, fl);
            g_cp_use_dirty = 0u;
        } else {
            cp_skip_bytes(len, fl);
        }
    }

    memset(g_audio_ring, 128, sizeof(g_audio_ring));
    g_audio_rpos = 0; g_audio_wpos = 0;
    g_adpcm_state = 0; g_adpcm_accum = 128;
    cp_service_audio();
    cp_service_audio();
    g_audio_enable = 1;
    return 1u;
}

void cp_force_full_redraw(void) {
    g_fb_resync_frames = 2u;
    memset(g_prev_dirty, 0xFFu, sizeof(g_prev_dirty));
}

void cp_upload_map_chunk(uint16_t off, const uint8_t *data, uint16_t len) {
    /* Zero-stack-buffer direct UART stream (keeps ATmega644 stack tiny!) */
    uint16_t total = (uint16_t)(6u + len);
    tx_u8(UCP_SYNC);
    tx_u8(COPROC_CMD_ARENA_LOAD);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(UCP_FLAG_NO_ACK | UCP_FLAG_NO_CRC));
    tx_u8((uint8_t)(total & 0xFFu));
    tx_u8((uint8_t)(total >> 8));
    tx_u8(SLOT_MAP); tx_u8(0x07u);
    tx_u8((uint8_t)(off & 0xFFu)); tx_u8((uint8_t)(off >> 8));
    tx_u8(0u); tx_u8(4u); /* 1024 B */
    for (uint16_t i = 0; i < len; i++) tx_u8(data[i]);
}

void cp_patch_map_tile(uint8_t tx, uint8_t ty, uint8_t tid) {
    uint16_t off = ((uint16_t)ty << 5) | tx;
    uint8_t pkt[7] = {
        SLOT_MAP, 0x07u,
        (uint8_t)(off & 0xFFu), (uint8_t)(off >> 8),
        0u, 4u, tid
    };
    cp_send_pkt(COPROC_CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, pkt, 7);
}

void cp_send_draw_ops(const uint8_t *draw_ops, uint16_t draw_len) {
    if (draw_len == 0u) return;
    cp_send_pkt(COPROC_CMD_FB_DRAW, UCP_FLAG_NO_ACK, draw_ops, draw_len);
}

void cp_service_audio(void) {
    uint16_t rp;
    cli(); rp = g_audio_rpos; sei();
    uint16_t used = (g_audio_wpos - rp) & AUDIO_RING_MASK;
    uint16_t free_s = AUDIO_RING_MASK - used;
    if (free_s < 280u) return;

    uint8_t req[4] = { (uint8_t)(262u & 0xFFu), (uint8_t)(262u >> 8), 0xFFu, 0u };
    cp_send_short(COPROC_CMD_APU_RENDER, req, 4);

    uint8_t op = 0, fl = 0; uint16_t len = 0;
    if (!cp_recv_hdr_fast(&op, &len, &fl)) return;
    if (op != COPROC_RSP_APU_PCM || len < 4u) {
        cp_skip_bytes(len, fl);
        return;
    }
    uint8_t rhdr[4];
    for (uint8_t i = 0; i < 4u; i++) { if (!fast_rx_u8(&rhdr[i])) return; }
    uint16_t scount = (uint16_t)rhdr[0] | ((uint16_t)rhdr[1] << 8);
    uint16_t dbytes = (uint16_t)(len - 4u);
    uint16_t wp = g_audio_wpos;
    uint16_t out_n = 0;
    uint8_t st = g_adpcm_state, acc = g_adpcm_accum;
    uint8_t v_on = (g_voice_rd != g_voice_wr) ? 1u : 0u;
    for (uint16_t i = 0; i < dbytes; i++) {
        uint8_t packed = 0;
        if (!fast_rx_u8(&packed)) break;
        for (uint8_t nb = 0u; nb < 2u && out_n < scount; nb++) {
            uint8_t s = adpcm4_step(nb ? (packed >> 4) : (packed & 0x0Fu), &st, &acc);
            if (v_on) {
                if ((g_voice_rep++ & 3u) == 0u) {
                    if (g_voice_rd != g_voice_wr) g_voice_cur = voice_ima_next();
                    else { g_voice_cur = 0; v_on = 0u; }
                }
                int16_t mix = 128 + (((int16_t)s - 128) >> 1) + (int16_t)g_voice_cur;
                if (mix < 0) mix = 0; else if (mix > 255) mix = 255;
                s = (uint8_t)mix;
            }
            g_audio_ring[wp++ & AUDIO_RING_MASK] = s;
            out_n++;
        }
    }
    g_adpcm_state = st; g_adpcm_accum = acc;
    if (!(fl & UCP_FLAG_NO_CRC)) { uint8_t crc; (void)fast_rx_u8(&crc); }
    g_audio_wpos = wp & AUDIO_RING_MASK;
}

static void spiram_write_row_direct(uint8_t y) {
    uint16_t off = (uint16_t)y * FB_ROW_BYTES;
    if (!g_fb_front_idx) off |= 0x2000u;
    (void)SPSR; (void)SPDR;
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x02u); spi_xfer(0x00u);
    spi_xfer((uint8_t)(off >> 8)); spi_xfer((uint8_t)(off & 0xFFu));
    const uint8_t *src = &g_row_io[1];
    for (uint8_t i = 0; i < FB_ROW_BYTES; i++) {
        SPDR = *src;
        src += 2;
        while (!(SPSR & (1 << SPIF))) { }
    }
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
}

static inline void uart_drain_one_main(void) {
    if (!in_safe_vblank_now()) return;
    if (UCSR0A & (1 << RXC0)) {
        cli();
        if (UCSR0A & (1 << RXC0)) {
            uint8_t h = g_uart_rx_head;
            g_uart_rx_buf[h] = UDR0;
            g_uart_rx_head = (uint8_t)(h + 1u);
        }
        sei();
    }
}

static inline void decode_one_row_to_back(uint8_t y, uint16_t *rem) {
    if (in_safe_vblank_now()) {
        if (g_wr_row_ready) {
            uint8_t py = g_wr_row_y; g_wr_row_ready = 0u;
            spiram_write_row_direct(py);
        }
        rle_decode_to_spiram_asm(y, rem);
    } else {
        while (g_wr_row_ready) {
            uart_drain_one_main();
            if (in_safe_vblank_now()) {
                uint8_t py = g_wr_row_y; g_wr_row_ready = 0u;
                spiram_write_row_direct(py);
                break;
            }
        }
        if (in_safe_vblank_now()) {
            rle_decode_to_spiram_asm(y, rem);
        } else {
            rle_decode_row_asm(&g_row_io[1], rem);
            g_wr_row_y = y; g_wr_row_ready = 1u;
        }
    }
}

static uint8_t stream_rle_span_to_back(uint8_t y_start, uint8_t y_end) {
    uint8_t y = y_start;
    while (y < y_end) {
        uint8_t want = (uint8_t)(y_end - y);
        if (want > 32u) want = 32u;
        uint8_t cap = in_early_vblank_now() ? 0x20u : 0x10u;
        uint8_t req[6] = { y, 0u, want, 0u, FB_PACK_RLE, cap };
        cp_send_short(COPROC_CMD_FB_READ_LINES, req, 6);

        uint8_t op = 0, fl = 0; uint16_t len = 0;
        if (!cp_recv_hdr_fast(&op, &len, &fl)) return 0u;
        if (op != COPROC_RSP_FB_LINES || len < 8u) { cp_skip_bytes(len, fl); return 0u; }
        uint8_t rhdr[8];
        for (uint8_t i = 0; i < 8u; i++) { if (!fast_rx_u8(&rhdr[i])) return 0u; }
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

uint8_t cp_stream_frame_to_back_rows(uint8_t max_rows) {
    if (max_rows > FB_H || g_fb_resync_frames > 0u) max_rows = FB_H;
    if (!g_cp_use_dirty) {
        if (!stream_rle_span_to_back(0u, max_rows)) return 0u;
    } else {
        uint8_t curr_dirty[12];
        memset(curr_dirty, 0, sizeof(curr_dirty));
        uint8_t y = 0;
        while (y < max_rows) {
            uint8_t want = (uint8_t)(max_rows - y);
            if (want > 32u) want = 32u;
            uint8_t cap = in_early_vblank_now() ? 0x20u : 0x10u;
            uint8_t req[6] = { y, 0u, want, 0u, FB_PACK_DIRTY_RLE, cap };
            cp_send_short(COPROC_CMD_FB_READ_LINES, req, 6);

            uint8_t op = 0, fl = 0; uint16_t len = 0;
            if (!cp_recv_hdr_fast(&op, &len, &fl)) return 0u;
            if (op != COPROC_RSP_FB_LINES || len < 8u) { cp_skip_bytes(len, fl); return 0u; }
            uint8_t rhdr[8];
            for (uint8_t i = 0; i < 8u; i++) { if (!fast_rx_u8(&rhdr[i])) return 0u; }
            uint8_t lines_got = rhdr[2];
            uint16_t rem = (uint16_t)(len - 8u);
            uint8_t mask_bytes = (uint8_t)((want + 7u) >> 3);
            uint8_t dmask[4] = { 0u, 0u, 0u, 0u };
            for (uint8_t m = 0; m < mask_bytes && rem > 0u; m++) {
                if (!fast_rx_u8(&dmask[m])) return 0u;
                rem--;
            }
            for (uint8_t li = 0; li < lines_got && y < max_rows; li++) {
                if (!(dmask[li >> 3] & (uint8_t)(1u << (li & 7u)))) { y++; continue; }
                curr_dirty[y >> 3] |= (uint8_t)(1u << (y & 7u));
                decode_one_row_to_back(y, &rem);
                y++;
            }
            if (rem || !(fl & UCP_FLAG_NO_CRC)) cp_skip_bytes(rem, fl);
            if (lines_got == 0u) break;
        }

        uint8_t fixup[12]; uint8_t any_fix = 0u;
        for (uint8_t i = 0; i < 12u; i++) {
            fixup[i] = (uint8_t)(g_prev_dirty[i] & (uint8_t)~curr_dirty[i]);
            any_fix |= fixup[i];
        }
        if (any_fix) {
            uint8_t fy = 0u;
            while (fy < max_rows) {
                if (!(fixup[fy >> 3] & (uint8_t)(1u << (fy & 7u)))) { fy++; continue; }
                uint8_t fstart = fy;
                while (fy < max_rows && (fixup[fy >> 3] & (uint8_t)(1u << (fy & 7u)))) fy++;
                if (!stream_rle_span_to_back(fstart, fy)) return 0u;
            }
        }
        if (g_fb_resync_frames > 0u) {
            g_fb_resync_frames--;
            memset(g_prev_dirty, 0xFFu, sizeof(g_prev_dirty));
        } else {
            memcpy(g_prev_dirty, curr_dirty, sizeof(g_prev_dirty));
        }
    }

    while (g_wr_row_ready) {
        uart_drain_one_main();
        if (in_safe_vblank_now()) {
            uint8_t py = g_wr_row_y; g_wr_row_ready = 0u;
            spiram_write_row_direct(py);
            break;
        }
    }
    return 1u;
}

uint8_t cp_stream_frame_to_back(void) {
    return cp_stream_frame_to_back_rows(FB_H);
}

uint8_t cp_umx_io(uint8_t op, uint8_t stream_id, uint8_t arg0,
                  const void *tx_data, uint16_t tx_len,
                  coproc_rsp_umx_io_t *rsp_out,
                  uint8_t *rx_buf, uint16_t rx_cap, uint16_t *rx_len) {
    if (!g_cp_ready || !g_cp_has_umx) return 0u;

    uint16_t total = (uint16_t)(sizeof(coproc_cmd_umx_io_t) + tx_len);
    tx_u8(UCP_SYNC);
    tx_u8(COPROC_CMD_UMX_IO);
    tx_u8(g_seq++);
    tx_u8(UCP_FLAG_NO_CRC);
    tx_u8((uint8_t)(total & 0xFFu));
    tx_u8((uint8_t)(total >> 8));
    tx_u8(op); tx_u8(stream_id); tx_u8(arg0); tx_u8(0u);
    const uint8_t *dp = (const uint8_t *)tx_data;
    for (uint16_t i = 0; i < tx_len; i++) tx_u8(dp[i]);

    uint8_t rop = 0, fl = 0; uint16_t plen = 0;
    if (!cp_recv_hdr(&rop, &plen, &fl, 60u)) return 0u;
    if (rop != COPROC_RSP_UMX_IO || plen < sizeof(coproc_rsp_umx_io_t)) {
        cp_skip_bytes(plen, fl);
        return 0u;
    }
    uint8_t rhdr[sizeof(coproc_rsp_umx_io_t)];
    for (uint8_t i = 0; i < sizeof(rhdr); i++) {
        if (!rx_u8(&rhdr[i], 60u)) return 0u;
    }
    if (rsp_out) memcpy(rsp_out, rhdr, sizeof(rhdr));
    uint16_t dlen = (uint16_t)(plen - sizeof(rhdr));
    uint16_t stored = 0u;
    for (uint16_t i = 0; i < dlen; i++) {
        uint8_t b = 0;
        if (!rx_u8(&b, 60u)) return 0u;
        if (rx_buf && stored < rx_cap) rx_buf[stored++] = b;
    }
    if (!(fl & UCP_FLAG_NO_CRC)) { uint8_t crc; (void)rx_u8(&crc, 40u); }
    if (rx_len) *rx_len = stored;
    return 1u;
}

/* ---- Music & Grounded Alchemy/Engineering/Martial SFX ---- */
void cp_music_select(uint8_t song_idx, uint8_t loop) {
    uint8_t ctl[6] = { 0x12u, 1u, song_idx, loop ? 0x04u : 0x00u, 0u, 0u };
    cp_send_pkt(COPROC_CMD_APU_WRITE, UCP_FLAG_NO_ACK, ctl, sizeof(ctl));
}

#define PINC_HZ(hz) ((uint32_t)(((uint64_t)(hz) * 4294967296ULL) / 15734ULL))

static void sfx_trigger_voice(uint8_t voice, uint8_t src_mode, uint8_t duty,
                              uint8_t vol, uint32_t pinc, uint16_t len_cnt,
                              uint8_t sw_flags, uint8_t sw_per, uint8_t sw_shift,
                              uint8_t env_decay) {
    uint8_t buf[34];
    uint8_t pos = 0;
    buf[pos++] = 0x01u; buf[pos++] = voice; buf[pos++] = src_mode; buf[pos++] = duty;
    buf[pos++] = 0u;    buf[pos++] = 0u;    buf[pos++] = vol;      buf[pos++] = 0u;
    buf[pos++] = (uint8_t)(pinc & 0xFFu);        buf[pos++] = (uint8_t)((pinc >> 8) & 0xFFu);
    buf[pos++] = (uint8_t)((pinc >> 16) & 0xFFu); buf[pos++] = (uint8_t)((pinc >> 24) & 0xFFu);
    buf[pos++] = 0x0Du; buf[pos++] = 15u;
    buf[pos++] = (uint8_t)(len_cnt & 0xFFu);     buf[pos++] = (uint8_t)(len_cnt >> 8);

    buf[pos++] = 0x06u; buf[pos++] = voice; buf[pos++] = 4u; buf[pos++] = env_decay;
    buf[pos++] = 0u; buf[pos++] = 0u; buf[pos++] = 0u; buf[pos++] = 0u;
    buf[pos++] = (uint8_t)(len_cnt & 0xFFu);     buf[pos++] = (uint8_t)(len_cnt >> 8);
    buf[pos++] = 0u; buf[pos++] = 0u;

    buf[pos++] = 0x07u; buf[pos++] = voice; buf[pos++] = sw_flags;
    buf[pos++] = sw_per; buf[pos++] = sw_shift; buf[pos++] = 0u;
    cp_send_pkt(COPROC_CMD_APU_WRITE, UCP_FLAG_NO_ACK, buf, pos);
}

void cp_sfx_firebomb(void)  { sfx_trigger_voice(7u, 3u, 0u,   180u, PINC_HZ(1600), 18u, 0x03u, 1u, 2u, 12u); }
void cp_sfx_acid(void)      { sfx_trigger_voice(7u, 3u, 0u,   135u, PINC_HZ(4200), 14u, 0x03u, 2u, 3u, 15u); }
void cp_sfx_cryo(void)      { sfx_trigger_voice(5u, 1u, 64u,  140u, PINC_HZ(1280), 14u, 0x03u, 1u, 3u, 16u); }
void cp_sfx_voltaic(void)   { sfx_trigger_voice(4u, 1u, 32u,  175u, PINC_HZ(880),  12u, 0x03u, 1u, 1u, 14u); }
void cp_sfx_bolt(void)      { sfx_trigger_voice(5u, 2u, 128u, 145u, PINC_HZ(620),   8u, 0x03u, 1u, 2u, 22u); }
void cp_sfx_slash(void)     { sfx_trigger_voice(6u, 3u, 0u,   155u, PINC_HZ(2900),  9u, 0x03u, 1u, 2u, 24u); }
void cp_sfx_giant_slam(void){ sfx_trigger_voice(6u, 2u, 128u, 200u, PINC_HZ(180),  22u, 0x03u, 1u, 2u, 10u); }
void cp_sfx_loot(void)      { sfx_trigger_voice(5u, 1u, 128u, 150u, PINC_HZ(880),  14u, 0x01u, 2u, 2u, 15u); }
void cp_sfx_tonic(void)     { sfx_trigger_voice(4u, 2u, 128u, 150u, PINC_HZ(340),  16u, 0x01u, 1u, 3u, 12u); }
void cp_sfx_hurt(void)      { sfx_trigger_voice(4u, 1u, 64u,  165u, PINC_HZ(310),  14u, 0x03u, 1u, 2u, 14u); }
void cp_sfx_levelup(void)   { sfx_trigger_voice(5u, 1u, 128u, 175u, PINC_HZ(440),  28u, 0x01u, 1u, 3u,  8u); }
void cp_sfx_ui_click(void)  { sfx_trigger_voice(5u, 1u, 128u, 120u, PINC_HZ(1100),  5u, 0x01u, 1u, 4u, 28u); }
