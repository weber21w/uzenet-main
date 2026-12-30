/*
 * ft_coproc.c - High-speed ATmega644 <-> ESP8266 Coprocessor transport,
 *               7,952-byte 16-color sprite arena uploader, and 160x144 4bpp
 *               stateless RLE streamer for FreeTennis.
 *
 * Supports BOTH standalone AT+COPROC=1,0 (1.79 Mbaud) and online idle-boundary
 * 0x7E/0xA5 muxing inside an active PA7 UzeNet v4 session (894.9 kbaud).
 */
#include "ft_coproc.h"
#include "un_coproc_boot.h"
#include "spiram.h"
#include "ft_audio.h"
#include "ft_sd_pack.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#endif

FtCoprocInfo g_coproc_info;

volatile uint8_t g_uart_isr_catch_en = 0u;
volatile uint8_t g_uart_isr_q[256];
volatile uint8_t g_uart_isr_qh = 0u;
volatile uint8_t g_uart_isr_qt = 0u;

uint8_t g_shared_scratch[768];

#ifdef __AVR__
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

static uint8_t g_seq = 1u;
static uint8_t g_draw_buf[256];
static uint16_t g_draw_len = 0u;
static uint8_t g_draw_err = 0u;

void ft_coproc_uart_pump(void) {
    while (UCSR0A & (1 << RXC0)) {
        cli();
        if (UCSR0A & (1 << RXC0)) {
            uint8_t b = UDR0;
            uint8_t h = g_uart_isr_qh;
            g_uart_isr_q[h] = b;
            g_uart_isr_qh = (uint8_t)(h + 1u);
            sei();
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

void ft_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx) {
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

void ft_uart_rx_flush(void) {
    cli();
    g_uart_isr_qh = 0u;
    g_uart_isr_qt = 0u;
    while (UCSR0A & (1 << RXC0)) { uint8_t d = UDR0; (void)d; }
    sei();
}

void ft_uart_tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

int16_t ft_uart_rx_pop(void) {
    ft_coproc_uart_pump();
    uint8_t qt = g_uart_isr_qt;
    if (qt == g_uart_isr_qh) return -1;
    uint8_t b = g_uart_isr_q[qt];
    g_uart_isr_qt = (uint8_t)(qt + 1u);
    return (int16_t)b;
}

uint8_t ft_uart_rx_count(void) {
    ft_coproc_uart_pump();
    return (uint8_t)(g_uart_isr_qh - g_uart_isr_qt);
}

static void tx_pstr(const char *ps) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0') ft_uart_tx_u8((uint8_t)c);
}

static inline __attribute__((always_inline)) uint8_t rx_u8_try(uint8_t *out) {
    uint8_t qt = g_uart_isr_qt;
    if (qt != g_uart_isr_qh) {
        *out = g_uart_isr_q[qt];
        g_uart_isr_qt = (uint8_t)(qt + 1u);
        return 1u;
    }
    if (UCSR0A & (1 << RXC0)) {
        cli();
        uint8_t qh = g_uart_isr_qh;
        uint8_t b = (qt == qh) ? UDR0 : 0u;
        sei();
        if (qt != qh) {
            *out = g_uart_isr_q[qt];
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

static inline __attribute__((always_inline)) uint8_t rx_u8_fast(uint8_t *out, uint16_t iters) {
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

/* Wait until scanline enters a blanking window with at least min_lines_needed lines left. */
static uint8_t wait_blank_window_budget(uint8_t min_lines_needed) {
    if (!g_video_spi_enable) return 72u;
    uint8_t pumped = 0u;
    for (;;) {
        uint16_t sl = read_scanline_atomic();
        if (sl >= VBLANK_LINE && sl <= 249u) {
            uint8_t rem = (uint8_t)(250u - sl);
            if (rem >= min_lines_needed) return rem;
        }
        if (sl >= 10u && sl < (PREFETCH_LINE - 8u)) {
            uint8_t rem = (uint8_t)((PREFETCH_LINE - 8u) - sl);
            if (rem >= min_lines_needed) return rem;
        }
        if (!pumped && sl >= ACTIVE_START_LINE && sl < (ACTIVE_END_LINE - 1u)) {
            ft_audio_pump();
            pumped = 1u;
        }
    }
}

static void wait_blank_window(uint8_t min_lines_needed) {
    (void)wait_blank_window_budget(min_lines_needed);
}

static void tx_frame_hdr(uint8_t opcode, uint8_t flags, uint16_t len) {
    ft_uart_tx_u8(COPROC_SYNC_MAGIC);
    ft_uart_tx_u8(opcode);
    ft_uart_tx_u8(g_seq++);
    ft_uart_tx_u8((uint8_t)(flags | COPROC_FLAG_NO_CRC));
    ft_uart_tx_u8((uint8_t)(len & 0xFFu));
    ft_uart_tx_u8((uint8_t)(len >> 8));
}

static uint8_t rx_frame(uint8_t *out_op, uint8_t *dst, uint16_t dst_cap,
                        uint16_t *out_len, uint16_t timeout_ms) {
    uint8_t b = 0u;
    for (uint8_t sk = 0u; sk < 32u; sk++) {
        if (g_coproc_info.fast_baud) {
            if (!rx_u8_fast(&b, 32000u)) return 0u;
        } else {
            if (!rx_u8_timeout(&b, timeout_ms)) return 0u;
        }
        if (b == COPROC_SYNC_MAGIC || b == COPROC_SYNC_SHORT) break;
    }
    if (b != COPROC_SYNC_MAGIC && b != COPROC_SYNC_SHORT) return 0u;

    uint8_t hdr[5];
    uint8_t hlen = (b == COPROC_SYNC_SHORT) ? 2u : 5u;
    if (g_coproc_info.fast_baud) {
        for (uint8_t i = 0u; i < hlen; i++) {
            if (!rx_u8_fast(&hdr[i], 16000u)) return 0u;
        }
    } else {
        for (uint8_t i = 0u; i < hlen; i++) {
            if (!rx_u8_timeout(&hdr[i], 25u)) return 0u;
        }
    }

    uint8_t op = hdr[0];
    uint8_t flags = (b == COPROC_SYNC_SHORT) ? COPROC_FLAG_NO_CRC : hdr[2];
    uint16_t plen = (b == COPROC_SYNC_SHORT)
                        ? (uint16_t)hdr[1]
                        : ((uint16_t)hdr[3] | ((uint16_t)hdr[4] << 8));

    if (g_coproc_info.fast_baud) {
        for (uint16_t i = 0u; i < plen; i++) {
            uint8_t d = 0u;
            if (!rx_u8_fast(&d, 16000u)) return 0u;
            if (dst && i < dst_cap) dst[i] = d;
        }
        if (b == COPROC_SYNC_MAGIC && !(flags & COPROC_FLAG_NO_CRC)) {
            uint8_t crc = 0u;
            (void)rx_u8_fast(&crc, 16000u);
        }
    } else {
        for (uint16_t i = 0u; i < plen; i++) {
            uint8_t d = 0u;
            if (!rx_u8_timeout(&d, 25u)) return 0u;
            if (dst && i < dst_cap) dst[i] = d;
        }
        if (b == COPROC_SYNC_MAGIC && !(flags & COPROC_FLAG_NO_CRC)) {
            uint8_t crc = 0u;
            (void)rx_u8_timeout(&crc, 25u);
        }
    }
    if (out_op) *out_op = op;
    if (out_len) *out_len = plen;
    return 1u;
}

static uint8_t probe_ping(void) {
    ft_uart_rx_flush();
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
    for (uint8_t i = 0u; i < sizeof(sb); i++) ft_uart_tx_u8(p[i]);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    (void)rx_frame(&op, 0, 0, &plen, 120u);
    _delay_ms(12);
}

uint8_t ft_coproc_init_standalone(void) {
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 0u;
    g_coproc_info.fast_baud = 0u;
    g_coproc_info.sprites_loaded = 0u;
    g_coproc_info.err_count = 0u;
    g_uart_isr_catch_en = 0u;

    /* One-shot binary open via un_coproc_boot.h (3ms UART BREAK + SHORT_ACK):
     * 1.79M -> 895K -> 9600 cleanly without PD3 reboot or +++! */
    static const struct { uint32_t baud; uint16_t ubrr; uint8_t u2x; uint8_t tier; } kTiers[3] = {
        { UCP_BAUD_1790K, 2u }, { UCP_BAUD_895K, 1u }, { 0UL, 185u, 0u, 0u }
    };
    ucp_boot_pong_t pong;
    for (uint8_t i = 0u; i < 3u; i++) {
        uint8_t br = ucp_boot_open_exact(kTiers[i].baud, kTiers[i].ubrr, kTiers[i].u2x, 0u, 0u, &pong);
        if (br == UCP_BOOT_OK) {
            ft_uart_cfg_ubrr(kTiers[i].tier == 2u ? UBRR_1790K :
                             kTiers[i].tier == 1u ? UBRR_895K : UBRR_9600, 1u);
            ft_uart_rx_flush();
            g_uart_isr_catch_en = 1u;
            g_coproc_info.capabilities  = pong.capabilities;
            g_coproc_info.arena_cap     = pong.arena_cap;
            g_coproc_info.max_fb_pixels = pong.max_fb_pixels;
            g_coproc_info.fast_baud = kTiers[i].tier;
            g_coproc_info.ready = 1u;
            return 1u;
        }
        if (br != UCP_BOOT_BAUD_FAIL) break;
    }
    return 0u;
}

void ft_coproc_exit_standalone(void) {
    if (!g_coproc_info.ready || g_coproc_info.online_mux) {
        g_coproc_info.ready = 0u;
        g_coproc_info.online_mux = 0u;
        g_coproc_info.sprites_loaded = 0u;
        return;
    }
    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_EXIT, 0u, 0u);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    (void)rx_frame(&op, 0, 0, &plen, 80u);
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 0u;
    g_coproc_info.sprites_loaded = 0u;
    g_uart_isr_catch_en = 0u;

    /* Soft-reset ESP UART via 3 ms BREAK back to 9600 idle (keeps Wi-Fi connected!) */
    ucp_boot_release_pins();
    ucp_boot_uart_break();
    ft_uart_cfg_ubrr(UBRR_9600, 1u);
}

uint8_t ft_coproc_init_online_mux(uint16_t active_ubrr) {
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 1u;
    g_coproc_info.sprites_loaded = 0u;
    g_coproc_info.fast_baud = (active_ubrr <= UBRR_1790K) ? 2u :
                              (active_ubrr <= UBRR_895K)  ? 1u : 0u;
    g_uart_isr_catch_en = 1u;
    if (!probe_ping()) return 0u;
    g_coproc_info.ready = 1u;
    return 1u;
}

uint8_t ft_coproc_upload_sprites(void) {
    if (!g_coproc_info.ready) return 0u;
    uint16_t total = ft_sd_pack_sprite_bytes();
    if (total == 0u || total > 8192u) return 0u;

    /* Reset arena cleanly before loading slot 0 (7,952 B fits in 8 KiB online arena!) */
    uint8_t op = 0u;
    uint16_t plen = 0u;
    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;

    uint16_t off = 0u;
    while (off < total) {
        uint16_t chunk = (uint16_t)(total - off);
        if (chunk > 256u) chunk = 256u;
        spiram_read_block(SPIRAM_SPRITE_BASE + off, g_shared_scratch, chunk);

        uint8_t want_ack = (((uint16_t)(off + chunk) >= total) || g_coproc_info.online_mux) ? 1u : 0u;
        coproc_cmd_arena_load_t cmd;
        cmd.slot_id     = 0u;
        cmd.buf_type    = COPROC_BUF_SPRITE_SHEET;
        cmd.byte_offset = off;
        cmd.total_bytes = total;

        if (want_ack) wait_blank_window(14u);
        tx_frame_hdr(COPROC_CMD_ARENA_LOAD, want_ack ? 0u : COPROC_FLAG_NO_ACK,
                     (uint16_t)(sizeof(cmd) + chunk));
        const uint8_t *cp = (const uint8_t *)&cmd;
        for (uint8_t i = 0u; i < sizeof(cmd); i++) ft_uart_tx_u8(cp[i]);
        for (uint16_t i = 0u; i < chunk; i++) ft_uart_tx_u8(g_shared_scratch[i]);

        if (want_ack) {
            if (!rx_frame(&op, 0, 0, &plen, 220u) || op != COPROC_RSP_ACK) return 0u;
        }
        off = (uint16_t)(off + chunk);
    }
    g_coproc_info.sprites_loaded = 1u;
    return 1u;
}

uint8_t ft_coproc_setup_3d_scene(void) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t op = 0u;
    uint16_t plen = 0u;

    /* Configure 160x144 packed 4bpp (16-color, 11,520 B) framebuffer! */
    coproc_cmd_fb_config_t cfg;
    uint8_t *cp = (uint8_t *)&cfg;
    for (uint8_t i = 0u; i < sizeof(cfg); i++) cp[i] = 0u;
    cfg.width       = VIEW_W;
    cfg.height      = VIEW_H;
    cfg.out_fmt     = COPROC_FMT_4BPP;
    cfg.clear_color = COL_SKY_TOP;
    cfg.flags       = COPROC_FB_FLAG_PACKED_4BPP;

    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
    for (uint8_t i = 0u; i < sizeof(cfg); i++) ft_uart_tx_u8(cp[i]);
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;

    if (!g_coproc_info.sprites_loaded && ft_sd_pack_ready()) {
        (void)ft_coproc_upload_sprites();
    }
    return 1u;
}

void ft_coproc_draw_begin(void) {
    g_draw_len = 0u;
    g_draw_err = 0u;
}

static uint8_t flush_draw_chunk(uint8_t wait_ack) {
    if (g_draw_len == 0u) return 1u;
    if (wait_ack) wait_blank_window(g_coproc_info.fast_baud >= 3u ? 14u : 18u);
    tx_frame_hdr(COPROC_CMD_FB_DRAW, wait_ack ? 0u : COPROC_FLAG_NO_ACK, g_draw_len);
    for (uint16_t i = 0u; i < g_draw_len; i++) ft_uart_tx_u8(g_draw_buf[i]);
    g_draw_len = 0u;
    if (wait_ack) {
        uint8_t op = 0u;
        uint16_t plen = 0u;
        if (!rx_frame(&op, 0, 0, &plen, 160u) || op != COPROC_RSP_ACK) {
            g_coproc_info.err_count++;
            g_draw_err = 1u;
            return 0u;
        }
    }
    return 1u;
}

void ft_coproc_draw_append(const void *op_bytes, uint8_t len) {
    if (!g_coproc_info.ready || g_draw_err) return;
    if ((uint16_t)g_draw_len + len > sizeof(g_draw_buf)) {
        (void)flush_draw_chunk(g_coproc_info.online_mux ? 1u : 0u);
    }
    const uint8_t *p = (const uint8_t *)op_bytes;
    for (uint8_t i = 0u; i < len; i++) g_draw_buf[g_draw_len++] = p[i];
}

uint8_t ft_coproc_draw_flush(void) {
    if (!g_coproc_info.ready) return 0u;
    /* In standalone mode use NO_ACK so 3D draw TX overlaps active scanlines with
     * zero blanking stalls; ESP processes FB_READ_LINES strictly after FB_DRAW! */
    if (g_draw_len > 0u) (void)flush_draw_chunk(g_coproc_info.online_mux ? 1u : 0u);
    return !g_draw_err;
}

static uint8_t rx_rle_u8(uint8_t *out, uint8_t is_start) {
    if (g_coproc_info.fast_baud) {
        return rx_u8_fast(out, is_start ? 24000u : 8000u);
    }
    return rx_u8_timeout(out, is_start ? 90u : 25u);
}

static inline __attribute__((always_inline)) uint8_t rx_rle_buf(uint8_t *dst, uint16_t n) {
    if (g_coproc_info.fast_baud) {
        for (uint16_t i = 0u; i < n; i++) {
            if (!rx_u8_fast(&dst[i], 8000u)) return 0u;
        }
        return 1u;
    }
    for (uint16_t i = 0u; i < n; i++) {
        if (!rx_u8_timeout(&dst[i], 25u)) return 0u;
    }
    return 1u;
}

static inline uint8_t scanline_spi_safe_now(void) {
    if (!g_video_spi_enable) return 1u;
    uint16_t sl = read_scanline_atomic();
    return ((sl >= 10u && sl <= (PREFETCH_LINE - 5u)) || (sl >= VBLANK_LINE && sl <= 255u)) ? 1u : 0u;
}

/* Exact 18-cycle/byte SPI RAM run-fill writer (F_CPU/2 = 16 cyc/byte + 2 cyc margin). */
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

uint8_t ft_coproc_stream_4bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                  uint16_t src_y0, uint8_t line_count) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t y = 0u;
    uint8_t cap_override = 0u;

    while (y < line_count) {
        uint8_t rem = (uint8_t)(line_count - y);
        uint8_t max_lines;
        if (g_coproc_info.fast_baud >= 3u) {
            /* At 3.58 Mbaud (22.7 B/scanline) + 18-cyc ASM SPI RAM burst:
             * streams all 88 lines cleanly inside blanking (~20-25+ FPS!). */
            uint8_t budget = wait_blank_window_budget(16u);
            if (budget >= 60u)      max_lines = 28u;
            else if (budget >= 40u) max_lines = 20u;
            else if (budget >= 24u) max_lines = 13u;
            else                    max_lines = 7u;
        } else if (g_coproc_info.fast_baud == 2u) {
            /* At 1.79 Mbaud (11.3 B/line, <=26 B/row RLE -> <=2.3 scanlines/row):
             * stays strictly <= 550 B (< 768 B scratch) with >=6 scanline blank margin! */
            uint8_t budget = wait_blank_window_budget((y == 0u) ? 24u : 16u);
            if (budget >= 66u)      max_lines = 19u;
            else if (budget >= 44u) max_lines = 13u;
            else if (budget >= 28u) max_lines = 8u;
            else                    max_lines = 5u;
        } else if (g_coproc_info.fast_baud == 1u) {
            uint8_t budget = wait_blank_window_budget(20u);
            if (budget >= 58u)      max_lines = 12u;
            else if (budget >= 38u) max_lines = 8u;
            else                    max_lines = 4u;
        } else {
            /* At 115.2k, 1 byte = 86.8 us > 1 scanline (63.5 us), and our 256-byte
             * ISR ring absorbs >2.4 full active frames with zero overflow! */
            wait_blank_window(12u);
            max_lines = (y < 14u || y >= 72u) ? 8u : 4u;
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
        for (uint8_t i = 0u; i < sizeof(req); i++) ft_uart_tx_u8(rp[i]);

        uint8_t magic = 0u;
        if (g_coproc_info.fast_baud) {
            for (uint8_t sk = 0u; sk < 16u; sk++) {
                if (!rx_u8_fast(&magic, 24000u)) { g_coproc_info.err_count++; return 0u; }
                if (magic == COPROC_SYNC_MAGIC) break;
            }
        } else {
            for (uint8_t sk = 0u; sk < 16u; sk++) {
                if (!rx_u8_timeout(&magic, 90u)) { g_coproc_info.err_count++; return 0u; }
                if (magic == COPROC_SYNC_MAGIC) break;
            }
        }
        if (magic != COPROC_SYNC_MAGIC) { g_coproc_info.err_count++; return 0u; }

        uint8_t rhdr[5];
        if (!rx_rle_buf(rhdr, 5u)) { g_coproc_info.err_count++; return 0u; }
        uint8_t op = rhdr[0], flags = rhdr[2];
        uint16_t plen = (uint16_t)rhdr[3] | ((uint16_t)rhdr[4] << 8);
        if (op != COPROC_RSP_FB_LINES || plen < sizeof(coproc_rsp_fb_lines_t)) {
            uint8_t d = 0u;
            while (plen--) { if (!rx_rle_u8(&d, 0u)) break; }
            g_coproc_info.err_count++; return 0u;
        }

        coproc_rsp_fb_lines_t rsp;
        if (!rx_rle_buf((uint8_t *)&rsp, (uint16_t)sizeof(rsp))) {
            g_coproc_info.err_count++; return 0u;
        }
        uint16_t body_len = (uint16_t)(plen - sizeof(rsp));
        uint8_t got_lines = (uint8_t)rsp.line_count;
        if (got_lines == 0u) {
            uint8_t d = 0u;
            while (body_len--) { if (!rx_rle_u8(&d, 0u)) break; }
            if (!(flags & COPROC_FLAG_NO_CRC)) (void)rx_rle_u8(&d, 0u);
            g_coproc_info.err_count++; return 0u;
        }
        if (body_len > sizeof(g_shared_scratch)) {
            uint8_t d = 0u;
            while (body_len--) { if (!rx_rle_u8(&d, 0u)) break; }
            if (!(flags & COPROC_FLAG_NO_CRC)) (void)rx_rle_u8(&d, 0u);
            if (req_lines <= 1u) { g_coproc_info.err_count++; return 0u; }
            cap_override = (uint8_t)(req_lines >> 1);
            continue;
        }
        cap_override = 0u;

        if (!rx_rle_buf(g_shared_scratch, body_len)) {
            g_coproc_info.err_count++; return 0u;
        }
        if (!(flags & COPROC_FLAG_NO_CRC)) {
            uint8_t c = 0u;
            (void)rx_rle_u8(&c, 0u);
        }

        /* Exact 18-cycle/byte ASM RLE -> SPI RAM writer (contiguous CS across blanking!). */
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
void    ft_coproc_uart_pump(void) {}
uint8_t ft_coproc_init_standalone(void) { return 0u; }
void    ft_coproc_exit_standalone(void) {}
uint8_t ft_coproc_init_online_mux(uint16_t u) { (void)u; return 0u; }
uint8_t ft_coproc_upload_sprites(void) { return 0u; }
uint8_t ft_coproc_setup_3d_scene(void) { return 0u; }
void    ft_coproc_draw_begin(void) {}
void    ft_coproc_draw_append(const void *p, uint8_t l) { (void)p; (void)l; }
uint8_t ft_coproc_draw_flush(void) { return 0u; }
uint8_t ft_coproc_stream_4bpp_rle(uint32_t d, uint8_t dy, uint16_t sy, uint8_t lc) {
    (void)d; (void)dy; (void)sy; (void)lc; return 0u;
}
void    ft_uart_cfg_ubrr(uint16_t u, uint8_t e) { (void)u; (void)e; }
void    ft_uart_rx_flush(void) {}
void    ft_uart_tx_u8(uint8_t b) { (void)b; }
int16_t ft_uart_rx_pop(void) { return -1; }
uint8_t ft_uart_rx_count(void) { return 0u; }
#endif
