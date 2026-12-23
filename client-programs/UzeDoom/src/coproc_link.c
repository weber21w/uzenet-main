/*
 * coproc_link.c - High-speed ATmega644 <-> ESP8266 Coprocessor transport.
 */
#include "coproc_link.h"
#include "spiram.h"
#include "doom_audio.h"
#include "../../../custom-firmware/include/un_wire.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#endif

CoprocLinkInfo g_coproc_info;

/* Shared with video_ccc.S blank-line UART RX catcher (16-byte ring!) */
volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[16];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;

#ifdef __AVR__
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

static uint8_t g_seq = 1;
uint8_t g_shared_scratch[3u * ROW_BYTES + 16u]; /* 592 B: shared CCC/HUD/SD/map staging! */
#define g_ccc_row_tmp g_shared_scratch
static uint8_t g_ccc_rmw[ROW_BYTES];

void coproc_link_uart_pump(void) {
    while (UCSR0A & (1 << RXC0)) {
        cli();
        if (UCSR0A & (1 << RXC0)) {
            uint8_t b = UDR0;
            uint8_t h = g_uart_isr_qh;
            g_uart_isr_qh = (uint8_t)(h + 1u);
            sei();
            g_uart_isr_q[h & 15u] = b;
        } else {
            sei();
            break;
        }
    }
}

static inline uint16_t read_scanline_atomic(void) {
    uint16_t a, b;
    do { a = g_scanline; b = g_scanline; } while (a != b);
    return a;
}

static uint8_t g_uart_u2x = 1u;

/* Open-drain ONLY on PA7 (GPIO0) & PD3 (ESP RST): never drive 5V high into 3.3V ESP8266! */
static inline void pa7_release(void) {
    DDRA  &= (uint8_t)~_BV(PA7);
    PORTA &= (uint8_t)~_BV(PA7);
}
static inline void pa7_low(void) {
    PORTA &= (uint8_t)~_BV(PA7);
    DDRA  |= _BV(PA7);
}
static inline void pd3_release(void) {
    DDRD  &= (uint8_t)~_BV(PD3);
    PORTD &= (uint8_t)~_BV(PD3);
}
static inline void pd3_low(void) {
    PORTD &= (uint8_t)~_BV(PD3);
    DDRD  |= _BV(PD3);
}

static void uart_init_mode(uint8_t u2x, uint16_t ubrr) {
    g_uart_u2x = u2x ? 1u : 0u;
    PORTD |= _BV(PD1);
    DDRD  |= _BV(PD1);
    UCSR0B = 0u;
    UCSR0A = u2x ? _BV(U2X0) : 0u;
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}

static void uart_init_9600(void)   { uart_init_mode(1u, 372u); } /* 9,597 bps (-0.03%, matches UNOS) */
static void uart_init_115200(void) { uart_init_mode(1u, 30u);  } /* 115,469 bps (+0.23%) */
static void uart_init_447k(void)   { uart_init_mode(0u, 3u);   } /* 447,443 bps (-0.11%, UNOS HW rate!) */
static void uart_init_895k(void)   { uart_init_mode(0u, 1u);   } /* 894,886 bps (+0.45%) */
static void uart_init_1790k(void)  { uart_init_mode(1u, 1u);   } /* 1,789,772 bps (-0.67%) */
static void uart_init_3580k(void)  { uart_init_mode(1u, 0u);   } /* 3,579,545 bps (+1.59%) */

static void uart_init_boot_bm(uint8_t bm) {
    if (bm == 0u) uart_init_9600();
    else          uart_init_115200();
}

static void uart_rx_flush(void) {
    cli();
    g_uart_isr_qh = 0;
    g_uart_isr_qt = 0;
    while (UCSR0A & (1 << RXC0)) {
        uint8_t d = UDR0;
        (void)d;
    }
    sei();
}

static inline void tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UCSR0A = (g_uart_u2x ? _BV(U2X0) : 0u) | _BV(TXC0);
    UDR0 = b;
}

static inline void tx_flush(void) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    while (!(UCSR0A & (1 << TXC0))) { }
}

static void tx_pstr(const char *ps) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0') {
        tx_u8((uint8_t)c);
    }
}

static inline uint8_t rx_u8_try(uint8_t *out) {
    uint8_t qt = g_uart_isr_qt;
    if (qt != g_uart_isr_qh) {
        *out = g_uart_isr_q[qt & 15u];
        g_uart_isr_qt = (uint8_t)(qt + 1u);
        return 1;
    }
    if (UCSR0A & (1 << RXC0)) {
        cli();
        uint8_t qh = g_uart_isr_qh;
        uint8_t b = (qt == qh) ? UDR0 : 0u;
        sei();
        if (qt != qh) {
            *out = g_uart_isr_q[qt & 15u];
            g_uart_isr_qt = (uint8_t)(qt + 1u);
            return 1;
        }
        *out = b;
        return 1;
    }
    return 0;
}

static uint8_t rx_u8_timeout(uint8_t *out, uint16_t timeout_ms) {
    while (timeout_ms--) {
        uint16_t inner = 3200u;
        while (inner--) {
            if (rx_u8_try(out)) return 1;
        }
    }
    return 0;
}

static uint8_t rx_u8_fast(uint8_t *out, uint16_t iters) {
    while (iters--) {
        if (rx_u8_try(out)) return 1;
    }
    return 0;
}

/* Returns 1 on "OK", 2 on "ERROR", 0 on timeout. */
static uint8_t wait_for_at_reply(uint16_t timeout_ms) {
    uint8_t prev = 0, cur = 0, er = 0;
    while (timeout_ms--) {
        uint16_t inner = 3200u;
        while (inner--) {
            if (rx_u8_try(&cur)) {
                if (prev == 'O' && cur == 'K') return 1u;
                if (cur == 'E') er = 1u;
                else if (er == 1u && cur == 'R') er = 2u;
                else if (er == 2u && cur == 'R') er = 3u;
                else if (er == 3u && cur == 'O') er = 4u;
                else if (er == 4u && cur == 'R') return 2u;
                else er = 0u;
                prev = cur;
            }
        }
    }
    return 0u;
}

/* Wait until we are inside a clean blanking window with enough scanlines left
 * so a CCC reply finishes before VSYNC (line 0) or prefetch (line 56). */
static void wait_blank_window(uint8_t min_lines_needed) {
    if (!g_video_spi_enable) return;
    uint16_t bot_max = (min_lines_needed < 84u) ? (uint16_t)(259u - min_lines_needed) : VBLANK_LINE;
    uint16_t top_max = (min_lines_needed < 43u) ? (uint16_t)(52u - min_lines_needed) : 0u;
    uint8_t pumped = 0u;
    for (;;) {
        uint16_t sl = read_scanline_atomic();
        if (sl >= VBLANK_LINE && sl <= bot_max) return;
        if (top_max >= 9u && sl >= 9u && sl <= top_max) return;
        if (!pumped && sl >= ACTIVE_START_LINE && sl <= 152u) {
            doom_audio_pump();
            pumped = 1u;
        }
    }
}

static void tx_frame_hdr(uint8_t opcode, uint8_t flags, uint16_t len) {
    tx_u8(COPROC_SYNC_MAGIC);
    tx_u8(opcode);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(flags | COPROC_FLAG_NO_CRC));
    tx_u8((uint8_t)(len & 0xFFu));
    tx_u8((uint8_t)(len >> 8));
}

