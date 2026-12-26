#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <string.h>
#include "gw_coproc.h"
#include "coproc/un_coproc_boot.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "videoModeGW/gw_display.h"
#include "vm/gw_ai_vm_blob.h"
#include "network/vendor/un_wire.h"

/* Baud UBRR0 constants for F_CPU = 28,636,360 Hz */
#define GW_UBRR_9600_2X     372u
#define GW_UBRR_115200_2X   30u
#define GW_UBRR_149148_2X   23u
#define GW_UBRR_447443_1X   3u
#define GW_UBRR_894886_1X   1u

/* PA7-safe max payload per 0xA5 TX burst (fits in single ESP8266 un_worker wake) */
#define GW_PA7_SAFE_CHUNK   48u

GwCoprocInfo g_gw_coproc;
uint8_t g_gw_coproc_scratch[336];
uint8_t g_gw_video_active = 0u;
#define g_rx_tmp g_gw_coproc_scratch

static uint8_t g_seq = 1u;
static uint8_t g_uart_u2x = 1u;
static uint8_t g_fb_band_ready = 0u;

/* 0x7E UzeNet RX ring (256 B natural uint8_t wrap) */
static uint8_t g_net_rx[256];
static uint8_t g_net_rh = 0u, g_net_rt = 0u;

static inline void net_rx_push(uint8_t b) {
    uint8_t nxt = (uint8_t)(g_net_rh + 1u);
    if (nxt != g_net_rt) {
        g_net_rx[g_net_rh] = b;
        g_net_rh = nxt;
    }
}

static inline uint8_t net_rx_count(void) {
    return (uint8_t)(g_net_rh - g_net_rt);
}

/* Open-drain ONLY on PA7 (GPIO0) & PD3 (ESP RST): never drive 5V into 3.3V ESP! */
static inline void pa7_set_low(uint8_t low) {
    if (low) {
        PORTA &= (uint8_t)~_BV(PA7);
        DDRA  |= _BV(PA7);
    } else {
        DDRA  &= (uint8_t)~_BV(PA7);
        PORTA &= (uint8_t)~_BV(PA7);
    }
}

static inline void pd3_low(void) {
    PORTD &= (uint8_t)~_BV(PD3);
    DDRD  |= _BV(PD3);
}

static inline void pd3_release(void) {
    DDRD  &= (uint8_t)~_BV(PD3);
    PORTD &= (uint8_t)~_BV(PD3);
}

static void uart_init_mode(uint8_t u2x, uint16_t ubrr) {
    g_uart_u2x = u2x ? 1u : 0u;
    PORTD |= _BV(PD1);
    DDRD  |= _BV(PD1);
    UCSR0B = 0u;
    UCSR0A = g_uart_u2x ? _BV(U2X0) : 0u;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    g_gw_coproc.ubrr = ubrr;
}

static inline void tx_u8(uint8_t b) {
    while (!(UCSR0A & _BV(UDRE0))) { }
    UCSR0A = (uint8_t)((g_uart_u2x ? _BV(U2X0) : 0u) | _BV(TXC0));
    UDR0 = b;
}

static inline void tx_flush(void) {
    while (!(UCSR0A & _BV(UDRE0))) { }
    while (!(UCSR0A & _BV(TXC0))) { }
}

static void tx_pstr(const char *p) {
    uint8_t c;
    while ((c = pgm_read_byte(p++)) != 0u) tx_u8(c);
}

static inline uint8_t rx_u8_fast(uint8_t *out, uint16_t loops) {
    while (loops--) {
        if (UCSR0A & _BV(RXC0)) {
            *out = UDR0;
            return 1u;
        }
    }
    return 0u;
}

static uint8_t rx_u8_ms(uint8_t *out, uint16_t ms) {
    while (ms--) {
        (void)PINA;
        if (rx_u8_fast(out, 2800u)) return 1u;
    }
    return 0u;
}

