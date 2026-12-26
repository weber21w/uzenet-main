/*
 * coproc_client.c - UzeNet ESP8266 Coprocessor + 128 KiB SPI RAM + UZMOD/SFX APU
 *                   driver for UzeSonic16 (ATmega644 @ 28.636363 MHz).
 */
#include "coproc_client.h"
#include "assets_data.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "un_coproc_boot.h"

/* ---- Hardware pin definitions (Uzebox + 23LC1024 on PA4) ---- */
#define SPIRAM_CS_PORT   PORTA
#define SPIRAM_CS_DDR    DDRA
#define SPIRAM_CS_BIT    4
#define SD_CS_PORT       PORTD
#define SD_CS_DDR        DDRD
#define SD_CS_BIT        6

/* ---- Coprocessor wire constants (matching uzenet_coproc.h) ---- */
#define UCP_SYNC         0xA5u
#define UCP_SHORT        0xA6u
#define UCP_FLAG_NO_ACK  0x01u
#define UCP_FLAG_NO_CRC  0x04u

#define CMD_PING         0x01u
#define CMD_ARENA_RESET  0x02u
#define CMD_ARENA_LOAD   0x03u
#define CMD_SET_BAUD     0x14u
#define CMD_FB_CONFIG    0x20u
#define CMD_FB_DRAW      0x21u
#define CMD_FB_READ_LINES 0x22u
#define CMD_FLASH_WRITE  0x51u
#define CMD_FLASH_SLOT   0x53u
#define CMD_APU_CONFIG   0x78u
#define CMD_APU_WRITE    0x79u
#define CMD_APU_RENDER   0x7Au

#define RSP_PONG         0x81u
#define RSP_ACK          0x82u
#define RSP_FB_LINES     0xA0u
#define RSP_FLASH_SLOT   0xD1u
#define RSP_APU_PCM      0xF0u
#define RSP_ERROR        0xFEu

#define FB_FMT_4BPP      0x03u
#define FB_PACK_RLE      0x01u
#define FB_PACK_DIRTY_RLE 0x05u
#define FB_FLAG_KEEP_PREV (1u << 4)
#define FB_FLAG_PACK4    (1u << 6)
#define RLE_EOL          0x80u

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
extern uint8_t rle_decode_row_asm(uint8_t *dst_stride2, uint16_t *rem_ptr);
extern uint8_t rle_decode_to_spiram_asm(uint8_t y, uint16_t *rem_ptr);
static uint8_t  g_seq = 1;
static uint8_t  g_adpcm_state = 0;
static uint8_t  g_adpcm_accum = 128;
static uint8_t  g_fb_resync_frames = 2u; /* Force full 2-buffer repaint on boot & stage switch! */
static uint8_t  g_prev_dirty[12] = {
    0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu,
    0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu
};

/* ---- ADPCM4_FAST16 zero-multiply SRAM LUT decoder (3x faster than PROGMEM!) ---- */
static const uint8_t k_adpcm_mag_delta[128] = {
    /* state 0 (step=1) */   1,  1,  1,  1,  1,  1,  2,  2,
    /* state 1 (step=2) */   1,  1,  1,  2,  2,  3,  3,  4,
    /* state 2 (step=3) */   1,  1,  2,  3,  3,  4,  5,  6,
    /* state 3 (step=4) */   1,  2,  3,  4,  5,  6,  7,  8,
    /* state 4 (step=6) */   1,  2,  4,  5,  7,  8, 10, 11,
    /* state 5 (step=9) */   1,  3,  6,  8, 10, 12, 15, 17,
    /* state 6 (step=13) */  2,  5,  8, 11, 15, 18, 21, 24,
    /* state 7 (step=18) */  2,  7, 11, 16, 20, 25, 29, 34,
    /* state 8 (step=25) */  3,  9, 16, 22, 28, 34, 41, 47,
    /* state 9 (step=35) */  4, 13, 22, 31, 39, 48, 57, 66,
    /* state 10 (step=49) */ 6, 18, 31, 43, 55, 67, 80, 92,
    /* state 11 (step=68) */ 9, 26, 43, 60, 77, 94,111,127,
    /* state 12 (step=88) */11, 33, 55, 77, 99,121,127,127,
    /* state 13 (step=106)*/13, 40, 66, 93,119,127,127,127,
    /* state 14 (step=120)*/15, 45, 75,105,127,127,127,127,
    /* state 15 (step=127)*/16, 48, 79,111,127,127,127,127,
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

/* ---- SPI RAM init & clear (before video ISR starts) ---- */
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
    spi_xfer(0x01u); /* WRMR */
    spi_xfer(0x40u); /* Sequential */
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);

    /* Clear both 8 KiB framebuffers (0x0000..0x3FFF) to color 0 (sky blue!) */
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x02u); /* WRITE */
    spi_xfer(0x00u);
    spi_xfer(0x00u);
    spi_xfer(0x00u);
    for (uint16_t i = 0; i < 16384u; i++) {
        spi_xfer(0x00u);
    }
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
}

