/*
 * pool_coproc_link.c - Unified PA7 UzeNet (0x7E) + Coprocessor (0xA5) link
 *                      at 1.79 Mbaud (PA7 mux) or 3.58 Mbaud (standalone AT).
 *
 * Arbitration rule for PA7 0x7E/0xA5 muxing:
 *   - PA7 HIGH (released): ESP8266 pauses 0x7E replies; 0xA5 coproc frames
 *     run at full speed with zero interleaving.
 *   - PA7 LOW  (ready)   : VBlank net window drains pending 0x7E UzeNet frames
 *     straight into g_net_rx[] for PoolNet_Pump() (matchmaking, shots, chat).
 */
#include "pool_coproc_link.h"
#include "pool_spiram.h"
#include "pool_ccc_audio.h"
#include "../network/vendor/un_wire.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>

extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;
extern void pool_input_latch_vblank(void);

/* UART RX catch ring shared with video_ccc.S (zero DOR0 drops @ 1.79-3.58 Mbaud) */
volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[16];
volatile uint8_t g_uart_isr_qh = 0;
static   uint8_t g_uart_isr_qt = 0;

/* Net 0x7E RX ring for pool_net.c (256 B natural uint8_t wrap) */
#define NET_RX_SIZE 256u
#define NET_RX_MASK 255u
static uint8_t g_net_rx[NET_RX_SIZE];
static uint8_t g_net_rh = 0u, g_net_rt = 0u;

PoolCoprocInfo g_coproc;
uint8_t g_shared_scratch[384];
#define g_ccc_row_tmp g_shared_scratch
static uint8_t g_seq = 1u;

static inline void net_rx_push(uint8_t b) {
    uint8_t nxt = (uint8_t)((g_net_rh + 1u) & NET_RX_MASK);
    if (nxt != g_net_rt) {
        g_net_rx[g_net_rh] = b;
        g_net_rh = nxt;
    }
}

static inline uint8_t net_rx_count(void) {
    return (uint8_t)((g_net_rh - g_net_rt) & NET_RX_MASK);
}

static inline uint16_t read_scanline_atomic(void) {
    uint16_t a, b;
    do { a = g_scanline; b = g_scanline; } while (a != b);
    return a;
}

static uint8_t g_uart_u2x = 1u;

/* Open-drain ONLY on PA7 (GPIO0) & PD3 (ESP RST): never drive 5V high into 3.3V ESP8266! */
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
    /* Idle TX high guard before reconfiguring UART */
    PORTD |= _BV(PD1);
    DDRD  |= _BV(PD1);
    UCSR0B = 0u;
    UCSR0A = g_uart_u2x ? _BV(U2X0) : 0u;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    g_uart_isr_qh = g_uart_isr_qt = 0u;
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    g_coproc.ubrr = ubrr;
}

static inline void uart_init_9600(void)   { uart_init_mode(1u, UBRR_9600); }
static inline void uart_init_115200(void) { uart_init_mode(1u, UBRR_115200); }
static inline void uart_init_149k(void)   { uart_init_mode(1u, UBRR_149148); }
static inline void uart_init_447k(void)   { uart_init_mode(0u, 3u); }  /* 447,443 bps, 16x */
static inline void uart_init_895k(void)   { uart_init_mode(0u, 1u); }  /* 894,886 bps, 16x */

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

static inline uint8_t rx_u8_try(uint8_t *out) {
    uint8_t qt = g_uart_isr_qt;
    if (qt != g_uart_isr_qh) {
        *out = g_uart_isr_q[qt & 15u];
        g_uart_isr_qt = (uint8_t)(qt + 1u);
        return 1u;
    }
    if (UCSR0A & _BV(RXC0)) {
        uint8_t sreg = SREG;
        cli();
        uint8_t qh = g_uart_isr_qh;
        uint8_t b = (qt == qh) ? UDR0 : 0u;
        SREG = sreg;
        if (qt != qh) {
            *out = g_uart_isr_q[qt & 15u];
            g_uart_isr_qt = (uint8_t)(qt + 1u);
            return 1u;
        }
        *out = b;
        return 1u;
    }
    return 0u;
}

static inline uint8_t rx_u8_fast(uint8_t *out, uint16_t loops) {
    while (loops--) {
        if (rx_u8_try(out)) return 1u;
    }
    return 0u;
}

static uint8_t rx_u8_ms(uint8_t *out, uint16_t ms) {
    while (ms--) {
        (void)PINA; /* advance emulator PA7/UzeNet service clock (harmless 1-cyc read on HW) */
        if (rx_u8_fast(out, 3200u)) return 1u;
    }
    return 0u;
}

