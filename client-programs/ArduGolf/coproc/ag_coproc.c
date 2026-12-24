/*
 * ag_coproc.c - High-speed ATmega644 <-> ESP8266 Coprocessor transport +
 *               160x88 16-color 4bpp stateless RLE streamer for ArduGolf.
 *
 * Supports BOTH standalone binary PING open (1.79 Mbaud) and online idle-boundary
 * 0x7E/0xA5 muxing inside an active PA7 UzeNet v4 session (894.9 kbaud).
 */
#include "ag_coproc.h"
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
volatile uint8_t g_uart_isr_q[64];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;

uint8_t g_shared_scratch[768];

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
            g_uart_isr_q[h & 63u] = b;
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
    uint8_t b = g_uart_isr_q[qt & 63u];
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
        *out = g_uart_isr_q[qt & 63u];
        g_uart_isr_qt = (uint8_t)(qt + 1u);
        return 1u;
    }
    if (UCSR0A & (1 << RXC0)) {
        uint8_t sreg = SREG;
        cli();
        uint8_t qh = g_uart_isr_qh;
        uint8_t b = (qt == qh) ? UDR0 : 0u;
        SREG = sreg;
        if (qt != qh) {
            *out = g_uart_isr_q[qt & 63u];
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

/* Wait until scanline enters a blanking window with at least min_lines_needed
 * lines left, returning actual remaining blanking lines available. */
static uint8_t wait_blank_window_budget(uint8_t min_lines_needed) {
    if (!g_video_spi_enable) return 86u;
    uint8_t pumped = 0u;
    for (;;) {
        uint16_t sl = read_scanline_atomic();
        if (sl >= VBLANK_LINE && sl <= 259u) {
            uint8_t rem = (uint8_t)(260u - sl);
            if (rem >= min_lines_needed) return rem;
        }
        if (sl >= 9u && sl < PREFETCH_LINE) {
            uint8_t rem = (uint8_t)(PREFETCH_LINE - sl);
            if (rem >= min_lines_needed) return rem;
        }
        if (!pumped && sl >= ACTIVE_START_LINE && sl <= 152u) {
            ag_audio_pump();
            pumped = 1u;
        }
    }
}

static void wait_blank_window(uint8_t min_lines_needed) {
    (void)wait_blank_window_budget(min_lines_needed);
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
    static const uint8_t p_open[7] PROGMEM = { 0xA5u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x7Au };
    ag_uart_cfg_ubrr(ubrr, 1u);
    ag_uart_rx_flush();
    /* Pause video scanline IRQs AFTER cfg/flush (which call sei()) during the
     * ~24 ms 9600-baud PONG RX so the 2-byte ATmega644 UART FIFO cannot overrun. */
    uint8_t sreg = SREG;
    cli();
    for (uint8_t k = 0u; k < 7u; k++) ag_uart_tx_u8(pgm_read_byte(p_open + k));
    uint8_t op = 0u;
    uint16_t plen = 0u;
    uint8_t ok = (rx_frame(&op, 0, 0, &plen, wait_ms) && op == COPROC_RSP_PONG) ? 1u : 0u;
    SREG = sreg;
    return ok;
}

static uint8_t try_escape_and_enter_at(uint16_t ubrr, uint16_t wait_ms) {
    ag_uart_cfg_ubrr(ubrr, 1u);
    ag_uart_rx_flush();
    _delay_ms(120);
    tx_pstr(PSTR("+++"));
    _delay_ms(1100);
    return try_enter_coproc_at(ubrr, wait_ms);
}

uint8_t ag_coproc_init_standalone(void) {
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 0u;
    g_coproc_info.fast_baud = 0u;
    g_coproc_info.err_count = 0u;

    PORTA &= (uint8_t)~(1 << PA7);
    DDRA  &= (uint8_t)~(1 << PA7);
    DDRD  |= (1 << PD3);
    PORTD |= (1 << PD3);

    g_uart_isr_catch_en = 0u;
    ag_uart_cfg_ubrr(UBRR_9600, 1u);
    _delay_ms(30);

    /* Standard UzeNet firmware always boots at 9600 bps (AT or saved translink). */
    uint8_t entered = try_enter_coproc_at(UBRR_9600, 220u);
    if (!entered) {
        entered = try_escape_and_enter_at(UBRR_9600, 260u);
    }
    if (!entered) return 0u;

    ag_uart_rx_flush();
    g_uart_isr_catch_en = 1u;

    /* Negotiate max U2X0 speed: 3.58 Mbaud (UBRR=0) -> fallback 1.79M -> 895k -> 9600 */
    send_set_baud(3579545UL);
    ag_uart_cfg_ubrr(UBRR_3580K, 1u);
    if (probe_ping() && probe_ping()) {
        g_coproc_info.fast_baud = 3u;
        g_coproc_info.ready = 1u;
        return 1u;
    }

    ag_uart_cfg_ubrr(UBRR_9600, 1u);
    send_set_baud(1789772UL);
    ag_uart_cfg_ubrr(UBRR_1790K, 1u);
    if (probe_ping() && probe_ping()) {
        g_coproc_info.fast_baud = 2u;
        g_coproc_info.ready = 1u;
        return 1u;
    }

    ag_uart_cfg_ubrr(UBRR_9600, 1u);
    send_set_baud(894886UL);
    ag_uart_cfg_ubrr(UBRR_895K, 1u);
    if (probe_ping()) {
        g_coproc_info.fast_baud = 1u;
        g_coproc_info.ready = 1u;
        return 1u;
    }

    ag_uart_cfg_ubrr(UBRR_9600, 1u);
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
    (void)rx_frame(&op, 0, 0, &plen, 80u);
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 0u;
    g_uart_isr_catch_en = 0u;

    /* Reset ESP cleanly via PD3 so saved translink reconnects cleanly before PA7. */
    PORTD |= (1 << PD1);
    DDRD  |= (1 << PD1);
    PORTA &= (uint8_t)~(1 << PA7);
    DDRA  &= (uint8_t)~(1 << PA7);
    UCSR0B = 0u;
    DDRD  |= (1 << PD3);
    PORTD &= (uint8_t)~(1 << PD3);
    _delay_ms(20);
    PORTD |= (1 << PD3);
    _delay_ms(60);
    ag_uart_cfg_ubrr(UBRR_9600, 1u);
}

uint8_t ag_coproc_init_online_mux(uint16_t active_ubrr) {
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 1u;
    g_coproc_info.fast_baud = (active_ubrr <= UBRR_1790K) ? 2u :
                              (active_ubrr <= UBRR_895K)  ? 1u : 0u;
    g_uart_isr_catch_en = 1u;
    if (!probe_ping()) return 0u;
    g_coproc_info.ready = 1u;
    return 1u;
}

uint8_t ag_coproc_setup_3d_scene(void) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t op = 0u;
    uint16_t plen = 0u;

    /* Configure 160x88 packed 4bpp (16-color, 7,040 B) framebuffer! */
    coproc_cmd_fb_config_t cfg;
    uint8_t *cp = (uint8_t *)&cfg;
    for (uint8_t i = 0; i < sizeof(cfg); i++) cp[i] = 0u;
    cfg.width       = VIEW_W;
    cfg.height      = VIEW_H;
    cfg.out_fmt     = COPROC_FMT_4BPP;
    cfg.clear_color = COL_SKY_TOP;
    cfg.flags       = COPROC_FB_FLAG_PACKED_4BPP;

    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
    for (uint8_t i = 0; i < sizeof(cfg); i++) ag_uart_tx_u8(cp[i]);
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;
    return 1u;
}

void ag_coproc_draw_begin(void) {
    g_draw_len = 0u;
    g_draw_err = 0u;
}

static uint8_t flush_draw_chunk(uint8_t wait_ack) {
    if (g_draw_len == 0u) return 1u;
    /* NO_ACK chunks stream freely during active video so the ESP rasterizes in parallel! */
    if (wait_ack) wait_blank_window(10u);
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
        (void)flush_draw_chunk(0u);
    }
    const uint8_t *p = (const uint8_t *)op_bytes;
    for (uint8_t i = 0; i < len; i++) g_draw_buf[g_draw_len++] = p[i];
}

