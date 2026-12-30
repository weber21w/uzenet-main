/*
 * duke_coproc.c - Dual-mode ATmega644 <-> ESP8266 Coprocessor transport
 *                 (Standalone 3.58M/1.79M + Online PA7 894.9k 0x7E/0xA5 mux).
 */
#include "duke_coproc.h"
#include "un_coproc_boot.h"
#include "spiram.h"
#include "duke_audio.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#endif

DukeCoprocInfo g_coproc_info;

volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[64];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;

uint8_t g_shared_scratch[768]; /* 768 B shared SD/RLE/HUD/upload */

#ifdef __AVR__
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

static uint8_t g_seq = 1u;

void duke_coproc_uart_pump(void) {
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

void duke_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx) {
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

void duke_uart_rx_flush(void) {
    cli();
    g_uart_isr_qh = 0u;
    g_uart_isr_qt = 0u;
    while (UCSR0A & (1 << RXC0)) { uint8_t d = UDR0; (void)d; }
    sei();
}

void duke_uart_tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

int16_t duke_uart_rx_pop(void) {
    duke_coproc_uart_pump();
    uint8_t qt = g_uart_isr_qt;
    if (qt == g_uart_isr_qh) return -1;
    uint8_t b = g_uart_isr_q[qt & 63u];
    g_uart_isr_qt = (uint8_t)(qt + 1u);
    return (int16_t)b;
}

uint8_t duke_uart_rx_count(void) {
    duke_coproc_uart_pump();
    return (uint8_t)(g_uart_isr_qh - g_uart_isr_qt);
}

static void tx_pstr(const char *ps) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0') duke_uart_tx_u8((uint8_t)c);
}