/* Receive a single 0xA5 (or 0xA6) response frame. Copies up to dst_cap payload bytes. */
static uint8_t rx_frame(uint8_t *out_op, uint8_t *dst, uint16_t dst_cap,
                        uint16_t *out_len, uint16_t timeout_ms) {
    uint8_t b = 0;
    for (uint8_t sk = 0; sk < 32u; sk++) {
        if (!rx_u8_timeout(&b, timeout_ms)) return 0;
        if (b == COPROC_SYNC_MAGIC || b == COPROC_SYNC_SHORT) break;
    }
    if (b != COPROC_SYNC_MAGIC && b != COPROC_SYNC_SHORT) return 0;

    uint8_t op = 0, flags = COPROC_FLAG_NO_CRC;
    uint16_t plen = 0;
    if (b == COPROC_SYNC_SHORT) {
        uint8_t len8 = 0;
        if (!rx_u8_fast(&op, 8000u) || !rx_u8_fast(&len8, 8000u)) return 0;
        plen = len8;
    } else {
        uint8_t seq = 0, lo = 0, hi = 0;
        if (!rx_u8_fast(&op, 8000u) || !rx_u8_fast(&seq, 8000u) ||
            !rx_u8_fast(&flags, 8000u) || !rx_u8_fast(&lo, 8000u) ||
            !rx_u8_fast(&hi, 8000u)) return 0;
        plen = (uint16_t)lo | ((uint16_t)hi << 8);
    }

    for (uint16_t i = 0; i < plen; i++) {
        uint8_t d = 0;
        if (!rx_u8_fast(&d, 8000u)) return 0;
        if (dst && i < dst_cap) dst[i] = d;
    }
    if (b == COPROC_SYNC_MAGIC && !(flags & COPROC_FLAG_NO_CRC)) {
        uint8_t crc = 0;
        (void)rx_u8_fast(&crc, 4000u);
    }
    if (out_op) *out_op = op;
    if (out_len) *out_len = plen;
    return 1;
}

static uint8_t probe_portal_3d(void) {
    uart_rx_flush();
    wait_blank_window(10u);
    tx_frame_hdr(COPROC_CMD_PORTAL_RENDER, 0u, 0u);
    uint8_t op = 0;
    uint16_t plen = 0;
    coproc_rsp_error_t err;
    if (!rx_frame(&op, (uint8_t *)&err, sizeof(err), &plen, 160u)) return 0;
    return (op == COPROC_RSP_ERROR && plen >= sizeof(err) &&
            err.err_code == COPROC_ERR_BAD_LENGTH) ? 1u : 0u;
}

static uint8_t probe_ping(void) {
    uart_rx_flush();
    wait_blank_window(10u);
    tx_frame_hdr(COPROC_CMD_PING, 0u, 0u);
    uint8_t op = 0;
    uint16_t plen = 0;
    coproc_rsp_pong_t pong;
    if (!rx_frame(&op, (uint8_t *)&pong, sizeof(pong), &plen, 180u)) return 0;
    if (op != COPROC_RSP_PONG || plen < sizeof(pong)) return 0;
    g_coproc_info.capabilities  = pong.capabilities;
    g_coproc_info.arena_cap     = pong.arena_cap;
    g_coproc_info.max_fb_pixels = pong.max_fb_pixels;
    g_coproc_info.has_ccc_delta = (pong.reserved & COPROC_EXT_CAP_CCC_DELTA) ? 1u : 0u;
    g_coproc_info.has_portal_3d = (pong.reserved & COPROC_EXT_CAP_PORTAL_3D) ? 1u : probe_portal_3d();
    return 1;
}

static void __attribute__((noinline)) spin_wait(uint16_t units) {
    while (units--) {
        for (volatile uint8_t i = 0u; i < 200u; i++) { }
    }
}

static void __attribute__((noinline)) flush_spin_10(void) {
    while (UCSR0A & _BV(RXC0)) { volatile uint8_t d = UDR0; (void)d; }
    spin_wait(10u);
}

static void send_set_baud(uint32_t baud) {
    coproc_cmd_set_baud_t sb;
    sb.baud = baud;
    sb.flags = 0;
    sb.reserved[0] = sb.reserved[1] = sb.reserved[2] = 0;
    tx_frame_hdr(COPROC_CMD_SET_BAUD, COPROC_FLAG_NO_ACK, sizeof(sb));
    const uint8_t *p = (const uint8_t *)&sb;
    for (uint8_t i = 0; i < sizeof(sb); i++) tx_u8(p[i]);
    tx_flush();
    spin_wait(560u); /* ~45 ms settle (matches UNOS: 14 B @ 9600 + ESP UART switch) */
}

static void send_7e_escaped(uint8_t c) {
    if (c == UN_DELIM || c == UN_ESCAPE) {
        tx_u8(UN_ESCAPE);
        tx_u8((uint8_t)(c ^ 0x20u));
    } else {
        tx_u8(c);
    }
}

static uint8_t local_crc8(uint8_t crc, uint8_t byte) {
    crc ^= byte;
    for (uint8_t i = 0u; i < 8u; i++) {
        crc = (uint8_t)((crc << 1) ^ ((crc & 0x80u) ? 7u : 0u));
    }
    return crc;
}

static void send_7e_frame(const uint8_t *body, uint8_t len) {
    uint8_t crc = 0u;
    tx_u8(UN_DELIM);
    for (uint8_t i = 0u; i < len; i++) {
        send_7e_escaped(body[i]);
        crc = local_crc8(crc, body[i]);
    }
    send_7e_escaped(crc);
    tx_u8(UN_DELIM);
    tx_flush();
}

/* Exact UNOS/Barbarian pure non-AT binary PA7 entry (zero AT commands!):
 * Open-drain PA7 high >=120 ms -> pulse low ~45 ms -> ESP low/high ACK (up to 1.5s) ->
 * assert PA7 low (READY) -> consume 0x7E-framed UN_ENTERED (0x80,'U','N') (up to 2.0s).
 * Note: leaves PA7 held LOW (READY) on success, identical to UNOS! */
static uint8_t pa7_enter_once(void) {
    pa7_release();
    uint16_t hi = 0u, g = 600u;
    while (hi < 140u) {
        if (!g--) return 0u;
        flush_spin_10();
        if (PINA & _BV(PA7)) hi++; else hi = 0u;
    }
    pa7_low();
    spin_wait(560u); /* ~45 ms UM_PULSE (33..90 ms spec) */
    pa7_release();
    for (g = 1700u; (PINA & _BV(PA7)) && g--; ) flush_spin_10();
    if (PINA & _BV(PA7)) return 0u;
    for (g = 600u; !(PINA & _BV(PA7)) && g--; ) flush_spin_10();
    if (!(PINA & _BV(PA7))) return 0u;
    spin_wait(40u);
    uart_rx_flush();
    pa7_low(); /* Assert PA7 READY */
    uint8_t st = 0u;
    /* Wait up to ~2.0 s for 0x7E-framed UN_ENTERED (matching UNOS & un_minimal.c) */
    for (uint8_t outer = 0u; outer < 8u; outer++) {
        for (uint16_t sp = 60000u; sp--; ) {
            for (uint8_t j = 0u; j < 20u; j++) {
                if (UCSR0A & _BV(RXC0)) {
                    uint8_t b = UDR0;
                    if (b == 0x7Eu) { if (st == 4u) return 1u; st = 1u; }
                    else if (st == 1u && b == 0x80u) st = 2u;
                    else if (st == 2u && b == 'U')   st = 3u;
                    else if (st == 3u && b == 'N')   st = 4u;
                }
            }
        }
    }
    pa7_release();
    return 0u;
}