static void pa7_delay_ms(uint16_t ms) {
    while (ms--) {
        _delay_ms(1);
        (void)PINA;
    }
}

static void flush_spin_1ms(void) {
    for (uint8_t k = 0u; k < 10u; k++) {
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        _delay_us(95);
    }
    (void)PINA;
}

/* Wait for clean VBlank window only when active scanline video is enabled */
static inline void wait_vblank_safe(void) {
    if (g_gw_video_active && UosAudioIsEnabled()) {
        UosAudioWaitFrame();
        UosAudioService();
    }
}

static void tx_coproc_hdr(uint8_t opcode, uint8_t flags, uint16_t plen) {
    tx_u8(COPROC_SYNC_MAGIC);
    tx_u8(opcode);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(flags | COPROC_FLAG_NO_CRC));
    tx_u8((uint8_t)(plen & 0xFFu));
    tx_u8((uint8_t)(plen >> 8));
}

static uint8_t rx_coproc_frame(uint8_t *out_op, uint8_t *buf, uint16_t cap,
                               uint16_t *out_len, uint16_t timeout_ms) {
    uint8_t b = 0u;
    uint8_t in_7e = 0u;
    if (g_gw_coproc.pa7_mux) pa7_set_low(1u);
    for (uint16_t tries = 0u; tries < 260u; tries++) {
        if (!rx_u8_ms(&b, (tries == 0u) ? timeout_ms : 3u)) {
            if (g_gw_coproc.pa7_mux) pa7_set_low(0u);
            return 0u;
        }
        if (b == 0x7Eu) {
            net_rx_push(b);
            in_7e = (uint8_t)!in_7e;
            continue;
        }
        if (in_7e) {
            net_rx_push(b);
            continue;
        }
        if (b == COPROC_SYNC_MAGIC) break;
    }
    if (b != COPROC_SYNC_MAGIC) {
        if (g_gw_coproc.pa7_mux) pa7_set_low(0u);
        return 0u;
    }
    uint8_t op = 0u, seq = 0u, flags = 0u, lo = 0u, hi = 0u;
    if (!rx_u8_ms(&op, 25u) || !rx_u8_ms(&seq, 25u) ||
        !rx_u8_ms(&flags, 25u) || !rx_u8_ms(&lo, 25u) || !rx_u8_ms(&hi, 25u)) {
        if (g_gw_coproc.pa7_mux) pa7_set_low(0u);
        return 0u;
    }
    uint16_t plen = (uint16_t)lo | ((uint16_t)hi << 8);
    for (uint16_t i = 0u; i < plen; i++) {
        uint8_t d = 0u;
        if (!rx_u8_ms(&d, 25u)) {
            if (g_gw_coproc.pa7_mux) pa7_set_low(0u);
            return 0u;
        }
        if (buf && i < cap) buf[i] = d;
    }
    if (!(flags & COPROC_FLAG_NO_CRC)) {
        uint8_t crc = 0u;
        (void)rx_u8_ms(&crc, 10u);
    }
    if (g_gw_coproc.pa7_mux) pa7_set_low(0u);
    if (out_op) *out_op = op;
    if (out_len) *out_len = plen;
    return 1u;
}

static uint8_t coproc_ping(uint16_t timeout_ms) {
    tx_coproc_hdr(COPROC_CMD_PING, 0u, 0u);
    tx_flush();
    coproc_rsp_pong_t pong;
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, (uint8_t *)&pong, sizeof(pong), &plen, timeout_ms)) return 0u;
    if (op != COPROC_RSP_PONG || plen < sizeof(pong)) return 0u;
    g_gw_coproc.caps = pong.capabilities;
    return 1u;
}

/* Raw 0x7E SLIP helper for PA7 entry / UN_SET_BAUD */
static void send_7e_esc(uint8_t c) {
    if (c == UN_DELIM || c == UN_ESCAPE) {
        tx_u8(UN_ESCAPE);
        tx_u8((uint8_t)(c ^ 0x20u));
    } else {
        tx_u8(c);
    }
}

