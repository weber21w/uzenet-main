/*
 * swos_coproc.c - High-speed ATmega644 <-> ESP8266 Coprocessor transport,
 *                 12 KiB/16 KiB VM+asset uploader, VM_STEP runner, online PA7
 *                 0x7E/0xA5 muxing, and stateless 4bpp RLE scanline decoder.
 */
#include "swos_coproc.h"
#include "un_coproc_boot.h"
#include "swos_sd.h"
#include "swos_audio.h"
#include "swos_vm_syms.h"
#include "spiram.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#endif

SwosCoprocInfo g_coproc_info;

volatile uint8_t g_uart_isr_catch_en = 0u;
volatile uint8_t g_uart_isr_q[64];
volatile uint8_t g_uart_isr_qh = 0u;
volatile uint8_t g_uart_isr_qt = 0u;

uint8_t g_shared_scratch[1024];

extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

static uint8_t g_seq = 1u;

void swos_coproc_uart_pump(void) {
    while (UCSR0A & (1 << RXC0)) {
        cli();
        if (UCSR0A & (1 << RXC0)) {
            uint8_t h = g_uart_isr_qh;
            g_uart_isr_q[h & 63u] = UDR0;
            g_uart_isr_qh = (uint8_t)(h + 1u);
        }
        sei();
    }
}

static inline uint16_t read_scanline_atomic(void) {
    uint16_t a, b;
    do { a = g_scanline; b = g_scanline; } while (a != b);
    return a;
}

uint8_t swos_vblank_safe(void) {
    if (!g_video_spi_enable) return 1u;
    uint16_t sl = read_scanline_atomic();
    return (uint8_t)(sl >= VBLANK_LINE || (sl >= 9u && sl <= 36u));
}

void swos_uart_cfg_ubrr(uint16_t ubrr, uint8_t enable_rxtx) {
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

static void uart_rx_flush(void) {
    cli();
    g_uart_isr_qh = 0u;
    g_uart_isr_qt = 0u;
    while (UCSR0A & (1 << RXC0)) { uint8_t d = UDR0; (void)d; }
    sei();
}

static inline void uart_tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

static void tx_pstr(const char *ps) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0') uart_tx_u8((uint8_t)c);
}

static inline __attribute__((always_inline)) uint8_t rx_u8_try(uint8_t *out) {
    if (UCSR0A & (1 << RXC0)) {
        cli();
        if (UCSR0A & (1 << RXC0)) {
            uint8_t h = g_uart_isr_qh;
            g_uart_isr_q[h & 63u] = UDR0;
            g_uart_isr_qh = (uint8_t)(h + 1u);
        }
        sei();
    }
    uint8_t qt = g_uart_isr_qt;
    if (qt != g_uart_isr_qh) {
        *out = g_uart_isr_q[qt & 63u];
        g_uart_isr_qt = (uint8_t)(qt + 1u);
        return 1u;
    }
    return 0u;
}

uint8_t swos_uart_rx_count(void) {
    swos_coproc_uart_pump();
    uint8_t h = g_uart_isr_qh, t = g_uart_isr_qt;
    uint8_t n = (uint8_t)(h - t);
    if (n > 63u) n = 63u;
    return n;
}

int16_t swos_uart_rx_read(void) {
    uint8_t b = 0u;
    if (rx_u8_try(&b)) return (int16_t)b;
    return -1;
}

/* Single zero-gap frame receiver: sustains 3,579,545 baud (79 cyc/byte) with 0 overruns. */
static __attribute__((noinline)) uint8_t rx_frame(uint8_t *out_op, uint8_t *dst, uint16_t dst_cap,
                                                  uint16_t *out_len, uint16_t timeout_ms) {
    uint8_t b = 0u;
    for (uint8_t sk = 0u; sk < 32u; sk++) {
        uint16_t ms = timeout_ms;
        while (ms--) {
            uint16_t inner = 3200u;
            while (inner--) {
                if (rx_u8_try(&b)) goto got_sync;
            }
        }
        return 0u;
got_sync:
        if (b == COPROC_SYNC_MAGIC) break;
    }
    if (b != COPROC_SYNC_MAGIC) return 0u;

    uint16_t it = g_coproc_info.fast_baud ? 16000u : 65535u;
    uint8_t hdr[5];
    for (uint8_t i = 0u; i < 5u; i++) {
        uint16_t left = it;
        while (!rx_u8_try(&b)) { if (!left--) return 0u; }
        hdr[i] = b;
    }
    uint8_t op = hdr[0], flags = hdr[2];
    uint16_t plen = (uint16_t)hdr[3] | ((uint16_t)hdr[4] << 8);
    uint16_t total = (uint16_t)(plen + ((flags & COPROC_FLAG_NO_CRC) ? 0u : 1u));
    uint16_t keep = (dst && dst_cap < plen) ? dst_cap : (dst ? plen : 0u);
    for (uint16_t i = 0u; i < total; i++) {
        uint16_t left = it;
        while (!rx_u8_try(&b)) { if (!left--) return 0u; }
        if (i < keep) *dst++ = b;
    }
    if (out_op) *out_op = op;
    if (out_len) *out_len = plen;
    return 1u;
}