static void wait_blank_window(uint8_t need_lines) {
    /* Always honor VSync avoidance once NTSC video_init() is running (even if
     * g_video_spi_enable == 0, lines 0..8 still disable interrupts for ~570 us!). */
    if (need_lines > 80u) need_lines = 80u;
    uint8_t pumped = 0u;
    for (;;) {
        uint16_t sl = read_scanline_atomic();
        uint8_t avail = 0u;
        if (sl >= VBLANK_LINE && sl <= 258u) avail = (uint8_t)(258u - sl);
        else if (sl >= 9u && sl <= 54u)      avail = (uint8_t)(54u - sl);
        if (avail >= need_lines) return;
        if (g_video_spi_enable && !pumped && sl >= ACTIVE_START_LINE && sl <= 152u) {
            pool_ccc_audio_pump();
            pool_input_latch_vblank();
            pumped = 1u;
        }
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

/* Read one 0xA5 coproc frame, keeping PA7 LOW (READY) until the entire frame
 * arrives so PA7 tx_batch flow control can flush compact replies from un_tx[]. */
static uint8_t rx_coproc_frame(uint8_t *out_op, uint8_t *buf, uint16_t cap,
                               uint16_t *out_len, uint16_t timeout_ms) {
    uint8_t b = 0u;
    uint8_t in_7e = 0u;
    if (g_coproc.pa7_mux) pa7_set_low(1u);
    for (uint16_t tries = 0; tries < 320u; tries++) {
        if (!rx_u8_ms(&b, (tries == 0u) ? timeout_ms : 4u)) {
            if (g_coproc.pa7_mux) pa7_set_low(0u);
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
        if (g_coproc.pa7_mux) pa7_set_low(0u);
        return 0u;
    }

    uint8_t op = 0u, seq = 0u, flags = 0u, lo = 0u, hi = 0u;
    if (!rx_u8_ms(&op, 30u) || !rx_u8_ms(&seq, 30u) ||
        !rx_u8_ms(&flags, 30u) || !rx_u8_ms(&lo, 30u) || !rx_u8_ms(&hi, 30u)) {
        if (g_coproc.pa7_mux) pa7_set_low(0u);
        return 0u;
    }
    uint16_t plen = (uint16_t)lo | ((uint16_t)hi << 8);
    for (uint16_t i = 0; i < plen; i++) {
        uint8_t d = 0u;
        if (!rx_u8_ms(&d, 30u)) {
            if (g_coproc.pa7_mux) pa7_set_low(0u);
            return 0u;
        }
        if (buf && i < cap) buf[i] = d;
    }
    if (!(flags & COPROC_FLAG_NO_CRC)) {
        uint8_t crc = 0u;
        (void)rx_u8_ms(&crc, 16u);
    }
    if (g_coproc.pa7_mux) pa7_set_low(0u);
    if (out_op)  *out_op  = op;
    if (out_len) *out_len = plen;
    return 1u;
}

static uint8_t coproc_ping(uint16_t timeout_ms) {
    tx_coproc_hdr(COPROC_CMD_PING, 0u, 0u);
    coproc_rsp_pong_t pong;
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, (uint8_t *)&pong, sizeof(pong), &plen, timeout_ms)) return 0u;
    if (op != COPROC_RSP_PONG || plen < sizeof(pong)) return 0u;
    g_coproc.delta_cap = (pong.reserved & COPROC_EXT_CAP_CCC_DELTA) ? 1u : 0u;
    return 1u;
}

/* Send a raw 0x7E SLIP-escaped UzeNet frame with CRC8 (used at boot before pool_net) */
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
    for (uint8_t i = 0u; i < 8u; i++) crc = (uint8_t)((crc << 1) ^ ((crc & 0x80u) ? 7u : 0u));
    return crc;
}

static void send_7e_frame(const uint8_t *body, uint8_t len) {
    uint8_t crc = 0u;
    tx_u8(UN_DELIM);
    for (uint8_t i = 0; i < len; i++) {
        send_7e_escaped(body[i]);
        crc = local_crc8(crc, body[i]);
    }
    send_7e_escaped(crc);
    tx_u8(UN_DELIM);
    tx_flush();
}