static uint8_t crc8_step(uint8_t crc, uint8_t b) {
    crc ^= b;
    for (uint8_t i = 0u; i < 8u; i++) crc = (uint8_t)((crc << 1) ^ ((crc & 0x80u) ? 7u : 0u));
    return crc;
}

static void send_7e_frame(const uint8_t *body, uint8_t len) {
    uint8_t crc = 0u;
    tx_u8(UN_DELIM);
    for (uint8_t i = 0u; i < len; i++) {
        send_7e_esc(body[i]);
        crc = crc8_step(crc, body[i]);
    }
    send_7e_esc(crc);
    tx_u8(UN_DELIM);
    tx_flush();
}

static uint8_t recv_7e_reply(uint8_t *out, uint8_t cap, uint16_t timeout_ms) {
    pa7_set_low(1u);
    uint8_t started = 0u, esc = 0u, n = 0u, b = 0u;
    while (timeout_ms--) {
        if (!rx_u8_ms(&b, 1u)) continue;
        if (b == UN_DELIM) {
            if (started && n >= 2u) { pa7_set_low(0u); return n; }
            started = 1u; esc = 0u; n = 0u;
            continue;
        }
        if (!started) continue;
        if (esc) { b ^= 0x20u; esc = 0u; }
        else if (b == UN_ESCAPE) { esc = 1u; continue; }
        if (n < cap) out[n++] = b;
    }
    pa7_set_low(0u);
    return 0u;
}

static uint8_t pa7_enter_once(uint16_t ack_wait_ms) {
    pa7_set_low(0u);
    uint16_t hi = 0u, g = 500u;
    while (hi < 140u) {
        if (!g--) return 0u;
        flush_spin_1ms();
        if (PINA & _BV(PA7)) hi++; else hi = 0u;
    }
    pa7_set_low(1u);
    pa7_delay_ms(45u);
    pa7_set_low(0u);
    for (g = ack_wait_ms; (PINA & _BV(PA7)) && g--; ) flush_spin_1ms();
    if (PINA & _BV(PA7)) return 0u;
    for (g = 600u; !(PINA & _BV(PA7)) && g--; ) flush_spin_1ms();
    if (!(PINA & _BV(PA7))) return 0u;
    pa7_delay_ms(4u);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;

    pa7_set_low(1u);
    uint8_t st = 0u;
    for (uint16_t ms = 0u; ms < 700u; ms++) {
        for (uint16_t sp = 0u; sp < 1400u; sp++) {
            if (UCSR0A & _BV(RXC0)) {
                uint8_t b = UDR0;
                if (b == 0x7Eu) {
                    if (st == 4u) { pa7_set_low(0u); return 2u; }
                    st = 1u;
                } else if (st == 1u && b == 0x80u) st = 2u;
                else if (st == 2u && b == 'U')     st = 3u;
                else if (st == 3u && b == 'N')     st = 4u;
            }
        }
        (void)PINA;
    }
    pa7_set_low(0u);
    return 1u;
}

