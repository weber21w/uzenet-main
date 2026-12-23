/*
 * ag_coproc.c - High-speed ATmega644 <-> ESP8266 Coprocessor transport + CCC
 *               frame streamer for ArduGolf Coprocessor Edition.
 *
 * Supports BOTH standalone AT+COPROC=1,0 (1.79 / 3.58 Mbaud) and online
 * idle-boundary 0x7E/0xA5 muxing inside an active PA7 UzeNet v4 session.
 */
#include "ag_coproc.h"
#include "ag_textures.h"
#include "ag_sd_pack.h"
#include "spiram.h"
#include "ag_audio.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#endif

AgCoprocInfo g_coproc_info;

volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[16];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;

uint8_t g_shared_scratch[3u * ROW_BYTES + 16u]; /* 592 B */
#define g_ccc_row_tmp g_shared_scratch

#ifdef __AVR__
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

static uint8_t  g_seq = 1u;
static uint8_t  g_draw_buf[160];
static uint8_t  g_draw_len = 0u;
static uint8_t  g_draw_err = 0u;

void ag_coproc_uart_pump(void) {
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

void ag_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx) {
    /* Hold PD1 (AVR TX) idle-high before disabling USART0 so ESP never sees a break. */
    PORTD |= (1 << PD1);
    DDRD  |= (1 << PD1);
    UCSR0B = 0u;
    while (UCSR0A & (1 << RXC0)) { uint8_t d = UDR0; (void)d; }
    cli();
    g_uart_isr_qh = 0u;
    g_uart_isr_qt = 0u;
    sei();
    UCSR0A = (1 << U2X0);
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
    if (enable_rxtx) UCSR0B = (1 << RXEN0) | (1 << TXEN0);
}

void ag_uart_rx_flush(void) {
    cli();
    g_uart_isr_qh = 0u;
    g_uart_isr_qt = 0u;
    while (UCSR0A & (1 << RXC0)) { uint8_t d = UDR0; (void)d; }
    sei();
}

void ag_uart_tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

int16_t ag_uart_rx_pop(void) {
    ag_coproc_uart_pump();
    uint8_t qt = g_uart_isr_qt;
    if (qt == g_uart_isr_qh) return -1;
    uint8_t b = g_uart_isr_q[qt & 15u];
    g_uart_isr_qt = (uint8_t)(qt + 1u);
    return (int16_t)b;
}

uint8_t ag_uart_rx_count(void) {
    ag_coproc_uart_pump();
    return (uint8_t)(g_uart_isr_qh - g_uart_isr_qt);
}

static void tx_pstr(const char *ps) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0') ag_uart_tx_u8((uint8_t)c);
}

static inline uint8_t rx_u8_try(uint8_t *out) {
    uint8_t qt = g_uart_isr_qt;
    if (qt != g_uart_isr_qh) {
        *out = g_uart_isr_q[qt & 15u];
        g_uart_isr_qt = (uint8_t)(qt + 1u);
        return 1u;
    }
    if (UCSR0A & (1 << RXC0)) {
        cli();
        uint8_t qh = g_uart_isr_qh;
        uint8_t b = (qt == qh) ? UDR0 : 0u;
        sei();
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

static uint8_t rx_u8_timeout(uint8_t *out, uint16_t timeout_ms) {
    while (timeout_ms--) {
        uint16_t inner = 3200u;
        while (inner--) {
            if (rx_u8_try(out)) return 1u;
        }
    }
    return 0u;
}

static uint8_t rx_u8_fast(uint8_t *out, uint16_t iters) {
    while (iters--) {
        if (rx_u8_try(out)) return 1u;
    }
    return 0u;
}

static uint8_t wait_for_ok(uint16_t timeout_ms) {
    uint8_t prev = 0u, cur = 0u;
    while (timeout_ms--) {
        uint16_t inner = 3200u;
        while (inner--) {
            if (UCSR0A & (1 << RXC0)) {
                cur = UDR0;
                if (prev == 'O' && cur == 'K') return 1u;
                prev = cur;
            }
        }
    }
    return 0u;
}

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
            ag_audio_pump();
            pumped = 1u;
        }
    }
}