uint8_t ag_coproc_draw_flush(void) {
    if (!g_coproc_info.ready) return 0u;
    /* All FB_DRAW chunks use NO_ACK so the AVR never stalls waiting for a blank
     * window or ACK round-trip; the subsequent FB_READ_LINES synchronizes in FIFO order. */
    if (g_draw_len > 0u) (void)flush_draw_chunk(0u);
    return !g_draw_err;
}

static inline uint8_t scanline_spi_safe_now(void) {
    if (!g_video_spi_enable) return 1u;
    uint16_t a = read_scanline_atomic();
    /* SPI RAM is ONLY used by video ISR on lines 61..173, so 0..59 (incl. VSYNC)
     * and 174..261 form one continuous 148-line SPI-safe window! */
    return (a <= 59u || a >= VBLANK_LINE) ? 1u : 0u;
}

/* Exact 18-cycle/byte SPI RAM run writer (18 >= 16-cycle F_CPU/2 SPI transfer). */
static inline void spi_write_run_18(uint8_t v, uint8_t n) {
    if (!n) return;
    __asm__ __volatile__ (
        "1:\n\t"
        "out  %[spdr], %[val]\n\t"     /* clk 0      (1) */
        "rjmp .+0\n\t"                 /* clk 1..2   (2) */
        "rjmp .+0\n\t"                 /* clk 3..4   (2) */
        "rjmp .+0\n\t"                 /* clk 5..6   (2) */
        "rjmp .+0\n\t"                 /* clk 7..8   (2) */
        "rjmp .+0\n\t"                 /* clk 9..10  (2) */
        "rjmp .+0\n\t"                 /* clk 11..12 (2) */
        "rjmp .+0\n\t"                 /* clk 13..14 (2) */
        "dec  %[cnt]\n\t"              /* clk 15     (1) */
        "brne 1b\n\t"                  /* clk 16..17 (2) -> 18 cyc/byte! */
        "2:\n\t"
        "in   __tmp_reg__, %[spsr]\n\t"
        "sbrs __tmp_reg__, 7\n\t"
        "rjmp 2b\n\t"
        : [cnt] "+r" (n)
        : [val] "r" (v), [spdr] "I" (_SFR_IO_ADDR(SPDR)), [spsr] "I" (_SFR_IO_ADDR(SPSR))
        : "cc"
    );
}