static uint8_t try_enter_pa7_mux(void) {
    uint8_t pa7_ok = 0u;
    for (uint8_t attempt = 0u; attempt < 2u && !pa7_ok; attempt++) {
        if (attempt > 0u) {
            pa7_set_low(0u);
            pd3_low();
            pa7_delay_ms(35u);
            pd3_release();
            pa7_delay_ms(2200u);
        }
        uart_init_mode(1u, GW_UBRR_9600_2X);
        uint8_t r = pa7_enter_once((attempt == 0u) ? 900u : 1500u);
        if (r == 2u) {
            pa7_ok = 1u;
        } else if (r == 1u) {
            uart_init_mode(1u, GW_UBRR_115200_2X);
            uint8_t caps_req[1] = { UN_CAPS };
            uint8_t rep[24];
            for (uint8_t t = 0u; t < 2u && !pa7_ok; t++) {
                send_7e_frame(caps_req, 1u);
                uint8_t rn = recv_7e_reply(rep, sizeof(rep), 160u);
                if (rn >= 2u && rep[0] == (uint8_t)(UN_CAPS | 0x80u)) pa7_ok = 1u;
            }
        }
    }
    if (!pa7_ok) { g_gw_coproc.init_err = 1u; return 0u; }

    g_gw_coproc.pa7_mux = 1u;
    tx_coproc_hdr(COPROC_CMD_EXIT, COPROC_FLAG_NO_ACK, 0u);
    tx_flush();
    pa7_delay_ms(16u);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    if (!coproc_ping(350u) && !coproc_ping(350u)) {
        g_gw_coproc.pa7_mux = 0u;
        g_gw_coproc.init_err = 2u;
        return 0u;
    }

    static const uint32_t kBauds[3] PROGMEM = { 894886UL, 447443UL, 149148UL };
    uint8_t rep[24];
    uint8_t switched = 0u;
    for (uint8_t i = 0u; i < 3u && !switched; i++) {
        uint32_t baud = pgm_read_dword(&kBauds[i]);
        uint8_t breq[5] = {
            UN_SET_BAUD,
            (uint8_t)(baud & 0xFFu), (uint8_t)((baud >> 8) & 0xFFu),
            (uint8_t)((baud >> 16) & 0xFFu), (uint8_t)((baud >> 24) & 0xFFu)
        };
        send_7e_frame(breq, 5u);
        for (uint8_t rtry = 0u; rtry < 3u; rtry++) {
            uint8_t rn = recv_7e_reply(rep, sizeof(rep), 180u);
            if (!rn) break;
            if (rn >= 6u && rep[0] == UN_SET_BAUD_REPLY) {
                pa7_delay_ms(32u);
                if (i == 0u)      uart_init_mode(0u, GW_UBRR_894886_1X);
                else if (i == 1u) uart_init_mode(0u, GW_UBRR_447443_1X);
                else              uart_init_mode(1u, GW_UBRR_149148_2X);
                pa7_delay_ms(8u);
                switched = 1u;
                break;
            }
            if (rn >= 2u && rep[0] == UN_ERROR) break;
        }
    }

    pa7_set_low(0u);
    if (coproc_ping(250u) || coproc_ping(250u)) {
        g_gw_coproc.ready = 1u;
        g_gw_coproc.pa7_mux = 1u;
        g_gw_coproc.init_err = 0u;
        return 1u;
    }
    g_gw_coproc.pa7_mux = 0u;
    g_gw_coproc.init_err = 3u;
    return 0u;
}

static uint8_t wait_at_ok(uint16_t ms) {
    uint8_t prev = 0u, cur = 0u;
    while (ms--) {
        if (rx_u8_ms(&cur, 1u)) {
            if (prev == 'O' && cur == 'K') return 1u;
            prev = cur;
        }
    }
    return 0u;
}

static uint8_t try_enter_at_coproc(void) {
    /* One-shot binary open via un_coproc_boot.h (3ms UART BREAK + SHORT_ACK) */
    uint8_t br = ucp_boot_open(UCP_BAUD_895K, 12u, 16u, COPROC_OPEN_FLAG_AUTO_BORROW, NULL);
    if (br == UCP_BOOT_BAUD_FAIL) {
        br = ucp_boot_open(0UL, 185u, 0u, 12u, 16u, COPROC_OPEN_FLAG_AUTO_BORROW, NULL);
    }
    if (br != UCP_BOOT_OK) return 0u;
    g_gw_coproc.ready = 1u;
    g_gw_coproc.pa7_mux = 0u;
    g_gw_coproc.init_err = 0u;
    return 1u;
}

uint8_t gw_coproc_init(void) {
    memset(&g_gw_coproc, 0, sizeof(g_gw_coproc));
    g_net_rh = g_net_rt = 0u;
    g_fb_band_ready = 0u;
    if (try_enter_pa7_mux()) return 1u;
    if (try_enter_at_coproc()) return 1u;
    return 0u;
}

