/*
 * coproc_link.c - High-speed ATmega644 <-> ESP8266 Coprocessor transport
 *                 (VM_STEP + CCC delta scanout + UMX_IO networking).
 */
#include "coproc_link.h"
#include "un_coproc_boot.h"
#include "spiram.h"
#include "prion_audio.h"
#include "prion_vm_gen.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#endif

CoprocLinkInfo g_coproc_info;

/* Shared with video_ccc.S blank-line UART RX catcher (16-byte ring) */
volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[16];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;

uint8_t g_shared_scratch[528u];

#ifdef __AVR__
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

static uint8_t g_seq = 1;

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
    while (UCSR0A & (1 << RXC0)) { uint8_t d = UDR0; (void)d; }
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
    while ((c = (char)pgm_read_byte(ps++)) != '\0') tx_u8((uint8_t)c);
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

static void wait_blank_window(uint8_t min_lines_needed) {
    if (!g_video_spi_enable) return;
    uint16_t bot_max = (min_lines_needed < 50u) ? (uint16_t)(259u - min_lines_needed) : VBLANK_LINE;
    uint16_t top_max = (min_lines_needed < 37u) ? (uint16_t)(46u - min_lines_needed) : 0u;
    uint8_t pumped = 0u;
    for (;;) {
        uint16_t sl = read_scanline_atomic();
        if (sl >= VBLANK_LINE && sl <= bot_max) return;
        if (top_max >= 9u && sl >= 9u && sl <= top_max) return;
        if (!pumped && sl >= ACTIVE_START_LINE && sl <= 190u) {
            prion_audio_pump();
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

static uint8_t probe_ping(void) {
    uart_rx_flush();
    wait_blank_window(10u);
    tx_frame_hdr(COPROC_CMD_PING, 0u, 0u);
    uint8_t op = 0;
    uint16_t plen = 0;
    coproc_rsp_pong_t pong;
    if (!rx_frame(&op, (uint8_t *)&pong, sizeof(pong), &plen, 180u)) return 0;
    if (op != COPROC_RSP_PONG || plen < sizeof(pong)) return 0;
    if (pong.arena_cap > 262144UL || pong.max_fb_pixels > 65535u) return 0;
    g_coproc_info.capabilities  = pong.capabilities;
    g_coproc_info.arena_cap     = pong.arena_cap;
    g_coproc_info.max_fb_pixels = pong.max_fb_pixels;
    g_coproc_info.has_vm        = (pong.capabilities & COPROC_CAP_BYTECODE_VM) ? 1u : 0u;
    g_coproc_info.has_umx       = (pong.capabilities & COPROC_CAP_UMX_BRIDGE) ? 1u : 0u;
    g_coproc_info.has_ccc_delta = (pong.reserved & COPROC_EXT_CAP_CCC_DELTA) ? 1u : 0u;
    return 1;
}

#define UN_DELIM   0x7Eu
#define UN_ESCAPE  0x7Du
#define UN_EXIT    0x03u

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
    spin_wait(560u); /* ~45 ms settle (matches UNOS & UzeDoom Build 13) */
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

/* Exact UNOS/UzeDoom Build 13 pure non-AT binary PA7 entry (zero AT commands!):
 * Open-drain PA7 high >=120 ms -> pulse low ~45 ms -> ESP low/high ACK (up to 1.5s) ->
 * assert PA7 low (READY) -> consume 0x7E-framed UN_ENTERED (0x80,'U','N') (up to 2.0s).
 * Leaves PA7 held LOW (READY) on success, identical to UNOS & UzeDoom! */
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
    /* Wait up to ~2.0 s for 0x7E-framed UN_ENTERED */
    for (uint8_t outer = 0u; outer < 8u; outer++) {
        for (uint16_t sp = 60000u; sp--; ) {
            for (uint8_t j = 0u; j < 20u; j++) {
                if (UCSR0A & _BV(RXC0)) {
                    uint8_t b = UDR0;
                    if (b == UN_DELIM) { if (st == 4u) return 1u; st = 1u; }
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

/* Enter pure non-AT PA7 binary session + probe 0xA5 mux @ 9600 (matches UNOS & UzeDoom Build 13). */
static uint8_t enter_pa7_and_ping(uint8_t max_attempts, uint8_t allow_reset) {
    uart_init_9600();
    uint8_t pa7_ok = 0u;
    for (uint8_t attempt = 0u; attempt < max_attempts && !pa7_ok; attempt++) {
        if (allow_reset && (attempt == 2u || attempt == 4u)) {
            /* Open-drain PD3 cold reset if ESP was stuck at a fast baud from a prior session */
            pa7_release();
            pd3_low();
            spin_wait(400u);
            pd3_release();
            spin_wait(32000u); /* ~2.45 s for ESP-AT + WiFi boot */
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

/* Drain the 0x7E-framed UN_EXIT reply (0x83) while keeping PA7 LOW (READY!)
 * so the ESP8266 flushes the reply and executes un_exit() cleanly back to AT idle! */
static void exit_pa7_cleanly(void) {
    tx_frame_hdr(COPROC_CMD_EXIT, COPROC_FLAG_NO_ACK, 0u);
    tx_flush();
    spin_wait(120u);
    pa7_low();
    uint8_t ex[1] = { UN_EXIT };
    send_7e_frame(ex, 1u);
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
    spin_wait(120u);
    pa7_release();
    spin_wait(120u);
    uart_rx_flush();
}

/* Standalone AT+COPROC arena allocation: request tightest fit for PRION_VM_ARENA_REQ
 * (~21.5 KiB) FIRST so maximum ESP8266 DRAM heap remains free for fb_pixels + tx_scratch!
 * Also tries direct AT+COPROC if AT is silent (required for offline WASM web emulator). */
static uint8_t try_enter_at_coproc(uint8_t *boot_bm_out) {
    /* One-shot binary open with 3 ms UART BREAK + SHORT_ACK + best-fit 16..24 KiB arena */
    *boot_bm_out = 0u;
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(0UL, 185u, 0u, 16u, 24u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) return 0u;
    g_coproc_info.arena_cap = pong.arena_cap;
    g_coproc_info.capabilities = pong.capabilities;
    g_coproc_info.max_fb_pixels = pong.max_fb_pixels;
    return 1u;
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

/* Safe step-up baud negotiation: boot -> 447K -> 895K -> 1.79M -> 3.58M (exact UzeDoom Build 13). */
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
        uint32_t prev_b = (cur_mode == 0u) ? ((boot_bm == 0u) ? 9600UL : 115200UL)
                                           : pgm_read_dword(&kModeBauds[cur_mode]);
        send_set_baud(prev_b);
        uart_init_by_mode(cur_mode, boot_bm);
        uart_rx_flush();
        if (probe_ping()) break;
        g_coproc_info.init_err = 2u;
        return 0u;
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
    g_coproc_info.has_vm = 0;
    g_coproc_info.has_ccc_delta = 0;
    g_coproc_info.has_umx = 0;
    g_coproc_info.zero_latency = 0;
    g_coproc_info.esp_fast = 1;
    g_coproc_info.vm_kick_line = 80u;
    g_coproc_info.fb_band_h = VIEW_H;
    g_coproc_info.init_err = 0;
    g_coproc_info.capabilities = 0;
    g_coproc_info.arena_cap = 0;
    g_coproc_info.max_fb_pixels = 0;
    g_coproc_info.err_count = 0;

    /* Open-drain ONLY on PA7 (GPIO0) & PD3 (ESP RST); never drive 5V high! */
    pa7_release();
    pd3_release();

    /* Pause video scanout AND disable ISR UART catcher during boot init so polling
     * matches UNOS & UzeDoom Build 13 1:1 with zero ISR byte stealing or timing skew! */
    uint8_t prev_vid = g_video_spi_enable;
    g_video_spi_enable = 0u;
    g_uart_isr_catch_en = 0u;
    spin_wait(120u);

    uint8_t boot_bm = 0u; /* 0=9600, 1=115200 */
    uint8_t ok = 0u;

    /* Stage 1: Pure non-AT PA7 binary entry (100% identical to UNOS & UzeDoom Build 13,
     * including open-drain PD3 cold reset recovery on attempts 2 & 4!) */
    if (enter_pa7_and_ping(6u, 1u)) {
        ok = 1u;
        boot_bm = 0u;
        /* UzePrion VM needs 24 KiB arena; if PA7 online arena is smaller (12 KiB on ESP8266),
         * cleanly exit PA7 (draining UN_EXIT with PA7 LOW!) and upgrade via AT+COPROC! */
        if (g_coproc_info.arena_cap < PRION_VM_ARENA_REQ) {
            uint32_t pa7_arena = g_coproc_info.arena_cap;
            exit_pa7_cleanly();

            uint8_t at_bm = 0u;
            if (try_enter_at_coproc(&at_bm) && (probe_ping() || probe_ping()) &&
                g_coproc_info.arena_cap >= pa7_arena) {
                g_coproc_info.pa7_mux = 0u;
                boot_bm = at_bm;
            } else {
                ok = enter_pa7_and_ping(4u, 1u);
                boot_bm = 0u;
            }
        }
    } else if (try_enter_at_coproc(&boot_bm) && (probe_ping() || probe_ping())) {
        /* Fallback for WASM web emulator or ESP-AT setups without PA7 wired */
        g_coproc_info.pa7_mux = 0u;
        ok = 1u;
    }

    if (ok) {
        /* Re-enable blank-line HSYNC UART RX catcher BEFORE stepping up to 447K..3.58M
         * so the HSYNC sync pulse never overruns high-baud PONG frames! */
        uart_rx_flush();
        g_uart_isr_catch_en = 1u;
        if (!negotiate_coproc_baud(boot_bm, 4u)) {
            /* If high-speed step-up stranded a real PCB TX divider, cold-reset directly
             * into UNOS-proven 447,443 bps (-0.11% err) mode! */
            g_uart_isr_catch_en = 0u;
            pa7_release();
            pd3_low();
            spin_wait(400u);
            pd3_release();
            spin_wait(32000u);
            if (enter_pa7_and_ping(4u, 0u)) {
                if (g_coproc_info.arena_cap < PRION_VM_ARENA_REQ) {
                    exit_pa7_cleanly();
                    uint8_t at_bm = 0u;
                    if (try_enter_at_coproc(&at_bm) && (probe_ping() || probe_ping())) {
                        g_coproc_info.pa7_mux = 0u;
                        uart_rx_flush();
                        g_uart_isr_catch_en = 1u;
                        ok = negotiate_coproc_baud(at_bm, 1u);
                    } else {
                        ok = enter_pa7_and_ping(4u, 0u);
                        uart_rx_flush();
                        g_uart_isr_catch_en = 1u;
                        if (ok) ok = negotiate_coproc_baud(0u, 1u);
                    }
                } else {
                    uart_rx_flush();
                    g_uart_isr_catch_en = 1u;
                    ok = negotiate_coproc_baud(0u, 1u);
                }
            } else {
                ok = 0u;
            }
        }
    }

    if (!ok && !g_coproc_info.init_err) g_coproc_info.init_err = 1u;
    uart_rx_flush();
    g_uart_isr_catch_en = 1u;
    g_video_spi_enable = prev_vid;
    return ok;
}

static uint8_t upload_slot_pgm(uint8_t slot_id, uint8_t buf_type,
                               const uint8_t *pgm_src, uint16_t init_bytes,
                               uint16_t total_bytes) {
    uint16_t off = 0;
    while (off < init_bytes) {
        uint16_t chunk = (uint16_t)(init_bytes - off);
        if (chunk > 512u) chunk = 512u;
        coproc_cmd_arena_load_t h;
        h.slot_id     = slot_id;
        h.buf_type    = buf_type;
        h.byte_offset = off;
        h.total_bytes = total_bytes;

        wait_blank_window(16u);
        tx_frame_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(h) + chunk));
        const uint8_t *hp = (const uint8_t *)&h;
        for (uint8_t i = 0; i < sizeof(h); i++) tx_u8(hp[i]);
        for (uint16_t i = 0; i < chunk; i++) tx_u8(pgm_read_byte(pgm_src + off + i));

        uint8_t op = 0; uint16_t plen = 0;
        if (!rx_frame(&op, 0, 0, &plen, 80u) || op != COPROC_RSP_ACK) return 0;
        off = (uint16_t)(off + chunk);
        prion_audio_pump();
    }
    return 1;
}

uint8_t coproc_link_load_vm(void) {
    if (!g_coproc_info.ready || !g_coproc_info.has_vm) { g_coproc_info.init_err = 3u; return 0; }
    uint8_t prev_vid = g_video_spi_enable;
    g_video_spi_enable = 0u; /* zero active-video DOR0 during bulk VM upload; keep HSYNC RX catcher ON! */
    g_uart_isr_catch_en = 1u;
    uart_rx_flush();
    uint8_t op = 0; uint16_t plen = 0;
    uint8_t ok = 0u;

    tx_frame_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    if (!rx_frame(&op, 0, 0, &plen, 80u) || op != COPROC_RSP_ACK) { g_coproc_info.init_err = 4u; goto done; }

    /* Pre-allocate the coprocessor's 2048 B tx_scratch ONCE using a tiny 4x4 4bpp FB,
     * then shrink fb_pixels to 2x1 (1 B) before probing band heights so FB_CONFIG
     * never fails due to stale fb_pixels or leaves 0 B for FB_READ_LINES RLE! */
    {
        coproc_cmd_fb_config_t fb;
        uint8_t *fp = (uint8_t *)&fb;
        for (uint8_t i = 0; i < sizeof(fb); i++) fp[i] = 0;
        fb.width = 4u; fb.height = 4u;
        fb.out_fmt = COPROC_FMT_4BPP;
        fb.flags   = COPROC_FB_FLAG_PACKED_4BPP;
        tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(fb));
        for (uint8_t i = 0; i < sizeof(fb); i++) tx_u8(fp[i]);
        if (rx_frame(&op, 0, 0, &plen, 80u) && op == COPROC_RSP_ACK) {
            coproc_cmd_fb_read_lines_t rq;
            rq.start_line = 0u; rq.line_count = 4u;
            rq.pack_mode = COPROC_FB_PACK_RLE; rq.reserved = COPROC_FB_READ_CAP256(1u);
            tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(rq));
            const uint8_t *rp = (const uint8_t *)&rq;
            for (uint8_t i = 0; i < sizeof(rq); i++) tx_u8(rp[i]);
            (void)rx_frame(&op, 0, 0, &plen, 80u);
            fb.width = 2u; fb.height = 1u;
            tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(fb));
            for (uint8_t i = 0; i < sizeof(fb); i++) tx_u8(fp[i]);
            (void)rx_frame(&op, 0, 0, &plen, 80u);
        }
    }

    /* Adaptive crisp 16-color PACKED_4BPP FB probe (80 B/line!):
     *   160x64 (5.0K, 1-band EVERYWHERE including real ESP8266 29.6K!) -> 160x32 (2.5K, 2-band) -> 160x24. */
#ifdef PRION_FORCE_BAND_H
    static const uint8_t kBandH[3] = { PRION_FORCE_BAND_H, 32u, 24u };
#else
    static const uint8_t kBandH[3] = { VIEW_H, 32u, 24u };
#endif
    uint8_t fb_ok = 0u;
    for (uint8_t bi = 0u; bi < 3u && !fb_ok; bi++) {
        coproc_cmd_fb_config_t fb;
        uint8_t *fp = (uint8_t *)&fb;
        for (uint8_t i = 0; i < sizeof(fb); i++) fp[i] = 0;
        fb.width       = VIEW_W;
        fb.height      = kBandH[bi];
        fb.out_fmt     = COPROC_FMT_4BPP;
        fb.clear_color = 0x00u;
        fb.flags       = COPROC_FB_FLAG_PACKED_4BPP;

        tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(fb));
        for (uint8_t i = 0; i < sizeof(fb); i++) tx_u8(fp[i]);
        if (!rx_frame(&op, 0, 0, &plen, 80u) || op != COPROC_RSP_ACK) continue;

        /* Verify RLE read fits alongside fb_pixels + tx_scratch (needs 240 B line_buf!) */
        coproc_cmd_fb_read_lines_t rq;
        rq.start_line = 0u; rq.line_count = 4u;
        rq.pack_mode = COPROC_FB_PACK_RLE; rq.reserved = COPROC_FB_READ_CAP256(1u);
        tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(rq));
        const uint8_t *rp = (const uint8_t *)&rq;
        for (uint8_t i = 0; i < sizeof(rq); i++) tx_u8(rp[i]);
        if (rx_frame(&op, 0, 0, &plen, 80u) && op == COPROC_RSP_FB_LINES) {
            g_coproc_info.fb_band_h = kBandH[bi];
            fb_ok = 1u;
        } else {
            /* Shrink stale fb_pixels to 1 B before probing next smaller band! */
            fb.width = 2u; fb.height = 1u;
            tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(fb));
            for (uint8_t i = 0; i < sizeof(fb); i++) tx_u8(fp[i]);
            (void)rx_frame(&op, 0, 0, &plen, 80u);
        }
    }
    if (!fb_ok) { g_coproc_info.init_err = 5u; goto done; }

    /* Upload VM_CODE and initialized prefix of VM_DATA (tail auto-zeroed by arena!) */
    if (!upload_slot_pgm(UCP_SLOT_VM_CODE, COPROC_BUF_VM_CODE,
                         prion_vm_code, PRION_VM_CODE_BYTES, PRION_VM_CODE_BYTES)) { g_coproc_info.init_err = 6u; goto done; }
    if (!upload_slot_pgm(UCP_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                         prion_vm_data_init, PRION_VM_DATA_INIT_BYTES, PRION_VM_DATA_BYTES)) { g_coproc_info.init_err = 7u; goto done; }

    /* Configure VM entry point & stack top */
    coproc_cmd_vm_config_t vc;
    memset(&vc, 0, sizeof(vc));
    vc.code_slot = UCP_SLOT_VM_CODE;
    vc.data_slot = UCP_SLOT_VM_DATA;
    vc.entry_pc  = PRION_VM_ENTRY_MAIN;
    vc.stack_top = PRION_VM_STACK_TOP;

    tx_frame_hdr(COPROC_CMD_VM_CONFIG, 0u, sizeof(vc));
    const uint8_t *vp = (const uint8_t *)&vc;
    for (uint8_t i = 0; i < sizeof(vc); i++) tx_u8(vp[i]);
    if (!rx_frame(&op, 0, 0, &plen, 80u) || op != COPROC_RSP_ACK) { g_coproc_info.init_err = 8u; goto done; }
    ok = 1u;
done:
    uart_rx_flush();
    g_uart_isr_catch_en = 1u;
    g_video_spi_enable = prev_vid;
    return ok;
}

static uint8_t  g_vm_measure_lat = 0;
static uint16_t g_vm_sl0 = 0;

void coproc_link_vm_step_begin(const PrionVmIn *in, uint8_t reset_pc) {
    if (!g_coproc_info.ready) return;
    g_vm_measure_lat = 0u;
    if (g_video_spi_enable) {
        if (g_coproc_info.zero_latency) {
            /* Web emulator (browser_uart.inc) replies with 0-cycle ESP latency:
             * execute inside blanking so COPROC_RSP_VM_RESULT never hits active video! */
            wait_blank_window(12u);
        } else {
            /* Real ESP8266 (80/160 MHz) / native CUzeBoxEX: kick at auto-calibrated
             * active-video scanline so COPROC_RSP_VM_RESULT lands inside VBLANK (210..261)! */
            uint16_t k0 = g_coproc_info.vm_kick_line;
            if (in->flags > 0u) {
                /* Secondary render-only band finishes faster than band 0: shift kick later */
                k0 = (uint16_t)(k0 + 20u);
                if (k0 > 192u) k0 = 192u;
            }
            uint16_t k1 = (uint16_t)(k0 + 6u);
            if (k1 > 204u) k1 = 204u;
            for (;;) {
                uint16_t sl = read_scanline_atomic();
                if (sl >= k0 && sl <= k1) break;
            }
        }
    }
    coproc_cmd_vm_step_t st;
    st.fuel_limit = 65535u;
    st.in_offset  = PRION_VM_IN_OFF;
    st.in_bytes   = (uint16_t)sizeof(PrionVmIn);
    st.out_offset = PRION_VM_OUT_OFF;
    st.out_bytes  = (uint16_t)sizeof(PrionVmOut);
    st.reset_pc   = reset_pc ? 1u : 0u;
    st.reserved   = 0u;

    tx_frame_hdr(COPROC_CMD_VM_STEP, 0u, (uint16_t)(sizeof(st) + st.in_bytes));
    const uint8_t *sp = (const uint8_t *)&st;
    for (uint8_t i = 0; i < sizeof(st); i++) tx_u8(sp[i]);
    const uint8_t *ip = (const uint8_t *)in;
    for (uint8_t i = 0; i < sizeof(PrionVmIn); i++) tx_u8(ip[i]);
}

uint8_t coproc_link_vm_step_wait(PrionVmOut *out) {
    if (!g_coproc_info.ready) return 0;
    uint16_t cont_fuel = 14000u;
    for (uint8_t iter = 0; iter < 160u; iter++) {
        uint8_t rbuf[sizeof(coproc_rsp_vm_result_t) + sizeof(PrionVmOut)];
        uint8_t op = 0; uint16_t plen = 0;
        if (!rx_frame(&op, rbuf, sizeof(rbuf), &plen, 120u) ||
            op != COPROC_RSP_VM_RESULT || plen < sizeof(coproc_rsp_vm_result_t)) {
            g_coproc_info.err_count++;
            g_vm_measure_lat = 0u;
            return 0;
        }
        if (g_vm_measure_lat) {
            uint16_t sl1 = read_scanline_atomic();
            uint16_t dt = (sl1 >= g_vm_sl0) ? (uint16_t)(sl1 - g_vm_sl0)
                                            : (uint16_t)(TOTAL_LINES - g_vm_sl0 + sl1);
            /* 8k VM steps take ~2 lines in WASM web emu, ~18-30 on 160MHz ESP/CUzeBox, ~58 on 80MHz ESP */
            if (dt <= 6u) {
                g_coproc_info.zero_latency = 1u;
                g_coproc_info.esp_fast = 1u;
                cont_fuel = 65535u;
            } else {
                g_coproc_info.zero_latency = 0u;
                g_coproc_info.esp_fast = (dt <= 30u) ? 1u : 0u;
                cont_fuel = g_coproc_info.esp_fast ? 18000u : 6000u;
                /* 160 MHz steady-state 160x64 VM_STEP takes ~170 lines -> kick at sl 38 so
                 * VM_RESULT lands right at VBLANK (sl 210), then self-tuner fine-locks +/-2 lines! */
                uint16_t est = (uint16_t)(dt * 6u);
                uint16_t kl  = (est >= 198u) ? 12u : (uint16_t)(210u - est);
                if (kl < 12u) kl = 12u;
                if (kl > 186u) kl = 186u;
                g_coproc_info.vm_kick_line = (uint8_t)kl;
            }
            g_vm_measure_lat = 0u;
        }
        const coproc_rsp_vm_result_t *res = (const coproc_rsp_vm_result_t *)rbuf;
        if (res->status == COPROC_VM_STATUS_YIELDED) {
            if (out && plen >= sizeof(coproc_rsp_vm_result_t) + sizeof(PrionVmOut)) {
                const uint8_t *src = rbuf + sizeof(coproc_rsp_vm_result_t);
                uint8_t *dst = (uint8_t *)out;
                for (uint8_t i = 0; i < sizeof(PrionVmOut); i++) dst[i] = src[i];
            }
            /* Self-tune vm_kick_line so steady-state VM_STEP lands right on VBLANK (sl 210..213)! */
            if (!g_coproc_info.zero_latency && g_video_spi_enable && iter == 0u) {
                uint16_t sld = read_scanline_atomic();
                if (sld > 213u && sld < 260u && g_coproc_info.vm_kick_line > 12u) {
                    uint8_t step = (sld > 224u) ? 4u : 2u;
                    g_coproc_info.vm_kick_line = (g_coproc_info.vm_kick_line > (uint8_t)(12u + step))
                                               ? (uint8_t)(g_coproc_info.vm_kick_line - step) : 12u;
                } else if (sld < 45u && g_coproc_info.vm_kick_line > 12u) {
                    /* Spilled past 261 into next frame top blanking: pull kick much earlier! */
                    g_coproc_info.vm_kick_line = (g_coproc_info.vm_kick_line > 20u)
                                               ? (uint8_t)(g_coproc_info.vm_kick_line - 8u) : 12u;
                } else if (sld >= ACTIVE_START_LINE && sld < 208u && g_coproc_info.vm_kick_line < 186u) {
                    g_coproc_info.vm_kick_line = (uint8_t)(g_coproc_info.vm_kick_line + 4u);
                }
            }
            return 1;
        }
        if (res->status != COPROC_VM_STATUS_NO_FUEL) {
            g_coproc_info.err_count++;
            return 0;
        }
        /* Continuation slice (init_world): adapts fuel to WASM / 160MHz / 80MHz ESP8266 */
        prion_audio_pump();
        coproc_cmd_vm_step_t st;
        st.fuel_limit = g_coproc_info.zero_latency ? 65535u : cont_fuel;
        st.in_offset  = PRION_VM_IN_OFF;
        st.in_bytes   = 0u;
        st.out_offset = PRION_VM_OUT_OFF;
        st.out_bytes  = (uint16_t)sizeof(PrionVmOut);
        st.reset_pc   = 0u;
        st.reserved   = 0u;
        wait_blank_window(g_coproc_info.zero_latency ? 12u : 46u);
        tx_frame_hdr(COPROC_CMD_VM_STEP, 0u, (uint16_t)sizeof(st));
        const uint8_t *sp = (const uint8_t *)&st;
        for (uint8_t i = 0; i < sizeof(st); i++) tx_u8(sp[i]);
    }
    return 0;
}

uint8_t coproc_link_vm_step(const PrionVmIn *in, PrionVmOut *out, uint8_t reset_pc) {
    /* Synchronous init/reset step: 6k-fuel calibration slice fits 52-line VBLANK on 80 & 160 MHz ESP */
    uart_rx_flush();
    coproc_cmd_vm_step_t st;
    st.fuel_limit = 6000u;
    st.in_offset  = PRION_VM_IN_OFF;
    st.in_bytes   = (uint16_t)sizeof(PrionVmIn);
    st.out_offset = PRION_VM_OUT_OFF;
    st.out_bytes  = (uint16_t)sizeof(PrionVmOut);
    st.reset_pc   = reset_pc ? 1u : 0u;
    st.reserved   = 0u;
    wait_blank_window(46u);
    g_vm_sl0 = read_scanline_atomic();
    g_vm_measure_lat = 1u;
    tx_frame_hdr(COPROC_CMD_VM_STEP, 0u, (uint16_t)(sizeof(st) + st.in_bytes));
    const uint8_t *sp = (const uint8_t *)&st;
    for (uint8_t i = 0; i < sizeof(st); i++) tx_u8(sp[i]);
    const uint8_t *ip = (const uint8_t *)in;
    for (uint8_t i = 0; i < sizeof(PrionVmIn); i++) tx_u8(ip[i]);
    return coproc_link_vm_step_wait(out);
}

/* Stream crisp 16-color PACKED_4BPP scanlines via COPROC_FB_PACK_RLE (0 B fb_prev!).
 * Uses adaptive CAP256(1..3) bursts (up to 768 B/window, 1,536 B/NTSC frame!) with
 * pre-blanking RLE pipelining and direct-to-SPI-RAM decode for max 16-color FPS. */
uint8_t coproc_link_stream_4bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                    uint16_t src_y0, uint8_t line_count) {
    if (!g_coproc_info.ready) return 0;
    uint8_t y = 0u;

    while (y < line_count) {
        uint8_t rem = (uint8_t)(line_count - y);
        uint8_t cap_flag = COPROC_FB_READ_CAP256(1u);
        uint8_t max_lines = rem;
        if (g_coproc_info.turbo_358) {
            uint8_t pumped = 0u;
            uint8_t zl = g_coproc_info.zero_latency;
            uint8_t ef = g_coproc_info.esp_fast;
            for (;;) {
                uint16_t sl = read_scanline_atomic();
                uint16_t avail = 0u;
                if (sl >= VBLANK_LINE && sl < 260u) avail = (uint16_t)(260u - sl);
                else if (sl >= 9u && sl < 47u)      avail = (uint16_t)(47u - sl);
                if (zl) {
                    /* Web Emulator (0-cycle ESP encode): 512 B fits BOTH blanking windows cleanly! */
                    if (avail >= 24u)      { cap_flag = COPROC_FB_READ_CAP256(2u); max_lines = rem; break; }
                    else if (avail >= 13u) { cap_flag = COPROC_FB_READ_CAP256(1u); max_lines = rem; break; }
                } else if (ef) {
                    /* 160 MHz ESP8266 / CUzeBoxEX: 512 B bottom VBLANK + 512 B top blanking -> 20-30 FPS! */
                    if (sl >= 202u && sl <= 205u) {
                        cap_flag = COPROC_FB_READ_CAP256(2u); max_lines = 40u; break;
                    } else if (sl >= 2u && sl <= 5u) {
                        cap_flag = COPROC_FB_READ_CAP256(2u); max_lines = 36u; break;
                    } else if (avail >= 27u) {
                        cap_flag = COPROC_FB_READ_CAP256(2u); max_lines = 36u; break;
                    } else if (avail >= 16u) {
                        cap_flag = COPROC_FB_READ_CAP256(1u); max_lines = 24u; break;
                    }
                } else {
                    /* 80 MHz physical ESP8266: conservative safe blanking windows */
                    if (avail >= 44u)      { cap_flag = COPROC_FB_READ_CAP256(2u); max_lines = 24u; break; }
                    else if (avail >= 22u) { cap_flag = COPROC_FB_READ_CAP256(1u); max_lines = 16u; break; }
                }
                if (!pumped && sl >= ACTIVE_START_LINE && sl <= 190u) {
                    prion_audio_pump();
                    pumped = 1u;
                }
            }
        } else {
            uint8_t min_lines = (g_coproc_info.baud_mode == 3u) ? 28u : 42u;
            wait_blank_window(min_lines);
            max_lines = 16u;
        }

        coproc_cmd_fb_read_lines_t req;
        req.start_line = (uint16_t)(src_y0 + y);
        req.line_count = (rem > max_lines) ? max_lines : rem;
        req.pack_mode  = COPROC_FB_PACK_RLE;
        req.reserved   = cap_flag; /* <=768 B fits g_shared_scratch[784]! */

        tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(req));
        const uint8_t *rp = (const uint8_t *)&req;
        for (uint8_t i = 0; i < sizeof(req); i++) tx_u8(rp[i]);

        uint8_t op = 0; uint16_t plen = 0;
        if (!rx_frame(&op, g_shared_scratch, sizeof(g_shared_scratch), &plen, 60u) ||
            op != COPROC_RSP_FB_LINES || plen < sizeof(coproc_rsp_fb_lines_t)) {
            g_coproc_info.err_count++;
            return 0;
        }
        const coproc_rsp_fb_lines_t *rsp = (const coproc_rsp_fb_lines_t *)g_shared_scratch;
        uint8_t got = (uint8_t)rsp->line_count;
        if (got == 0u) { g_coproc_info.err_count++; return 0; }
        if (got > rem) got = rem;

        /* Fast direct-to-SPI-RAM RLE decode: keeps sequential CS open across consecutive
         * scanlines while safely inside blanking (cuts SPI write overhead ~2x!). */
        uint16_t pos = (uint16_t)sizeof(coproc_rsp_fb_lines_t);
        uint8_t spi_open = 0u;
        for (uint8_t li = 0u; li < got; li++) {
            if (spi_open) {
                uint16_t sl = read_scanline_atomic();
                if (sl >= 46u && sl < VBLANK_LINE) {
                    spiram_seq_end();
                    spi_open = 0u;
                }
            }
            if (!spi_open) {
                spiram_wait_main_safe();
                spiram_seq_write_begin(dst_fb_base + (uint32_t)(dst_y0 + y + li) * ROW_BYTES);
                spi_open = 1u;
            }
            uint8_t rem_x = ROW_BYTES;
            while (pos < plen) {
                uint8_t tok = g_shared_scratch[pos++];
                if (tok == COPROC_RLE_EOL) break;
                if (tok & 0x80u) {
                    uint8_t cnt = (uint8_t)(tok & 0x7Fu);
                    if (pos >= plen) break;
                    uint8_t val = g_shared_scratch[pos++];
                    if (cnt > rem_x) cnt = rem_x;
                    rem_x = (uint8_t)(rem_x - cnt);
                    if (cnt) {
                        SPDR = val;
                        while (--cnt) {
                            while (!(SPSR & (1 << SPIF))) { }
                            SPDR = val;
                        }
                        while (!(SPSR & (1 << SPIF))) { }
                    }
                } else {
                    uint8_t cnt = tok;
                    uint16_t avail_b = (uint16_t)(plen - pos);
                    if (cnt > avail_b) cnt = (uint8_t)avail_b;
                    uint8_t w = (cnt > rem_x) ? rem_x : cnt;
                    uint8_t skip = (uint8_t)(cnt - w);
                    rem_x = (uint8_t)(rem_x - w);
                    if (w) {
                        SPDR = g_shared_scratch[pos++];
                        while (--w) {
                            uint8_t v = g_shared_scratch[pos++];
                            while (!(SPSR & (1 << SPIF))) { }
                            SPDR = v;
                        }
                        while (!(SPSR & (1 << SPIF))) { }
                    }
                    pos = (uint16_t)(pos + skip);
                }
            }
            while (rem_x--) spiram_write_byte_fast(0u);
        }
        if (spi_open) spiram_seq_end();
        y = (uint8_t)(y + got);
    }
    return 1u;
}