/* Enter pure non-AT PA7 binary session + probe 0xA5 mux @ 9600 (matches UNOS init_coprocessor). */
static uint8_t enter_pa7_and_ping(uint8_t max_attempts, uint8_t allow_reset, uint8_t restore_vid) {
    uart_init_9600();
    uint8_t pa7_ok = 0u;
    for (uint8_t attempt = 0u; attempt < max_attempts && !pa7_ok; attempt++) {
        if (allow_reset && (attempt == 2u || attempt == 4u)) {
            /* Open-drain PD3 cold reset if ESP was stuck at a fast baud from a prior session;
             * keep video visible during the 2.45 s ESP boot wait so screen never goes black! */
            pa7_release();
            pd3_low();
            spin_wait(400u);
            pd3_release();
            g_video_spi_enable = restore_vid;
            spin_wait(14000u); /* ~2.45 s with video scanout active (or ~1.1 s if off) */
            g_video_spi_enable = 0u;
            spin_wait(40u);
        }
        pa7_ok = pa7_enter_once();
    }
    if (!pa7_ok) { g_coproc_info.init_err = 1u; return 0u; }

    /* Clear any stale warm-reset ucp_ctx/fb_pixels, then probe 0xA5 mux directly @ 9600 bps! */
    tx_frame_hdr(COPROC_CMD_EXIT, COPROC_FLAG_NO_ACK, 0u);
    tx_flush();
    spin_wait(140u);
    uart_rx_flush();
    if (!probe_ping() && !probe_ping()) {
        g_coproc_info.init_err = 2u;
        return 0u;
    }
    g_coproc_info.pa7_mux = 1u;
    return 1u;
}

static uint8_t send_fb_config_once(uint16_t w, uint16_t h) {
    coproc_cmd_fb_config_t cfg;
    uint8_t *cp = (uint8_t *)&cfg;
    for (uint8_t i = 0; i < sizeof(cfg); i++) cp[i] = 0;
    cfg.width = w;
    cfg.height = h;
    cfg.out_fmt = COPROC_FMT_8BPP;
    cfg.clear_color = 0x00u;
    cfg.flags = 0u;

    uart_rx_flush();
    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
    for (uint8_t i = 0; i < sizeof(cfg); i++) tx_u8(cp[i]);
    tx_flush();
    uint8_t op = 0;
    uint16_t plen = 0;
    coproc_rsp_error_t err;
    if (!rx_frame(&op, (uint8_t *)&err, sizeof(err), &plen, 180u)) {
        g_coproc_info.last_err_code = 0xFEu;
        return 0u;
    }
    if (op == COPROC_RSP_ACK) return 1u;
    if (op == COPROC_RSP_ERROR && plen >= sizeof(err)) {
        g_coproc_info.last_err_code = err.err_code;
    }
    return 0u;
}

/* Verify that FB (w x h) + tx_scratch (1,024 B) + ~2 KiB transient PORTAL_RENDER
 * workspace all fit comfortably inside real ESP8266 DRAM before committing to (w, h)!
 * NOTE: COPROC_CMD_FB_CONFIG allocates the new FB BEFORE freeing the old one, so we
 * release the temporary h_probe FB via a 1x1 stub before allocating final (w, h)! */
static uint8_t probe_fb_config(uint16_t w, uint16_t h) {
    /* On tight heaps (h <= 72), first probe (h + 10) px (+1,920 B) so PORTAL_RENDER's
     * transient work_bytes + sprite clip arrays have guaranteed contiguous DRAM headroom! */
    uint16_t h_probe = (h <= 72u) ? (uint16_t)(h + 10u) : h;
    if (!send_fb_config_once(w, h_probe)) return 0u;

    /* Trigger lazy 1,024 B tx_scratch allocation via a 0-line CCC read (10-byte reply!) */
    coproc_cmd_fb_read_lines_t req;
    req.start_line = 0u;
    req.line_count = 0u;
    req.pack_mode  = COPROC_FB_PACK_CCC;
    req.reserved   = 0u;
    uart_rx_flush();
    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(req));
    const uint8_t *rp = (const uint8_t *)&req;
    for (uint8_t i = 0; i < sizeof(req); i++) tx_u8(rp[i]);
    tx_flush();
    uint8_t op = 0;
    uint16_t plen = 0;
    coproc_rsp_error_t err;
    if (!rx_frame(&op, (uint8_t *)&err, sizeof(err), &plen, 180u)) {
        g_coproc_info.last_err_code = 0xFEu;
        (void)send_fb_config_once(1u, 1u);
        return 0u;
    }
    if (op != COPROC_RSP_FB_LINES) {
        if (op == COPROC_RSP_ERROR && plen >= sizeof(err)) {
            g_coproc_info.last_err_code = err.err_code;
        }
        (void)send_fb_config_once(1u, 1u);
        return 0u;
    }

    /* Free h_probe via 1x1 stub, then allocate final (w, h) -> leaves ~2 KiB free headroom! */
    if (h_probe != h) {
        (void)send_fb_config_once(1u, 1u);
        if (!send_fb_config_once(w, h)) return 0u;
    }
    g_coproc_info.fb_h = (uint8_t)h;
    g_coproc_info.fb_row_start = (uint8_t)(VIEW_ROW_START + ((VIEW_ROW_COUNT - (uint8_t)(h >> 2)) >> 1));
    g_coproc_info.fb_ready = 1u;
    return 1u;
}

static uint8_t probe_best_fb(uint8_t max_h, uint8_t min_h) {
    static const uint8_t kHeights[7] PROGMEM = { 84u, 72u, 64u, 56u, 48u, 44u, 40u };
    for (uint8_t i = 0u; i < 7u; i++) {
        uint8_t h = pgm_read_byte(&kHeights[i]);
        if (h > max_h) continue;
        if (h < min_h) break;
        if (probe_fb_config(VIEW_W, h)) return 1u;
    }
    return 0u;
}

/* Standalone AT+COPROC arena+FB co-negotiation:
 *  - 28K + 84p: ESP32 / high-RAM emulator (full 84p + 3.58M + CCC delta, all 15 maps!)
 *  - 16K + 56p..72p: mid-RAM setups
 *  - 14K + 44p..56p: Real ESP8266 sweet spot (full E1M1 walls + sprites + flats + weapon!)
 *  - 12K / 10K + 40p..56p: tight ESP8266 heap fallback! */