/* Wait for a 0x7E reply frame with PA7 held low (AVR ready) */
static uint8_t recv_7e_reply(uint8_t *out, uint8_t cap, uint16_t timeout_ms) {
    pa7_set_low(1u);
    uint8_t started = 0u, esc = 0u, n = 0u, b = 0u;
    uint16_t budget = timeout_ms;
    while (budget > 0u) {
        if (!rx_u8_ms(&b, 1u)) { budget--; continue; }
        if (b == UN_DELIM) {
            if (started && n >= 2u) { pa7_set_low(0u); return n; }
            started = 1u;
            esc = 0u;
            n = 0u;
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

static void pa7_delay_ms(uint16_t ms) {
    while (ms--) {
        _delay_ms(1);
        (void)PINA; /* allow emulator GPIO/UzeNet timer to sample PA7 cleanly */
    }
}

static void flush_spin_1ms(void) {
    for (uint8_t k = 0u; k < 10u; k++) {
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        _delay_us(95);
    }
    (void)PINA;
}

/* Exact UzeDoom/UNOS/UzeNetWhiteBoard hardware-proven PA7 binary entry:
 * Open-drain PA7 high >=140 ms -> 45 ms low pulse -> wait up to 1.7s for ESP ACK low
 * + up to 600 ms for ACK high -> assert PA7 READY -> consume UN_ENTERED (0x80,'U','N').
 * Returns: 2 = PA7 entered + UN_ENTERED received, 1 = PA7 ACK seen (try alt baud), 0 = no ACK. */
static uint8_t pa7_enter_once(uint16_t ack_wait_ms) {
    pa7_set_low(0u);
    uint16_t hi = 0u, g = 600u;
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
    g_uart_isr_qh = g_uart_isr_qt = 0u;

    /* Assert PA7 READY and wait up to ~900 ms for 0x7E-framed UN_ENTERED (0x80,'U','N') */
    pa7_set_low(1u);
    uint8_t st = 0u;
    for (uint16_t ms = 0u; ms < 900u; ms++) {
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
    return 1u; /* ACK was observed — session is open, probably at 115200 bps */
}

/* Negotiate PA7 binary session + hardware-proven 894,886 bps (16x oversampling) */
static uint8_t try_enter_pa7_mux(void) {
    uint8_t pa7_ok = 0u;
    for (uint8_t attempt = 0u; attempt < 4u && !pa7_ok; attempt++) {
        if (attempt > 0u) {
            /* Open-drain PD3 cold reset + 2.45 s settle if ESP did not ACK warm */
            pa7_set_low(0u);
            pd3_low();
            pa7_delay_ms(35u);
            pd3_release();
            pa7_delay_ms(2450u);
        }
        uart_init_9600();
        uint8_t r = pa7_enter_once((attempt == 0u) ? 1400u : 1700u);
        if (r == 2u) {
            pa7_ok = 1u;
        } else if (r == 1u) {
            /* ESP ACK'd PA7 but UN_ENTERED wasn't at 9600 -> try 115200 UN_CAPS! */
            uart_init_115200();
            uint8_t caps_req[1] = { UN_CAPS };
            uint8_t rep[24];
            for (uint8_t t = 0u; t < 2u && !pa7_ok; t++) {
                send_7e_frame(caps_req, 1u);
                uint8_t rn = recv_7e_reply(rep, sizeof(rep), 180u);
                if (rn >= 2u && rep[0] == (uint8_t)(UN_CAPS | 0x80u)) pa7_ok = 1u;
            }
        }
    }
    if (!pa7_ok) { g_coproc.init_err = 1u; return 0u; }

    /* Clear any stale warm-reset ucp_ctx/fb_pixels, then verify 0xA5 PING @ 9600 */
    g_coproc.pa7_mux = 1u;
    tx_coproc_hdr(COPROC_CMD_EXIT, COPROC_FLAG_NO_ACK, 0u);
    tx_flush();
    pa7_delay_ms(18u);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    g_uart_isr_qh = g_uart_isr_qt = 0u;
    if (!coproc_ping(450u) && !coproc_ping(450u)) {
        g_coproc.pa7_mux = 0u;
        g_coproc.init_err = 2u;
        return 0u;
    }

    /* Upgrade PA7 + coproc UART via UN_SET_BAUD:
     * 894,886 bps (16x oversampling, UNOS/WhiteBoard proven on real ESP8266) -> 447K -> 149K */
    static const uint32_t kBauds[3] PROGMEM = { 894886UL, 447443UL, 149148UL };
    uint8_t rep[24];
    uint8_t switched = 0u;
    for (uint8_t i = 0u; i < 3u && !switched; i++) {
        uint32_t baud = pgm_read_dword(&kBauds[i]);
        uint8_t breq[5];
        breq[0] = UN_SET_BAUD;
        breq[1] = (uint8_t)(baud & 0xFFu);
        breq[2] = (uint8_t)((baud >> 8) & 0xFFu);
        breq[3] = (uint8_t)((baud >> 16) & 0xFFu);
        breq[4] = (uint8_t)((baud >> 24) & 0xFFu);
        send_7e_frame(breq, 5u);
        for (uint8_t rtry = 0u; rtry < 3u; rtry++) {
            uint8_t rn = recv_7e_reply(rep, sizeof(rep), 200u);
            if (rn == 0u) break;
            if (rn >= 6u && rep[0] == UN_SET_BAUD_REPLY) {
                pa7_delay_ms(38u);
                if (i == 0u)      uart_init_895k();
                else if (i == 1u) uart_init_447k();
                else              uart_init_149k();
                pa7_delay_ms(8u);
                switched = 1u;
                break;
            }
            if (rn >= 2u && rep[0] == UN_ERROR) break;
        }
    }

    /* Verify inline 0xA5 coproc muxing at the active speed */
    pa7_set_low(0u);
    if (coproc_ping(300u) || coproc_ping(300u)) {
        g_coproc.ready     = 1u;
        g_coproc.pa7_mux   = 1u;
        g_coproc.turbo_358 = 0u;
        g_coproc.init_err  = 0u;
        return 1u;
    }
    g_coproc.pa7_mux = 0u;
    g_coproc.init_err = 3u;
    return 0u;
}

static uint8_t wait_at_ok(uint16_t timeout_ms) {
    uint8_t prev = 0u, cur = 0u;
    while (timeout_ms--) {
        if (rx_u8_ms(&cur, 1u)) {
            if (prev == 'O' && cur == 'K') return 1u;
            prev = cur;
        }
    }
    return 0u;
}

/* Fallback standalone binary PING open (borrow_net=1 minimal arena, 895K hardware-safe baud) */
static uint8_t try_enter_at_coproc(void) {
    static const uint8_t p0[15] PROGMEM = { 0xA5u,0x01u,0x00u,0x00u,0x08u,0x00u, 0,0,0,0, 0x00u,0x10u,0x01u,0x00u, 0xB1u };
    static const uint8_t p1[15] PROGMEM = { 0xA5u,0x01u,0x00u,0x00u,0x08u,0x00u, 0,0,0,0, 0x00u,0x10u,0x00u,0x00u, 0x75u };
    static const uint8_t p2[15] PROGMEM = { 0xA5u,0x01u,0x00u,0x00u,0x08u,0x00u, 0,0,0,0, 0x00u,0x00u,0x00u,0x00u, 0x3Fu };
    const uint8_t *probes[3] = { p0, p1, p2 };

    pa7_set_low(0u);
    for (uint8_t bm = 0u; bm < 2u; bm++) {
        if (bm == 0u) uart_init_9600();
        else          uart_init_115200();
        uint8_t entered = 0u;
        for (uint8_t ci = 0u; ci < 3u && !entered; ci++) {
            while (UCSR0A & _BV(RXC0)) (void)UDR0;
            for (uint8_t k = 0u; k < 15u; k++) tx_u8(pgm_read_byte(probes[ci] + k));
            tx_flush();
            coproc_rsp_pong_t pong;
            uint8_t op = 0u; uint16_t plen = 0u;
            if (rx_coproc_frame(&op, (uint8_t *)&pong, sizeof(pong), &plen, 300u) &&
                op == COPROC_RSP_PONG && plen >= sizeof(pong)) {
                g_coproc.delta_cap = (pong.reserved & COPROC_EXT_CAP_CCC_DELTA) ? 1u : 0u;
                entered = 1u;
            }
        }
        if (!entered) continue;
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        if (!coproc_ping(300u) && !coproc_ping(300u)) continue;

        /* Upgrade to rock-solid 894,886 bps (16x oversampling) */
        coproc_cmd_set_baud_t sb = { 894886UL, 0u, { 0u, 0u, 0u } };
        tx_coproc_hdr(COPROC_CMD_SET_BAUD, COPROC_FLAG_NO_ACK, sizeof(sb));
        const uint8_t *sp = (const uint8_t *)&sb;
        for (uint8_t i = 0u; i < sizeof(sb); i++) tx_u8(sp[i]);
        tx_flush();
        pa7_delay_ms(45u);
        uart_init_895k();
        if (coproc_ping(250u) || coproc_ping(250u)) {
            g_coproc.ready = 1u;
            g_coproc.pa7_mux = 0u;
            g_coproc.turbo_358 = 0u;
            g_coproc.init_err = 0u;
            return 1u;
        }
        if (bm == 0u) uart_init_9600(); else uart_init_115200();
        if (coproc_ping(250u)) {
            g_coproc.ready = 1u;
            g_coproc.pa7_mux = 0u;
            g_coproc.turbo_358 = 0u;
            g_coproc.init_err = 0u;
            return 1u;
        }
    }
    return 0u;
}

uint8_t pool_coproc_init(void) {
    g_coproc.ready = 0u;
    g_coproc.pa7_mux = 0u;
    g_coproc.turbo_358 = 0u;
    g_coproc.delta_cap = 0u;
    g_coproc.init_err = 0u;
    g_coproc.err_count = 0u;
    g_net_rh = g_net_rt = 0u;

    /* Open-drain ONLY on PA7 (GPIO0) & PD3 (ESP RST); never drive 5V high! */
    pa7_set_low(0u);
    pd3_release();

    /* Pause active SPI scanout & ISR UART catch during boot handshake (exact UzeDoom pattern) */
    uint8_t prev_vid = g_video_spi_enable;
    g_video_spi_enable = 0u;
    g_uart_isr_catch_en = 0u;
    pa7_delay_ms(12u);

    uint8_t ok = try_enter_pa7_mux();
    if (!ok) ok = try_enter_at_coproc();

    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    g_uart_isr_qh = g_uart_isr_qt = 0u;
    g_uart_isr_catch_en = 1u;
    g_video_spi_enable = prev_vid;
    return ok;
}

static uint8_t wait_ack_diag(uint16_t timeout_ms) {
    uint8_t op = 0u;
    uint16_t plen = 0u;
    coproc_rsp_error_t er;
    er.err_code = 0xFFu;
    if (!rx_coproc_frame(&op, (uint8_t *)&er, sizeof(er), &plen, timeout_ms)) {
        g_coproc.last_op  = 0u;
        g_coproc.last_err = 0xFEu;
        return 0u;
    }
    g_coproc.last_op  = op;
    g_coproc.last_err = (op == COPROC_RSP_ERROR && plen >= sizeof(er)) ? er.err_code : 0xFFu;
    return (op == COPROC_RSP_ACK) ? 1u : 0u;
}

static uint8_t upload_ram_slot(uint8_t slot_id, uint8_t buf_type,
                               const uint8_t *data, uint16_t total_bytes) {
    uint16_t off = 0u;
    while (off < total_bytes) {
        /* 48 B payload + 12 B hdr = 60 B <= 64 B (single PA7 un_worker budget=64 wake,
         * matching hardware-proven UNOS UCP_TX_CAP!). Retry once on transient beacon stall. */
        uint16_t chunk = (uint16_t)(total_bytes - off);
        if (chunk > 48u) chunk = 48u;
        coproc_cmd_arena_load_t al;
        al.slot_id     = slot_id;
        al.buf_type    = buf_type;
        al.byte_offset = off;
        al.total_bytes = total_bytes;
        uint8_t chunk_ok = 0u;
        for (uint8_t tr = 0u; tr < 2u && !chunk_ok; tr++) {
            wait_blank_window(42u);
            tx_coproc_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(al) + chunk));
            const uint8_t *ap = (const uint8_t *)&al;
            for (uint8_t i = 0; i < sizeof(al); i++) tx_u8(ap[i]);
            for (uint16_t i = 0; i < chunk; i++) tx_u8(data[off + i]);
            tx_flush();
            if (wait_ack_diag(240u)) chunk_ok = 1u;
            else pa7_delay_ms(12u);
        }
        if (!chunk_ok) return 0u;
        off = (uint16_t)(off + chunk);
    }
    return 1u;
}

uint8_t pool_coproc_upload_font_pgm(const uint8_t *font_pgm, uint16_t bytes) {
    if (!g_coproc.ready) return 0u;
    uint16_t off = 0u;
    while (off < bytes) {
        uint16_t chunk = (uint16_t)(bytes - off);
        if (chunk > 48u) chunk = 48u;
        coproc_cmd_arena_load_t al;
        al.slot_id     = UCP_SLOT_FONT;
        al.buf_type    = COPROC_BUF_SPRITE_SHEET;
        al.byte_offset = off;
        al.total_bytes = bytes;
        uint8_t chunk_ok = 0u;
        for (uint8_t tr = 0u; tr < 2u && !chunk_ok; tr++) {
            wait_blank_window(42u);
            tx_coproc_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(al) + chunk));
            const uint8_t *ap = (const uint8_t *)&al;
            for (uint8_t i = 0; i < sizeof(al); i++) tx_u8(ap[i]);
            for (uint16_t i = 0; i < chunk; i++) tx_u8(pgm_read_byte(font_pgm + off + i));
            tx_flush();
            if (wait_ack_diag(240u)) chunk_ok = 1u;
            else pa7_delay_ms(12u);
        }
        if (!chunk_ok) return 0u;
        off = (uint16_t)(off + chunk);
    }
    return 1u;
}

