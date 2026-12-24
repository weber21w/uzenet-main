/*
 * coproc_uzenet.c - Native cuzebox-ex / UzeNet ESP8266 Coprocessor + UMX1 adapter.
 *
 * Streams Stream-1 UMX_DATA directly UDR0 -> 124 KiB SPI RAM ring (wrap-safe so it
 * never overwrites the 4 KiB 160x88 CCC framebuffer at SPIRAM_FB_BASE = 0x1F000).
 * Uses paced Stream-0 pull (UCP_UMX_CTRL_S0_PULL = 0x21) so multi-packet Search and
 * Thumbnail replies never overflow CU_UMX_EVQ_CAP=4!
 */
#include "coproc_if.h"
#include "uart_burst.h"
#include "spiram_ring.h"
#include "stream_decoder.h"
#include "uzenettube_config.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

static inline uint16_t read_scanline_atomic(void) {
    uint8_t sreg = SREG;
    cli();
    uint16_t sl = g_scanline;
    SREG = sreg;
    return sl;
}

/* Wait for a clean blank-line window before sending/polling a 3.58 Mbaud UCP packet
 * so a 1,750-cycle active scanline ISR NEVER fires mid-packet and drops UDR0 bytes! */
static void wait_uart_safe_window(void) {
    if (!g_video_spi_enable) return;
    for (;;) {
        uint16_t sl = read_scanline_atomic();
        if ((sl >= 192u && sl <= 254u) || (sl >= 9u && sl <= 32u)) return;
    }
}

static uint8_t g_ucp_ready = 0;
static uint8_t g_turbo_358 = 0;
static uint8_t g_umx_inflight = 0;
static uint8_t g_umx_idle_frames = 0;

volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[8];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;

static void uart_rx_flush_all(void) {
    cli();
    g_uart_isr_qh = 0;
    g_uart_isr_qt = 0;
    while (UCSR0A & (1 << RXC0)) {
        uint8_t dummy = UDR0;
        (void)dummy;
    }
    sei();
}

uint8_t coproc_is_turbo(void) {
    return g_turbo_358;
}

/* Tiny Stream-0 control reassembly scratch (64 B, paced <=60 B per UMX1 packet) */
static uint8_t g_s0_buf[64];
static uint8_t g_s0_pos = 0;
static uint8_t g_s0_len = 0;
static uint8_t g_s0_got_chunk = 0;

static inline void tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

static void tx_pstr(const char *ps) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0') {
        tx_u8((uint8_t)c);
    }
}

static uint8_t rx_u8_timeout(uint8_t *out, uint16_t timeout_ms) {
    while (timeout_ms--) {
        uint16_t inner = 3500;
        while (inner--) {
            if (g_uart_isr_qt != g_uart_isr_qh || (UCSR0A & (1 << RXC0))) {
                cli();
                if (g_uart_isr_qt != g_uart_isr_qh) {
                    *out = g_uart_isr_q[g_uart_isr_qt++ & 7u];
                    sei();
                    return 1;
                }
                if (UCSR0A & (1 << RXC0)) {
                    *out = UDR0;
                    sei();
                    return 1;
                }
                sei();
            }
        }
    }
    return 0;
}

static uint8_t rx_u8_fast(uint8_t *out, uint16_t iters) {
    while (iters--) {
        if (g_uart_isr_qt != g_uart_isr_qh || (UCSR0A & (1 << RXC0))) {
            cli();
            if (g_uart_isr_qt != g_uart_isr_qh) {
                *out = g_uart_isr_q[g_uart_isr_qt++ & 7u];
                sei();
                return 1;
            }
            if (UCSR0A & (1 << RXC0)) {
                *out = UDR0;
                sei();
                return 1;
            }
            sei();
        }
    }
    return 0;
}

static uint8_t wait_for_ok(uint16_t timeout_ms) {
    uint8_t prev = 0, cur = 0;
    while (timeout_ms--) {
        uint16_t inner = 3500;
        while (inner--) {
            if (UCSR0A & (1 << RXC0)) {
                cur = UDR0;
                if (prev == 'O' && cur == 'K') return 1;
                prev = cur;
            }
        }
    }
    return 0;
}

static void ucp_send_short(uint8_t opcode, const uint8_t *payload, uint8_t len) {
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(opcode);
    tx_u8(len);
    for (uint8_t i = 0; i < len; i++) tx_u8(payload[i]);
}