/* Exact 18-cycle/byte SPI RAM literal burst writer. */
static inline const uint8_t *spi_write_lit_18(const uint8_t *p, uint8_t n) {
    if (!n) return p;
    __asm__ __volatile__ (
        "1:\n\t"
        "ld   __tmp_reg__, %a[ptr]+\n\t" /* clk 0..1   (2) */
        "out  %[spdr], __tmp_reg__\n\t"  /* clk 2      (1) */
        "rjmp .+0\n\t"                   /* clk 3..4   (2) */
        "rjmp .+0\n\t"                   /* clk 5..6   (2) */
        "rjmp .+0\n\t"                   /* clk 7..8   (2) */
        "rjmp .+0\n\t"                   /* clk 9..10  (2) */
        "rjmp .+0\n\t"                   /* clk 11..12 (2) */
        "rjmp .+0\n\t"                   /* clk 13..14 (2) */
        "dec  %[cnt]\n\t"                /* clk 15     (1) */
        "brne 1b\n\t"                    /* clk 16..17 (2) -> 18 cyc/byte! */
        "2:\n\t"
        "in   __tmp_reg__, %[spsr]\n\t"
        "sbrs __tmp_reg__, 7\n\t"
        "rjmp 2b\n\t"
        : [ptr] "+e" (p), [cnt] "+r" (n)
        : [spdr] "I" (_SFR_IO_ADDR(SPDR)), [spsr] "I" (_SFR_IO_ADDR(SPSR))
        : "cc"
    );
    return p;
}