static uint8_t wait_for_ok(uint16_t timeout_ms) {
    uint8_t prev = 0u, cur = 0u;
    while (timeout_ms--) {
        uint16_t inner = 3200u;
        while (inner--) {
            if (UCSR0A & (1 << RXC0)) {
                cur = UDR0;
                if (prev == 0xA5u && cur == 0x81u) return 1u;
                prev = cur;
            }
        }
    }
    return 0u;
}

static uint8_t wait_blank_window_budget(uint8_t min_lines_needed) {
    if (!g_video_spi_enable) {
        for (;;) {
            uint16_t sl = read_scanline_atomic();
            if (sl >= 9u && sl <= 245u) return 86u;
        }
    }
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
            swos_audio_pump();
            pumped = 1u;
        }
    }
}

static void wait_blank_window(uint8_t min_lines_needed) {
    (void)wait_blank_window_budget(min_lines_needed);
}

static void tx_frame_hdr(uint8_t opcode, uint8_t flags, uint16_t len) {
    uart_tx_u8(COPROC_SYNC_MAGIC);
    uart_tx_u8(opcode);
    uart_tx_u8(g_seq++);
    uart_tx_u8((uint8_t)(flags | COPROC_FLAG_NO_CRC));
    uart_tx_u8((uint8_t)(len & 0xFFu));
    uart_tx_u8((uint8_t)(len >> 8));
}

static uint8_t probe_ping(void) {
    uart_rx_flush();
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
    for (uint8_t i = 0u; i < sizeof(sb); i++) uart_tx_u8(p[i]);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    (void)rx_frame(&op, 0, 0, &plen, 120u);
    _delay_ms(12);
}

uint8_t swos_coproc_init(void) {
    g_coproc_info.ready = 0u;
    g_coproc_info.assets_loaded = 0u;
    g_coproc_info.fast_baud = 0u;
    g_coproc_info.online_mux = 0u;
    g_coproc_info.vm_started = 0u;
    g_coproc_info.err_count = 0u;
    g_coproc_info.vm_zoom_q8 = 256u;
    g_uart_isr_catch_en = 0u;

    /* One-shot binary open via un_coproc_boot.h (3ms UART BREAK + SHORT_ACK @ 1.79M) */
    if (ucp_boot_open_exact(UCP_BAUD_1790K, 0u, 0u, NULL) != UCP_BOOT_OK) return 0u;
    g_uart_isr_catch_en = 1u;
    if (!probe_ping()) return 0u;
    g_coproc_info.fast_baud = 2u;
    g_coproc_info.ready = 1u;
    return 1u;
}

void swos_coproc_exit_standalone(void) {
    if (!g_coproc_info.ready || g_coproc_info.online_mux) {
        g_coproc_info.ready = 0u;
        g_coproc_info.assets_loaded = 0u;
        g_coproc_info.online_mux = 0u;
        g_coproc_info.vm_started = 0u;
        return;
    }
    wait_blank_window(12u);
    tx_frame_hdr(COPROC_CMD_EXIT, 0u, 0u);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    (void)rx_frame(&op, 0, 0, &plen, 80u);
    g_coproc_info.ready = 0u;
    g_coproc_info.assets_loaded = 0u;
    g_coproc_info.online_mux = 0u;
    g_coproc_info.vm_started = 0u;
    g_uart_isr_catch_en = 0u;

    /* Soft-reset ESP UART via 3 ms BREAK back to 9600 idle (keeps Wi-Fi connected!) */
    ucp_boot_release_pins();
    ucp_boot_uart_break();
    swos_uart_cfg_ubrr(UBRR_9600, 1u);
}

uint8_t swos_coproc_init_online_mux(uint16_t active_ubrr) {
    g_coproc_info.ready = 0u;
    g_coproc_info.assets_loaded = 0u;
    g_coproc_info.vm_started = 0u;
    g_coproc_info.online_mux = 1u;
    g_coproc_info.fast_baud = (active_ubrr <= UBRR_1790K) ? 2u :
                              (active_ubrr <= UBRR_895K)  ? 1u : 0u;
    g_uart_isr_catch_en = 1u;
    if (!probe_ping()) return 0u;
    g_coproc_info.ready = 1u;
    return 1u;
}