void cp_set_palette(const uint8_t pal16[16]) {
    for (uint16_t i = 0; i < 256u; i++) {
        g_pal_hi[i] = pal16[i >> 4];
    }
}

void cp_set_palette_P(const uint8_t *pal16_pgm) {
    uint8_t pal[16];
    for (uint8_t i = 0; i < 16u; i++) {
        pal[i] = pgm_read_byte(pal16_pgm + i);
    }
    cp_set_palette(pal);
}

/* ---- UART helpers (shared seamlessly with ISR ring) ---- */
static void uart_set_baud(uint16_t ubrr, uint8_t u2x) {
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);
    UCSR0A = u2x ? (1 << U2X0) : 0u;
    UCSR0B = (1 << RXEN0) | (1 << TXEN0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

static inline uint8_t in_safe_vblank_now(void) {
    /* Lock-free single-byte check: g_scanline high byte is 1 for 256..261,
     * and low byte is >=232 or <=32 when hi==0 (8 full scanlines = 14,560 cyc
     * margin before active line 40 -> rle_decode_to_spiram_asm NEVER collides!). */
    uint8_t hi = *((volatile uint8_t *)&g_scanline + 1);
    if (hi) return 1u;
    uint8_t lo = *((volatile uint8_t *)&g_scanline);
    return (lo >= 232u || lo <= 32u);
}

static inline uint8_t in_early_vblank_now(void) {
    /* True on scanlines 232..250 (>= 44 blank lines ahead -> safe for CAP512 burst!) */
    uint8_t hi = *((volatile uint8_t *)&g_scanline + 1);
    if (hi) return 0u;
    uint8_t lo = *((volatile uint8_t *)&g_scanline);
    return (lo >= 232u && lo <= 250u);
}

uint8_t cp_in_safe_vblank(void) {
    return in_safe_vblank_now();
}

static inline void tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

static void tx_flush_done(void) {
    UCSR0A |= (1 << TXC0);
    while (!(UCSR0A & (1 << UDRE0))) { }
    for (volatile uint16_t d = 0; d < 200u; d++) { }
}

static void rx_flush(void) {
    cli();
    g_uart_rx_head = 0;
    g_uart_rx_tail = 0;
    while (UCSR0A & (1 << RXC0)) {
        uint8_t d = UDR0;
        (void)d;
    }
    sei();
}

/* Ultra-fast inline ring reader for 3.58 Mbaud streaming (ISR fills g_uart_rx_buf!) */
static inline uint8_t fast_rx_u8(uint8_t *out) {
    uint8_t t = g_uart_rx_tail;
    if (t != g_uart_rx_head) {
        *out = g_uart_rx_buf[t];
        g_uart_rx_tail = (uint8_t)(t + 1u);
        return 1u;
    }
    uint16_t guard = 24000u;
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

static void tx_pstr(const char *ps) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0') {
        tx_u8((uint8_t)c);
    }
}

static uint8_t wait_for_pong_hdr(uint16_t timeout_ticks) {
    uint8_t prev = 0, b = 0;
    while (rx_u8(&b, timeout_ticks)) {
        if (prev == 0xA5u && b == 0x81u) return 1u;
        if (prev == 0xA5u && b == 0xFFu) return 0u;
        prev = b;
    }
    return 0u;
}

static void wait_frames(uint8_t n) {
    while (n--) {
        g_vblank_flag = 0;
        while (!g_vblank_flag) { }
    }
}

/* ---- Coprocessor packet TX/RX (NO_CRC fast framing + UCP_SHORT 3B header!) ---- */
static void cp_send_short(uint8_t op, const uint8_t *payload, uint8_t len) {
    tx_u8(UCP_SHORT);
    tx_u8(op);
    tx_u8(len);
    for (uint8_t i = 0; i < len; i++) {
        tx_u8(payload[i]);
    }
}