static void ucp_umx_send(uint8_t stream_id, const uint8_t *data, uint8_t len) {
    wait_uart_safe_window();
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_UMX_IO);
    tx_u8((uint8_t)(4 + len));
    tx_u8(UCP_UMX_OP_SEND);
    tx_u8(stream_id);
    tx_u8(UCP_UMX_FLAG_UNRELIABLE);
    tx_u8(0);
    for (uint8_t i = 0; i < len; i++) tx_u8(data[i]);

    uint8_t m = 0, op = 0, rlen = 0, dummy = 0;
    for (uint8_t sk = 0; sk < 8; sk++) {
        if (!rx_u8_fast(&m, 4000)) return;
        if (m == UCP_SYNC_SHORT || m == UCP_SYNC_MAGIC) break;
    }
    if (m == UCP_SYNC_SHORT) {
        if (!rx_u8_fast(&op, 1500) || !rx_u8_fast(&rlen, 1500)) return;
        while (rlen--) (void)rx_u8_fast(&dummy, 1500);
    } else if (m == UCP_SYNC_MAGIC) {
        uint8_t lo = 0, hi = 0;
        if (!rx_u8_fast(&op, 1500) || !rx_u8_fast(&dummy, 1500) ||
            !rx_u8_fast(&dummy, 1500) || !rx_u8_fast(&lo, 1500) ||
            !rx_u8_fast(&hi, 1500)) return;
        uint16_t n = (uint16_t)lo | ((uint16_t)hi << 8);
        while (n--) (void)rx_u8_fast(&dummy, 1500);
        (void)rx_u8_fast(&dummy, 1500); /* CRC */
    }
}

static uint8_t ucp_umx_poll_one(SpiRamRing *ring, uint16_t *out_s1_bytes) {
    static const uint8_t poll_cmd[4] PROGMEM = { UCP_UMX_OP_POLL, 0, 0, 0 };
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_UMX_IO);
    tx_u8(4);
    for (uint8_t i = 0; i < 4; i++) tx_u8(pgm_read_byte(&poll_cmd[i]));

    uint8_t magic = 0, op = 0;
    uint16_t rlen = 0;
    for (uint8_t sk = 0; sk < 16; sk++) {
        if (!rx_u8_fast(&magic, 5000)) return 0;
        if (magic == UCP_SYNC_SHORT || magic == UCP_SYNC_MAGIC) break;
    }

    if (magic == UCP_SYNC_SHORT) {
        uint8_t l8 = 0;
        if (!rx_u8_fast(&op, 1500) || !rx_u8_fast(&l8, 1500)) return 0;
        rlen = l8;
    } else if (magic == UCP_SYNC_MAGIC) {
        uint8_t seq = 0, flags = 0, lo = 0, hi = 0;
        if (!rx_u8_fast(&op, 1500) || !rx_u8_fast(&seq, 1500) ||
            !rx_u8_fast(&flags, 1500) || !rx_u8_fast(&lo, 1500) ||
            !rx_u8_fast(&hi, 1500)) return 0;
        rlen = (uint16_t)lo | ((uint16_t)hi << 8);
    } else {
        return 0;
    }

    if (op != UCP_RSP_UMX_IO || rlen < 6) {
        uint8_t d = 0;
        while (rlen--) (void)rx_u8_fast(&d, 1500);
        return 0;
    }

    uint8_t rhdr[6];
    for (uint8_t i = 0; i < 6; i++) {
        if (!rx_u8_fast(&rhdr[i], 1500)) return 0;
    }
    uint8_t ev_type   = rhdr[1];
    uint8_t stream_id = rhdr[2];
    uint8_t pending   = rhdr[5];
    uint16_t dlen     = (uint16_t)(rlen - 6);

    if (ev_type == UCP_UMX_TYPE_DATA && stream_id == 1 && ring != 0 && dlen > 0) {
        uint32_t free_sp = SPIRAM_SIZE - ring->count;
        if ((uint32_t)dlen <= free_sp) {
            uint32_t wh = ring->write_head;
            spiram_seq_write_begin(wh);
            for (uint16_t i = 0; i < dlen; i++) {
                uint8_t b = 0;
                if (!rx_u8_fast(&b, 1500)) {
                    spiram_seq_end();
                    return 0;
                }
                if (wh == SPIRAM_SIZE) {
                    spiram_seq_end();
                    wh = 0;
                    spiram_seq_write_begin(0);
                }
                spiram_write_byte_fast(b);
                wh++;
            }
            spiram_seq_end();
            if (wh >= SPIRAM_SIZE) wh -= SPIRAM_SIZE;
            ring->write_head = wh;
            ring->count += dlen;
            if (out_s1_bytes) *out_s1_bytes += dlen;
        } else {
            uint8_t d = 0;
            while (dlen--) (void)rx_u8_fast(&d, 1500);
        }
    } else if (ev_type == UCP_UMX_TYPE_DATA && stream_id == 0 && dlen > 0) {
        g_s0_pos = 0;
        g_s0_len = 0;
        for (uint16_t i = 0; i < dlen; i++) {
            uint8_t b = 0;
            if (!rx_u8_fast(&b, 1500)) return 0;
            if (g_s0_len < sizeof(g_s0_buf)) g_s0_buf[g_s0_len++] = b;
        }
        g_s0_got_chunk = 1;
    } else {
        uint8_t d = 0;
        while (dlen--) (void)rx_u8_fast(&d, 1500);
    }

    if (magic == UCP_SYNC_MAGIC) {
        uint8_t crc_dummy = 0;
        (void)rx_u8_fast(&crc_dummy, 1500);
    }
    return pending;
}