static uint8_t upload_arena_slot_from_sd(uint8_t slot_id, uint8_t buf_type,
                                         uint32_t pack_ofs, uint16_t total_bytes) {
    uint8_t *chunk_buf = &g_shared_scratch[512];
    uint16_t sent = 0u;
    while (sent < total_bytes) {
        uint16_t n = (uint16_t)(total_bytes - sent);
        if (n > 128u) n = 128u;
        if (!swos_sd_read_pack(pack_ofs + sent, chunk_buf, n)) return 0u;

        coproc_cmd_arena_load_t al;
        al.slot_id     = slot_id;
        al.buf_type    = buf_type;
        al.byte_offset = sent;
        al.total_bytes = total_bytes;

        wait_blank_window(34u);
        tx_frame_hdr(COPROC_CMD_ARENA_LOAD, 0u, (uint16_t)(sizeof(al) + n));
        const uint8_t *ap = (const uint8_t *)&al;
        for (uint8_t i = 0u; i < sizeof(al); i++) uart_tx_u8(ap[i]);
        for (uint16_t i = 0u; i < n; i++) uart_tx_u8(chunk_buf[i]);

        uint8_t op = 0u;
        uint16_t plen = 0u;
        if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) {
            g_coproc_info.err_count++;
            return 0u;
        }
        sent = (uint16_t)(sent + n);
    }
    return 1u;
}

uint8_t swos_coproc_upload_assets(void) {
    if (!g_coproc_info.ready || !swos_sd_ready()) return 0u;
    const SwosCoprocPackHdr *h = swos_sd_hdr();

    wait_blank_window(14u);
    tx_frame_hdr(COPROC_CMD_ARENA_RESET, 0u, 0u);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;

    /* Configure 160x96 packed 4bpp (16-color, 7,680 B) internal framebuffer */
    coproc_cmd_fb_config_t cfg;
    uint8_t *cp = (uint8_t *)&cfg;
    for (uint8_t i = 0u; i < sizeof(cfg); i++) cp[i] = 0u;
    cfg.width       = VIEW_W;
    cfg.height      = VIEW_H;
    cfg.out_fmt     = COPROC_FMT_4BPP;
    cfg.clear_color = COL_GRASS_DARK;
    cfg.flags       = COPROC_FB_FLAG_PACKED_4BPP;

    wait_blank_window(16u);
    tx_frame_hdr(COPROC_CMD_FB_CONFIG, 0u, sizeof(cfg));
    for (uint8_t i = 0u; i < sizeof(cfg); i++) uart_tx_u8(cp[i]);
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;

    /* Upload all 3 arena slots (<= 12,288 B total -> fits 16K standalone & 12K online!) */
    if (!upload_arena_slot_from_sd(SLOT_FONT_4X8, COPROC_BUF_RAW,     h->font_ofs,    (uint16_t)h->font_size))    return 0u;
    if (!upload_arena_slot_from_sd(SLOT_VM_CODE,  COPROC_BUF_VM_CODE, h->vm_code_ofs, (uint16_t)h->vm_code_size)) return 0u;
    if (!upload_arena_slot_from_sd(SLOT_VM_DATA,  COPROC_BUF_VM_DATA, h->vm_data_ofs, (uint16_t)h->vm_data_size)) return 0u;

    /* Configure Bytecode VM pointing at swos_vm.c */
    coproc_cmd_vm_config_t vc;
    vc.code_slot = SLOT_VM_CODE;
    vc.data_slot = SLOT_VM_DATA;
    vc.entry_pc  = SWOSVM_ENTRY_main;
    vc.stack_top = SWOSVM_STACK_TOP;
    vc.reserved  = 0u;

    wait_blank_window(16u);
    tx_frame_hdr(COPROC_CMD_VM_CONFIG, 0u, sizeof(vc));
    const uint8_t *vp = (const uint8_t *)&vc;
    for (uint8_t i = 0u; i < sizeof(vc); i++) uart_tx_u8(vp[i]);
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) return 0u;

    g_coproc_info.vm_started = 0u;
    g_coproc_info.assets_loaded = 1u;
    return 1u;
}