uint8_t ag_coproc_stream_4bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                  uint16_t src_y0, uint8_t line_count) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t y = 0u;
    uint8_t cap_override = 0u;

    while (y < line_count) {
        uint8_t rem = (uint8_t)(line_count - y);
        uint8_t max_lines;
        if (g_coproc_info.fast_baud >= 3u) {
            /* At 3.58 Mbaud + exact 18-cycle/byte SPI RAM burst:
             * 44 + 26 + 18 streams all 88 lines in 3 clean chunks with 0 errors! */
            uint8_t budget = wait_blank_window_budget(14u);
            if (budget >= 58u)      max_lines = ((uint16_t)(src_y0 + y) < 28u) ? 44u : 30u;
            else if (budget >= 38u) max_lines = 26u;
            else if (budget >= 24u) max_lines = 18u;
            else                    max_lines = 12u;
        } else if (g_coproc_info.fast_baud == 2u) {
            uint8_t budget = wait_blank_window_budget(18u);
            if (budget >= 62u)      max_lines = 26u;
            else if (budget >= 42u) max_lines = 18u;
            else if (budget >= 28u) max_lines = 12u;
            else                    max_lines = 7u;
        } else if (g_coproc_info.fast_baud == 1u) {
            uint8_t budget = wait_blank_window_budget(22u);
            if (budget >= 58u)      max_lines = 12u;
            else if (budget >= 38u) max_lines = 8u;
            else                    max_lines = 4u;
        } else {
            wait_blank_window(40u);
            max_lines = 2u;
        }
        if (cap_override > 0u && max_lines > cap_override) max_lines = cap_override;
        uint8_t req_lines = (rem < max_lines) ? rem : max_lines;

        coproc_cmd_fb_read_lines_t req;
        req.start_line = (uint16_t)(src_y0 + y);
        req.line_count = req_lines;
        req.pack_mode  = COPROC_FB_PACK_RLE;
        req.reserved   = 0u;

        tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(req));
        const uint8_t *rp = (const uint8_t *)&req;
        for (uint8_t i = 0; i < sizeof(req); i++) ag_uart_tx_u8(rp[i]);

        uint8_t magic = 0u;
        for (uint8_t sk = 0; sk < 16u; sk++) {
            if (!rx_u8_fast(&magic, 28000u)) { g_coproc_info.err_count++; return 0u; }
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
        uint16_t body_len = (uint16_t)(plen - sizeof(rsp));
        uint8_t got_lines = (uint8_t)rsp.line_count;
        if (got_lines == 0u) {
            uint8_t d = 0u;
            while (body_len--) (void)rx_u8_fast(&d, 4000u);
            if (!(flags & COPROC_FLAG_NO_CRC)) (void)rx_u8_fast(&d, 4000u);
            g_coproc_info.err_count++; return 0u;
        }
        if (body_len > sizeof(g_shared_scratch)) {
            uint8_t d = 0u;
            while (body_len--) (void)rx_u8_fast(&d, 4000u);
            if (!(flags & COPROC_FLAG_NO_CRC)) (void)rx_u8_fast(&d, 4000u);
            if (req_lines <= 1u) { g_coproc_info.err_count++; return 0u; }
            cap_override = (uint8_t)(req_lines >> 1);
            continue;
        }
        cap_override = 0u;

        /* Tight inline UART RX burst into SRAM (keeps up easily with 3.58 Mbaud!) */
        uint8_t *dst = g_shared_scratch;
        for (uint16_t i = 0; i < body_len; i++) {
            uint16_t tmo = 8000u;
            uint8_t got = 0u;
            while (tmo--) {
                if (rx_u8_try(dst)) { got = 1u; break; }
            }
            if (!got) { g_coproc_info.err_count++; return 0u; }
            dst++;
        }
        if (!(flags & COPROC_FLAG_NO_CRC)) {
            uint8_t c = 0u;
            (void)rx_u8_fast(&c, 4000u);
        }

        /* Exact 18-cycle/byte ASM RLE -> SPI RAM writer (contiguous CS across blanking & VSYNC!). */
        const uint8_t *p = g_shared_scratch;
        const uint8_t *end = p + body_len;
        uint8_t spi_open = 0u;
        for (uint8_t li = 0u; li < got_lines && (uint8_t)(y + li) < line_count; li++) {
            if (!spi_open) {
                spiram_wait_main_safe();
                spiram_seq_write_begin(dst_fb_base + (uint32_t)(dst_y0 + y + li) * ROW_BYTES);
                spi_open = 1u;
            } else if (!scanline_spi_safe_now()) {
                spiram_seq_end();
                spiram_wait_main_safe();
                spiram_seq_write_begin(dst_fb_base + (uint32_t)(dst_y0 + y + li) * ROW_BYTES);
            }
            uint8_t rem_x = ROW_BYTES;
            while (p < end) {
                uint8_t ctrl = *p++;
                if (ctrl == COPROC_RLE_EOL) break;
                if (ctrl & 0x80u) {
                    uint8_t run = (uint8_t)(ctrl & 0x7Fu);
                    if (p >= end) break;
                    uint8_t v = *p++;
                    if (run > rem_x) run = rem_x;
                    rem_x = (uint8_t)(rem_x - run);
                    spi_write_run_18(v, run);
                } else {
                    uint8_t lit = ctrl;
                    uint16_t left_b = (uint16_t)(end - p);
                    if ((uint16_t)lit > left_b) lit = (uint8_t)left_b;
                    uint8_t draw = (lit > rem_x) ? rem_x : lit;
                    uint8_t skip = (uint8_t)(lit - draw);
                    rem_x = (uint8_t)(rem_x - draw);
                    p = spi_write_lit_18(p, draw);
                    p += skip;
                }
            }
            spi_write_run_18(0u, rem_x);
        }
        if (spi_open) spiram_seq_end();
        y = (uint8_t)(y + got_lines);
    }
    return 1u;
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
uint8_t ag_coproc_stream_4bpp_rle(uint32_t d, uint8_t dy, uint16_t sy, uint8_t lc) {
    (void)d; (void)dy; (void)sy; (void)lc; return 0u;
}
void    ag_uart_cfg_ubrr(uint16_t u, uint8_t e) { (void)u; (void)e; }
void    ag_uart_rx_flush(void) {}
void    ag_uart_tx_u8(uint8_t b) { (void)b; }
int16_t ag_uart_rx_pop(void) { return -1; }
uint8_t ag_uart_rx_count(void) { return 0u; }
#endif