static uint8_t s0_next_byte(uint8_t *out, uint16_t timeout_ms) {
    uint8_t pull_cooldown = 0;
    while (g_s0_pos >= g_s0_len) {
        if (timeout_ms == 0) return 0;
        wait_uart_safe_window();
        (void)ucp_umx_poll_one(0, 0);
        if (g_s0_pos < g_s0_len) break;
        /* Only send 0x21 pull AFTER chunk 0 has arrived (server auto-sends chunk 0
         * when SEARCH/THUMB/PLAY completes; never spam 0x21 while yt-dlp is running!) */
        if (g_s0_got_chunk) {
            if (pull_cooldown == 0) {
                uint8_t pull[2] = { UCP_UMX_CTRL_S0_PULL, 1 };
                ucp_umx_send(0, pull, 2);
                pull_cooldown = 125; /* 250 ms retry only if a UDP packet drops */
            } else {
                pull_cooldown--;
            }
        }
        _delay_ms(2);
        timeout_ms = (timeout_ms >= 2) ? (uint16_t)(timeout_ms - 2) : 0;
    }
    *out = g_s0_buf[g_s0_pos++];
    return 1;
}

static void ucp_send_set_baud(uint32_t baud) {
    uint8_t pl[8] = {
        (uint8_t)(baud & 0xFFu),
        (uint8_t)((baud >> 8) & 0xFFu),
        (uint8_t)((baud >> 16) & 0xFFu),
        (uint8_t)((baud >> 24) & 0xFFu),
        0, 0, 0, 0
    };
    ucp_send_short(UCP_CMD_SET_BAUD, pl, 8);
    uint8_t d = 0;
    for (uint8_t i = 0; i < 4; i++) (void)rx_u8_timeout(&d, 15);
    /* Wait briefly for ESP8266 uart_wait_tx_done + baud flip */
    _delay_ms(5);
}

/* Verify local AVR<->ESP UCP link health at the current baud (2 clean OP_POLL round-trips) */
static uint8_t ucp_probe_link(void) {
    for (uint8_t attempt = 0; attempt < 2; attempt++) {
        uart_rx_flush_all();
        tx_u8(UCP_SYNC_SHORT);
        tx_u8(UCP_CMD_UMX_IO);
        tx_u8(4);
        tx_u8(UCP_UMX_OP_POLL);
        tx_u8(0); tx_u8(0); tx_u8(0);

        uint8_t m = 0, op = 0, rlen = 0, d = 0;
        if (!rx_u8_timeout(&m, 40) || m != UCP_SYNC_SHORT) return 0;
        if (!rx_u8_timeout(&op, 20) || op != UCP_RSP_UMX_IO) return 0;
        if (!rx_u8_timeout(&rlen, 20) || rlen < 6) return 0;
        while (rlen--) {
            if (!rx_u8_timeout(&d, 20)) return 0;
        }
    }
    return 1;
}