uint8_t gw_coproc_arena_reset(void) {
    if (!g_gw_coproc.ready) return 0u;
    wait_vblank_safe();
    tx_coproc_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    tx_flush();
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, NULL, 0u, &plen, 80u) || op != COPROC_RSP_ACK) {
        g_gw_coproc.err_count++;
        return 0u;
    }
    return 1u;
}

static uint8_t arena_load_impl(uint8_t slot, uint8_t type, uint16_t total_bytes,
                               uint16_t off, const uint8_t *src, uint16_t len, uint8_t is_pgm) {
    if (!g_gw_coproc.ready) return 0u;
    uint16_t pos = 0u;
    while (pos < len) {
        uint16_t chunk = (uint16_t)(len - pos);
        if (chunk > GW_PA7_SAFE_CHUNK) chunk = GW_PA7_SAFE_CHUNK;
        wait_vblank_safe();
        coproc_cmd_arena_load_t h;
        h.slot_id = slot;
        h.buf_type = type;
        h.total_bytes = total_bytes;
        h.byte_offset = (uint16_t)(off + pos);
        tx_coproc_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(h) + chunk));
        const uint8_t *hp = (const uint8_t *)&h;
        for (uint8_t i = 0u; i < sizeof(h); i++) tx_u8(hp[i]);
        for (uint16_t i = 0u; i < chunk; i++) {
            tx_u8(is_pgm ? pgm_read_byte(src + pos + i) : src[pos + i]);
        }
        tx_flush();
        uint8_t op = 0u;
        uint16_t plen = 0u;
        if (!rx_coproc_frame(&op, NULL, 0u, &plen, 80u) || op != COPROC_RSP_ACK) {
            g_gw_coproc.err_count++;
            return 0u;
        }
        pos = (uint16_t)(pos + chunk);
    }
    return 1u;
}

uint8_t gw_coproc_arena_load_ram(uint8_t slot, uint8_t type, uint16_t total_bytes,
                                 uint16_t off, const uint8_t *src, uint16_t len) {
    return arena_load_impl(slot, type, total_bytes, off, src, len, 0u);
}

uint8_t gw_coproc_arena_load_pgm(uint8_t slot, uint8_t type, uint16_t total_bytes,
                                 uint16_t off, const uint8_t *pgm_src, uint16_t len) {
    return arena_load_impl(slot, type, total_bytes, off, pgm_src, len, 1u);
}

uint8_t gw_coproc_proc_gen(uint8_t dst_slot, uint8_t mode, uint8_t w, uint8_t h,
                           uint8_t p0, uint8_t p1, uint32_t seed,
                           uint8_t *out_buf, uint16_t out_cap) {
    if (!g_gw_coproc.ready) return 0u;
    wait_vblank_safe();
    coproc_cmd_proc_gen_t c;
    c.dst_slot = dst_slot;
    c.mode = mode;
    c.width = w;
    c.height = h;
    c.param0 = p0;
    c.param1 = p1;
    c.reserved = 0u;
    c.seed = seed;
    tx_coproc_hdr(COPROC_CMD_PROC_GEN, 0u, sizeof(c));
    const uint8_t *cp = (const uint8_t *)&c;
    for (uint8_t i = 0u; i < sizeof(c); i++) tx_u8(cp[i]);
    tx_flush();
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, out_buf, out_cap, &plen, 180u)) {
        g_gw_coproc.err_count++;
        return 0u;
    }
    if (dst_slot == 0xFFu) return (op == COPROC_RSP_DATA_BLOB) ? 1u : 0u;
    return (op == COPROC_RSP_ACK) ? 1u : 0u;
}