uint8_t pool_coproc_setup_scene(uint8_t clear_col) {
    if (!g_coproc.ready) return 0u;
    pa7_set_low(0u);
    uint8_t prev_vid = g_video_spi_enable;
    g_video_spi_enable = 0u;
    pa7_delay_ms(4u);

    uint8_t ok = 0u;
    g_coproc.setup_stage = 1u;
    g_coproc.last_op     = 0u;
    g_coproc.last_err    = 0xFFu;

    wait_blank_window(42u);
    tx_coproc_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    tx_flush();
    if (!wait_ack_diag(240u)) goto done;

    /* Smooth 16x16 Mahogany wood-grain texture -> UCP_SLOT_WOOD (256 B, 4x64B ACKed) */
    g_coproc.setup_stage = 2u;
    for (uint8_t y = 0; y < 16u; y++) {
        for (uint8_t x = 0; x < 16u; x++) {
            uint8_t grain = (uint8_t)((y * 2u + (x >> 2)) & 3u);
            uint8_t r = (grain == 0u) ? 3u : (grain == 3u) ? 5u : 4u;
            uint8_t g = (grain == 3u) ? 2u : 1u;
            g_shared_scratch[(uint16_t)y * 16u + x] = RGB332(r, g, 0u);
        }
    }
    if (!upload_ram_slot(UCP_SLOT_WOOD, COPROC_BUF_SPRITE_SHEET, g_shared_scratch, 256u)) goto done;

    /* Subtle 16x16 tournament emerald baize felt -> UCP_SLOT_FELT (256 B, 4x64B ACKed) */
    g_coproc.setup_stage = 3u;
    for (uint8_t y = 0; y < 16u; y++) {
        for (uint8_t x = 0; x < 16u; x++) {
            uint8_t v = (uint8_t)(((x ^ y) & 3u) == 0u);
            g_shared_scratch[(uint16_t)y * 16u + x] = v ? RGB332(0u, 5u, 0u) : RGB332(0u, 4u, 0u);
        }
    }
    if (!upload_ram_slot(UCP_SLOT_FELT, COPROC_BUF_SPRITE_SHEET, g_shared_scratch, 256u)) goto done;

    /* Auto-size 8bpp RGB332 FB to fit real ESP8266 DRAM alongside PA7 + WiFi/TLS:
     *   84 px = 16,128 B (1 band)  | 44 px = 8,448 B (2 bands) | 28 px = 5,376 B (3 bands)
     *   16 px =  3,072 B (6 bands) | 12 px = 2,304 B (7 bands)
     * Probe 1-row FB_READ_LINES immediately after FB_CONFIG to pre-allocate tx_scratch! */
    static const uint8_t kBandH[5] PROGMEM = { 84u, 44u, 28u, 16u, 12u };
    g_coproc.fb_band_h = 0u;
    for (uint8_t bi = 0u; bi < 5u; bi++) {
        uint8_t bh = pgm_read_byte(&kBandH[bi]);
        g_coproc.setup_stage = 4u;
        coproc_cmd_fb_config_t cfg;
        uint8_t *cp = (uint8_t *)&cfg;
        for (uint8_t i = 0; i < sizeof(cfg); i++) cp[i] = 0u;
        cfg.width       = VIEW_W;
        cfg.height      = bh;
        cfg.out_fmt     = COPROC_FMT_8BPP;
        cfg.clear_color = clear_col;
        cfg.flags       = 0u;
        wait_blank_window(42u);
        tx_coproc_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
        for (uint8_t i = 0; i < sizeof(cfg); i++) tx_u8(cp[i]);
        tx_flush();
        if (wait_ack_diag(240u)) {
            g_coproc.setup_stage = 5u;
            if (pool_coproc_stream_ccc(SPIRAM_FB1_BASE, VIEW_ROW_START, 1u, 0u)) {
                g_coproc.fb_band_h = bh;
                g_coproc.setup_stage = 0u;
                ok = 1u;
                break;
            }
        }
        pa7_delay_ms(6u);
    }

done:
    g_video_spi_enable = prev_vid;
    return ok;
}