static inline uint8_t rx_u8_try(uint8_t *out) {
    uint8_t qt = g_uart_isr_qt;
    if (qt != g_uart_isr_qh) {
        *out = g_uart_isr_q[qt & 63u];
        g_uart_isr_qt = (uint8_t)(qt + 1u);
        return 1u;
    }
    if (UCSR0A & (1 << RXC0)) {
        cli();
        uint8_t qh = g_uart_isr_qh;
        uint8_t b = (qt == qh) ? UDR0 : 0u;
        sei();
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

static uint8_t rx_u8_body(uint8_t *out) {
    if (g_coproc_info.baud_tier >= 2u) return rx_u8_fast(out, 12000u);
    if (g_coproc_info.baud_tier == 1u) return rx_u8_fast(out, 28000u);
    return rx_u8_timeout(out, 25u);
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

static uint8_t wait_blank_window_budget(uint8_t min_lines_needed) {
    if (!g_video_spi_enable) return 84u;
    uint8_t pumped = 0u, refilled = 0u;
    for (;;) {
        uint16_t sl = read_scanline_atomic();
        if (!refilled && (sl >= VBLANK_LINE || (sl >= 9u && sl <= 48u))) {
            duke_audio_music_refill_raw();
            refilled = 1u;
            sl = read_scanline_atomic();
        }
        uint8_t avail = 0u;
        if (sl >= VBLANK_LINE && sl <= 258u) avail = (uint8_t)(258u - sl);
        else if (sl >= 9u && sl <= 55u)      avail = (uint8_t)(55u - sl);
        if (avail >= min_lines_needed) return avail;
        if (!pumped && sl >= ACTIVE_START_LINE && sl <= 152u) {
            duke_audio_pump();
            pumped = 1u;
        }
    }
}

static void wait_blank_window(uint8_t min_lines_needed) {
    (void)wait_blank_window_budget(min_lines_needed);
}

static inline uint8_t scanline_spi_safe_now(void) {
    if (!g_video_spi_enable) return 1u;
    uint16_t sl = read_scanline_atomic();
    return (sl < 56u || sl >= VBLANK_LINE) ? 1u : 0u;
}

static void tx_frame_hdr(uint8_t opcode, uint8_t flags, uint16_t len) {
    duke_uart_tx_u8(COPROC_SYNC_MAGIC);
    duke_uart_tx_u8(opcode);
    duke_uart_tx_u8(g_seq++);
    duke_uart_tx_u8((uint8_t)(flags | COPROC_FLAG_NO_CRC));
    duke_uart_tx_u8((uint8_t)(len & 0xFFu));
    duke_uart_tx_u8((uint8_t)(len >> 8));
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

static uint8_t probe_portal_3d(void) {
    duke_uart_rx_flush();
    wait_blank_window(10u);
    tx_frame_hdr(COPROC_CMD_PORTAL_RENDER, 0u, 0u);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    coproc_rsp_error_t err;
    if (!rx_frame(&op, (uint8_t *)&err, sizeof(err), &plen, 80u)) return 0u;
    return (op == COPROC_RSP_ERROR && plen >= sizeof(err) &&
            err.err_code == COPROC_ERR_BAD_LENGTH) ? 1u : 0u;
}

static uint8_t probe_ping(void) {
    duke_uart_rx_flush();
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
    g_coproc_info.has_portal_3d = (pong.reserved & COPROC_EXT_CAP_PORTAL_3D) ? 1u : probe_portal_3d();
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
    for (uint8_t i = 0; i < sizeof(sb); i++) duke_uart_tx_u8(p[i]);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    (void)rx_frame(&op, 0, 0, &plen, 60u);
    _delay_ms(6);
}

uint8_t duke_coproc_init_standalone(void) {
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 0u;
    g_coproc_info.baud_tier = 0u;
    g_coproc_info.has_portal_3d = 0u;
    g_coproc_info.has_ccc_delta = 0u;
    g_coproc_info.capabilities = 0UL;
    g_coproc_info.arena_cap = 0UL;
    g_coproc_info.max_fb_pixels = 0u;
    g_coproc_info.err_count = 0u;
    g_uart_isr_catch_en = 0u;

    /* One-shot binary open via un_coproc_boot.h (3ms UART BREAK + SHORT_ACK):
     * 3.58M -> 1.79M -> 895K -> 9600 cleanly without PD3 reboot or +++! */
    static const struct { uint32_t baud; uint16_t ubrr; uint8_t u2x; uint8_t tier; } kTiers[4] = {
        { UCP_BAUD_3580K, 3u }, { UCP_BAUD_1790K, 2u }, { UCP_BAUD_895K, 1u }, { 0UL, 185u, 0u, 0u }
    };
    ucp_boot_pong_t pong;
    for (uint8_t i = 0u; i < 4u; i++) {
        uint8_t br = ucp_boot_open_exact(kTiers[i].baud, kTiers[i].ubrr, kTiers[i].u2x, 0u, 0u, &pong);
        if (br == UCP_BOOT_OK) {
            duke_uart_cfg_ubrr(kTiers[i].tier == 3u ? UBRR_3580K :
                               kTiers[i].tier == 2u ? UBRR_1790K :
                               kTiers[i].tier == 1u ? UBRR_895K : UBRR_9600, 1u);
            duke_uart_rx_flush();
            g_uart_isr_catch_en = 1u;
            g_coproc_info.capabilities  = pong.capabilities;
            g_coproc_info.arena_cap     = pong.arena_cap;
            g_coproc_info.max_fb_pixels = pong.max_fb_pixels;
            g_coproc_info.has_ccc_delta = (pong.ext_caps & COPROC_EXT_CAP_CCC_DELTA) ? 1u : 0u;
            g_coproc_info.has_portal_3d = (pong.ext_caps & COPROC_EXT_CAP_PORTAL_3D) ? 1u : probe_portal_3d();
            g_coproc_info.baud_tier = kTiers[i].tier;
            g_coproc_info.ready = 1u;
            return 1u;
        }
        if (br != UCP_BOOT_BAUD_FAIL) break;
    }
    return 0u;
}

void duke_coproc_exit_standalone(void) {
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

    /* Soft-reset ESP UART via 3 ms BREAK back to 9600 idle (keeps Wi-Fi connected!) */
    ucp_boot_release_pins();
    ucp_boot_uart_break();
    duke_uart_cfg_ubrr(UBRR_9600, 1u);
}

uint8_t duke_coproc_init_online_mux(uint16_t active_ubrr) {
    g_coproc_info.ready = 0u;
    g_coproc_info.online_mux = 1u;
    g_coproc_info.baud_tier = (active_ubrr == UBRR_3580K) ? 3u :
                              (active_ubrr <= UBRR_1790K) ? 2u :
                              (active_ubrr <= UBRR_895K)  ? 1u : 0u;
    g_uart_isr_catch_en = 1u;
    if (!probe_ping()) return 0u;
    g_coproc_info.ready = 1u;
    return 1u;
}

uint8_t duke_coproc_reset_and_fb(uint16_t w, uint16_t h, uint8_t clear_col) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t op = 0u;
    uint16_t plen = 0u;

    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    if (!rx_frame(&op, 0, 0, &plen, 100u) || op != COPROC_RSP_ACK) return 0u;

    coproc_cmd_fb_config_t cfg;
    uint8_t *cp = (uint8_t *)&cfg;
    for (uint8_t i = 0; i < sizeof(cfg); i++) cp[i] = 0u;
    cfg.width = w;
    cfg.height = h;
    cfg.out_fmt = COPROC_FMT_2BPP;
    cfg.clear_color = clear_col;
    cfg.flags = COPROC_FB_FLAG_PACKED_2BPP; /* 40 B/row packed 2bpp (3,360 B total!) */

    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
    for (uint8_t i = 0; i < sizeof(cfg); i++) duke_uart_tx_u8(cp[i]);
    if (!rx_frame(&op, 0, 0, &plen, 100u) || op != COPROC_RSP_ACK) return 0u;
    return 1u;
}

static uint8_t upload_slot_pgm(uint8_t slot_id, uint8_t buf_type,
                               const uint8_t *src, const uint8_t *pal16,
                               uint16_t total_bytes) {
    if (!g_coproc_info.ready) return 0u;
    uint16_t off = 0u;
    while (off < total_bytes) {
        uint16_t chunk = (uint16_t)(total_bytes - off);
        if (chunk > 256u) chunk = 256u;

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
        for (uint8_t i = 0; i < sizeof(hdr); i++) duke_uart_tx_u8(hp[i]);
        if (pal16) {
            uint16_t in_off = (uint16_t)(off >> 1);
            uint16_t pairs  = (uint16_t)(chunk >> 1);
            for (uint16_t i = 0; i < pairs; i++) {
                uint8_t b = pgm_read_byte(src + in_off + i);
                duke_uart_tx_u8(pgm_read_byte(pal16 + (b >> 4)));
                duke_uart_tx_u8(pgm_read_byte(pal16 + (b & 0x0Fu)));
            }
        } else {
            for (uint16_t i = 0; i < chunk; i++) duke_uart_tx_u8(pgm_read_byte(src + off + i));
        }

        if (is_last) {
            uint8_t op = 0u;
            uint16_t plen = 0u;
            if (!rx_frame(&op, 0, 0, &plen, 140u) || op != COPROC_RSP_ACK) {
                g_coproc_info.err_count++;
                return 0u;
            }
        }
        off = (uint16_t)(off + chunk);
    }
    return 1u;
}

uint8_t duke_coproc_upload_pgm(uint8_t slot_id, uint8_t buf_type,
                               const void *pgm_src, uint16_t total_bytes) {
    return upload_slot_pgm(slot_id, buf_type, (const uint8_t *)pgm_src, 0, total_bytes);
}

uint8_t duke_coproc_upload_weapon_4bpp(uint8_t slot_id, const uint8_t *pgm_4bpp,
                                       const uint8_t *pgm_pal16, uint16_t out_bytes) {
    return upload_slot_pgm(slot_id, COPROC_BUF_SPRITE_SHEET, pgm_4bpp, pgm_pal16, out_bytes);
}

uint8_t duke_coproc_upload_spiram(uint8_t slot_id, uint8_t buf_type,
                                  uint32_t spiram_addr, uint16_t total_bytes) {
    if (!g_coproc_info.ready) return 0u;
    uint16_t off = 0u;
    while (off < total_bytes) {
        uint16_t chunk = (uint16_t)(total_bytes - off);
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
        for (uint8_t i = 0; i < sizeof(hdr); i++) duke_uart_tx_u8(hp[i]);
        for (uint16_t i = 0; i < chunk; i++) duke_uart_tx_u8(g_shared_scratch[i]);

        if (is_last) {
            uint8_t op = 0u;
            uint16_t plen = 0u;
            if (!rx_frame(&op, 0, 0, &plen, 140u) || op != COPROC_RSP_ACK) {
                g_coproc_info.err_count++;
                return 0u;
            }
        }
        off = (uint16_t)(off + chunk);
    }
    return 1u;
}

uint8_t duke_coproc_patch_ram(uint8_t slot_id, uint8_t buf_type,
                              uint16_t byte_offset, uint16_t total_bytes,
                              const void *ram_src, uint16_t patch_len) {
    if (!g_coproc_info.ready) return 0u;
    coproc_cmd_arena_load_t hdr;
    hdr.slot_id = slot_id;
    hdr.buf_type = buf_type;
    hdr.byte_offset = byte_offset;
    hdr.total_bytes = total_bytes;

    tx_frame_hdr(COPROC_CMD_ARENA_LOAD, COPROC_FLAG_NO_ACK, (uint16_t)(sizeof(hdr) + patch_len));
    const uint8_t *hp = (const uint8_t *)&hdr;
    for (uint8_t i = 0; i < sizeof(hdr); i++) duke_uart_tx_u8(hp[i]);
    const uint8_t *sp = (const uint8_t *)ram_src;
    for (uint16_t i = 0; i < patch_len; i++) duke_uart_tx_u8(sp[i]);
    return 1u;
}

void duke_coproc_portal_render(const coproc_cmd_portal_render_t *cmd,
                               const coproc_portal_sprite_t *sprites,
                               uint8_t sprite_count) {
    if (!g_coproc_info.ready) return;
    uint16_t spr_bytes = (uint16_t)sprite_count * (uint16_t)sizeof(coproc_portal_sprite_t);
    tx_frame_hdr(COPROC_CMD_PORTAL_RENDER, COPROC_FLAG_NO_ACK,
                 (uint16_t)(sizeof(*cmd) + spr_bytes));
    const uint8_t *cp = (const uint8_t *)cmd;
    for (uint8_t i = 0; i < sizeof(*cmd); i++) duke_uart_tx_u8(cp[i]);
    const uint8_t *sp = (const uint8_t *)sprites;
    for (uint16_t i = 0; i < spr_bytes; i++) duke_uart_tx_u8(sp[i]);
}

void duke_coproc_fb_draw_begin(const uint8_t *ops, uint16_t ops_len) {
    if (!g_coproc_info.ready) return;
    tx_frame_hdr(COPROC_CMD_FB_DRAW, 0u, ops_len);
    for (uint16_t i = 0; i < ops_len; i++) duke_uart_tx_u8(ops[i]);
}

uint8_t duke_coproc_fb_draw_wait(void) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_frame(&op, 0, 0, &plen, 140u) || op != COPROC_RSP_ACK) {
        g_coproc_info.err_count++;
        return 0u;
    }
    return 1u;
}

uint8_t duke_coproc_fb_draw_sync(const uint8_t *ops, uint16_t ops_len) {
    duke_coproc_fb_draw_begin(ops, ops_len);
    return duke_coproc_fb_draw_wait();
}

/* Exact 18-cycle/byte SPI RAM run burst writer (ArduGolf Patch 27 proven ASM). */
static inline void spi_write_run_18(uint8_t v, uint8_t n) {
    if (!n) return;
    __asm__ __volatile__ (
        "1:\n\t"
        "out  %[spdr], %[val]\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "dec  %[cnt]\n\t"
        "brne 1b\n\t"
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
        "ld   __tmp_reg__, %a[ptr]+\n\t"
        "out  %[spdr], __tmp_reg__\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "rjmp .+0\n\t"
        "dec  %[cnt]\n\t"
        "brne 1b\n\t"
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

uint8_t duke_coproc_stream_2bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                    uint16_t src_y0, uint8_t line_count) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t y = 0u;

    while (y < line_count) {
        uint8_t rem = (uint8_t)(line_count - y);
        uint8_t cap_flag = COPROC_FB_READ_CAP256(1u);

        if (g_coproc_info.baud_tier >= 3u) {
            /* 3.58 Mbaud: 768 B UART (~34 lines) + SPI (~10 lines) = ~44 lines! */
            uint8_t budget = wait_blank_window_budget(18u);
            if (budget >= 44u)      cap_flag = COPROC_FB_READ_CAP256(3u);
            else if (budget >= 28u) cap_flag = COPROC_FB_READ_CAP256(2u);
            else                    cap_flag = COPROC_FB_READ_CAP256(1u);
        } else if (g_coproc_info.baud_tier == 2u) {
            /* 1.79 Mbaud: 512 B (~46 lines) or 256 B (~23 lines) */
            uint8_t budget = wait_blank_window_budget(26u);
            if (budget >= 54u)      cap_flag = COPROC_FB_READ_CAP256(2u);
            else                    cap_flag = COPROC_FB_READ_CAP256(1u);
        } else if (g_coproc_info.baud_tier == 1u) {
            /* 895k online PA7 mux: 256 B (~45 lines), fits cleanly in bottom VBLANK */
            (void)wait_blank_window_budget(46u);
            cap_flag = COPROC_FB_READ_CAP256(1u);
        } else {
            (void)wait_blank_window_budget(46u);
            cap_flag = COPROC_FB_READ_CAP256(1u);
        }

        coproc_cmd_fb_read_lines_t req;
        req.start_line = (uint16_t)(src_y0 + y);
        req.line_count = rem;
        req.pack_mode  = COPROC_FB_PACK_RLE;
        req.reserved   = cap_flag;

        tx_frame_hdr(COPROC_CMD_FB_READ_LINES, 0u, sizeof(req));
        const uint8_t *rp = (const uint8_t *)&req;
        for (uint8_t i = 0; i < sizeof(req); i++) duke_uart_tx_u8(rp[i]);

        uint8_t magic = 0u;
        for (uint8_t sk = 0; sk < 16u; sk++) {
            if (!rx_u8_body(&magic)) { g_coproc_info.err_count++; return 0u; }
            if (magic == COPROC_SYNC_MAGIC) break;
        }
        if (magic != COPROC_SYNC_MAGIC) { g_coproc_info.err_count++; return 0u; }

        uint8_t op = 0u, seq = 0u, flags = 0u, lo = 0u, hi = 0u;
        if (!rx_u8_body(&op) || !rx_u8_body(&seq) ||
            !rx_u8_body(&flags) || !rx_u8_body(&lo) ||
            !rx_u8_body(&hi)) { g_coproc_info.err_count++; return 0u; }
        uint16_t plen = (uint16_t)lo | ((uint16_t)hi << 8);
        if (op != COPROC_RSP_FB_LINES || plen < sizeof(coproc_rsp_fb_lines_t)) {
            uint8_t d = 0u;
            while (plen--) (void)rx_u8_body(&d);
            g_coproc_info.err_count++;
            return 0u;
        }

        coproc_rsp_fb_lines_t rsp;
        uint8_t *rsp_p = (uint8_t *)&rsp;
        for (uint8_t i = 0; i < sizeof(rsp); i++) {
            if (!rx_u8_body(&rsp_p[i])) { g_coproc_info.err_count++; return 0u; }
        }
        uint16_t body_len = (uint16_t)(plen - sizeof(rsp));
        uint8_t got_lines = (uint8_t)rsp.line_count;
        if (got_lines == 0u || body_len > sizeof(g_shared_scratch)) {
            uint8_t d = 0u;
            while (body_len--) (void)rx_u8_body(&d);
            if (!(flags & COPROC_FLAG_NO_CRC)) (void)rx_u8_body(&d);
            g_coproc_info.err_count++;
            return 0u;
        }

        /* Tight inline UART RX burst into g_shared_scratch (keeps up at 3.58 Mbaud!) */
        uint8_t *dst = g_shared_scratch;
        for (uint16_t i = 0; i < body_len; i++) {
            if (!rx_u8_body(dst)) { g_coproc_info.err_count++; return 0u; }
            dst++;
        }
        if (!(flags & COPROC_FLAG_NO_CRC)) {
            uint8_t crc = 0u;
            (void)rx_u8_body(&crc);
        }

        /* Decode RLE straight into SPI RAM at 18 cycles/byte (contiguous CS across blanking!) */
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
            if (rem_x) spi_write_run_18(0u, rem_x);
        }
        if (spi_open) spiram_seq_end();

        y = (uint8_t)(y + got_lines);
    }
    return 1u;
}