uint8_t gw_coproc_fb_config_band(uint8_t clear_col) {
    if (!g_gw_coproc.ready) return 0u;
    if (g_fb_band_ready) {
        uint8_t clr[2] = { COPROC_FB_OP_CLEAR, clear_col };
        return gw_coproc_fb_draw(clr, sizeof(clr));
    }
    wait_vblank_safe();
    coproc_cmd_fb_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.width = GW_COPROC_BAND_W;
    cfg.height = GW_COPROC_BAND_H;
    cfg.out_fmt = COPROC_FMT_4BPP;
    cfg.clear_color = clear_col;
    cfg.flags = COPROC_FB_FLAG_PACKED_4BPP;
    tx_coproc_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
    const uint8_t *cp = (const uint8_t *)&cfg;
    for (uint8_t i = 0u; i < sizeof(cfg); i++) tx_u8(cp[i]);
    tx_flush();
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, NULL, 0u, &plen, 120u) || op != COPROC_RSP_ACK) {
        g_gw_coproc.err_count++;
        return 0u;
    }
    g_fb_band_ready = 1u;
    return 1u;
}

uint8_t gw_coproc_fb_draw(const uint8_t *ops, uint16_t len) {
    if (!g_gw_coproc.ready || !len) return 0u;
    wait_vblank_safe();
    tx_coproc_hdr(COPROC_CMD_FB_DRAW, 0u, len);
    for (uint16_t i = 0u; i < len; i++) tx_u8(ops[i]);
    tx_flush();
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, NULL, 0u, &plen, 120u) || op != COPROC_RSP_ACK) {
        g_gw_coproc.err_count++;
        return 0u;
    }
    return 1u;
}

/* Decode COPROC_FB_PACK_RLE packed 4bpp scanlines from ESP8266 directly into
 * BOTH SPI RAM Bank 1 (clean terrain mirror) and Bank 0 (live display). */
uint8_t gw_coproc_fb_stream_band_to_spiram(uint16_t world_y0, uint8_t lines) {
    if (!g_gw_coproc.ready) return 0u;
    uint8_t y = 0u;
    while (y < lines) {
        uint8_t batch = 1u; /* 1 row x 216B + header <= 336B g_rx_tmp safe */
        wait_vblank_safe();
        coproc_cmd_fb_read_lines_t rq;
        rq.start_line = y;
        rq.line_count = batch;
        rq.pack_mode = COPROC_FB_PACK_RAW;
        rq.reserved = 0u;
        tx_coproc_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(rq));
        const uint8_t *rp = (const uint8_t *)&rq;
        for (uint8_t i = 0u; i < sizeof(rq); i++) tx_u8(rp[i]);
        tx_flush();

        uint8_t op = 0u;
        uint16_t plen = 0u;
        if (!rx_coproc_frame(&op, g_rx_tmp, sizeof(g_rx_tmp), &plen, 120u) ||
            op != COPROC_RSP_FB_LINES || plen < sizeof(coproc_rsp_fb_lines_t)) {
            g_gw_coproc.err_count++;
            return 0u;
        }
        const uint8_t *pix = g_rx_tmp + sizeof(coproc_rsp_fb_lines_t);
        uint16_t avail = (uint16_t)(plen - sizeof(coproc_rsp_fb_lines_t));
        for (uint8_t r = 0u; r < batch; r++) {
            uint16_t off = (uint16_t)r * GW_WORLD_STRIDE;
            if (off + GW_WORLD_STRIDE > avail) break;
            uint16_t row_off = (uint16_t)(world_y0 + y + r) * GW_WORLD_STRIDE;
            UosSpiWrite(1u, (uint16_t)(GW_CLEAN_ADDR + row_off), pix + off, GW_WORLD_STRIDE);
            UosSpiWrite(0u, (uint16_t)(GW_FIELD_ADDR + row_off), pix + off, GW_WORLD_STRIDE);
        }
        y = (uint8_t)(y + batch);
    }
    return 1u;
}