void coproc_init(void) {
    DDRD  |= (1 << PD3);
    PORTD |= (1 << PD3);
    g_uart_isr_catch_en = 0;
    uart_burst_init(UBRR_115200);
    uart_rx_flush_all();
    g_ucp_ready = 0;
    g_turbo_358 = 0;
    g_umx_inflight = 0;
    g_umx_idle_frames = 0;
    g_s0_pos = g_s0_len = 0;
    g_s0_got_chunk = 0;

    for (uint16_t ms = 0; ms < 350; ms++) {
        while (UCSR0A & (1 << RXC0)) {
            uint8_t dummy = UDR0;
            (void)dummy;
        }
        _delay_ms(1);
    }

    tx_pstr(PSTR("AT+UNMUX=1,\"" UZENETTUBE_UMX_SID "\",\"" UZENETTUBE_UMX_KEY "\",\""
                 UZENETTUBE_UMX_HOST "\"," UZENETTUBE_UMX_PORT "\r\n"));
    if (!wait_for_ok(1000)) return;
    _delay_ms(50);

    tx_pstr(PSTR("AT+UNMUX=2,0,4,\"ctrl\"\r\n"));
    (void)wait_for_ok(500);
    tx_pstr(PSTR("AT+UNMUX=2,1,5,\"av\"\r\n"));
    (void)wait_for_ok(500);

    /* Binary CRC-8 COPROC_CMD_PING open probe (replaces AT+COPROC=1) */
    {
        static const uint8_t p_open[7] PROGMEM = { 0xA5u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x7Au };
        uart_rx_flush_all();
        for (uint8_t k = 0; k < 7; k++) tx_u8(pgm_read_byte(p_open + k));
        uint8_t seen = 0, ok = 0, b = 0;
        for (uint8_t k = 0; k < 48; k++) {
            if (!rx_u8_timeout(&b, 12)) break;
            if (b == 0x81u && seen) { ok = 1; break; }
            seen = (b == 0xA5u);
        }
        if (!ok) return;
        _delay_ms(30);
    }

    /* Enable blank-line HSYNC UART RX catch before switching to high baud */
    uart_rx_flush_all();
    g_uart_isr_catch_en = 1;

    /* 1. Try 3.58 Mbaud turbo (UBRR0=0, U2X0=1 = 3,579,545 baud) and verify clean UCP round-trip */
    ucp_send_set_baud(UZENETTUBE_TURBO_BAUD);
    uart_burst_init(UZENETTUBE_TURBO_UBRR);
    if (ucp_probe_link()) {
        g_turbo_358 = 1;
        g_ucp_ready = 1;
        return;
    }

    /* 2. Auto-fallback to proven 1.79 Mbaud (UBRR0=1, U2X0=1 = 1,789,773 baud, -0.67% err) */
    ucp_send_set_baud(UZENETTUBE_DEFAULT_BAUD);
    uart_burst_init(UBRR_115200);
    ucp_send_set_baud(UZENETTUBE_DEFAULT_BAUD);
    uart_burst_init(UZENETTUBE_DEFAULT_UBRR);
    uart_rx_flush_all();
    g_turbo_358 = 0;
    g_ucp_ready = 1;
}

void coproc_send_raw(const uint8_t *frame, uint16_t len) {
    if (!g_ucp_ready) return;
    g_s0_pos = 0;
    g_s0_len = 0;
    g_s0_got_chunk = 0;
    uint16_t off = 0;
    while (off < len) {
        uint8_t chunk = (uint8_t)((len - off > 32) ? 32 : (len - off));
        ucp_umx_send(0, frame + off, chunk);
        off += chunk;
    }
}

uint8_t coproc_recv_header(uint8_t *msg_type, uint16_t *payload_len, uint16_t timeout_ms) {
    if (!g_ucp_ready) return 0;
    uint8_t b0 = 0, b1 = 0, b2 = 0;
    if (!s0_next_byte(&b0, timeout_ms)) return 0;
    if (!s0_next_byte(&b1, 500)) return 0;
    if (!s0_next_byte(&b2, 500)) return 0;
    *msg_type = b0;
    *payload_len = (uint16_t)b1 | ((uint16_t)b2 << 8);
    return 1;
}

uint8_t coproc_recv_payload(uint8_t *dst, uint16_t len, uint16_t max_dst) {
    for (uint16_t i = 0; i < len; i++) {
        uint8_t b = 0;
        if (!s0_next_byte(&b, 500)) return 0;
        if (dst && i < max_dst) dst[i] = b;
    }
    return 1;
}