static uint8_t try_enter_at_coproc(uint8_t *boot_bm_out) {
    static const char c0[] PROGMEM = "AT+COPROC=1,0,28672\r\n";
    static const char c1[] PROGMEM = "AT+COPROC=1,0,16384\r\n";
    static const char c2[] PROGMEM = "AT+COPROC=1,0,14336\r\n";
    static const char c3[] PROGMEM = "AT+COPROC=1,0,12288\r\n";
    static const char c4[] PROGMEM = "AT+COPROC=1,0,10240\r\n";
    static const uint8_t kMaxH[5] PROGMEM = { 84u, 72u, 56u, 56u, 48u };
    static const uint8_t kMinH[5] PROGMEM = { 84u, 56u, 44u, 40u, 40u };
    const char *cmds[5] = { c0, c1, c2, c3, c4 };

    for (uint8_t bm = 0u; bm < 2u; bm++) {
        uart_init_boot_bm(bm);
        uart_rx_flush();
        tx_pstr(PSTR("\r\nAT\r\n"));
        tx_flush();
        if (wait_for_at_reply(220u) != 1u) {
            uart_rx_flush();
            tx_pstr(PSTR("AT\r\n"));
            tx_flush();
            if (wait_for_at_reply(220u) != 1u) continue;
        }
        *boot_bm_out = bm;
        for (uint8_t ci = 0u; ci < 5u; ci++) {
            uart_rx_flush();
            tx_pstr(cmds[ci]);
            tx_flush();
            if (wait_for_at_reply(320u) != 1u) continue;
            uint8_t mxh = pgm_read_byte(&kMaxH[ci]);
            uint8_t mnh = pgm_read_byte(&kMinH[ci]);
            if ((probe_ping() || probe_ping()) && probe_best_fb(mxh, mnh)) {
                return 1u;
            }
            /* Arena + FB + workspace exceeded real ESP8266 heap: exit and try next smaller tier! */
            tx_frame_hdr(COPROC_CMD_EXIT, COPROC_FLAG_NO_ACK, 0u);
            tx_flush();
            spin_wait(180u);
            g_coproc_info.fb_ready = 0u;
            g_coproc_info.fb_h = 0u;
        }
        break; /* AT already answered at this baud; no need to timeout on the other baud! */
    }
    return 0u;
}

/* Drain the 0x7E-framed UN_EXIT reply (0x83) while keeping PA7 LOW (READY!)
 * so the ESP8266 flushes the reply and executes un_exit() cleanly back to AT idle! */
static void exit_pa7_cleanly(void) {
    tx_frame_hdr(COPROC_CMD_EXIT, COPROC_FLAG_NO_ACK, 0u);
    tx_flush();
    spin_wait(120u);
    pa7_low();
    uint8_t ex[1] = { UN_EXIT };
    send_7e_frame(ex, 1u);
    /* Wait for opening and closing 0x7E of UN_EXIT reply while PA7 stays LOW */
    uint8_t delims = 0u;
    for (uint16_t sp = 0u; sp < 4000u && delims < 2u; sp++) {
        for (uint8_t j = 0u; j < 20u; j++) {
            if (UCSR0A & _BV(RXC0)) {
                uint8_t b = UDR0;
                if (b == UN_DELIM) {
                    delims++;
                    if (delims >= 2u) break;
                }
            }
        }
    }
    /* Keep PA7 LOW briefly after reply drains so ESP8266 un_exit() condition (!un_line_high) triggers! */
    spin_wait(120u);
    pa7_release();
    spin_wait(120u);
    uart_rx_flush();
}

static uint8_t probe_ping_n(uint8_t count) {
    while (count--) {
        if (!probe_ping()) return 0u;
    }
    return 1u;
}

static void uart_init_by_mode(uint8_t mode, uint8_t boot_bm) {
    if (mode == 4u)      uart_init_3580k();
    else if (mode == 3u) uart_init_1790k();
    else if (mode == 2u) uart_init_895k();
    else if (mode == 1u) uart_init_447k();
    else                 uart_init_boot_bm(boot_bm);
}

/* Safe step-up baud negotiation: boot -> 447K -> 895K -> 1.79M -> 3.58M.
 * Never gets stranded at an unhearable speed: attempts recovery at previous baud,
 * and returns 0 only if even 447K/boot cannot ping (triggering clean 447K fallback). */
static uint8_t negotiate_coproc_baud(uint8_t boot_bm, uint8_t max_mode) {
    static const uint32_t kModeBauds[5] PROGMEM = {
        9600UL, 447443UL, 894886UL, 1789772UL, 3579545UL
    };
    uint8_t cur_mode = 0u;
    uart_rx_flush();

    for (uint8_t next = 1u; next <= max_mode; next++) {
        uint32_t target = pgm_read_dword(&kModeBauds[next]);
        send_set_baud(target);
        uart_init_by_mode(next, boot_bm);
        uart_rx_flush();
        if (probe_ping_n(2u)) {
            cur_mode = next;
            continue;
        }
        /* Step-up failed: try pulling ESP back down to cur_mode (sent at `next` baud!) */
        uint32_t prev_b = (cur_mode == 0u) ? ((boot_bm == 0u) ? 9600UL : 115200UL)
                                           : pgm_read_dword(&kModeBauds[cur_mode]);
        send_set_baud(prev_b);
        uart_init_by_mode(cur_mode, boot_bm);
        uart_rx_flush();
        if (probe_ping()) break; /* cleanly recovered to cur_mode! */
        g_coproc_info.init_err = 3u;
        return 0u; /* stranded on higher baud -> caller will cold-reset into safe 447K! */
    }

    g_coproc_info.baud_mode = cur_mode;
    g_coproc_info.turbo_358 = (cur_mode == 4u) ? 1u : 0u;
    g_coproc_info.ready     = 1u;
    return 1u;
}