uint8_t pool_coproc_fb_draw(const uint8_t *ops, uint16_t ops_len) {
    if (!g_coproc.ready || ops_len == 0u) return 0u;
    pa7_set_low(0u);
    uint8_t need = 14u;
    if (g_coproc.pa7_mux) {
        /* In PA7 mux mode, ESP drains un_rx at >=64 B/ms (~16 lines/ms);
         * wait for a VBlank window wide enough for the ACK to land safely. */
        uint16_t ticks = (uint16_t)((ops_len + COPROC_HDR_SIZE + 63u) >> 6);
        uint16_t lines = (uint16_t)(16u + ticks * 16u);
        need = (lines > 78u) ? 78u : (uint8_t)lines;
    }
    wait_blank_window(need);
    tx_coproc_hdr(COPROC_CMD_FB_DRAW, 0u, ops_len);
    for (uint16_t i = 0; i < ops_len; i++) tx_u8(ops[i]);
    tx_flush();
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_coproc_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) {
        g_coproc.err_count++;
        return 0u;
    }
    return 1u;
}

uint8_t pool_coproc_stream_ccc(uint32_t dst_fb_base, uint8_t dst_row0,
                               uint8_t row_count, uint8_t use_delta) {
    if (!g_coproc.ready) return 0u;
    pa7_set_low(0u);
    uint8_t delta = (use_delta && g_coproc.delta_cap) ? 1u : 0u;
    uint8_t ok_rows = 0u;
    uint8_t r = 0u;

    while (r < row_count) {
        uint8_t rem_rows = (uint8_t)(row_count - r);
        uint8_t cap_flag = COPROC_FB_READ_CAP256(1u);
        uint8_t batch = 1u;

        if (delta) {
            /* Keep delta body <= 256 B so full/sparse rows always fit in g_shared_scratch[384].
             * At 894,886 bps (320 cyc/B), 192 B = 34 lines + up to 16 lines PA7 latency = 50 lines
             * -> fits cleanly inside our 84-line bottom VBlank (lines 174..258)! */
            wait_blank_window(g_coproc.pa7_mux ? 56u : 44u);
            cap_flag = COPROC_FB_READ_CAP256(1u);
        } else {
            wait_blank_window(g_coproc.pa7_mux ? 56u : 44u);
            batch = 1u;
        }

        coproc_cmd_fb_read_lines_t req;
        req.start_line = (uint16_t)((uint16_t)r * 4u);
        req.line_count = delta ? (uint16_t)(rem_rows * 4u) : (uint16_t)(batch * 4u);
        req.pack_mode  = COPROC_FB_PACK_CCC;
        req.reserved   = delta ? (uint8_t)(COPROC_FB_READ_DELTA | cap_flag) : 0u;

        tx_coproc_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(req));
        const uint8_t *rp = (const uint8_t *)&req;
        for (uint8_t i = 0; i < sizeof(req); i++) tx_u8(rp[i]);

        uint8_t magic = 0u, in_7e = 0u;
        if (g_coproc.pa7_mux) pa7_set_low(1u);
        for (uint16_t sk = 0; sk < 320u; sk++) {
            if (!rx_u8_ms(&magic, (sk == 0u) ? 40u : 8u)) {
                if (g_coproc.pa7_mux) pa7_set_low(0u);
                g_coproc.err_count++;
                return 0u;
            }
            if (magic == 0x7Eu) { net_rx_push(magic); in_7e = (uint8_t)!in_7e; continue; }
            if (in_7e) { net_rx_push(magic); continue; }
            if (magic == COPROC_SYNC_MAGIC) break;
        }
        if (magic != COPROC_SYNC_MAGIC) {
            if (g_coproc.pa7_mux) pa7_set_low(0u);
            g_coproc.err_count++;
            return 0u;
        }

        uint8_t op = 0u, seq = 0u, flags = 0u, lo = 0u, hi = 0u;
        if (!rx_u8_ms(&op, 25u) || !rx_u8_ms(&seq, 25u) ||
            !rx_u8_ms(&flags, 25u) || !rx_u8_ms(&lo, 25u) ||
            !rx_u8_ms(&hi, 25u)) {
            if (g_coproc.pa7_mux) pa7_set_low(0u);
            g_coproc.err_count++;
            return 0u;
        }
        uint16_t plen = (uint16_t)lo | ((uint16_t)hi << 8);
        if (op != COPROC_RSP_FB_LINES || plen < sizeof(coproc_rsp_fb_lines_t)) {
            g_coproc.last_op = op;
            g_coproc.last_err = 0xFFu;
            uint8_t d = 0u;
            for (uint16_t k = 0; k < plen; k++) {
                (void)rx_u8_ms(&d, 10u);
                if (op == COPROC_RSP_ERROR && k == 1u) g_coproc.last_err = d;
            }
            if (g_coproc.pa7_mux) pa7_set_low(0u);
            g_coproc.err_count++;
            return 0u;
        }

        coproc_rsp_fb_lines_t rsp;
        uint8_t *rsp_p = (uint8_t *)&rsp;
        for (uint8_t i = 0; i < sizeof(rsp); i++) {
            if (!rx_u8_ms(&rsp_p[i], 25u)) {
                if (g_coproc.pa7_mux) pa7_set_low(0u);
                g_coproc.err_count++;
                return 0u;
            }
        }
        uint16_t body_rem = (uint16_t)(plen - sizeof(rsp));
        uint8_t got_rows = (uint8_t)(rsp.line_count >> 2);
        if (got_rows == 0u) {
            uint8_t d = 0u;
            while (body_rem--) (void)rx_u8_ms(&d, 10u);
            if (g_coproc.pa7_mux) pa7_set_low(0u);
            g_coproc.err_count++;
            return 0u;
        }

        if (!delta) {
            /* Buffer received raw CCC rows into g_ccc_row_tmp first so SPI writes
             * never stall UART RX! */
            uint16_t rx_bytes = (uint16_t)got_rows * ROW_BYTES;
            if (rx_bytes > sizeof(g_ccc_row_tmp)) rx_bytes = sizeof(g_ccc_row_tmp);
            if (body_rem < rx_bytes) rx_bytes = body_rem;
            for (uint16_t i = 0; i < rx_bytes; i++) {
                if (!rx_u8_ms(&g_ccc_row_tmp[i], 25u)) {
                    if (g_coproc.pa7_mux) pa7_set_low(0u);
                    g_coproc.err_count++;
                    return 0u;
                }
            }
            body_rem = (uint16_t)(body_rem - rx_bytes);
            while (body_rem--) { uint8_t d = 0u; (void)rx_u8_ms(&d, 10u); }
            if (!(flags & COPROC_FLAG_NO_CRC)) { uint8_t c = 0u; (void)rx_u8_ms(&c, 10u); }
            if (g_coproc.pa7_mux) pa7_set_low(0u);
            uint8_t nfull = (uint8_t)(rx_bytes / ROW_BYTES);
            for (uint8_t b = 0; b < nfull; b++) {
                uint32_t row_addr = dst_fb_base + (uint32_t)(dst_row0 + r + b) * ROW_BYTES;
                spiram_write_block(row_addr, &g_ccc_row_tmp[(uint16_t)b * ROW_BYTES], ROW_BYTES);
                ok_rows++;
            }
            r = (uint8_t)(r + got_rows);
            continue;
        }

        /* Delta-CCC path: buffer ALL full (0xFF) & sparse (1..38) rows into g_ccc_row_tmp
         * before touching SPI RAM so UART RX never collides with active video scanout! */
        uint16_t sp_len = 0u;
        uint8_t  sp_rows = 0u;
        for (uint8_t b = 0; b < got_rows && body_rem > 0u; b++) {
            uint8_t tag = 0u;
            if (!rx_u8_ms(&tag, 25u)) {
                if (g_coproc.pa7_mux) pa7_set_low(0u);
                g_coproc.err_count++;
                return 0u;
            }
            body_rem--;
            uint8_t dst_by = (uint8_t)(dst_row0 + r + b);
            if (tag == 0x00u) {
                ok_rows++;
            } else if (tag == 0xFFu) {
                if (body_rem < ROW_BYTES) break;
                if (sp_len + 2u + ROW_BYTES <= sizeof(g_ccc_row_tmp)) {
                    g_ccc_row_tmp[sp_len++] = dst_by;
                    g_ccc_row_tmp[sp_len++] = 0xFFu;
                    for (uint16_t i = 0; i < ROW_BYTES; i++) {
                        if (!rx_u8_ms(&g_ccc_row_tmp[sp_len++], 25u)) {
                            if (g_coproc.pa7_mux) pa7_set_low(0u);
                            g_coproc.err_count++;
                            return 0u;
                        }
                    }
                    sp_rows++;
                } else {
                    for (uint16_t i = 0; i < ROW_BYTES; i++) {
                        uint8_t d = 0u;
                        if (!rx_u8_ms(&d, 25u)) {
                            if (g_coproc.pa7_mux) pa7_set_low(0u);
                            g_coproc.err_count++;
                            return 0u;
                        }
                    }
                }
                body_rem = (uint16_t)(body_rem - ROW_BYTES);
                ok_rows++;
            } else {
                uint16_t need_b = (uint16_t)tag * 5u;
                if (need_b > body_rem) break;
                if (sp_len + 2u + need_b <= sizeof(g_ccc_row_tmp)) {
                    g_ccc_row_tmp[sp_len++] = dst_by;
                    g_ccc_row_tmp[sp_len++] = tag;
                    for (uint16_t i = 0; i < need_b; i++) {
                        if (!rx_u8_ms(&g_ccc_row_tmp[sp_len++], 25u)) {
                            if (g_coproc.pa7_mux) pa7_set_low(0u);
                            g_coproc.err_count++;
                            return 0u;
                        }
                    }
                    sp_rows++;
                } else {
                    for (uint16_t i = 0; i < need_b; i++) {
                        uint8_t d = 0u;
                        if (!rx_u8_ms(&d, 25u)) {
                            if (g_coproc.pa7_mux) pa7_set_low(0u);
                            g_coproc.err_count++;
                            return 0u;
                        }
                    }
                }
                body_rem = (uint16_t)(body_rem - need_b);
                ok_rows++;
            }
        }
        while (body_rem--) { uint8_t d = 0u; (void)rx_u8_ms(&d, 10u); }
        if (!(flags & COPROC_FLAG_NO_CRC)) { uint8_t c = 0u; (void)rx_u8_ms(&c, 10u); }
        if (g_coproc.pa7_mux) pa7_set_low(0u);

        uint16_t pos = 0u;
        for (uint8_t sr = 0; sr < sp_rows && pos + 2u <= sp_len; sr++) {
            uint8_t dst_by = g_ccc_row_tmp[pos++];
            uint8_t tag    = g_ccc_row_tmp[pos++];
            uint32_t row_addr = dst_fb_base + (uint32_t)dst_by * ROW_BYTES;
            if (tag == 0xFFu) {
                if (pos + ROW_BYTES > sp_len) break;
                spiram_write_block(row_addr, &g_ccc_row_tmp[pos], ROW_BYTES);
                pos = (uint16_t)(pos + ROW_BYTES);
                continue;
            }
            uint16_t need_b = (uint16_t)tag * 5u;
            if (pos + need_b > sp_len) break;
            const uint8_t *blk = &g_ccc_row_tmp[pos];
            for (uint8_t k = 0; k < tag; k++) {
                if ((k & 7u) == 0u) spiram_wait_main_safe();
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
            pos = (uint16_t)(pos + need_b);
        }
        r = (uint8_t)(r + got_rows);
    }
    return (ok_rows == row_count) ? 1u : 0u;
}

