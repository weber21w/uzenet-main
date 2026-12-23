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

static void uart_init_9600(void)   { uart_init_mode(0u, 185u); } /* 9,622 bps (+0.23%) */
static void uart_init_115200(void) { uart_init_mode(1u, 30u);  } /* 115,469 bps (+0.23%) */
static void uart_init_895k(void)   { uart_init_mode(0u, 1u);   } /* 894,886 bps (~0% ESP err) */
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
    if (!rx_frame(&op, (uint8_t *)&err, sizeof(err), &plen, 60u)) return 0;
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
    if (!rx_frame(&op, (uint8_t *)&pong, sizeof(pong), &plen, 60u)) return 0;
    if (op != COPROC_RSP_PONG || plen < sizeof(pong)) return 0;
    g_coproc_info.capabilities  = pong.capabilities;
    g_coproc_info.arena_cap     = pong.arena_cap;
    g_coproc_info.max_fb_pixels = pong.max_fb_pixels;
    g_coproc_info.has_ccc_delta = (pong.reserved & COPROC_EXT_CAP_CCC_DELTA) ? 1u : 0u;
    g_coproc_info.has_portal_3d = (pong.reserved & COPROC_EXT_CAP_PORTAL_3D) ? 1u : probe_portal_3d();
    return 1;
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
    _delay_ms(12);
}