/* Receive MSG_THUMB_DATA (row-interleaved 160x88 keyframe slice) straight into SPI RAM FB!
 * Caller must disable ISR SPI video prefetch (`g_video_spi_enable = 0`) around thumbnail fetch. */
uint8_t coproc_recv_thumb_direct(uint16_t payload_len) {
    if (payload_len < 2) return coproc_recv_payload(0, payload_len, 0);
    uint8_t o_lo = 0, o_hi = 0;
    if (!s0_next_byte(&o_lo, 500) || !s0_next_byte(&o_hi, 500)) return 0;
    uint16_t off = (uint16_t)o_lo | ((uint16_t)o_hi << 8);
    uint16_t rem = (uint16_t)(payload_len - 2);
    uint8_t chunk[32];
    while (rem > 0) {
        uint8_t n = (rem > sizeof(chunk)) ? (uint8_t)sizeof(chunk) : (uint8_t)rem;
        for (uint8_t i = 0; i < n; i++) {
            if (!s0_next_byte(&chunk[i], 500)) return 0;
        }
        if (off < KEYFRAME_BYTES) {
            uint16_t w = n;
            if ((uint32_t)off + w > KEYFRAME_BYTES) w = (uint16_t)(KEYFRAME_BYTES - off);
            spiram_raw_write(SPIRAM_FB_BASE + off, chunk, w);
        }
        off += n;
        rem -= n;
    }
    return 1;
}

void coproc_enter_stream_mode(uint16_t ubrr_val) {
    (void)ubrr_val;
    g_umx_inflight = 0;
    g_umx_idle_frames = 0;
}

void coproc_exit_stream_mode(void) {
    g_umx_inflight = 0;
    g_umx_idle_frames = 0;
    _delay_ms(20);
    for (uint8_t i = 0; i < 8; i++) {
        if (ucp_umx_poll_one(0, 0) == 0) break;
    }
    g_s0_pos = 0;
    g_s0_len = 0;
}

void coproc_set_stream_rate(uint8_t kbps) {
    if (!g_ucp_ready) return;
    uint16_t sl = read_scanline_atomic();
    if ((sl >= 192u && sl <= 259u) || (sl >= 9u && sl <= 36u)) {
        uint8_t pkt[2] = { UCP_UMX_CTRL_RATE, kbps };
        ucp_umx_send(0, pkt, 2);
    }
}