void pool_coproc_net_pump_window(void) {
    if (!g_coproc.pa7_mux) return;
    wait_blank_window(34u);
    /* Pull PA7 LOW briefly so ESP flushes any queued 0x7E UzeNet bytes */
    pa7_set_low(1u);
    uint8_t b = 0u;
    uint16_t idle = 0u;
    while (idle < 240u) {
        (void)PINA;
        if (rx_u8_fast(&b, 16u)) {
            net_rx_push(b);
            idle = 0u;
        } else {
            idle++;
        }
        if (net_rx_count() >= (NET_RX_SIZE - 8u)) break;
    }
    pa7_set_low(0u);
    /* Drain any final byte already in UART shifter */
    while (rx_u8_fast(&b, 40u)) net_rx_push(b);
}

uint8_t pool_coproc_net_tx(uint8_t byte) {
    tx_u8(byte);
    return 1u;
}

int16_t pool_coproc_net_rx(void) {
    if (g_net_rt == g_net_rh) return -1;
    uint8_t b = g_net_rx[g_net_rt];
    g_net_rt = (uint8_t)((g_net_rt + 1u) & NET_RX_MASK);
    return (int16_t)b;
}

uint8_t pool_coproc_net_rx_free(void) {
    return (uint8_t)((NET_RX_SIZE - 1u) - net_rx_count());
}