static void pa7_delay_ms(uint16_t ms) {
    while (ms--) {
        _delay_ms(1);
        (void)PINA; /* let emulator sample PA7 cleanly */
    }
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

static uint8_t recv_7e_reply(uint8_t *out, uint8_t cap, uint16_t timeout_ms) {
    pa7_low();
    uint8_t started = 0u, esc = 0u, n = 0u, b = 0u;
    while (timeout_ms > 0u) {
        if (!rx_u8_timeout(&b, 1u)) { timeout_ms--; continue; }
        if (b == UN_DELIM) {
            if (started && n >= 2u) { pa7_release(); return n; }
            started = 1u; esc = 0u; n = 0u;
            continue;
        }
        if (!started) continue;
        if (esc) { b ^= 0x20u; esc = 0u; }
        else if (b == UN_ESCAPE) { esc = 1u; continue; }
        if (n < cap) out[n++] = b;
    }
    pa7_release();
    return 0u;
}

/* Pure non-AT PA7 binary entry (0x7E UN_ENTERED -> UN_CAPS -> UN_SET_BAUD -> 0xA5 mux).
 * Returns 1 if PA7 + 0xA5 coproc ping succeeded (leaves g_coproc_info populated). */
static uint8_t try_enter_pa7_binary(uint8_t boot_bm, uint8_t require_large_arena) {
    uart_init_boot_bm(boot_bm);
    uart_rx_flush();
    pa7_release();

    /* Require PA7 high & UART quiet before entry pulse */
    uint8_t hi = 0u, quiet = 0u;
    for (uint16_t ms = 0u; ms < 220u && (hi < 105u || quiet < 20u); ms++) {
        uint8_t b = 0u, got = 0u;
        while (rx_u8_try(&b)) got = 1u;
        quiet = got ? 0u : (uint8_t)(quiet + 1u);
        hi = (PINA & _BV(PA7)) ? (uint8_t)(hi + 1u) : 0u;
        pa7_delay_ms(1u);
    }
    if (hi < 100u) return 0u;

    /* 45 ms open-drain PA7 pulse (within 20..90 ms spec) */
    pa7_low();
    pa7_delay_ms(45u);
    pa7_release();

    /* Observe ESP8266 ACK pulse: PA7 pulled low then released high */
    uint8_t saw_low = 0u, saw_high = 0u;
    for (uint16_t ms = 0u; ms < 180u; ms++) {
        pa7_delay_ms(1u);
        uint8_t cur = (PINA & _BV(PA7)) ? 1u : 0u;
        if (!cur) saw_low = 1u;
        else if (saw_low && ms >= 18u) { saw_high = 1u; break; }
    }
    if (!saw_low || !saw_high) return 0u;

    pa7_delay_ms(6u);
    uart_rx_flush();

    /* Consume UN_ENTERED (0x80) banner */
    uint8_t rep[24];
    (void)recv_7e_reply(rep, sizeof(rep), 120u);

    /* Probe binary UN_CAPS -> 0x81 */
    uint8_t caps_req[1] = { UN_CAPS };
    uint8_t got_caps = 0u;
    for (uint8_t t = 0u; t < 2u && !got_caps; t++) {
        send_7e_frame(caps_req, 1u);
        for (uint8_t rtry = 0u; rtry < 3u; rtry++) {
            uint8_t rn = recv_7e_reply(rep, sizeof(rep), 120u);
            if (rn == 0u) break;
            if (rn >= 2u && rep[0] == (uint8_t)(UN_CAPS | 0x80u)) { got_caps = 1u; break; }
        }
        if (!got_caps) pa7_delay_ms(12u);
    }
    if (!got_caps) return 0u;

    /* Upgrade binary UART speed via UN_SET_BAUD: 1.79M -> 895K -> 115200 */
    static const uint32_t kBauds[3] PROGMEM = { 1789772UL, 894886UL, 115200UL };
    uint8_t bmode = 0u;
    for (uint8_t i = 0u; i < 3u; i++) {
        uint32_t baud = pgm_read_dword(&kBauds[i]);
        uint8_t breq[5];
        breq[0] = UN_SET_BAUD;
        breq[1] = (uint8_t)(baud & 0xFFu);
        breq[2] = (uint8_t)((baud >> 8) & 0xFFu);
        breq[3] = (uint8_t)((baud >> 16) & 0xFFu);
        breq[4] = (uint8_t)((baud >> 24) & 0xFFu);
        send_7e_frame(breq, 5u);
        uint8_t switched = 0u;
        for (uint8_t rtry = 0u; rtry < 3u; rtry++) {
            uint8_t rn = recv_7e_reply(rep, sizeof(rep), 140u);
            if (rn == 0u) break;
            if (rn >= 6u && rep[0] == UN_SET_BAUD_REPLY) {
                pa7_delay_ms(34u);
                if (i == 0u) { uart_init_1790k(); bmode = 2u; }
                else if (i == 1u) { uart_init_895k(); bmode = 1u; }
                else { uart_init_115200(); bmode = 0u; }
                uart_rx_flush();
                pa7_delay_ms(6u);
                switched = 1u;
                break;
            }
            if (rn >= 2u && rep[0] == UN_ERROR) break;
        }
        if (switched) break;
    }

    /* Keep PA7 released HIGH (pauses 0x7E) and test inline 0xA5 coproc mux */
    pa7_release();
    if (probe_ping()) {
        if (!require_large_arena || g_coproc_info.arena_cap >= 20480UL) {
            g_coproc_info.pa7_mux   = 1u;
            g_coproc_info.baud_mode = bmode;
            g_coproc_info.turbo_358 = 0u;
            g_coproc_info.ready     = 1u;
            return 1u;
        }
        /* Online PA7 arena is too small for large maps (e.g. 12 KiB on ESP8266):
         * cleanly exit coproc & PA7 session so AT+COPROC can allocate 20-28 KiB! */
        tx_frame_hdr(COPROC_CMD_EXIT, COPROC_FLAG_NO_ACK, 0u);
        tx_flush();
        pa7_delay_ms(10u);
    }
    {
        uint8_t ex[1] = { UN_EXIT };
        send_7e_frame(ex, 1u);
        (void)recv_7e_reply(rep, sizeof(rep), 80u);
        pa7_delay_ms(16u);
    }
    return 0u;
}

/* Standalone AT+COPROC entry at 9600 (Uzebox default) then 115200 (ESP-AT default).
 * Negotiates largest available arena: 28 KiB -> 20 KiB -> 16 KiB -> firmware default. */
static uint8_t try_enter_at_coproc(uint8_t *boot_bm_out) {
    static const char c0[] PROGMEM = "AT+COPROC=1,0,28672\r\n";
    static const char c1[] PROGMEM = "AT+COPROC=1,0,20480\r\n";
    static const char c2[] PROGMEM = "AT+COPROC=1,0,16384\r\n";
    static const char c3[] PROGMEM = "AT+COPROC=1,0\r\n";
    const char *cmds[4] = { c0, c1, c2, c3 };

    for (uint8_t bm = 0u; bm < 2u; bm++) {
        uart_init_boot_bm(bm);
        uart_rx_flush();
        tx_pstr(PSTR("\r\nAT\r\n"));
        tx_flush();
        if (wait_for_at_reply(160u) != 1u) {
            uart_rx_flush();
            tx_pstr(PSTR("AT\r\n"));
            tx_flush();
            if (wait_for_at_reply(160u) != 1u) continue;
        }
        *boot_bm_out = bm;
        for (uint8_t ci = 0u; ci < 4u; ci++) {
            uart_rx_flush();
            tx_pstr(cmds[ci]);
            tx_flush();
            if (wait_for_at_reply(260u) == 1u) return 1u;
        }
    }
    return 0u;
}

static uint8_t negotiate_coproc_baud(uint8_t boot_bm) {
    uart_rx_flush();
    /* Verify binary PING at boot baud first */
    if (!probe_ping() && !probe_ping()) return 0u;

    /* 1. Try 3.58 Mbaud turbo */
    send_set_baud(3579545UL);
    uart_init_3580k();
    uart_rx_flush();
    if (probe_ping() && probe_ping()) {
        g_coproc_info.baud_mode = 3u;
        g_coproc_info.turbo_358 = 1u;
        g_coproc_info.ready     = 1u;
        return 1u;
    }

    /* 2. Fallback to 1.79 Mbaud */
    uart_init_boot_bm(boot_bm);
    _delay_ms(4);
    send_set_baud(1789772UL);
    uart_init_1790k();
    uart_rx_flush();
    if (probe_ping()) {
        g_coproc_info.baud_mode = 2u;
        g_coproc_info.turbo_358 = 0u;
        g_coproc_info.ready     = 1u;
        return 1u;
    }

    /* 3. Hardware-safe fallback: 894,886 bps (~0% ESP8266 clock error!) */
    uart_init_boot_bm(boot_bm);
    _delay_ms(4);
    send_set_baud(894886UL);
    uart_init_895k();
    uart_rx_flush();
    if (probe_ping()) {
        g_coproc_info.baud_mode = 1u;
        g_coproc_info.turbo_358 = 0u;
        g_coproc_info.ready     = 1u;
        return 1u;
    }

    /* 4. Final fallback: boot baud */
    uart_init_boot_bm(boot_bm);
    uart_rx_flush();
    if (probe_ping()) {
        g_coproc_info.baud_mode = 0u;
        g_coproc_info.turbo_358 = 0u;
        g_coproc_info.ready     = 1u;
        return 1u;
    }
    return 0u;
}

uint8_t coproc_link_init(void) {
    g_coproc_info.ready = 0;
    g_coproc_info.turbo_358 = 0;
    g_coproc_info.baud_mode = 0;
    g_coproc_info.pa7_mux = 0;
    g_coproc_info.has_portal_3d = 0;
    g_coproc_info.has_ccc_delta = 0;
    g_coproc_info.capabilities = 0;
    g_coproc_info.arena_cap = 0;
    g_coproc_info.max_fb_pixels = 0;
    g_coproc_info.err_count = 0;

    /* Open-drain ONLY on PA7 (GPIO0) & PD3 (ESP RST); never drive 5V high! */
    pa7_release();
    pd3_release();

    /* Pause active video scanout during UART probe so active scanlines cannot
     * overrun 115200 RX or stretch the 45 ms PA7 pulse; NTSC sync stays active! */
    uint8_t prev_vid = g_video_spi_enable;
    g_video_spi_enable = 0u;
    g_uart_isr_catch_en = 1u;
    _delay_ms(20);

    uint8_t boot_bm = 0u;
    uint8_t ok = 0u;

    /* Stage 1: Warm probe — already in binary coproc mode? */
    for (uint8_t m = 0u; m < 3u && !ok; m++) {
        if (m == 0u) uart_init_3580k();
        else if (m == 1u) uart_init_1790k();
        else uart_init_895k();
        if (probe_ping()) {
            g_coproc_info.baud_mode = (uint8_t)(3u - m);
            g_coproc_info.turbo_358 = (m == 0u) ? 1u : 0u;
            g_coproc_info.ready     = 1u;
            ok = 1u;
        }
    }

    /* Stage 2: Warm standalone AT+COPROC (9600 -> 115200, 28K -> 20K -> 16K arena) */
    if (!ok && try_enter_at_coproc(&boot_bm)) {
        ok = negotiate_coproc_baud(boot_bm);
    }

    /* Stage 3: Warm pure non-AT PA7 binary entry (9600 -> 115200) */
    if (!ok) {
        if (try_enter_pa7_binary(0u, 1u) || try_enter_pa7_binary(1u, 1u)) {
            ok = 1u;
        } else if (try_enter_at_coproc(&boot_bm)) {
            /* PA7 UN_EXIT cleanly returned ESP to idle AT mode; retry AT+COPROC! */
            ok = negotiate_coproc_baud(boot_bm);
        }
    }

    /* Stage 4: Cold open-drain PD3 hardware reset + 2.45 s ESP8266 boot settle */
    if (!ok) {
        g_video_spi_enable = prev_vid; /* keep title visible during 2.45 s boot */
        pa7_release();                 /* MUST be high so ESP boots normal flash! */
        pd3_low();
        _delay_ms(65);
        pd3_release();
        for (uint16_t w = 0u; w < 245u; w++) _delay_ms(10);

        g_video_spi_enable = 0u;
        if (try_enter_at_coproc(&boot_bm)) {
            ok = negotiate_coproc_baud(boot_bm);
        }
        /* Final pure non-AT PA7 fallback (accept any arena >= 12 KiB) */
        if (!ok && (try_enter_pa7_binary(0u, 0u) || try_enter_pa7_binary(1u, 0u))) {
            ok = 1u;
        }
    }

    g_video_spi_enable = prev_vid;
    return ok;
}

uint8_t coproc_link_reset_and_fb(uint16_t w, uint16_t h, uint8_t clear_col) {
    if (!g_coproc_info.ready) return 0;
    uint8_t op = 0;
    uint16_t plen = 0;

    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    if (!rx_frame(&op, 0, 0, &plen, 80u) || op != COPROC_RSP_ACK) return 0;

    coproc_cmd_fb_config_t cfg;
    uint8_t *cp = (uint8_t *)&cfg;
    for (uint8_t i = 0; i < sizeof(cfg); i++) cp[i] = 0;
    cfg.width = w;
    cfg.height = h;
    cfg.out_fmt = COPROC_FMT_8BPP;
    cfg.clear_color = clear_col;
    cfg.flags = 0u; /* PORTAL_RENDER clears FB itself; never wipe 3D scene in FB_DRAW! */

    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
    for (uint8_t i = 0; i < sizeof(cfg); i++) tx_u8(cp[i]);
    if (!rx_frame(&op, 0, 0, &plen, 80u) || op != COPROC_RSP_ACK) return 0;
    return 1;
}

uint8_t coproc_link_upload_chunk(uint8_t slot_id, uint8_t buf_type,
                                 uint16_t byte_offset, uint16_t total_bytes,
                                 const void *ram_src, uint16_t chunk_len, uint8_t is_last) {
    if (!g_coproc_info.ready) return 0;
    coproc_cmd_arena_load_t hdr;
    hdr.slot_id = slot_id;
    hdr.buf_type = buf_type;
    hdr.byte_offset = byte_offset;
    hdr.total_bytes = total_bytes;

    uint8_t fl = is_last ? 0u : COPROC_FLAG_NO_ACK;
    if (is_last) wait_blank_window(12u);

    tx_frame_hdr(COPROC_CMD_ARENA_LOAD, fl, (uint16_t)(sizeof(hdr) + chunk_len));
    const uint8_t *hp = (const uint8_t *)&hdr;
    for (uint8_t i = 0; i < sizeof(hdr); i++) tx_u8(hp[i]);
    const uint8_t *sp = (const uint8_t *)ram_src;
    for (uint16_t i = 0; i < chunk_len; i++) tx_u8(sp[i]);

    if (is_last) {
        uint8_t op = 0;
        uint16_t plen = 0;
        if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) {
            g_coproc_info.err_count++;
            return 0;
        }
    }
    return 1;
}