static void tx_frame_hdr(uint8_t opcode, uint8_t flags, uint16_t len) {
    ag_uart_tx_u8(COPROC_SYNC_MAGIC);
    ag_uart_tx_u8(opcode);
    ag_uart_tx_u8(g_seq++);
    ag_uart_tx_u8((uint8_t)(flags | COPROC_FLAG_NO_CRC));
    ag_uart_tx_u8((uint8_t)(len & 0xFFu));
    ag_uart_tx_u8((uint8_t)(len >> 8));
}

static uint8_t rx_u8_body(uint8_t *out) {
    if (g_coproc_info.fast_baud) return rx_u8_fast(out, 16000u);
    return rx_u8_timeout(out, 25u);
}

static uint8_t rx_frame(uint8_t *out_op, uint8_t *dst, uint16_t dst_cap,
                        uint16_t *out_len, uint16_t timeout_ms) {
    uint8_t b = 0u;
    for (uint8_t sk = 0; sk < 32u; sk++) {
        if (!rx_u8_timeout(&b, timeout_ms)) return 0u;
        if (b == COPROC_SYNC_MAGIC || b == COPROC_SYNC_SHORT) break;
    }
    if (b != COPROC_SYNC_MAGIC && b != COPROC_SYNC_SHORT) return 0u;

    uint8_t op = 0u, flags = COPROC_FLAG_NO_CRC;
    uint16_t plen = 0u;
    if (b == COPROC_SYNC_SHORT) {
        uint8_t len8 = 0u;
        if (!rx_u8_body(&op) || !rx_u8_body(&len8)) return 0u;
        plen = len8;
    } else {
        uint8_t seq = 0u, lo = 0u, hi = 0u;
        if (!rx_u8_body(&op) || !rx_u8_body(&seq) ||
            !rx_u8_body(&flags) || !rx_u8_body(&lo) ||
            !rx_u8_body(&hi)) return 0u;
        plen = (uint16_t)lo | ((uint16_t)hi << 8);
    }

    for (uint16_t i = 0; i < plen; i++) {
        uint8_t d = 0u;
        if (!rx_u8_body(&d)) return 0u;
        if (dst && i < dst_cap) dst[i] = d;
    }
    if (b == COPROC_SYNC_MAGIC && !(flags & COPROC_FLAG_NO_CRC)) {
        uint8_t crc = 0u;
        (void)rx_u8_body(&crc);
    }
    if (out_op) *out_op = op;
    if (out_len) *out_len = plen;
    return 1u;
}

static uint8_t probe_ping(void) {
    ag_uart_rx_flush();
    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_PING, 0u, 0u);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    coproc_rsp_pong_t pong;
    if (!rx_frame(&op, (uint8_t *)&pong, sizeof(pong), &plen, 80u)) return 0u;
    if (op != COPROC_RSP_PONG || plen < sizeof(pong)) return 0u;
    g_coproc_info.capabilities  = pong.capabilities;
    g_coproc_info.arena_cap     = pong.arena_cap;
    g_coproc_info.max_fb_pixels = pong.max_fb_pixels;
    g_coproc_info.has_ccc_delta = (pong.reserved & COPROC_EXT_CAP_CCC_DELTA) ? 1u : 0u;
    return 1u;
}

static void send_set_baud(uint32_t baud) {
    coproc_cmd_set_baud_t sb;
    sb.baud = baud;
    sb.flags = 0u;
    sb.reserved[0] = sb.reserved[1] = sb.reserved[2] = 0u;
    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_SET_BAUD, 0u, sizeof(sb));
    const uint8_t *p = (const uint8_t *)&sb;
    for (uint8_t i = 0; i < sizeof(sb); i++) ag_uart_tx_u8(p[i]);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    (void)rx_frame(&op, 0, 0, &plen, 120u);
    _delay_ms(12);
}

static uint8_t try_enter_coproc_at(uint16_t ubrr, uint16_t wait_ms) {
    ag_uart_cfg_ubrr(ubrr, 1u);
    ag_uart_rx_flush();
    tx_pstr(PSTR("\r\nAT+COPROC=1,0\r\n"));
    return wait_for_ok(wait_ms);
}

static uint8_t try_escape_and_enter_at(uint16_t ubrr, uint16_t wait_ms) {
    ag_uart_cfg_ubrr(ubrr, 1u);
    ag_uart_rx_flush();
    /* Standard Hayes/ESP-AT +++ escape from saved transparent/translink mode:
     * >=100 ms pre-silence, "+++" with no CRLF, >=1050 ms post-guard silence. */
    _delay_ms(120);
    tx_pstr(PSTR("+++"));
    _delay_ms(1100);
    ag_uart_rx_flush();
    tx_pstr(PSTR("\r\nAT+COPROC=1,0\r\n"));
    return wait_for_ok(wait_ms);
}