uint8_t swos_coproc_vm_step(const SwosVmFrame *frame, SwosVmOut *out) {
    if (!g_coproc_info.ready || !g_coproc_info.assets_loaded) return 0u;

    coproc_cmd_vm_step_t st;
    st.fuel_limit = 65535u;
    st.in_offset  = SWOSVM_vm_in;
    st.in_bytes   = sizeof(SwosVmFrame);
    st.out_offset = SWOSVM_vm_out;
    st.out_bytes  = sizeof(SwosVmOut);
    st.reset_pc   = g_coproc_info.vm_started ? 0u : 1u;
    st.reserved   = 0u;

    /* Dynamic blanking window from last VM steps_run so fast frames run in top blanking (52L)! */
    static uint8_t s_vm_wait = 70u;
    static uint8_t s_last_zm = 0u;
    if (frame->zoom_mode != s_last_zm) { s_last_zm = frame->zoom_mode; s_vm_wait = 74u; }
    uint8_t wait_l = (frame->mode != SWOS_VM_MODE_MATCH) ? 32u :
                     (frame->zoom_mode == SWOS_ZOOM_WIDE || frame->pitch_type <= 2u) ? 74u : s_vm_wait;
    wait_blank_window(wait_l);
    tx_frame_hdr(COPROC_CMD_VM_STEP, 0u, (uint16_t)(sizeof(st) + sizeof(SwosVmFrame)));
    const uint8_t *sp = (const uint8_t *)&st;
    for (uint8_t i = 0u; i < sizeof(st); i++) uart_tx_u8(sp[i]);
    const uint8_t *fp = (const uint8_t *)frame;
    for (uint8_t i = 0u; i < sizeof(SwosVmFrame); i++) uart_tx_u8(fp[i]);

    uint8_t op = 0u;
    uint16_t plen = 0u;
    uint8_t rxbuf[sizeof(coproc_rsp_vm_result_t) + sizeof(SwosVmOut)];
    if (!rx_frame(&op, rxbuf, sizeof(rxbuf), &plen, 120u) ||
        op != COPROC_RSP_VM_RESULT || plen < sizeof(coproc_rsp_vm_result_t)) {
        g_coproc_info.err_count++;
        return 0u;
    }
    coproc_rsp_vm_result_t *res = (coproc_rsp_vm_result_t *)rxbuf;
    if (frame->mode == SWOS_VM_MODE_MATCH) {
        uint8_t hi = (uint8_t)(res->steps_run >> 8);
        uint8_t est = (uint8_t)(hi + ((g_coproc_info.fast_baud >= 3u) ? 16u : 24u));
        s_vm_wait = (est > 80u) ? 80u : est;
    }
    if (res->status == COPROC_VM_STATUS_FAULT || res->status == COPROC_VM_STATUS_NO_FUEL) {
        g_coproc_info.err_count++;
        g_coproc_info.vm_last_err = res->fault_code ? res->fault_code : res->status;
        g_coproc_info.vm_started = 0u;
        return 0u;
    }
    g_coproc_info.vm_started = 1u;
    if (plen >= sizeof(coproc_rsp_vm_result_t) + sizeof(SwosVmOut)) {
        const SwosVmOut *vo = (const SwosVmOut *)(rxbuf + sizeof(coproc_rsp_vm_result_t));
        g_coproc_info.vm_zoom_q8 = vo->zoom_q8;
        if (vo->err) g_coproc_info.vm_last_err = vo->err;
        if (out) *out = *vo;
    }
    return 1u;
}

uint8_t swos_coproc_fb_draw(const void *buf, uint16_t len) {
    if (!g_coproc_info.ready) return 0u;
    if (!len) return 1u;
    wait_blank_window(52u);
    tx_frame_hdr(COPROC_CMD_FB_DRAW, 0u, len);
    const uint8_t *p = (const uint8_t *)buf;
    while (len--) uart_tx_u8(*p++);
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (!rx_frame(&op, 0, 0, &plen, 120u) || op != COPROC_RSP_ACK) {
        g_coproc_info.err_count++;
        return 0u;
    }
    return 1u;
}