uint8_t coproc_link_init(void) {
    g_coproc_info.ready = 0;
    g_coproc_info.turbo_358 = 0;
    g_coproc_info.baud_mode = 0;
    g_coproc_info.pa7_mux = 0;
    g_coproc_info.init_err = 0;
    g_coproc_info.fb_ready = 0;
    g_coproc_info.fb_h = 0;
    g_coproc_info.fb_row_start = VIEW_ROW_START;
    g_coproc_info.last_err_code = 0;
    g_coproc_info.has_portal_3d = 0;
    g_coproc_info.has_ccc_delta = 0;
    g_coproc_info.capabilities = 0;
    g_coproc_info.arena_cap = 0;
    g_coproc_info.max_fb_pixels = 0;
    g_coproc_info.err_count = 0;

    /* Open-drain ONLY on PA7 (GPIO0) & PD3 (ESP RST); never drive 5V high! */
    pa7_release();
    pd3_release();

    /* Pause video scanout briefly during PA7 pulse timing & baud switch, keeping ISR catcher off */
    uint8_t prev_vid = g_video_spi_enable;
    g_video_spi_enable = 0u;
    g_uart_isr_catch_en = 0u;
    spin_wait(120u);

    uint8_t boot_bm = 0u; /* 0=9600, 1=115200 */
    uint8_t ok = 0u;

    /* Stage 1: Pure non-AT PA7 binary entry (100% identical to UNOS, incl. video-on PD3 reset!) */
    if (enter_pa7_and_ping(6u, 1u, prev_vid)) {
        ok = 1u;
        boot_bm = 0u;
        /* If PA7 online arena < 20 KiB (12 KiB on ESP8266, 16 KiB on CUEX), cleanly exit PA7
         * and co-negotiate the best AT+COPROC arena+FB height! Keep title screen visible during AT! */
        if (g_coproc_info.arena_cap < 20480UL) {
            exit_pa7_cleanly();

            g_video_spi_enable = prev_vid;
            uint8_t at_bm = 0u;
            if (try_enter_at_coproc(&at_bm)) {
                g_coproc_info.pa7_mux = 0u;
                boot_bm = at_bm;
                g_video_spi_enable = 0u;
            } else {
                g_video_spi_enable = 0u;
                /* Restore pure non-AT PA7 binary session immediately */
                ok = enter_pa7_and_ping(4u, 1u, prev_vid);
                if (ok) (void)probe_best_fb(56u, 40u);
                boot_bm = 0u;
            }
        } else {
            (void)probe_best_fb(84u, 40u);
        }
    } else {
        g_video_spi_enable = prev_vid;
        if (try_enter_at_coproc(&boot_bm)) {
            /* Fallback for ESP-AT setups running at 115200 without PA7 wired */
            g_coproc_info.pa7_mux = 0u;
            ok = 1u;
        }
        g_video_spi_enable = 0u;
    }

    if (ok) {
        /* Try 3.58M turbo only on high-RAM ESP32/emulators (>=24K arena); real ESP8266 caps cleanly
         * at 1.79M/895K/447K without risking a 3.58M divider strand + 2.45 s cold reset! */
        uint8_t max_bm = (g_coproc_info.arena_cap >= 24576UL) ? 4u : 3u;
        if (!negotiate_coproc_baud(boot_bm, max_bm)) {
            /* If high-speed step-up stranded a real PCB TX divider, cold-reset directly
             * into UNOS-proven 447,443 bps (-0.11% err) pure PA7 binary mode! */
            pa7_release();
            pd3_low();
            spin_wait(400u);
            pd3_release();
            g_video_spi_enable = prev_vid;
            spin_wait(14000u);
            g_video_spi_enable = 0u;
            g_coproc_info.fb_ready = 0u;
            g_coproc_info.fb_h = 0u;
            ok = enter_pa7_and_ping(4u, 0u, prev_vid);
            if (ok) {
                (void)probe_best_fb(56u, 40u);
                ok = negotiate_coproc_baud(0u, 1u);
            }
        }
    }

    /* Enable blank-line UART RX catcher and restore video scanout */
    uart_rx_flush();
    g_uart_isr_catch_en = 1u;
    g_video_spi_enable = prev_vid;
    return ok;
}

static uint8_t wait_ack_checked(uint16_t timeout_ms) {
    uint8_t op = 0;
    uint16_t plen = 0;
    coproc_rsp_error_t err;
    if (!rx_frame(&op, (uint8_t *)&err, sizeof(err), &plen, timeout_ms)) {
        g_coproc_info.last_err_code = 0xFEu;
        g_coproc_info.err_count++;
        return 0u;
    }
    if (op == COPROC_RSP_ACK) return 1u;
    if (op == COPROC_RSP_ERROR && plen >= sizeof(err)) {
        g_coproc_info.last_err_code = err.err_code;
    } else {
        g_coproc_info.last_err_code = op;
    }
    g_coproc_info.err_count++;
    return 0u;
}

uint8_t coproc_link_reset_and_fb(uint16_t w, uint16_t h, uint8_t clear_col) {
    (void)clear_col;
    if (!g_coproc_info.ready) return 0;

    uart_rx_flush();
    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    if (!wait_ack_checked(140u)) return 0;

    /* On high-RAM ESP32 (>=24K arena), re-run FB_CONFIG to clear fb_prev_rows for delta mode;
     * on tight ESP8266 (<24K, non-delta), keep existing FB to avoid heap fragmentation! */
    if (!g_coproc_info.fb_ready) {
        (void)w; (void)h;
        if (!probe_best_fb(84u, 40u)) return 0;
    } else if (g_coproc_info.arena_cap >= 24576UL) {
        if (!send_fb_config_once(VIEW_W, g_coproc_info.fb_h ? g_coproc_info.fb_h : VIEW_H)) return 0;
    }
    return 1;
}

uint8_t coproc_link_upload_chunk(uint8_t slot_id, uint8_t buf_type,
                                 uint16_t byte_offset, uint16_t total_bytes,
                                 const void *ram_src, uint16_t chunk_len, uint8_t is_last) {
    (void)is_last;
    if (!g_coproc_info.ready) return 0;
    coproc_cmd_arena_load_t hdr;
    hdr.slot_id = slot_id;
    hdr.buf_type = buf_type;
    hdr.byte_offset = byte_offset;
    hdr.total_bytes = total_bytes;

    /* Wait for ACK on EVERY chunk so real ESP8266's 128 B UART0 RX FIFO never overflows! */
    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(hdr) + chunk_len));
    const uint8_t *hp = (const uint8_t *)&hdr;
    for (uint8_t i = 0; i < sizeof(hdr); i++) tx_u8(hp[i]);
    const uint8_t *sp = (const uint8_t *)ram_src;
    for (uint16_t i = 0; i < chunk_len; i++) tx_u8(sp[i]);

    return wait_ack_checked(160u);
}

uint8_t coproc_link_upload_weapon_spiram(uint8_t slot_id, uint32_t spiram_4bpp_addr,
                                         const uint8_t *pgm_pal16, uint16_t out_bytes) {
    if (!g_coproc_info.ready) return 0;
    uint16_t off = 0;
    while (off < out_bytes) {
        uint16_t chunk = out_bytes - off;
        if (chunk > 128u) chunk = 128u;
        uint16_t pairs = (uint16_t)(chunk >> 1);
        spiram_read_block(spiram_4bpp_addr + (off >> 1), g_shared_scratch, pairs);

        coproc_cmd_arena_load_t hdr;
        hdr.slot_id = slot_id;
        hdr.buf_type = COPROC_BUF_SPRITE_SHEET;
        hdr.byte_offset = off;
        hdr.total_bytes = out_bytes;

        wait_blank_window(14u);
        tx_frame_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(hdr) + chunk));
        const uint8_t *hp = (const uint8_t *)&hdr;
        for (uint8_t i = 0; i < sizeof(hdr); i++) tx_u8(hp[i]);
        for (uint16_t i = 0; i < pairs; i++) {
            uint8_t b = g_shared_scratch[i];
            tx_u8(pgm_read_byte(pgm_pal16 + (b >> 4)));
            tx_u8(pgm_read_byte(pgm_pal16 + (b & 0x0Fu)));
        }

        if (!wait_ack_checked(160u)) return 0;
        off += chunk;
    }
    return 1;
}

uint8_t coproc_link_upload_spiram(uint8_t slot_id, uint8_t buf_type,
                                  uint32_t spiram_addr, uint16_t total_bytes) {
    if (!g_coproc_info.ready) return 0;
    uint16_t off = 0;
    while (off < total_bytes) {
        uint16_t chunk = total_bytes - off;
        if (chunk > 128u) chunk = 128u;

        spiram_read_block(spiram_addr + off, g_shared_scratch, chunk);

        coproc_cmd_arena_load_t hdr;
        hdr.slot_id = slot_id;
        hdr.buf_type = buf_type;
        hdr.byte_offset = off;
        hdr.total_bytes = total_bytes;

        wait_blank_window(14u);
        tx_frame_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(hdr) + chunk));
        const uint8_t *hp = (const uint8_t *)&hdr;
        for (uint8_t i = 0; i < sizeof(hdr); i++) tx_u8(hp[i]);
        for (uint16_t i = 0; i < chunk; i++) tx_u8(g_shared_scratch[i]);

        if (!wait_ack_checked(160u)) return 0;
        off += chunk;
    }
    return 1;
}