static void cp_send_pkt(uint8_t op, uint8_t flags, const uint8_t *payload, uint16_t len) {
    tx_u8(UCP_SYNC);
    tx_u8(op);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(flags | UCP_FLAG_NO_CRC));
    tx_u8((uint8_t)(len & 0xFFu));
    tx_u8((uint8_t)(len >> 8));
    for (uint16_t i = 0; i < len; i++) {
        tx_u8(payload[i]);
    }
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
            if (!rx_u8(&op, timeout)) return 0u;
            if (!rx_u8(&seq, timeout)) return 0u;
            if (!rx_u8(&fl, timeout)) return 0u;
            if (!rx_u8(&lo, timeout)) return 0u;
            if (!rx_u8(&hi, timeout)) return 0u;
            *out_op = op;
            *out_flags = fl;
            *out_len = (uint16_t)lo | ((uint16_t)hi << 8);
            return 1u;
        }
        if (b == UCP_SHORT) {
            uint8_t op, len8;
            if (!rx_u8(&op, timeout)) return 0u;
            if (!rx_u8(&len8, timeout)) return 0u;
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
        if (!rx_u8(&dst[i], 80u)) return 0u;
    }
    if (!(flags & UCP_FLAG_NO_CRC)) {
        uint8_t crc;
        (void)rx_u8(&crc, 40u);
    }
    return 1u;
}

static uint8_t cp_ping(void) {
    cp_send_pkt(CMD_PING, 0, NULL, 0);
    uint8_t op = 0, fl = 0;
    uint16_t len = 0;
    if (!cp_recv_hdr(&op, &len, &fl, 80u)) return 0u;
    cp_skip_bytes(len, fl);
    return (op == RSP_PONG) ? 1u : 0u;
}

static void cp_arena_upload_P(uint8_t slot_id, uint8_t buf_type,
                              uint16_t total_bytes, uint16_t dst_off,
                              const uint8_t *pgm_src, uint16_t chunk_total) {
    uint16_t sent = 0;
    while (sent < chunk_total) {
        uint16_t n = chunk_total - sent;
        if (n > 240u) n = 240u;
        uint8_t hdr[6] = {
            slot_id,
            buf_type,
            (uint8_t)((dst_off + sent) & 0xFFu),
            (uint8_t)((dst_off + sent) >> 8),
            (uint8_t)(total_bytes & 0xFFu),
            (uint8_t)(total_bytes >> 8)
        };
        cp_send_pkt_P(CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, hdr, 6, pgm_src + sent, n);
        sent += n;
    }
}

/* Upload UZM1 ProTracker music pack into ESP8266 Flash cache (0 B ESP DRAM!) */
static uint32_t cp_upload_uzm1_flash(void) {
    uint8_t open_req[20];
    memset(open_req, 0, sizeof(open_req));
    open_req[0] = 0u; /* COPROC_FSLOT_OP_OPEN */
    memcpy(open_req + 4, "UZSONIC1", 8);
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

    cp_send_pkt(CMD_FLASH_SLOT, 0, open_req, 20);
    uint8_t op = 0, fl = 0;
    uint16_t len = 0;
    uint8_t rsp[16];
    if (!cp_recv_hdr(&op, &len, &fl, 120u) || op != RSP_FLASH_SLOT || len < 16u) {
        if (len) cp_skip_bytes(len, fl);
        return 0xFFFFFFFFUL;
    }
    if (!cp_recv_exact(rsp, 16u, fl)) return 0xFFFFFFFFUL;

    uint8_t status = rsp[0];
    uint32_t foff = (uint32_t)rsp[4] | ((uint32_t)rsp[5] << 8) |
                    ((uint32_t)rsp[6] << 16) | ((uint32_t)rsp[7] << 24);
    if (status == 1u) {
        return foff; /* HIT: already cached in flash! */
    }
    if (status != 2u) {
        return 0xFFFFFFFFUL; /* unsupported or error */
    }

    /* MISS: stream UZM1 pack via FLASH_WRITE in 240-byte chunks */
    uint16_t off = 0;
    while (off < (uint16_t)UZM1_PACK_LEN) {
        uint16_t n = (uint16_t)UZM1_PACK_LEN - off;
        if (n > 240u) n = 240u;
        uint32_t waddr = foff + off;
        uint8_t whdr[8] = {
            (uint8_t)(waddr & 0xFFu),
            (uint8_t)((waddr >> 8) & 0xFFu),
            (uint8_t)((waddr >> 16) & 0xFFu),
            (uint8_t)((waddr >> 24) & 0xFFu),
            (uint8_t)(n & 0xFFu),
            (uint8_t)(n >> 8),
            0u, 0u
        };
        cp_send_pkt_P(CMD_FLASH_WRITE, 0, whdr, 8, g_uzm1_pack + off, n);
        if (!cp_recv_hdr(&op, &len, &fl, 120u)) return 0xFFFFFFFFUL;
        cp_skip_bytes(len, fl);
        off += n;
    }

    /* COMMIT */
    open_req[0] = 1u; /* COPROC_FSLOT_OP_COMMIT */
    cp_send_pkt(CMD_FLASH_SLOT, 0, open_req, 20);
    if (!cp_recv_hdr(&op, &len, &fl, 160u) || op != RSP_FLASH_SLOT || len < 16u) {
        if (len) cp_skip_bytes(len, fl);
        return 0xFFFFFFFFUL;
    }
    if (!cp_recv_exact(rsp, 16u, fl)) return 0xFFFFFFFFUL;
    return (rsp[0] == 5u) ? foff : 0xFFFFFFFFUL;
}