uint8_t coproc_link_umx_io(uint8_t op, uint8_t stream_id, uint8_t arg0,
                           const void *tx_data, uint16_t tx_len,
                           coproc_rsp_umx_io_t *rsp_out,
                           uint8_t *rx_buf, uint16_t rx_cap, uint16_t *rx_len) {
    if (!g_coproc_info.ready || !g_coproc_info.has_umx) return 0;

    coproc_cmd_umx_io_t cmd;
    cmd.op        = op;
    cmd.stream_id = stream_id;
    cmd.arg0      = arg0;
    cmd.reserved  = 0u;

    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_UMX_IO, 0u, (uint16_t)(sizeof(cmd) + tx_len));
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0; i < sizeof(cmd); i++) tx_u8(cp[i]);
    const uint8_t *dp = (const uint8_t *)tx_data;
    for (uint16_t i = 0; i < tx_len; i++) tx_u8(dp[i]);

    /* Receive response into g_shared_scratch (safe because not in CCC delta) */
    uint8_t rop = 0; uint16_t plen = 0;
    if (!rx_frame(&rop, g_shared_scratch, sizeof(g_shared_scratch), &plen, 60u)) return 0;
    if (rop != COPROC_RSP_UMX_IO || plen < sizeof(coproc_rsp_umx_io_t)) return 0;
    if (rsp_out) {
        uint8_t *dst = (uint8_t *)rsp_out;
        for (uint8_t i = 0; i < sizeof(coproc_rsp_umx_io_t); i++) dst[i] = g_shared_scratch[i];
    }
    uint16_t dlen = (uint16_t)(plen - sizeof(coproc_rsp_umx_io_t));
    if (rx_buf && dlen) {
        uint16_t n = (dlen > rx_cap) ? rx_cap : dlen;
        for (uint16_t i = 0; i < n; i++) rx_buf[i] = g_shared_scratch[sizeof(coproc_rsp_umx_io_t) + i];
    }
    if (rx_len) *rx_len = dlen;
    return 1;
}
#else
uint8_t coproc_link_init(void) { return 0; }
uint8_t coproc_link_load_vm(void) { return 0; }
uint8_t coproc_link_vm_step(const PrionVmIn *in, PrionVmOut *out, uint8_t r) { (void)in; (void)out; (void)r; return 0; }
void coproc_link_vm_step_begin(const PrionVmIn *in, uint8_t r) { (void)in; (void)r; }
uint8_t coproc_link_vm_step_wait(PrionVmOut *out) { (void)out; return 0; }
uint8_t coproc_link_stream_4bpp_rle(uint32_t d, uint8_t dy, uint16_t sy, uint8_t lc) { (void)d; (void)dy; (void)sy; (void)lc; return 0; }
uint8_t coproc_link_umx_io(uint8_t o, uint8_t s, uint8_t a, const void *t, uint16_t tl, coproc_rsp_umx_io_t *r, uint8_t *rb, uint16_t rc, uint16_t *rl) {
    (void)o; (void)s; (void)a; (void)t; (void)tl; (void)r; (void)rb; (void)rc; (void)rl; return 0;
}
void coproc_link_uart_pump(void) { }
#endif