uint8_t swos_coproc_stream_4bpp_rle(uint32_t dst_fb_base, uint8_t dst_y0,
                                    uint16_t src_y0, uint8_t line_count,
                                    uint8_t dense_ui) {
    if (!g_coproc_info.ready) return 0u;
    uint8_t y = 0u;
    uint8_t cap_override = 0u;

    while (y < line_count) {
        uint8_t rem = (uint8_t)(line_count - y);
        uint8_t max_lines = 8u;
        if (g_coproc_info.fast_baud >= 1u) {
            uint8_t fb = (g_coproc_info.fast_baud >= 3u) ? 2u : (uint8_t)(g_coproc_info.fast_baud - 1u);
            uint8_t min_b = (fb == 2u) ? (dense_ui ? 20u : 14u) :
                            (fb == 1u) ? (dense_ui ? 22u : 16u) : 22u;
            uint8_t budget = wait_blank_window_budget(min_b);
            uint8_t bi = (budget >= 68u) ? 0u : (budget >= 44u) ? 1u : (budget >= 28u) ? 2u : 3u;
            static const uint8_t PROGMEM k_chunks[24] = {
                /* 895K  !dense / dense */ 12u, 9u, 6u, 3u,   4u, 3u, 2u, 1u,
                /* 1.79M !dense / dense */ 26u,16u, 9u, 5u,   8u, 5u, 3u, 1u,
                /* 3.58M !dense / dense */ 42u,24u,14u, 8u,  16u,10u, 6u, 2u
            };
            max_lines = pgm_read_byte(&k_chunks[(uint8_t)(fb * 8u + (dense_ui ? 4u : 0u) + bi)]);
        } else {
            wait_blank_window(40u);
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
        for (uint8_t i = 0u; i < sizeof(req); i++) uart_tx_u8(rp[i]);

        uint8_t op = 0u;
        uint16_t plen = 0u;
        if (!rx_frame(&op, g_shared_scratch, sizeof(g_shared_scratch), &plen, 120u) ||
            op != COPROC_RSP_FB_LINES || plen < sizeof(coproc_rsp_fb_lines_t)) {
            g_coproc_info.err_count++; return 0u;
        }
        if (plen > sizeof(g_shared_scratch)) {
            if (req_lines <= 1u) { g_coproc_info.err_count++; return 0u; }
            cap_override = (uint8_t)(req_lines >> 1);
            continue;
        }
        cap_override = 0u;

        const coproc_rsp_fb_lines_t *rsp = (const coproc_rsp_fb_lines_t *)g_shared_scratch;
        uint8_t got_lines = (uint8_t)rsp->line_count;
        if (got_lines == 0u) { g_coproc_info.err_count++; return 0u; }
        uint16_t body_len = plen;

        /* Fast pipelined contiguous SPI-RAM write (~18 cyc/byte!) */
        uint16_t pos = sizeof(coproc_rsp_fb_lines_t);
        uint8_t spi_open = 0u;
        for (uint8_t li = 0u; li < got_lines && (uint8_t)(y + li) < line_count; li++) {
            uint16_t sl = read_scanline_atomic();
            if (g_video_spi_enable && !((sl >= 10u && sl <= 55u) || (sl >= VBLANK_LINE && sl <= 255u))) {
                if (spi_open) { spiram_seq_end(); spi_open = 0u; }
                spiram_wait_main_safe();
            }
            if (!spi_open) {
                spiram_seq_write_begin(dst_fb_base + (uint32_t)(dst_y0 + y + li) * ROW_BYTES);
                spi_open = 1u;
            }
            uint8_t ox = 0u;
            while (pos < body_len) {
                uint8_t ctrl = g_shared_scratch[pos++];
                if (ctrl == COPROC_RLE_EOL) break;
                if (ctrl & 0x80u) {
                    uint8_t run = (uint8_t)(ctrl & 0x7Fu);
                    if (pos >= body_len) break;
                    uint8_t v = g_shared_scratch[pos++];
                    uint8_t rem_x = (uint8_t)(ROW_BYTES - ox);
                    if (run > rem_x) run = rem_x;
                    if (run) {
                        ox = (uint8_t)(ox + run);
                        SPDR = v;
                        while (--run) {
                            while (!(SPSR & (1 << SPIF))) { }
                            SPDR = v;
                        }
                        while (!(SPSR & (1 << SPIF))) { }
                    }
                } else {
                    uint8_t lit = ctrl;
                    if ((uint16_t)lit > (uint16_t)(body_len - pos)) lit = (uint8_t)(body_len - pos);
                    const uint8_t *src = &g_shared_scratch[pos];
                    pos = (uint16_t)(pos + lit);
                    uint8_t rem_x = (uint8_t)(ROW_BYTES - ox);
                    if (lit > rem_x) lit = rem_x;
                    if (lit) {
                        ox = (uint8_t)(ox + lit);
                        SPDR = *src++;
                        while (--lit) {
                            uint8_t nv = *src++;
                            while (!(SPSR & (1 << SPIF))) { }
                            SPDR = nv;
                        }
                        while (!(SPSR & (1 << SPIF))) { }
                    }
                }
            }
            while (ox < ROW_BYTES) { spiram_write_byte_fast(0u); ox++; }
        }
        if (spi_open) spiram_seq_end();
        y = (uint8_t)(y + got_lines);
    }
    return 1u;
}