void pool_coproc_net_pa7(uint8_t low) {
    pa7_set_low(low);
}

uint8_t pool_coproc_pa7_already_open(void) {
    return g_coproc.pa7_mux;
}

uint16_t pool_coproc_active_ubrr(void) {
    return g_coproc.ubrr;
}
#else
PoolCoprocInfo g_coproc;
uint8_t g_shared_scratch[384];
uint8_t pool_coproc_init(void) { return 0; }
uint8_t pool_coproc_setup_scene(uint8_t c) { (void)c; return 0; }
uint8_t pool_coproc_fb_draw(const uint8_t *o, uint16_t l) { (void)o; (void)l; return 0; }
uint8_t pool_coproc_stream_ccc(uint32_t d, uint8_t dr, uint8_t rc, uint8_t ud) { (void)d; (void)dr; (void)rc; (void)ud; return 0; }
void pool_coproc_net_pump_window(void) { }
uint8_t pool_coproc_net_tx(uint8_t b) { (void)b; return 0; }
int16_t pool_coproc_net_rx(void) { return -1; }
uint8_t pool_coproc_net_rx_free(void) { return 0; }
void pool_coproc_net_pa7(uint8_t l) { (void)l; }
uint8_t pool_coproc_pa7_already_open(void) { return 0; }
uint16_t pool_coproc_active_ubrr(void) { return 0; }
#endif