uint8_t cp_init_and_upload(void) {
    /* One-shot binary open via un_coproc_boot.h (3ms UART BREAK + SHORT_ACK +
     * BORROW_NET -> 0 B ESP8266 heap). Try 3.58 Mbaud turbo -> 1.79 Mbaud! */
    uint8_t br = ucp_boot_open_exact(UCP_BAUD_3580K, 0u, COPROC_OPEN_FLAG_BORROW_NET, NULL);
    if (br == UCP_BOOT_BAUD_FAIL) {
        br = ucp_boot_open_exact(UCP_BAUD_1790K, 0u, COPROC_OPEN_FLAG_BORROW_NET, NULL);
    }
    if (br != UCP_BOOT_OK) return 0u;

    /* 3. Pipelined arena reset (NO_ACK; subsequent uploads & FB_CONFIG confirm) */
    cp_send_pkt(CMD_ARENA_RESET, UCP_FLAG_NO_ACK, NULL, 0);

    cp_arena_upload_P(SLOT_TILES, 0x06u, sizeof(g_tiles_4bpp), 0u,
                      g_tiles_4bpp, sizeof(g_tiles_4bpp));

    uint16_t maps_total = sizeof(g_map_clouds) + sizeof(g_map_mtn) +
                          sizeof(g_map_hills) + FG_MAP_BYTES + OVER_MAP_BYTES;
    cp_arena_upload_P(SLOT_MAPS, 0x07u, maps_total, MAP_OFF_CLOUDS, g_map_clouds, sizeof(g_map_clouds));
    cp_arena_upload_P(SLOT_MAPS, 0x07u, maps_total, MAP_OFF_MTN,    g_map_mtn,    sizeof(g_map_mtn));
    cp_arena_upload_P(SLOT_MAPS, 0x07u, maps_total, MAP_OFF_HILLS,  g_map_hills,  sizeof(g_map_hills));

    cp_arena_upload_P(SLOT_SPRITES, 0x06u, sizeof(g_sprites_4bpp), 0u,
                      g_sprites_4bpp, sizeof(g_sprites_4bpp));

    cp_arena_upload_P(SLOT_FONT, 0x00u, sizeof(g_font_4x6), 0u,
                      g_font_4x6, sizeof(g_font_4x6));

    /* Reserve 36-byte HUD text slot */
    uint8_t hud_init[6 + 36];
    hud_init[0] = SLOT_HUD_TEXT; hud_init[1] = 0x00u;
    hud_init[2] = 0u; hud_init[3] = 0u;
    hud_init[4] = 36u; hud_init[5] = 0u;
    memset(hud_init + 6, ' ', 36);
    cp_send_pkt(CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, hud_init, sizeof(hud_init));

    /* 4. Configure internal 128x96 PACKED_4BPP + KEEP_PREV framebuffer (12,288 B on ESP8266!) */
    uint8_t fbcfg[20];
    memset(fbcfg, 0, sizeof(fbcfg));
    fbcfg[0] = (uint8_t)(FB_W & 0xFFu); fbcfg[1] = (uint8_t)(FB_W >> 8);
    fbcfg[2] = (uint8_t)(FB_H & 0xFFu); fbcfg[3] = (uint8_t)(FB_H >> 8);
    fbcfg[4] = FB_FMT_4BPP;
    fbcfg[5] = 0u; /* clear_color = 0 (sky blue) */
    fbcfg[6] = (uint8_t)(FB_FLAG_PACK4 | FB_FLAG_KEEP_PREV);
    cp_send_pkt(CMD_FB_CONFIG, 0, fbcfg, sizeof(fbcfg));
    {
        uint8_t op = 0, fl = 0; uint16_t len = 0;
        if (!cp_recv_hdr(&op, &len, &fl, 100u) || op != RSP_ACK) return 0u;
        cp_skip_bytes(len, fl);
    }

    /* 5. Configure 8-voice ESP8266 APU (4 voices UZMOD + 4 voices Mario SFX)
     *    Output: 15,734 Hz MONO_ADPCM4_FAST16 (2:1 UART savings -> 131 B/frame!) */
    uint8_t apucfg[24];
    memset(apucfg, 0, sizeof(apucfg));
    apucfg[0]  = 8u;   /* num_voices: 0..3 = UZMOD, 4..7 = Mario SFX */
    apucfg[1]  = 0x02u;/* COPROC_APU_FLAG_SOFT_CLIP */
    apucfg[2]  = 2u;   /* COPROC_APU_OUT_MONO_ADPCM4_FAST16 */
    apucfg[3]  = 1u;   /* oversample = 1x */
    /* out_rate = 15734 (0x3D76) */
    apucfg[4]  = 0x76u; apucfg[5] = 0x3Du;
    /* tick_hz = 60 */
    apucfg[12] = 60u;
    apucfg[14] = 225u; /* master_vol */
    apucfg[16] = 1u;   /* COPROC_APU_FILT_LP1 (warm chiptune smoothing) */
    apucfg[17] = 185u; /* lp_alpha */
    apucfg[18] = 248u; /* hp_alpha (DC blocker) */
    cp_send_pkt(CMD_APU_CONFIG, 0, apucfg, sizeof(apucfg));
    {
        uint8_t op = 0, fl = 0; uint16_t len = 0;
        if (cp_recv_hdr(&op, &len, &fl, 100u)) cp_skip_bytes(len, fl);
    }

    /* 6. Upload UZM1 chiptune pack to ESP8266 Flash cache & start Song 0! */
    uint32_t mod_foff = cp_upload_uzm1_flash();
    if (mod_foff != 0xFFFFFFFFUL) {
        uint8_t ml[12] = {
            0x11u, /* COPROC_APU_W_MOD_LOAD */
            0x07u, /* FLASH | AUTOPLAY | LOOP_SONG */
            0u,    /* slot unused when FLASH */
            0u,    /* base_voice = 0 (uses voices 0..3) */
            (uint8_t)(mod_foff & 0xFFu),
            (uint8_t)((mod_foff >> 8) & 0xFFu),
            (uint8_t)((mod_foff >> 16) & 0xFFu),
            (uint8_t)((mod_foff >> 24) & 0xFFu),
            0u,    /* song_idx = 0 ("Sunny Kingdom") */
            1u,    /* COPROC_APU_INTERP_LINEAR */
            210u,  /* music_vol */
            0u
        };
        cp_send_pkt(CMD_APU_WRITE, UCP_FLAG_NO_ACK, ml, sizeof(ml));
    }

    /* Pre-fill audio ring buffer (524 samples = 2 full NTSC frames of cushion!) */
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

void cp_load_level(const uint8_t *fg_pgm, const uint8_t *over_pgm) {
    uint16_t maps_total = sizeof(g_map_clouds) + sizeof(g_map_mtn) +
                          sizeof(g_map_hills) + FG_MAP_BYTES + OVER_MAP_BYTES;
    cp_service_audio();
    cp_arena_upload_P(SLOT_MAPS, 0x07u, maps_total, MAP_OFF_FG,       fg_pgm,   FG_MAP_BYTES);
    cp_arena_upload_P(SLOT_MAPS, 0x07u, maps_total, MAP_OFF_OVER_TOP, over_pgm, OVER_MAP_BYTES);
    /* Force BOTH double buffers (FB0 & FB1) to repaint 100% of rows on level switch -> zero flicker! */
    g_fb_resync_frames = 2u;
    memset(g_prev_dirty, 0xFFu, sizeof(g_prev_dirty));
    cp_service_audio();
}

void cp_patch_fg_tile(uint8_t tx, uint8_t ty, uint8_t tid) {
    uint16_t off = (uint16_t)MAP_OFF_FG + (uint16_t)ty * FG_MAP_W + (uint16_t)tx;
    uint16_t maps_total = sizeof(g_map_clouds) + sizeof(g_map_mtn) +
                          sizeof(g_map_hills) + FG_MAP_BYTES + OVER_MAP_BYTES;
    uint8_t pkt[7] = {
        SLOT_MAPS, 0x07u,
        (uint8_t)(off & 0xFFu), (uint8_t)(off >> 8),
        (uint8_t)(maps_total & 0xFFu), (uint8_t)(maps_total >> 8),
        tid
    };
    cp_send_pkt(CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, pkt, 7);
}

void cp_update_hud_text(const char *str36) {
    uint8_t pkt[6 + 36];
    pkt[0] = SLOT_HUD_TEXT; pkt[1] = 0x00u;
    pkt[2] = 0u; pkt[3] = 0u;
    pkt[4] = 36u; pkt[5] = 0u;
    memcpy(pkt + 6, str36, 36);
    cp_send_pkt(CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, pkt, sizeof(pkt));
}

static uint8_t cp_recv_hdr_fast(uint8_t *out_op, uint16_t *out_len, uint8_t *out_flags);

/* ---- Request ADPCM4 audio from ESP8266 APU when ring has >= 262 samples free ---- */
void cp_service_audio(void) {
    uint16_t rp;
    cli();
    rp = g_audio_rpos;
    sei();
    uint16_t used = (g_audio_wpos - rp) & AUDIO_RING_MASK;
    uint16_t free_s = AUDIO_RING_MASK - used;
    if (free_s < 280u) return;

    uint16_t want = 262u; /* 1 exact NTSC frame = 131 ADPCM4 bytes */
    uint8_t req[4] = {
        (uint8_t)(want & 0xFFu), (uint8_t)(want >> 8),
        0xFFu, /* use configured ADPCM4_FAST16 */
        0u
    };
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
    uint16_t wp = g_audio_wpos;
    uint16_t out_n = 0;
    uint8_t st = g_adpcm_state;
    uint8_t acc = g_adpcm_accum;
    for (uint16_t i = 0; i < dbytes; i++) {
        uint8_t packed = 0;
        if (!fast_rx_u8(&packed)) break;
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
    if (!(fl & UCP_FLAG_NO_CRC)) {
        uint8_t crc;
        (void)fast_rx_u8(&crc);
    }
    g_audio_wpos = wp & AUDIO_RING_MASK;
}

/* ---- Submit FB_DRAW + stream all dirty RLE rows into FB0 ---- */
/* Direct SPI RAM row write during safe blanking lines (232..261 or 0..36)
 * into FB_back (true 128 KiB SPI RAM double buffer: 0x0000 <-> 0x2000)! */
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
        while (!(SPSR & (1 << SPIF))) { }
    }
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
}