uint16_t uart_burst_vblank_poll(
    UartBurstState *st,
    SpiRamRing *ring,
    uint8_t requested_cmd
) {
    if (!g_ucp_ready) return 0;

    if (requested_cmd == CMD_STOP) {
        g_umx_inflight = 0;
        g_umx_idle_frames = 0;
        uint8_t stop_f[3] = { MSG_STOP, 0, 0 };
        coproc_send_raw(stop_f, 3);
        return 0;
    }
    if (requested_cmd == CMD_SEEK_FWD || requested_cmd == CMD_SEEK_BACK) {
        g_umx_inflight = 0;
        g_umx_idle_frames = 0;
        int16_t delta = (requested_cmd == CMD_SEEK_FWD) ? 15 : -15;
        uint8_t seek_f[5] = {
            MSG_SEEK, 2, 0,
            (uint8_t)((uint16_t)delta & 0xFF),
            (uint8_t)((uint16_t)delta >> 8)
        };
        coproc_send_raw(seek_f, 5);
        return 0;
    }
    if (requested_cmd == CMD_PAUSE || requested_cmd == CMD_RESUME || requested_cmd == CMD_HOLD) {
        return 0;
    }

    /* Hysteresis watermark for 124 KiB ring: pause credit pulls above 116 KiB */
    if (ring->count >= SPIRAM_HIGH_WATERMARK) {
        st->holding = 1;
    } else if (ring->count <= SPIRAM_RESUME_WATERMARK) {
        st->holding = 0;
    }
    if (st->holding) return 0;

    /* 176x144 1:1 VBLANK budget (70 blank lines 192..261 before VSYNC line 0!):
     *   Keep `want = 3` in flight to fit CU_UMX_EVQ_CAP=4 cleanly on native UDP/ESP8266.
     *   At 3.58 Mbaud (~13 scanlines/chunk): Prebuffer/Rebuffer & Field 0 drain up to 4 chunks
     *   (992 B, sl<=245), Field 1 drains up to 2 chunks (496 B) -> up to 44 KB/s sustained!
     *   At 1.79 Mbaud (~26 scanlines/chunk): Field 0 pulls up to 2 chunks (sl<=234),
     *   Field 1 pulls 1 chunk (sl<=234) -> 16-22 KB/s sustained. */
    uint8_t is_prebuf = (requested_cmd == CMD_BURST_1536) ? 1 : 0;
    uint8_t max_rx;
    uint16_t sl_cutoff;
    if (g_turbo_358) {
        max_rx    = (requested_cmd == CMD_BURST_512) ? 2 : 4;
        sl_cutoff = 245u;
    } else {
        max_rx    = (requested_cmd == CMD_BURST_512) ? 1 : 2;
        sl_cutoff = 234u;
    }
    uint8_t want      = 3;
    uint16_t got = 0;
    uint8_t drained = 0;
    uint8_t rem = 0;

    uint8_t empty_retries = 0;
    for (uint8_t p = 0; p < max_rx + 2; p++) {
        uint16_t sl = read_scanline_atomic();
        if (sl < 192u || sl > sl_cutoff) break;

        uint16_t prev = got;
        rem = ucp_umx_poll_one(ring, &got);
        if (got > prev) {
            drained++;
            if (g_umx_inflight > 0) g_umx_inflight--;
            if (drained >= max_rx) break;
            if (rem == 0) {
                if (g_umx_inflight == 0 || empty_retries >= 1) break;
                empty_retries++;
                _delay_us(60);
            }
        } else {
            if (g_umx_inflight == 0 || empty_retries >= 1) break;
            empty_retries++;
            _delay_us(60);
        }
    }

    if (drained > 0) {
        g_umx_idle_frames = 0;
    } else if (g_umx_inflight > 0) {
        g_umx_idle_frames++;
        uint8_t idle_limit = is_prebuf ? 20 : 45;
        if (g_umx_idle_frames >= idle_limit) {
            g_umx_inflight = 0;
            g_umx_idle_frames = 0;
        }
    }

    /* Strict sliding-window credit top-up: `rem` is already a subset of `g_umx_inflight`! */
    uint8_t in_pipe = (rem > g_umx_inflight) ? rem : g_umx_inflight;
    if (in_pipe < want && ring->count < SPIRAM_HIGH_WATERMARK) {
        uint8_t ask = (uint8_t)(want - in_pipe);
        if (in_pipe + ask > 3) ask = (uint8_t)(3 - in_pipe);
        if (ask > 0) {
            /* Never send UCP frame across VSYNC serration pulses (lines 0..8);
             * a 2-byte credit send takes <2 scanlines, so lines 192..259 finish cleanly before line 0! */
            uint16_t sl = read_scanline_atomic();
            if (sl > 259u || sl < 9u) {
                while (sl > 259u || sl < 9u) sl = read_scanline_atomic();
            }
            if ((sl >= 192u && sl <= 259u) || (sl >= 9u && sl <= 36u)) {
                uint8_t cred[2] = { UCP_UMX_CTRL_CREDIT, ask };
                ucp_umx_send(0, cred, 2);
                g_umx_inflight = (uint8_t)(in_pipe + ask);
                g_umx_idle_frames = 0;
            }
        }
    }

    if (got > 0) st->bursts_ok++;
    return got;
}

#else
void coproc_init(void) { }
void coproc_send_raw(const uint8_t *frame, uint16_t len) { (void)frame; (void)len; }
uint8_t coproc_recv_header(uint8_t *msg_type, uint16_t *payload_len, uint16_t timeout_ms) {
    (void)msg_type; (void)payload_len; (void)timeout_ms; return 0;
}
uint8_t coproc_recv_payload(uint8_t *dst, uint16_t len, uint16_t max_dst) {
    (void)dst; (void)len; (void)max_dst; return 0;
}
uint8_t coproc_recv_thumb_direct(uint16_t payload_len) { (void)payload_len; return 0; }
void coproc_enter_stream_mode(uint16_t ubrr_val) { (void)ubrr_val; }
void coproc_exit_stream_mode(void) { }
uint8_t coproc_is_turbo(void) { return 0; }
void coproc_set_stream_rate(uint8_t kbps) { (void)kbps; }
volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[8];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;
#endif