uint8_t ag_coproc_init_standalone(void) {
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 0u;
    g_coproc_info.fast_baud = 0u;
    g_coproc_info.err_count = 0u;

    /* Release PA7 high-Z and ESP reset (PD3 high) */
    PORTA &= (uint8_t)~(1 << PA7);
    DDRA  &= (uint8_t)~(1 << PA7);
    DDRD  |= (1 << PD3);
    PORTD |= (1 << PD3);

    g_uart_isr_catch_en = 0u;
    ag_uart_cfg_ubrr(UBRR_115200, 1u);
    _delay_ms(30);

    /* Fast path: standard AT mode at 115200 or 9600 (instant on web/default ESP) */
    uint16_t boot_ubrr = UBRR_115200;
    uint8_t entered = try_enter_coproc_at(UBRR_115200, 120u);
    if (!entered) {
        boot_ubrr = UBRR_9600;
        entered = try_enter_coproc_at(UBRR_9600, 220u);
    }
    /* Fallback: ESP booted into saved UzeNet translink (unvarnished) mode!
     * Escape with "+++" at 9600 first (factory UzeNet default), then 115200. */
    if (!entered) {
        boot_ubrr = UBRR_9600;
        entered = try_escape_and_enter_at(UBRR_9600, 260u);
    }
    if (!entered) {
        boot_ubrr = UBRR_115200;
        entered = try_escape_and_enter_at(UBRR_115200, 200u);
    }
    if (!entered) return 0u;

    ag_uart_rx_flush();
    g_uart_isr_catch_en = 1u;

    /* Negotiate rock-solid 1,789,772 bps (UBRR=1, U2X0=1) */
    send_set_baud(1789772UL);
    ag_uart_cfg_ubrr(UBRR_1790K, 1u);
    if (probe_ping() && probe_ping()) {
        g_coproc_info.fast_baud = 2u;
        g_coproc_info.ready = 1u;
        return 1u;
    }

    /* Fallback to 894,886 bps */
    ag_uart_cfg_ubrr(boot_ubrr, 1u);
    send_set_baud(894886UL);
    ag_uart_cfg_ubrr(UBRR_895K, 1u);
    if (probe_ping()) {
        g_coproc_info.fast_baud = 1u;
        g_coproc_info.ready = 1u;
        return 1u;
    }

    /* Final fallback: boot baud */
    ag_uart_cfg_ubrr(boot_ubrr, 1u);
    if (probe_ping()) {
        g_coproc_info.fast_baud = 0u;
        g_coproc_info.ready = 1u;
        return 1u;
    }
    return 0u;
}

void ag_coproc_exit_standalone(void) {
    if (!g_coproc_info.ready || g_coproc_info.online_mux) {
        g_coproc_info.ready = 0u;
        g_coproc_info.online_mux = 0u;
        return;
    }
    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_EXIT, 0u, 0u);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    (void)rx_frame(&op, 0, 0, &plen, 40u);
    _delay_ms(10);
    g_uart_isr_catch_en = 0u;
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 0u;
    /* Release PA7 high-Z, hold TX idle-high, and pulse ESP reset (PD3 low) so
     * any saved UzeNet translink reconnects cleanly before PA7 binary entry. */
    PORTA &= (uint8_t)~(1 << PA7);
    DDRA  &= (uint8_t)~(1 << PA7);
    PORTD |= (1 << PD1);
    DDRD  |= (1 << PD1);
    UCSR0B = 0u;
    PORTD &= (uint8_t)~(1 << PD3);
    DDRD  |= (1 << PD3);
    _delay_ms(35);
    DDRD  &= (uint8_t)~(1 << PD3);
}

uint8_t ag_coproc_init_online_mux(uint16_t active_ubrr) {
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 1u;
    g_coproc_info.fast_baud = (active_ubrr <= UBRR_895K) ? 1u : 0u;
    g_uart_isr_catch_en = 1u;
    if (!probe_ping()) return 0u;
    g_coproc_info.ready = 1u;
    return ag_coproc_setup_3d_scene();
}