uint16_t duke_coproc_trng16(void) {
    if (!g_coproc_info.ready) return 0x1337u;
    coproc_cmd_state_hash_t req;
    req.slot_id = 0u;
    req.reserved = 0u;
    req.byte_offset = 0u;
    req.byte_len = 0u;
    wait_blank_window(10u);
    tx_frame_hdr(COPROC_CMD_STATE_HASH, 0u, sizeof(req));
    const uint8_t *rp = (const uint8_t *)&req;
    for (uint8_t i = 0; i < sizeof(req); i++) duke_uart_tx_u8(rp[i]);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    coproc_rsp_hash_trng_t rsp;
    if (!rx_frame(&op, (uint8_t *)&rsp, sizeof(rsp), &plen, 80u) ||
        op != COPROC_RSP_HASH_TRNG || plen < sizeof(rsp)) {
        return 0x1337u;
    }
    uint16_t v = (uint16_t)(rsp.hw_trng ^ (rsp.hw_trng >> 16));
    return v ? v : 0x1337u;
}

#else
void duke_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx) { (void)ubrr; (void)enable_rxtx; }
void duke_uart_rx_flush(void) {}
void duke_uart_tx_u8(uint8_t b) { (void)b; }
int16_t duke_uart_rx_pop(void) { return -1; }
uint8_t duke_uart_rx_count(void) { return 0; }
void duke_coproc_uart_pump(void) {}
uint8_t duke_coproc_init_standalone(void) { return 0; }
void duke_coproc_exit_standalone(void) {}
uint8_t duke_coproc_init_online_mux(uint16_t active_ubrr) { (void)active_ubrr; return 0; }
uint8_t duke_coproc_reset_and_fb(uint16_t w, uint16_t h, uint8_t clear_col) { (void)w;(void)h;(void)clear_col; return 0; }
uint8_t duke_coproc_upload_pgm(uint8_t s, uint8_t t, const void *p, uint16_t n) { (void)s;(void)t;(void)p;(void)n; return 0; }
uint8_t duke_coproc_upload_spiram(uint8_t s, uint8_t t, uint32_t a, uint16_t n) { (void)s;(void)t;(void)a;(void)n; return 0; }
uint8_t duke_coproc_upload_weapon_4bpp(uint8_t s, const uint8_t *p, const uint8_t *pal, uint16_t n) { (void)s;(void)p;(void)pal;(void)n; return 0; }
uint8_t duke_coproc_patch_ram(uint8_t s, uint8_t t, uint16_t o, uint16_t tot, const void *r, uint16_t l) { (void)s;(void)t;(void)o;(void)tot;(void)r;(void)l; return 0; }
void duke_coproc_portal_render(const coproc_cmd_portal_render_t *c, const coproc_portal_sprite_t *s, uint8_t n) { (void)c;(void)s;(void)n; }
void duke_coproc_fb_draw_begin(const uint8_t *o, uint16_t l) { (void)o;(void)l; }
uint8_t duke_coproc_fb_draw_wait(void) { return 0; }
uint8_t duke_coproc_fb_draw_sync(const uint8_t *o, uint16_t l) { (void)o;(void)l; return 0; }
uint8_t duke_coproc_stream_2bpp_rle(uint32_t b, uint8_t y0, uint16_t sy, uint8_t lc) { (void)b;(void)y0;(void)sy;(void)lc; return 0; }
uint16_t duke_coproc_trng16(void) { return 0x1337u; }
#endif