uint8_t coproc_link_patch_ram(uint8_t slot_id, uint8_t buf_type,
                              uint16_t byte_offset, uint16_t total_bytes,
                              const void *ram_src, uint16_t patch_len) {
    if (!g_coproc_info.ready) return 0;
    coproc_cmd_arena_load_t hdr;
    hdr.slot_id = slot_id;
    hdr.buf_type = buf_type;
    hdr.byte_offset = byte_offset;
    hdr.total_bytes = total_bytes;

    tx_frame_hdr(COPROC_CMD_ARENA_LOAD, COPROC_FLAG_NO_ACK, (uint16_t)(sizeof(hdr) + patch_len));
    const uint8_t *hp = (const uint8_t *)&hdr;
    for (uint8_t i = 0; i < sizeof(hdr); i++) tx_u8(hp[i]);
    const uint8_t *sp = (const uint8_t *)ram_src;
    for (uint16_t i = 0; i < patch_len; i++) tx_u8(sp[i]);
    return 1;
}

void coproc_link_portal_render(const coproc_cmd_portal_render_t *cmd,
                               const coproc_portal_sprite_t *sprites,
                               uint8_t sprite_count) {
    if (!g_coproc_info.ready) return;
    uint16_t spr_bytes = (uint16_t)sprite_count * (uint16_t)sizeof(coproc_portal_sprite_t);
    tx_frame_hdr(COPROC_CMD_PORTAL_RENDER, COPROC_FLAG_NO_ACK,
                 (uint16_t)(sizeof(*cmd) + spr_bytes));
    const uint8_t *cp = (const uint8_t *)cmd;
    for (uint8_t i = 0; i < sizeof(*cmd); i++) tx_u8(cp[i]);
    const uint8_t *sp = (const uint8_t *)sprites;
    for (uint16_t i = 0; i < spr_bytes; i++) tx_u8(sp[i]);
}

void coproc_link_fb_draw_begin(const uint8_t *ops, uint16_t ops_len) {
    if (!g_coproc_info.ready) return;
    tx_frame_hdr(COPROC_CMD_FB_DRAW, 0u, ops_len);
    for (uint16_t i = 0; i < ops_len; i++) tx_u8(ops[i]);
}

uint8_t coproc_link_fb_draw_wait(void) {
    if (!g_coproc_info.ready) return 0;
    uint8_t op = 0;
    uint16_t plen = 0;
    if (!rx_frame(&op, 0, 0, &plen, 120u)) {
        g_coproc_info.err_count++;
        return 0;
    }
    if (op != COPROC_RSP_ACK) {
        g_coproc_info.err_count++;
        return 0;
    }
    return 1;
}

uint8_t coproc_link_fb_draw_sync(const uint8_t *ops, uint16_t ops_len) {
    coproc_link_fb_draw_begin(ops, ops_len);
    return coproc_link_fb_draw_wait();
}

uint8_t coproc_link_stream_ccc_rows(uint32_t dst_fb_base, uint8_t dst_row0,
                                    uint16_t src_y0, uint8_t row_count) {
    if (!g_coproc_info.ready) return 0;

    /* At 3.58 Mbaud: 3 rows (576 B) takes ~26 scanlines -> 2x3 = 6 rows in bottom VBLANK +
     * 2 rows in top blank = 8 rows/frame -> 21-row 3D viewport in ~2.6 frames (~20-22 FPS!).
     * At 1.79 Mbaud: 1 row (192 B) takes ~17 scanlines -> 3 rows bottom + 1 top = 4 rows/frame (~12 FPS). */
    uint8_t ok_rows = 0;
    uint8_t r = 0;

    while (r < row_count) {
        uint8_t rem_rows = (uint8_t)(row_count - r);
        uint8_t batch = 1u;
        if (g_coproc_info.turbo_358) {
            /* Dynamically fit the largest 1..3 row burst into the remaining blanking window! */
            uint8_t pumped = 0u;
            uint8_t refilled = 0u;
            for (;;) {
                uint16_t sl = read_scanline_atomic();
                if (!refilled && (sl >= VBLANK_LINE || (sl >= 9u && sl <= 42u))) {
                    doom_audio_music_refill_raw();
                    refilled = 1u;
                    sl = read_scanline_atomic();
                }
                uint8_t avail = 0u;
                if (sl >= VBLANK_LINE && sl <= 258u) avail = (uint8_t)(258u - sl);
                else if (sl >= 9u && sl <= 46u) avail = (uint8_t)(46u - sl);
                if (avail >= 31u && rem_rows >= 3u)      { batch = 3u; break; }
                else if (avail >= 22u && rem_rows >= 2u) { batch = 2u; break; }
                else if (avail >= 12u)                   { batch = 1u; break; }
                if (!pumped && sl >= ACTIVE_START_LINE && sl <= 152u) {
                    doom_audio_pump();
                    pumped = 1u;
                }
            }
        } else {
            /* Refill music BEFORE waiting for blanking window so 192 B CCC row + SPI write
             * finishes cleanly inside VBLANK at 1.79M (26 ln), 895K (46 ln), or 447K (68 ln)! */
            uint8_t min_lines = (g_coproc_info.baud_mode >= 3u) ? 26u
                              : (g_coproc_info.baud_mode == 2u) ? 46u : 68u;
            wait_blank_window(min_lines);
            if (g_coproc_info.baud_mode >= 2u) {
                doom_audio_music_refill_raw();
                wait_blank_window(min_lines);
            }
        }

        coproc_cmd_fb_read_lines_t req;
        req.start_line = (uint16_t)(src_y0 + (uint16_t)r * 4u);
        req.line_count = (uint16_t)(batch * 4u);
        req.pack_mode  = COPROC_FB_PACK_CCC;
        req.reserved   = 0u;

        tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(req));
        const uint8_t *rp = (const uint8_t *)&req;
        for (uint8_t i = 0; i < sizeof(req); i++) tx_u8(rp[i]);

        uint8_t magic = 0;
        for (uint8_t sk = 0; sk < 16u; sk++) {
            if (!rx_u8_fast(&magic, 16000u)) { g_coproc_info.err_count++; r += batch; goto cont_loop; }
            if (magic == COPROC_SYNC_MAGIC) break;
        }
        if (magic != COPROC_SYNC_MAGIC) { g_coproc_info.err_count++; r += batch; continue; }

        uint8_t op = 0, seq = 0, flags = 0, lo = 0, hi = 0;
        if (!rx_u8_fast(&op, 4000u) || !rx_u8_fast(&seq, 4000u) ||
            !rx_u8_fast(&flags, 4000u) || !rx_u8_fast(&lo, 4000u) ||
            !rx_u8_fast(&hi, 4000u)) {
            g_coproc_info.err_count++;
            r += batch;
            continue;
        }
        uint16_t plen = (uint16_t)lo | ((uint16_t)hi << 8);
        uint16_t rx_bytes = (uint16_t)batch * ROW_BYTES;
        uint16_t need = (uint16_t)(sizeof(coproc_rsp_fb_lines_t) + rx_bytes);
        if (op != COPROC_RSP_FB_LINES || plen < need) {
            uint8_t d = 0;
            while (plen--) (void)rx_u8_fast(&d, 2000u);
            g_coproc_info.err_count++;
            r += batch;
            continue;
        }
        for (uint8_t i = 0; i < sizeof(coproc_rsp_fb_lines_t); i++) {
            uint8_t d = 0;
            if (!rx_u8_fast(&d, 4000u)) { g_coproc_info.err_count++; r += batch; goto cont_loop; }
        }
        uint16_t rem = (uint16_t)(plen - sizeof(coproc_rsp_fb_lines_t));
        for (uint16_t i = 0; i < rx_bytes; i++) {
            if (!rx_u8_fast(&g_ccc_row_tmp[i], 4000u)) {
                g_coproc_info.err_count++;
                r += batch;
                goto cont_loop;
            }
        }
        rem -= rx_bytes;
        while (rem--) {
            uint8_t d = 0;
            (void)rx_u8_fast(&d, 2000u);
        }
        if (!(flags & COPROC_FLAG_NO_CRC)) {
            uint8_t crc = 0;
            (void)rx_u8_fast(&crc, 2000u);
        }
        for (uint8_t b = 0; b < batch; b++) {
            spiram_write_block(dst_fb_base + (uint32_t)(dst_row0 + r + b) * ROW_BYTES,
                               &g_ccc_row_tmp[(uint16_t)b * ROW_BYTES], ROW_BYTES);
            ok_rows++;
        }
        r += batch;
cont_loop:
        (void)0;
    }
    return (ok_rows == row_count) ? 1u : 0u;
}