static uint8_t cp_recv_hdr_fast(uint8_t *out_op, uint16_t *out_len, uint8_t *out_flags) {
    uint8_t b = 0;
    for (uint16_t tries = 0; tries < 256u; tries++) {
        if (!fast_rx_u8(&b)) return 0u;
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

static inline void uart_drain_one_main(void) {
    /* Only poll UDR0 directly during VBlank so active scanlines NEVER see cli() jitter! */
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
            uint8_t py = g_wr_row_y;
            g_wr_row_ready = 0u;
            spiram_write_row_direct(py);
        }
        rle_decode_to_spiram_asm(y, rem);
    } else {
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
        uint8_t want = (uint8_t)(y_end - y);
        if (want > 32u) want = 32u;
        uint8_t cap = in_early_vblank_now() ? 0x20u : 0x10u; /* CAP512 early VB, CAP256 else */
        uint8_t req[6] = { y, 0u, want, 0u, FB_PACK_RLE, cap };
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

uint8_t cp_draw_and_stream_frame(const uint8_t *draw_ops, uint16_t draw_len) {
    /* 1. Send multi-layer parallax + sprites + HUD draw list (NO_ACK for pipelining!) */
    cp_send_pkt(CMD_FB_DRAW, UCP_FLAG_NO_ACK, draw_ops, draw_len);

    /* 2. Pass 1: Stream ONLY rows changed vs Frame N-1 (DIRTY_RLE) into FB_back!
     *    Records curr_dirty[12] (96-bit row mask). */
    uint8_t curr_dirty[12];
    memset(curr_dirty, 0, sizeof(curr_dirty));

    uint8_t y = 0;
    while (y < FB_H) {
        uint8_t want = (uint8_t)(FB_H - y);
        if (want > 32u) want = 32u;

        uint8_t cap = in_early_vblank_now() ? 0x20u : 0x10u; /* CAP512 early VB, CAP256 else */
        uint8_t req[6] = {
            y, 0u,
            want, 0u,
            FB_PACK_DIRTY_RLE,
            cap
        };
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
        uint8_t mask_bytes = (uint8_t)((want + 7u) >> 3);
        uint8_t dmask[4] = { 0u, 0u, 0u, 0u };
        for (uint8_t m = 0; m < mask_bytes && rem > 0u; m++) {
            if (!fast_rx_u8(&dmask[m])) return 0u;
            rem--;
        }

        for (uint8_t li = 0; li < lines_got && y < FB_H; li++) {
            if (!(dmask[li >> 3] & (uint8_t)(1u << (li & 7u)))) {
                y++; /* Unchanged vs N-1! */
                continue;
            }
            curr_dirty[y >> 3] |= (uint8_t)(1u << (y & 7u));
            decode_one_row_to_back(y, &rem);
            y++;
        }
        if (rem || !(fl & UCP_FLAG_NO_CRC)) cp_skip_bytes(rem, fl);
        if (lines_got == 0u) break;
    }

    /* 3. Pass 2: True double-buffer coherence! Any row dirty in N-1 (g_prev_dirty)
     *    that was NOT dirty in N (~curr_dirty) still holds N-2 in FB_back -> fetch it! */
    uint8_t fixup[12];
    uint8_t any_fix = 0u;
    for (uint8_t i = 0; i < 12u; i++) {
        fixup[i] = (uint8_t)(g_prev_dirty[i] & (uint8_t)~curr_dirty[i]);
        any_fix |= fixup[i];
    }
    if (any_fix) {
        uint8_t fy = 0u;
        while (fy < FB_H) {
            if (!(fixup[fy >> 3] & (uint8_t)(1u << (fy & 7u)))) {
                fy++;
                continue;
            }
            uint8_t fstart = fy;
            while (fy < FB_H && (fixup[fy >> 3] & (uint8_t)(1u << (fy & 7u)))) {
                fy++;
            }
            if (!stream_rle_span_to_back(fstart, fy)) return 0u;
        }
    }
    if (g_fb_resync_frames > 0u) {
        g_fb_resync_frames--;
        memset(g_prev_dirty, 0xFFu, sizeof(g_prev_dirty));
    } else {
        memcpy(g_prev_dirty, curr_dirty, sizeof(g_prev_dirty));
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
    return 1u;
}

/* ---- Music & Mario SFX commands on ESP8266 APU ---- */
void cp_music_select(uint8_t song_idx, uint8_t loop) {
    uint8_t ctl[6] = {
        0x12u, /* COPROC_APU_W_MOD_CTL */
        1u,    /* PLAY */
        song_idx,
        loop ? 0x04u : 0x00u, /* COPROC_APU_MOD_FLAG_LOOP_SONG */
        0u, 0u
    };
    cp_send_pkt(CMD_APU_WRITE, UCP_FLAG_NO_ACK, ctl, sizeof(ctl));
}

/* Helper: phase_inc = (freq_hz * 2^32) / 15734 */
#define PINC_HZ(hz) ((uint32_t)(((uint64_t)(hz) * 4294967296ULL) / 15734ULL))

static void sfx_trigger_voice(uint8_t voice, uint8_t src_mode, uint8_t duty,
                              uint8_t vol, uint32_t pinc, uint16_t len_cnt,
                              uint8_t sw_flags, uint8_t sw_per, uint8_t sw_shift,
                              uint8_t env_decay) {
    uint8_t buf[16 + 12 + 6];
    uint8_t pos = 0;

    /* COPROC_APU_W_TRIGGER (16 B) */
    buf[pos++] = 0x01u;
    buf[pos++] = voice;
    buf[pos++] = src_mode;
    buf[pos++] = duty;
    buf[pos++] = 0u; /* sample_id */
    buf[pos++] = 0u; /* interp */
    buf[pos++] = vol;
    buf[pos++] = 0u; /* pan */
    buf[pos++] = (uint8_t)(pinc & 0xFFu);
    buf[pos++] = (uint8_t)((pinc >> 8) & 0xFFu);
    buf[pos++] = (uint8_t)((pinc >> 16) & 0xFFu);
    buf[pos++] = (uint8_t)((pinc >> 24) & 0xFFu);
    buf[pos++] = 0x0Du; /* GATE_ON | RST_PHASE | RST_ENV */
    buf[pos++] = 15u;   /* lfsr_width */
    buf[pos++] = (uint8_t)(len_cnt & 0xFFu);
    buf[pos++] = (uint8_t)(len_cnt >> 8);

    /* COPROC_APU_W_ENV (12 B): exponential decay */
    buf[pos++] = 0x06u;
    buf[pos++] = voice;
    buf[pos++] = 4u; /* COPROC_APU_ENV_EXP_DEC */
    buf[pos++] = env_decay;
    buf[pos++] = 0u; buf[pos++] = 0u; buf[pos++] = 0u; buf[pos++] = 0u;
    buf[pos++] = (uint8_t)(len_cnt & 0xFFu);
    buf[pos++] = (uint8_t)(len_cnt >> 8);
    buf[pos++] = 0u; buf[pos++] = 0u;

    /* COPROC_APU_W_SWEEP (6 B) */
    buf[pos++] = 0x07u;
    buf[pos++] = voice;
    buf[pos++] = sw_flags;
    buf[pos++] = sw_per;
    buf[pos++] = sw_shift;
    buf[pos++] = 0u;

    cp_send_pkt(CMD_APU_WRITE, UCP_FLAG_NO_ACK, buf, pos);
}

void cp_sfx_jump(void) {
    /* Voice 4: iconic Sonic spin-jump upward whoosh */
    sfx_trigger_voice(4u, 1u, 96u, 155u, PINC_HZ(310), 15u, 0x01u, 1u, 3u, 10u);
}

void cp_sfx_ring(void) {
    /* Voice 5: bright metallic dual-tone Sonic ring sparkle! */
    static uint8_t alt = 0;
    alt ^= 1u;
    sfx_trigger_voice(5u, 1u, 128u, 165u, alt ? PINC_HZ(1319) : PINC_HZ(1568), 15u, 0x01u, 2u, 3u, 14u);
}

void cp_sfx_spindash(uint8_t rev) {
    /* Voice 6: revving spin-dash pitch climbs with each rev! */
    uint16_t hz = (uint16_t)(280u + (uint16_t)rev * 65u);
    if (hz > 880u) hz = 880u;
    sfx_trigger_voice(6u, 2u, 224u, 160u, PINC_HZ(hz), 12u, 0x01u, 1u, 4u, 16u);
}

void cp_sfx_dash_release(void) {
    /* Voice 7: turbo spin-dash launch whoosh! */
    sfx_trigger_voice(7u, 3u, 0u, 170u, PINC_HZ(4200), 16u, 0x03u, 1u, 3u, 14u);
    sfx_trigger_voice(6u, 2u, 200u, 150u, PINC_HZ(680), 14u, 0x01u, 1u, 3u, 14u);
}

void cp_sfx_spring(void) {
    /* Voice 4: classic Sonic spring BOING! */
    sfx_trigger_voice(4u, 1u, 64u, 175u, PINC_HZ(210), 22u, 0x01u, 1u, 2u, 8u);
}

void cp_sfx_badnik(void) {
    /* Voice 7 + 6: crisp Badnik pop explosion! */
    sfx_trigger_voice(7u, 3u, 0u, 175u, PINC_HZ(2400), 13u, 0x03u, 1u, 2u, 18u);
    sfx_trigger_voice(6u, 2u, 128u, 160u, PINC_HZ(340), 10u, 0x03u, 1u, 2u, 18u);
}

void cp_sfx_scatter(void) {
    /* Voice 5 + 7: cascading Sonic ring-scatter chime! */
    sfx_trigger_voice(5u, 1u, 64u, 175u, PINC_HZ(1760), 26u, 0x03u, 1u, 4u, 8u);
    sfx_trigger_voice(7u, 3u, 0u, 130u, PINC_HZ(5600), 20u, 0x03u, 2u, 4u, 10u);
}

void cp_sfx_boost(void) {
    /* Voice 6: high-speed dash panel swoosh! */
    sfx_trigger_voice(6u, 2u, 240u, 165u, PINC_HZ(520), 20u, 0x01u, 1u, 3u, 10u);
}

void cp_sfx_powerup(void) {
    /* Voice 6: monitor smash + bright rising synth chime */
    sfx_trigger_voice(6u, 1u, 128u, 170u, PINC_HZ(440), 26u, 0x01u, 1u, 3u, 8u);
}

void cp_sfx_hurt(void) {
    /* Voice 4: metallic downward hazard buzz */
    sfx_trigger_voice(4u, 1u, 64u, 175u, PINC_HZ(380), 24u, 0x03u, 1u, 3u, 9u);
}

void cp_sfx_signpost(void) {
    /* Voice 5: signpost metallic spin chime! */
    sfx_trigger_voice(5u, 1u, 96u, 165u, PINC_HZ(880), 24u, 0x01u, 1u, 3u, 9u);
}