static uint8_t upload_texture_sd(uint8_t slot_id) {
    uint16_t off = 0u;
    while (off < AG_TEX_BYTES) {
        uint16_t chunk = (uint16_t)(AG_TEX_BYTES - off);
        if (chunk > 256u) chunk = 256u;
        if (!ag_sd_pack_read_tex_chunk(slot_id, off, g_shared_scratch, chunk)) return 0u;

        coproc_cmd_arena_load_t hdr;
        hdr.slot_id     = slot_id;
        hdr.buf_type    = COPROC_BUF_TEX_LUT;
        hdr.byte_offset = off;
        hdr.total_bytes = AG_TEX_BYTES;

        wait_blank_window(12u);
        tx_frame_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(hdr) + chunk));
        const uint8_t *hp = (const uint8_t *)&hdr;
        for (uint8_t i = 0; i < sizeof(hdr); i++) ag_uart_tx_u8(hp[i]);
        for (uint16_t i = 0; i < chunk; i++) ag_uart_tx_u8(g_shared_scratch[i]);

        uint8_t op = 0u;
        uint16_t plen = 0u;
        if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;
        off = (uint16_t)(off + chunk);
    }
    return 1u;
}

uint8_t ag_coproc_setup_3d_scene(void) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t op = 0u;
    uint16_t plen = 0u;

    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;

    coproc_cmd_fb_config_t cfg;
    uint8_t *cp = (uint8_t *)&cfg;
    for (uint8_t i = 0; i < sizeof(cfg); i++) cp[i] = 0u;
    cfg.width       = VIEW_W;
    cfg.height      = VIEW_H;
    cfg.out_fmt     = COPROC_FMT_8BPP;
    cfg.clear_color = RGB332(1, 4, 3);
    /* Enable 8-bit Z-buffer! We issue explicit CLEAR at start of each frame. */
    cfg.flags       = COPROC_FB_FLAG_ZBUFFER;

    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
    for (uint8_t i = 0; i < sizeof(cfg); i++) ag_uart_tx_u8(cp[i]);
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;

    /* Upload all 5 procedural 32x32 RGB332 textures from ARDUGOLF.DAT (5,120 B total) */
    for (uint8_t t = 0u; t < AG_TEX_COUNT; t++) {
        if (!upload_texture_sd(t)) return 0u;
    }
    return 1u;
}

void ag_coproc_draw_begin(void) {
    g_draw_len = 0u;
    g_draw_err = 0u;
}

static uint8_t flush_draw_chunk(uint8_t wait_ack) {
    if (g_draw_len == 0u) return 1u;
    wait_blank_window(10u);
    tx_frame_hdr(COPROC_CMD_FB_DRAW, wait_ack ? 0u : COPROC_FLAG_NO_ACK, g_draw_len);
    for (uint8_t i = 0; i < g_draw_len; i++) ag_uart_tx_u8(g_draw_buf[i]);
    g_draw_len = 0u;
    if (wait_ack) {
        uint8_t op = 0u;
        uint16_t plen = 0u;
        if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) {
            g_coproc_info.err_count++;
            g_draw_err = 1u;
            return 0u;
        }
    }
    return 1u;
}

void ag_coproc_draw_append(const void *op_bytes, uint8_t len) {
    if (!g_coproc_info.ready || g_draw_err) return;
    if ((uint16_t)g_draw_len + len > sizeof(g_draw_buf)) {
        (void)flush_draw_chunk(1u);
    }
    const uint8_t *p = (const uint8_t *)op_bytes;
    for (uint8_t i = 0; i < len; i++) g_draw_buf[g_draw_len++] = p[i];
}

uint8_t ag_coproc_draw_flush(void) {
    if (!g_coproc_info.ready) return 0u;
    if (g_draw_len > 0u) (void)flush_draw_chunk(1u);
    return !g_draw_err;
}