uint8_t coproc_link_upload_weapon_spiram(uint8_t slot_id, uint32_t spiram_4bpp_addr,
                                         const uint8_t *pgm_pal16, uint16_t out_bytes) {
    if (!g_coproc_info.ready) return 0;
    uint16_t off = 0;
    while (off < out_bytes) {
        uint16_t chunk = out_bytes - off;
        if (chunk > 256u) chunk = 256u;
        uint16_t pairs = (uint16_t)(chunk >> 1);
        spiram_read_block(spiram_4bpp_addr + (off >> 1), g_shared_scratch, pairs);

        coproc_cmd_arena_load_t hdr;
        hdr.slot_id = slot_id;
        hdr.buf_type = COPROC_BUF_SPRITE_SHEET;
        hdr.byte_offset = off;
        hdr.total_bytes = out_bytes;

        uint8_t is_last = (off + chunk >= out_bytes) ? 1u : 0u;
        uint8_t fl = is_last ? 0u : COPROC_FLAG_NO_ACK;
        if (is_last) wait_blank_window(12u);

        tx_frame_hdr(COPROC_CMD_ARENA_LOAD, fl, (uint16_t)(sizeof(hdr) + chunk));
        const uint8_t *hp = (const uint8_t *)&hdr;
        for (uint8_t i = 0; i < sizeof(hdr); i++) tx_u8(hp[i]);
        for (uint16_t i = 0; i < pairs; i++) {
            uint8_t b = g_shared_scratch[i];
            tx_u8(pgm_read_byte(pgm_pal16 + (b >> 4)));
            tx_u8(pgm_read_byte(pgm_pal16 + (b & 0x0Fu)));
        }

        if (is_last) {
            uint8_t op = 0;
            uint16_t plen = 0;
            if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) {
                g_coproc_info.err_count++;
                return 0;
            }
        }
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
        if (chunk > 256u) chunk = 256u;

        spiram_read_block(spiram_addr + off, g_shared_scratch, chunk);

        coproc_cmd_arena_load_t hdr;
        hdr.slot_id = slot_id;
        hdr.buf_type = buf_type;
        hdr.byte_offset = off;
        hdr.total_bytes = total_bytes;

        uint8_t is_last = (off + chunk >= total_bytes) ? 1u : 0u;
        uint8_t fl = is_last ? 0u : COPROC_FLAG_NO_ACK;
        if (is_last) wait_blank_window(12u);

        tx_frame_hdr(COPROC_CMD_ARENA_LOAD, fl, (uint16_t)(sizeof(hdr) + chunk));
        const uint8_t *hp = (const uint8_t *)&hdr;
        for (uint8_t i = 0; i < sizeof(hdr); i++) tx_u8(hp[i]);
        for (uint16_t i = 0; i < chunk; i++) tx_u8(g_shared_scratch[i]);

        if (is_last) {
            uint8_t op = 0;
            uint16_t plen = 0;
            if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) {
                g_coproc_info.err_count++;
                return 0;
            }
        }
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
            wait_blank_window(21u);
            doom_audio_music_refill_raw();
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
            /* Safe blanking margin for 1.79M (30 lines) and 895K (54 lines -> bottom VBLANK) */
            wait_blank_window((g_coproc_info.baud_mode >= 2u) ? 30u : 54u);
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