uint8_t coproc_link_stream_ccc_delta(uint32_t dst_fb_base, uint8_t dst_row0,
                                     uint16_t src_y0, uint8_t row_count) {
    if (!g_coproc_info.ready) return 0;

    uint8_t ok_rows = 0;
    uint8_t r = 0;

    while (r < row_count) {
        uint8_t rem_rows = (uint8_t)(row_count - r);
        uint8_t cap_flag = COPROC_FB_READ_CAP256(1u); /* 256 B max body */
        if (g_coproc_info.turbo_358) {
            /* With 0xFF full rows streaming directly UART -> SPI RAM (100% overlapped!):
             * - Bottom VBLANK (lines 174..258, 84 lines): 5 rows (CAP256(4), ~62 lines) + 1 row (~13 lines) = 6 rows
             * - Top blanking  (lines   9.. 50, 41 lines): 2 rows (CAP256(2), ~26 lines) + 1 row (~13 lines) = 3 rows
             * Leaves >= 6-line safety margin before PREFETCH_ROW0_START (line 56) -> zero SPI clash! */
            uint8_t pumped = 0u;
            uint8_t refilled = 0u;
            for (;;) {
                uint16_t sl = read_scanline_atomic();
                /* Refill BEFORE measuring avail so top-blanking never creeps into PREFETCH_ROW0 (line 56)! */
                if (!refilled && (sl >= VBLANK_LINE || (sl >= 9u && sl <= 40u))) {
                    doom_audio_music_refill_raw();
                    refilled = 1u;
                    sl = read_scanline_atomic();
                }
                uint8_t avail = 0u;
                if (sl >= VBLANK_LINE && sl <= 258u) avail = (uint8_t)(258u - sl);
                else if (sl >= 9u && sl <= 46u) avail = (uint8_t)(46u - sl);
                if (avail >= 68u)      { cap_flag = COPROC_FB_READ_CAP256(4u); break; }
                else if (avail >= 48u) { cap_flag = COPROC_FB_READ_CAP256(3u); break; }
                else if (avail >= 32u) { cap_flag = COPROC_FB_READ_CAP256(2u); break; }
                else if (avail >= 18u) { cap_flag = COPROC_FB_READ_CAP256(1u); break; }
                if (!pumped && sl >= ACTIVE_START_LINE && sl <= 152u) {
                    doom_audio_pump();
                    pumped = 1u;
                }
            }
        } else {
            /* Safe blanking margin: 1.79M (30 lines), 895K (54 lines), 447K/boot (68 lines, 1 row) */
            uint8_t min_lines = (g_coproc_info.baud_mode >= 3u) ? 30u
                              : (g_coproc_info.baud_mode == 2u) ? 54u : 68u;
            if (g_coproc_info.baud_mode <= 1u && rem_rows > 1u) rem_rows = 1u;
            wait_blank_window(min_lines);
            doom_audio_music_refill_raw();
            cap_flag = COPROC_FB_READ_CAP256(1u);
        }

        coproc_cmd_fb_read_lines_t req;
        req.start_line = (uint16_t)(src_y0 + (uint16_t)r * 4u);
        req.line_count = (uint16_t)(rem_rows * 4u);
        req.pack_mode  = COPROC_FB_PACK_CCC;
        req.reserved   = (uint8_t)(COPROC_FB_READ_DELTA | cap_flag);

        tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(req));
        const uint8_t *rp = (const uint8_t *)&req;
        for (uint8_t i = 0; i < sizeof(req); i++) tx_u8(rp[i]);

        uint8_t magic = 0;
        for (uint8_t sk = 0; sk < 16u; sk++) {
            if (!rx_u8_fast(&magic, 16000u)) { g_coproc_info.err_count++; return 0; }
            if (magic == COPROC_SYNC_MAGIC) break;
        }
        if (magic != COPROC_SYNC_MAGIC) { g_coproc_info.err_count++; return 0; }

        uint8_t op = 0, seq = 0, flags = 0, lo = 0, hi = 0;
        if (!rx_u8_fast(&op, 4000u) || !rx_u8_fast(&seq, 4000u) ||
            !rx_u8_fast(&flags, 4000u) || !rx_u8_fast(&lo, 4000u) ||
            !rx_u8_fast(&hi, 4000u)) {
            g_coproc_info.err_count++;
            return 0;
        }
        uint16_t plen = (uint16_t)lo | ((uint16_t)hi << 8);
        if (op != COPROC_RSP_FB_LINES || plen < sizeof(coproc_rsp_fb_lines_t)) {
            uint8_t d = 0;
            while (plen--) (void)rx_u8_fast(&d, 2000u);
            g_coproc_info.err_count++;
            return 0;
        }

        coproc_rsp_fb_lines_t rsp;
        uint8_t *rsp_p = (uint8_t *)&rsp;
        for (uint8_t i = 0; i < sizeof(rsp); i++) {
            if (!rx_u8_fast(&rsp_p[i], 4000u)) { g_coproc_info.err_count++; return 0; }
        }
        uint16_t body_rem = (uint16_t)(plen - sizeof(rsp));
        uint8_t got_rows = (uint8_t)(rsp.line_count >> 2);
        if (got_rows == 0u) {
            uint8_t d = 0;
            while (body_rem--) (void)rx_u8_fast(&d, 2000u);
            g_coproc_info.err_count++;
            return 0;
        }

        /* Stream packet body live:
         *  - tag 0x00: unchanged (0 UART bytes, 0 SPI writes)
         *  - tag 0xFF: 192 B full row streamed LIVE UART -> SPI RAM (18 cyc SPI overlapped in 80 cyc/B UART!)
         *  - tag 1..38: deferred into g_ccc_row_tmp[] and patched to SPI RAM once UART RX finishes! */
        uint16_t sp_len = 0u;
        uint8_t  sp_rows = 0u;
        for (uint8_t b = 0; b < got_rows && body_rem > 0u; b++) {
            uint8_t tag = 0u;
            if (!rx_u8_fast(&tag, 4000u)) { g_coproc_info.err_count++; return 0; }
            body_rem--;
            uint8_t dst_by = (uint8_t)(dst_row0 + r + b);
            if (tag == 0x00u) {
                ok_rows++;
            } else if (tag == 0xFFu) {
                if (body_rem < ROW_BYTES) break;
                uint32_t row_addr = dst_fb_base + (uint32_t)dst_by * ROW_BYTES;
                spiram_seq_write_begin(row_addr);
                uint8_t px = 0u;
                if (!rx_u8_fast(&px, 4000u)) { spiram_seq_end(); g_coproc_info.err_count++; return 0; }
                SPDR = px;
                for (uint8_t i = 1u; i < ROW_BYTES; i++) {
                    if (!rx_u8_fast(&px, 4000u)) {
                        while (!(SPSR & (1 << SPIF))) { }
                        spiram_seq_end();
                        g_coproc_info.err_count++;
                        return 0;
                    }
                    while (!(SPSR & (1 << SPIF))) { }
                    SPDR = px;
                }
                while (!(SPSR & (1 << SPIF))) { }
                spiram_seq_end();
                body_rem -= ROW_BYTES;
                ok_rows++;
            } else {
                uint16_t need_b = (uint16_t)tag * 5u;
                if (need_b > body_rem) break;
                if (sp_len + 2u + need_b <= sizeof(g_ccc_row_tmp)) {
                    g_ccc_row_tmp[sp_len++] = dst_by;
                    g_ccc_row_tmp[sp_len++] = tag;
                    for (uint16_t i = 0; i < need_b; i++) {
                        if (!rx_u8_fast(&g_ccc_row_tmp[sp_len++], 4000u)) {
                            g_coproc_info.err_count++;
                            return 0;
                        }
                    }
                    sp_rows++;
                } else {
                    for (uint16_t i = 0; i < need_b; i++) {
                        uint8_t d = 0u;
                        if (!rx_u8_fast(&d, 4000u)) { g_coproc_info.err_count++; return 0; }
                    }
                }
                body_rem -= need_b;
                ok_rows++;
            }
        }
        while (body_rem--) {
            uint8_t d = 0u;
            (void)rx_u8_fast(&d, 2000u);
        }
        if (!(flags & COPROC_FLAG_NO_CRC)) {
            uint8_t crc = 0u;
            (void)rx_u8_fast(&crc, 2000u);
        }

        /* Apply any deferred sparse block patches safely after UART RX burst ends */
        uint16_t pos = 0u;
        for (uint8_t sr = 0; sr < sp_rows && pos + 2u <= sp_len; sr++) {
            uint8_t dst_by = g_ccc_row_tmp[pos++];
            uint8_t tag    = g_ccc_row_tmp[pos++];
            uint16_t need_b = (uint16_t)tag * 5u;
            if (pos + need_b > sp_len) break;
            const uint8_t *blk = &g_ccc_row_tmp[pos];
            uint32_t row_addr = dst_fb_base + (uint32_t)dst_by * ROW_BYTES;
            if (tag <= 12u) {
                spiram_wait_main_safe();
                for (uint8_t k = 0; k < tag; k++) {
                    uint8_t bx = blk[0];
                    if (bx < BLOCKS_X) {
                        spiram_seq_write_begin(row_addr + (uint32_t)bx * 2u);
                        spiram_write_byte_fast(blk[1]);
                        spiram_write_byte_fast(blk[2]);
                        spiram_seq_end();

                        spiram_seq_write_begin(row_addr + 96u + bx);
                        spiram_write_byte_fast(blk[3]);
                        spiram_seq_end();

                        spiram_seq_write_begin(row_addr + 144u + bx);
                        spiram_write_byte_fast(blk[4]);
                        spiram_seq_end();
                    }
                    blk += 5;
                }
            } else {
                spiram_read_block(row_addr, g_ccc_rmw, ROW_BYTES);
                for (uint8_t k = 0; k < tag; k++) {
                    uint8_t bx = blk[0];
                    if (bx < BLOCKS_X) {
                        g_ccc_rmw[(uint8_t)(bx * 2u)]      = blk[1];
                        g_ccc_rmw[(uint8_t)(bx * 2u + 1u)] = blk[2];
                        g_ccc_rmw[(uint8_t)(96u + bx)]     = blk[3];
                        g_ccc_rmw[(uint8_t)(144u + bx)]    = blk[4];
                    }
                    blk += 5;
                }
                spiram_write_block(row_addr, g_ccc_rmw, ROW_BYTES);
            }
            pos += need_b;
        }
        r += got_rows;
    }
    return (ok_rows == row_count) ? 1u : 0u;
}
#else
uint8_t g_shared_scratch[592];
uint8_t coproc_link_init(void) { return 0; }
void coproc_link_uart_pump(void) { }
uint8_t coproc_link_reset_and_fb(uint16_t w, uint16_t h, uint8_t clear_col) { (void)w; (void)h; (void)clear_col; return 0; }
uint8_t coproc_link_upload_spiram(uint8_t s, uint8_t t, uint32_t a, uint16_t n) { (void)s; (void)t; (void)a; (void)n; return 0; }
uint8_t coproc_link_upload_chunk(uint8_t s, uint8_t t, uint16_t o, uint16_t tot, const void *p, uint16_t n, uint8_t l) { (void)s; (void)t; (void)o; (void)tot; (void)p; (void)n; (void)l; return 0; }
uint8_t coproc_link_upload_weapon_spiram(uint8_t s, uint32_t a, const uint8_t *pal, uint16_t n) { (void)s; (void)a; (void)pal; (void)n; return 0; }
uint8_t coproc_link_patch_ram(uint8_t s, uint8_t t, uint16_t o, uint16_t tot, const void *p, uint16_t n) { (void)s; (void)t; (void)o; (void)tot; (void)p; (void)n; return 0; }
void coproc_link_portal_render(const coproc_cmd_portal_render_t *c, const coproc_portal_sprite_t *sp, uint8_t sc) { (void)c; (void)sp; (void)sc; }
void coproc_link_fb_draw_begin(const uint8_t *o, uint16_t l) { (void)o; (void)l; }
uint8_t coproc_link_fb_draw_wait(void) { return 0; }
uint8_t coproc_link_fb_draw_sync(const uint8_t *o, uint16_t l) { (void)o; (void)l; return 0; }
uint8_t coproc_link_stream_ccc_rows(uint32_t d, uint8_t dr, uint16_t sy, uint8_t rc) { (void)d; (void)dr; (void)sy; (void)rc; return 0; }
uint8_t coproc_link_stream_ccc_delta(uint32_t d, uint8_t dr, uint16_t sy, uint8_t rc) { (void)d; (void)dr; (void)sy; (void)rc; return 0; }
#endif