uint8_t gw_coproc_vm_config(uint16_t entry_pc, uint16_t stack_top) {
    if (!g_gw_coproc.ready) return 0u;
    wait_vblank_safe();
    coproc_cmd_vm_config_t cfg;
    cfg.code_slot = GW_SLOT_VM_CODE;
    cfg.data_slot = GW_SLOT_VM_DATA;
    cfg.entry_pc = entry_pc;
    cfg.stack_top = stack_top;
    cfg.reserved = 0u;
    tx_coproc_hdr(COPROC_CMD_VM_CONFIG, 0u, sizeof(cfg));
    const uint8_t *cp = (const uint8_t *)&cfg;
    for (uint8_t i = 0u; i < sizeof(cfg); i++) tx_u8(cp[i]);
    tx_flush();
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, NULL, 0u, &plen, 80u) || op != COPROC_RSP_ACK) {
        g_gw_coproc.err_count++;
        return 0u;
    }
    g_gw_coproc.vm_ready = 1u;
    return 1u;
}

uint8_t gw_coproc_vm_step(uint16_t fuel, uint8_t reset_pc,
                          uint16_t in_off, const void *in_data, uint16_t in_len,
                          uint16_t out_off, void *out_data, uint16_t out_len,
                          uint8_t *out_status) {
    if (!g_gw_coproc.ready || !g_gw_coproc.vm_ready) return 0u;
    wait_vblank_safe();
    coproc_cmd_vm_step_t st;
    st.fuel_limit = fuel;
    st.in_offset = in_off;
    st.in_bytes = in_len;
    st.out_offset = out_off;
    st.out_bytes = out_len;
    st.reset_pc = reset_pc ? 1u : 0u;
    st.reserved = 0u;
    tx_coproc_hdr(COPROC_CMD_VM_STEP, 0u, (uint16_t)(sizeof(st) + in_len));
    const uint8_t *sp = (const uint8_t *)&st;
    for (uint8_t i = 0u; i < sizeof(st); i++) tx_u8(sp[i]);
    const uint8_t *ip = (const uint8_t *)in_data;
    for (uint16_t i = 0u; i < in_len; i++) tx_u8(ip[i]);
    tx_flush();

    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, g_rx_tmp, sizeof(g_rx_tmp), &plen, 220u) ||
        op != COPROC_RSP_VM_RESULT || plen < sizeof(coproc_rsp_vm_result_t)) {
        g_gw_coproc.err_count++;
        return 0u;
    }
    coproc_rsp_vm_result_t vr;
    memcpy(&vr, g_rx_tmp, sizeof(vr));
    if (out_status) *out_status = vr.status;
    if (out_data && out_len) {
        uint16_t avail = (uint16_t)(plen - sizeof(vr));
        if (avail > out_len) avail = out_len;
        memcpy(out_data, g_rx_tmp + sizeof(vr), avail);
    }
    return 1u;
}

uint8_t gw_coproc_vm_run_to_yield(uint8_t max_steps,
                                  uint16_t in_off, const void *in_data, uint16_t in_len,
                                  uint16_t out_off, void *out_data, uint16_t out_len) {
    if (!g_gw_coproc.ready || !g_gw_coproc.vm_ready) return 0u;
    uint8_t st = 0u;
    /* Step 1: upload request payload cleanly in <=48B arena chunks if >48B (real-ESP8266 PA7 safe!) */
    if (in_len > GW_PA7_SAFE_CHUNK) {
        if (!gw_coproc_arena_load_ram(GW_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                      GW_VM_DATA_BYTES, in_off, (const uint8_t *)in_data, in_len)) {
            return 0u;
        }
        in_len = 0u;
    }
    for (uint8_t s = 0u; s < max_steps; s++) {
        if (!gw_coproc_vm_step(65000u, (s == 0u) ? 1u : 0u,
                               in_off, in_data, (s == 0u) ? in_len : 0u,
                               out_off, out_data, out_len, &st)) {
            return 0u;
        }
        if (st == COPROC_VM_STATUS_YIELDED || st == COPROC_VM_STATUS_HALTED) {
            return 1u;
        }
        if (st != COPROC_VM_STATUS_NO_FUEL) {
            g_gw_coproc.err_count++;
            return 0u;
        }
    }
    return 0u;
}