uint8_t ag_coproc_stream_ccc(uint32_t dst_fb_base, uint8_t dst_row0,
                             uint16_t src_y0, uint8_t row_count, uint8_t force_full) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t use_delta = (!force_full && g_coproc_info.has_ccc_delta) ? 1u : 0u;
    uint8_t ok_rows = 0u;
    uint8_t r = 0u;

    while (r < row_count) {
        uint8_t rem_rows = (uint8_t)(row_count - r);
        uint8_t cap_flag = 0u;
        if (use_delta) {
            uint8_t max_rows = (g_coproc_info.fast_baud >= 2u) ? 21u : 7u;
            if (rem_rows > max_rows) rem_rows = max_rows;
            if (g_coproc_info.fast_baud >= 2u) {
                wait_blank_window(48u);
                cap_flag = COPROC_FB_READ_CAP256(3u); /* <= 768 B fits cleanly in VBLANK */
            } else {
                wait_blank_window(40u);
                cap_flag = COPROC_FB_READ_CAP256(1u); /* <= 256 B safe at lower baud */
            }
        } else {
            uint8_t chunk_rows = (g_coproc_info.fast_baud >= 2u) ? 3u : 1u;
            if (rem_rows > chunk_rows) rem_rows = chunk_rows;
            wait_blank_window((g_coproc_info.fast_baud >= 2u) ? 38u : 30u);
        }

        coproc_cmd_fb_read_lines_t req;
        req.start_line = (uint16_t)(src_y0 + (uint16_t)r * 4u);
        req.line_count = (uint16_t)(rem_rows * 4u);
        req.pack_mode  = COPROC_FB_PACK_CCC;
        req.reserved   = use_delta ? (uint8_t)(COPROC_FB_READ_DELTA | cap_flag) : 0u;

        tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(req));
        const uint8_t *rp = (const uint8_t *)&req;
        for (uint8_t i = 0; i < sizeof(req); i++) ag_uart_tx_u8(rp[i]);

        uint8_t magic = 0u;
        for (uint8_t sk = 0; sk < 16u; sk++) {
            if (!rx_u8_fast(&magic, 24000u)) { g_coproc_info.err_count++; return 0u; }
            if (magic == COPROC_SYNC_MAGIC) break;
        }
        if (magic != COPROC_SYNC_MAGIC) { g_coproc_info.err_count++; return 0u; }

        uint8_t op = 0u, seq = 0u, flags = 0u, lo = 0u, hi = 0u;
        if (!rx_u8_fast(&op, 8000u) || !rx_u8_fast(&seq, 8000u) ||
            !rx_u8_fast(&flags, 8000u) || !rx_u8_fast(&lo, 8000u) ||
            !rx_u8_fast(&hi, 8000u)) {
            g_coproc_info.err_count++; return 0u;
        }
        uint16_t plen = (uint16_t)lo | ((uint16_t)hi << 8);
        if (op != COPROC_RSP_FB_LINES || plen < sizeof(coproc_rsp_fb_lines_t)) {
            uint8_t d = 0u;
            while (plen--) (void)rx_u8_fast(&d, 4000u);
            g_coproc_info.err_count++; return 0u;
        }

        coproc_rsp_fb_lines_t rsp;
        uint8_t *rsp_p = (uint8_t *)&rsp;
        for (uint8_t i = 0; i < sizeof(rsp); i++) {
            if (!rx_u8_fast(&rsp_p[i], 8000u)) { g_coproc_info.err_count++; return 0u; }
        }
        uint16_t body_rem = (uint16_t)(plen - sizeof(rsp));
        uint8_t got_rows = (uint8_t)(rsp.line_count >> 2);
        if (got_rows == 0u) {
            uint8_t d = 0u;
            while (body_rem--) (void)rx_u8_fast(&d, 4000u);
            g_coproc_info.err_count++; return 0u;
        }

        if (!use_delta) {
            for (uint8_t b = 0; b < got_rows && body_rem >= ROW_BYTES; b++) {
                /* Buffer the 192-byte row in SRAM first so SPI RAM CS is NEVER
                 * held open while waiting on UART bytes! */
                for (uint8_t i = 0u; i < ROW_BYTES; i++) {
                    if (!rx_u8_fast(&g_ccc_row_tmp[i], 8000u)) {
                        g_coproc_info.err_count++; return 0u;
                    }
                }
                uint32_t row_addr = dst_fb_base + (uint32_t)(dst_row0 + r + b) * ROW_BYTES;
                spiram_write_block(row_addr, g_ccc_row_tmp, ROW_BYTES);
                body_rem -= ROW_BYTES;
                ok_rows++;
            }
            while (body_rem--) { uint8_t d = 0u; (void)rx_u8_fast(&d, 4000u); }
            if (!(flags & COPROC_FLAG_NO_CRC)) { uint8_t c = 0u; (void)rx_u8_fast(&c, 4000u); }
            r = (uint8_t)(r + got_rows);
            continue;
        }

        uint16_t sp_len = 0u;
        uint8_t  sp_rows = 0u;
        for (uint8_t b = 0; b < got_rows && body_rem > 0u; b++) {
            uint8_t tag = 0u;
            if (!rx_u8_fast(&tag, 8000u)) { g_coproc_info.err_count++; return 0u; }
            body_rem--;
            uint8_t dst_by = (uint8_t)(dst_row0 + r + b);
            if (tag == 0x00u) {
                ok_rows++;
            } else if (tag == 0xFFu) {
                if (body_rem < ROW_BYTES) break;
                uint8_t row_buf[ROW_BYTES];
                for (uint8_t i = 0u; i < ROW_BYTES; i++) {
                    if (!rx_u8_fast(&row_buf[i], 8000u)) {
                        g_coproc_info.err_count++; return 0u;
                    }
                }
                uint32_t row_addr = dst_fb_base + (uint32_t)dst_by * ROW_BYTES;
                spiram_write_block(row_addr, row_buf, ROW_BYTES);
                body_rem -= ROW_BYTES;
                ok_rows++;
            } else {
                uint16_t need_b = (uint16_t)tag * 5u;
                if (need_b > body_rem) break;
                if (sp_len + 2u + need_b <= sizeof(g_ccc_row_tmp)) {
                    g_ccc_row_tmp[sp_len++] = dst_by;
                    g_ccc_row_tmp[sp_len++] = tag;
                    for (uint16_t i = 0; i < need_b; i++) {
                        if (!rx_u8_fast(&g_ccc_row_tmp[sp_len++], 8000u)) {
                            g_coproc_info.err_count++; return 0u;
                        }
                    }
                    sp_rows++;
                } else {
                    for (uint16_t i = 0; i < need_b; i++) {
                        uint8_t d = 0u;
                        if (!rx_u8_fast(&d, 8000u)) { g_coproc_info.err_count++; return 0u; }
                    }
                }
                body_rem -= need_b;
                ok_rows++;
            }
        }
        while (body_rem--) { uint8_t d = 0u; (void)rx_u8_fast(&d, 4000u); }
        if (!(flags & COPROC_FLAG_NO_CRC)) { uint8_t c = 0u; (void)rx_u8_fast(&c, 4000u); }

        uint16_t pos = 0u;
        for (uint8_t sr = 0; sr < sp_rows && pos + 2u <= sp_len; sr++) {
            uint8_t dst_by = g_ccc_row_tmp[pos++];
            uint8_t tag    = g_ccc_row_tmp[pos++];
            uint16_t need_b = (uint16_t)tag * 5u;
            if (pos + need_b > sp_len) break;
            const uint8_t *blk = &g_ccc_row_tmp[pos];
            uint32_t row_addr = dst_fb_base + (uint32_t)dst_by * ROW_BYTES;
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
            pos += need_b;
        }
        r = (uint8_t)(r + got_rows);
    }
    return (ok_rows == row_count) ? 1u : 0u;
}
#else
void    ag_coproc_uart_pump(void) {}
uint8_t ag_coproc_init_standalone(void) { return 0u; }
void    ag_coproc_exit_standalone(void) {}
uint8_t ag_coproc_init_online_mux(uint16_t u) { (void)u; return 0u; }
uint8_t ag_coproc_setup_3d_scene(void) { return 0u; }
void    ag_coproc_draw_begin(void) {}
void    ag_coproc_draw_append(const void *p, uint8_t l) { (void)p; (void)l; }
uint8_t ag_coproc_draw_flush(void) { return 0u; }
uint8_t ag_coproc_stream_ccc(uint32_t d, uint8_t dr, uint16_t sy, uint8_t rc, uint8_t f) {
    (void)d; (void)dr; (void)sy; (void)rc; (void)f; return 0u;
}
void    ag_uart_cfg_ubrr(uint16_t u, uint8_t e) { (void)u; (void)e; }
void    ag_uart_rx_flush(void) {}
void    ag_uart_tx_u8(uint8_t b) { (void)b; }
int16_t ag_uart_rx_pop(void) { return -1; }
uint8_t ag_uart_rx_count(void) { return 0u; }
#endif