uint8_t gw_coproc_phys_batch(const coproc_cmd_phys_batch_t *cfg,
                             coproc_phys_body_t *bodies, uint8_t count) {
    if (!g_gw_coproc.ready || !count) return 0u;
    if (count > 20u) count = 20u;
    uint16_t bbytes = (uint16_t)count * sizeof(coproc_phys_body_t);
    wait_vblank_safe();
    coproc_cmd_phys_batch_t c = *cfg;
    c.slot = 0xFFu;
    c.count = count;
    c.flags |= COPROC_PHYS_FLAG_RETURN_BODIES;
    tx_coproc_hdr(COPROC_CMD_PHYS_BATCH, 0u, (uint16_t)(sizeof(c) + bbytes));
    const uint8_t *cp = (const uint8_t *)&c;
    for (uint8_t i = 0u; i < sizeof(c); i++) tx_u8(cp[i]);
    const uint8_t *bp = (const uint8_t *)bodies;
    for (uint16_t i = 0u; i < bbytes; i++) tx_u8(bp[i]);
    tx_flush();

    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, g_rx_tmp, sizeof(g_rx_tmp), &plen, 80u) ||
        op != COPROC_RSP_PHYS_RESULT || plen < sizeof(coproc_rsp_phys_result_t) + bbytes) {
        return 0u;
    }
    memcpy(bodies, g_rx_tmp + sizeof(coproc_rsp_phys_result_t), bbytes);
    return 1u;
}

uint8_t gw_coproc_state_hash(uint32_t *out_hash, uint32_t *out_trng) {
    if (!g_gw_coproc.ready) return 0u;
    wait_vblank_safe();
    coproc_cmd_state_hash_t req;
    req.slot_id = GW_SLOT_VM_DATA;
    req.reserved = 0u;
    req.byte_offset = 0u;
    req.byte_len = 0u; /* 0 = full slot */
    tx_coproc_hdr(COPROC_CMD_STATE_HASH, 0u, sizeof(req));
    const uint8_t *rp = (const uint8_t *)&req;
    for (uint8_t i = 0u; i < sizeof(req); i++) tx_u8(rp[i]);
    tx_flush();
    uint8_t op = 0u;
    uint16_t plen = 0u;
    coproc_rsp_hash_trng_t rsp;
    if (!rx_coproc_frame(&op, (uint8_t *)&rsp, sizeof(rsp), &plen, 80u) ||
        op != COPROC_RSP_HASH_TRNG || plen < sizeof(rsp)) {
        return 0u;
    }
    if (out_hash) *out_hash = rsp.fnv1a_hash;
    if (out_trng) *out_trng = rsp.hw_trng;
    return 1u;
}

/* ---- PA7 0x7E UzeNet bridge hooks ---- */
void gw_coproc_net_pump_vblank(void) {
    if (!g_gw_coproc.pa7_mux) return;
    pa7_set_low(1u);
    uint8_t got = 0u;
    for (uint16_t spin = 0u; spin < 1200u; spin++) {
        if (UCSR0A & _BV(RXC0)) {
            net_rx_push(UDR0);
            got = 1u;
            spin = 0u;
            if (net_rx_count() > 220u) break;
        }
    }
    (void)got;
    pa7_set_low(0u);
}

uint8_t gw_coproc_net_tx(uint8_t byte) {
    tx_u8(byte);
    return 1u;
}

int16_t gw_coproc_net_rx(void) {
    if (g_net_rh == g_net_rt) return -1;
    uint8_t b = g_net_rx[g_net_rt++];
    return (int16_t)b;
}

uint8_t gw_coproc_net_rx_free(void) {
    return (uint8_t)(255u - net_rx_count());
}

void gw_coproc_net_pa7(uint8_t low) {
    pa7_set_low(low);
}

uint16_t gw_coproc_active_ubrr(void) {
    return g_gw_coproc.ubrr;
}
