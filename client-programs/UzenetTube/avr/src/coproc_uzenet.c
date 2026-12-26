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
#include "un_coproc_boot.h"
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;
extern volatile uint8_t  g_in_stream_mode;

static inline uint16_t read_scanline_atomic(void) {
    uint8_t sreg = SREG;
    cli();
    uint16_t sl = g_scanline;
    SREG = sreg;
    return sl;
}

/* Wait for a clean blank-line window before sending/polling a high-baud UCP packet
 * so a 1,750-cycle active scanline ISR or VSYNC pulse NEVER fires mid-packet!
 * Lines 192..228 leave 34 blank lines (2.16 ms) before VSYNC line 0 — covering a full
 * 1.0 ms real-ESP8266 FreeRTOS tick plus the entire UCP packet transfer. */
static void wait_uart_safe_window(void) {
    if (!g_video_spi_enable) return;
    for (;;) {
        uint16_t sl = read_scanline_atomic();
        if (sl >= 192u && sl <= 220u) return;
    }
}

static uint8_t g_ucp_ready = 0;
static uint8_t g_turbo_358 = 0;
static uint8_t g_baud_tier = 0;   /* 3=3.58M, 2=1.79M, 1=895K, 0=AT */
static uint8_t g_umx_v2 = 0;      /* 1=Stream-1 RX ring + OP_DRAIN active */
static uint8_t g_ext_caps = 0;    /* coproc_rsp_pong_t.ext_caps */
static uint8_t g_coproc_err = 1;  /* 0=OK, 1=NO_AT, 2=UNMUX, 3=COPROC, 4=UCP_LINK */
static uint8_t g_coproc_diag = 0;
static uint8_t g_start_diag = 0;  /* 0xF1=no-sync, 0xF2=bad-op, 0xF3=short, else ESP status */
static uint8_t g_ban_cnt = 0;
static uint8_t g_ban_b0 = 0;
static uint8_t g_ban_b1 = 0;
static uint8_t g_wifi_ip = 0xFF;  /* 1=STA IP ready, 0=no WiFi IP, 0xFF=unknown */
static uint8_t g_p_nosync = 0;
static uint8_t g_p_empty  = 0;
static uint8_t g_p_s0     = 0;
static uint8_t g_p_sret   = 0; /* retries in coproc_send_raw() */
static uint8_t g_p_dor    = 0;
static uint8_t g_p_b0     = 0;
static uint8_t g_p_b1     = 0;
static uint8_t  g_umx_inflight = 0;
static uint16_t g_umx_inflight_bytes = 0;
static uint8_t  g_umx_idle_frames = 0;

volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[256];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;
volatile uint8_t g_uart_mid0 = 0;
volatile uint8_t g_uart_mid1 = 0;
volatile uint8_t g_uart_mid2 = 0;
volatile uint8_t g_uart_mid_mask = 0;

static uint8_t  g_active_drain_pend = 0;
static uint8_t  g_top_staged_len = 0;
static uint8_t  g_last_s1_rem = 0;
static uint16_t g_poll_tail_rem = 0;
static uint8_t  g_poll_tail_crc = 0;

static void uart_set_1x(uint16_t ubrr_val) {
    UBRR0H = (uint8_t)(ubrr_val >> 8);
    UBRR0L = (uint8_t)(ubrr_val & 0xFF);
    UCSR0A = 0;
    UCSR0B = (1 << RXEN0) | (1 << TXEN0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

static void uart_rx_flush_all(void) {
    cli();
    g_uart_isr_qh = 0;
    g_uart_isr_qt = 0;
    g_uart_mid_mask = 0;
    while (UCSR0A & (1 << RXC0)) {
        uint8_t dummy = UDR0;
        (void)dummy;
    }
    sei();
}

uint8_t coproc_is_turbo(void) {
    return g_turbo_358;
}

uint8_t coproc_status_code(void) {
    return g_coproc_err;
}

uint8_t coproc_baud_tier(void) {
    return g_baud_tier;
}

uint8_t coproc_has_umx_v2(void) {
    return g_umx_v2;
}

uint8_t coproc_diag_bits(void) {
    return g_coproc_diag;
}

uint8_t coproc_start_diag(void) {
    return g_start_diag;
}

uint8_t coproc_ban_cnt(void) { return g_ban_cnt; }
uint8_t coproc_ban_b0(void)  { return g_ban_b0;  }
uint8_t coproc_ban_b1(void)  { return g_ban_b1;  }
uint8_t coproc_wifi_ip(void) { return g_wifi_ip; }
void coproc_get_poll_diag(uint8_t out[6]) {
    out[0] = g_p_sret;
    out[1] = g_p_nosync;
    out[2] = g_p_empty;
    out[3] = g_p_dor;
    out[4] = g_p_b0;
    out[5] = g_p_b1;
}

/* Stream-0 control reassembly buffer (192 B: holds full 181 B mini-thumb packet in 1 UDP chunk!) */
static uint8_t g_s0_buf[192];
static uint8_t g_s0_pos = 0;
static uint8_t g_s0_len = 0;
static uint8_t g_s0_got_chunk = 0;

static inline void tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

static uint8_t rx_u8_timeout(uint8_t *out, uint16_t timeout_ms) {
    while (timeout_ms--) {
        uint16_t inner = 3500;
        while (inner--) {
            if (g_uart_isr_qt != g_uart_isr_qh || (UCSR0A & (1 << RXC0))) {
                cli();
                if (g_uart_isr_qt != g_uart_isr_qh) {
                    *out = g_uart_isr_q[g_uart_isr_qt++];
                    sei();
                    return 1;
                }
                if (UCSR0A & (1 << RXC0)) {
                    uint8_t st = UCSR0A;
                    if (st & ((1 << FE0) | (1 << DOR0))) g_p_dor |= (uint8_t)(st & ((1 << FE0) | (1 << DOR0)));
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
                *out = g_uart_isr_q[g_uart_isr_qt++];
                sei();
                return 1;
            }
            if (UCSR0A & (1 << RXC0)) {
                uint8_t st = UCSR0A;
                if (st & ((1 << FE0) | (1 << DOR0))) g_p_dor |= (uint8_t)(st & ((1 << FE0) | (1 << DOR0)));
                *out = UDR0;
                sei();
                return 1;
            }
            sei();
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

/* Returns 1 if ESP8266 accepted UMX_SEND (status == 0), 0 on error or timeout.
 * Caller must already be inside a blank-line window (lines 192..248 or 9..36). */
static uint8_t ucp_umx_send_now(uint8_t stream_id, const uint8_t *data, uint8_t len) {
    uart_rx_flush_all();
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_UMX_IO);
    tx_u8((uint8_t)(4 + len));
    tx_u8(UCP_UMX_OP_SEND);
    tx_u8(stream_id);
    tx_u8(UCP_UMX_FLAG_UNRELIABLE);
    tx_u8(0);
    for (uint8_t i = 0; i < len; i++) tx_u8(data[i]);

    uint8_t m = 0, op = 0, rlen = 0, dummy = 0;
    uint8_t status = 0xFF;
    for (uint8_t sk = 0; sk < 8; sk++) {
        uint8_t got = g_in_stream_mode ? rx_u8_fast(&m, 24000u) : rx_u8_timeout(&m, 45);
        if (!got) return 0;
        if (m == UCP_SYNC_SHORT || m == UCP_SYNC_MAGIC) break;
    }
    uint16_t bwait = g_in_stream_mode ? 3000u : 12000u;
    if (m == UCP_SYNC_SHORT) {
        if (!rx_u8_fast(&op, bwait) || !rx_u8_fast(&rlen, bwait)) return 0;
        if (rlen > 0) {
            if (!rx_u8_fast(&status, bwait)) return 0;
            rlen--;
        }
        while (rlen--) (void)rx_u8_fast(&dummy, bwait);
        return (op == UCP_RSP_UMX_IO && status == 0) ? 1 : 0;
    } else if (m == UCP_SYNC_MAGIC) {
        uint8_t lo = 0, hi = 0;
        if (!rx_u8_fast(&op, bwait) || !rx_u8_fast(&dummy, bwait) ||
            !rx_u8_fast(&dummy, bwait) || !rx_u8_fast(&lo, bwait) ||
            !rx_u8_fast(&hi, bwait)) return 0;
        uint16_t n = (uint16_t)lo | ((uint16_t)hi << 8);
        if (n > 0) {
            if (!rx_u8_fast(&status, bwait)) return 0;
            n--;
        }
        while (n--) (void)rx_u8_fast(&dummy, bwait);
        (void)rx_u8_fast(&dummy, bwait); /* CRC */
        return (op == UCP_RSP_UMX_IO && status == 0) ? 1 : 0;
    }
    return 0;
}

static uint8_t ucp_umx_send(uint8_t stream_id, const uint8_t *data, uint8_t len) {
    wait_uart_safe_window();
    return ucp_umx_send_now(stream_id, data, len);
}

static uint8_t ucp_umx_poll_one(SpiRamRing *ring, uint16_t *out_s1_bytes) {
    if (!g_in_stream_mode) wait_uart_safe_window();
    uart_rx_flush_all();
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_UMX_IO);
    tx_u8(4);
    tx_u8(UCP_UMX_OP_POLL);
    tx_u8(0);
    tx_u8(0);
    tx_u8(0);

    uint8_t magic = 0, op = 0;
    uint16_t rlen = 0;
    uint16_t first_wait = g_in_stream_mode ? 10000u : 28000u;
    uint16_t byte_wait  = g_in_stream_mode ? 2500u  : 8000u;
    for (uint8_t sk = 0; sk < 16; sk++) {
        uint8_t got = g_in_stream_mode ? rx_u8_fast(&magic, first_wait) : rx_u8_timeout(&magic, 25);
        if (!got) { if (g_p_nosync < 255u) g_p_nosync++; return 0; }
        if (g_p_b0 == 0) g_p_b0 = magic;
        else if (g_p_b1 == 0) g_p_b1 = magic;
        if (magic == UCP_SYNC_SHORT || magic == UCP_SYNC_MAGIC) break;
    }

    if (magic == UCP_SYNC_SHORT) {
        uint8_t l8 = 0;
        if (!rx_u8_fast(&op, byte_wait) || !rx_u8_fast(&l8, byte_wait)) { return 0; }
        g_p_b0 = op;
        g_p_b1 = l8;
        rlen = l8;
    } else if (magic == UCP_SYNC_MAGIC) {
        uint8_t seq = 0, flags = 0, lo = 0, hi = 0;
        if (!rx_u8_fast(&op, byte_wait) || !rx_u8_fast(&seq, byte_wait) ||
            !rx_u8_fast(&flags, byte_wait) || !rx_u8_fast(&lo, byte_wait) ||
            !rx_u8_fast(&hi, byte_wait)) { return 0; }
        g_p_b0 = op;
        g_p_b1 = lo;
        rlen = (uint16_t)lo | ((uint16_t)hi << 8);
    } else {
        if (g_p_nosync < 255u) g_p_nosync++;
        return 0;
    }

    if (op != UCP_RSP_UMX_IO || rlen < 6) {
        uint8_t d = 0;
        while (rlen--) (void)rx_u8_fast(&d, byte_wait);
        return 0;
    }

    uint8_t rhdr[6];
    for (uint8_t i = 0; i < 6; i++) {
        if (!rx_u8_fast(&rhdr[i], byte_wait)) { return 0; }
    }
    uint8_t ev_type   = rhdr[1];
    uint8_t stream_id = rhdr[2];
    uint8_t pending   = rhdr[5];
    uint16_t dlen     = (uint16_t)(rlen - 6);
    if (ev_type == 0) {
        if (g_p_empty < 255u) g_p_empty++;
        g_p_b0 = rhdr[2]; /* ESP8266 umx_dbg_rx_pkts */
        g_p_b1 = rhdr[3]; /* ESP8266 umx_dbg_last_rc */
    } else {
        g_p_b0 = ev_type;
        g_p_b1 = stream_id;
    }

    if (ev_type == UCP_UMX_TYPE_DATA && stream_id == 1 && ring != 0 && dlen > 0) {
        uint32_t free_sp = SPIRAM_SIZE - ring->count;
        if ((uint32_t)dlen <= free_sp) {
            uint32_t wh = ring->write_head;
            spiram_seq_write_begin(wh);
            for (uint16_t i = 0; i < dlen; i++) {
                uint8_t b = 0;
                if (!rx_u8_fast(&b, byte_wait)) {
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
            while (dlen--) (void)rx_u8_fast(&d, byte_wait);
        }
    } else if (ev_type == UCP_UMX_TYPE_DATA && stream_id == 0 && dlen > 0) {
        /* Atomic commit: never expose truncated bytes if a mid-chunk UART gap occurs */
        uint8_t got_n = 0;
        for (uint16_t i = 0; i < dlen; i++) {
            uint8_t b = 0;
            if (!rx_u8_fast(&b, byte_wait)) {
                g_s0_pos = 0;
                g_s0_len = 0;
                return 0;
            }
            if (got_n < sizeof(g_s0_buf)) g_s0_buf[got_n++] = b;
        }
        g_s0_pos = 0;
        g_s0_len = got_n;
        g_s0_got_chunk = 1;
        if (g_p_s0 < 255u) g_p_s0++;
    } else {
        uint8_t d = 0;
        while (dlen--) (void)rx_u8_fast(&d, byte_wait);
    }

    if (magic == UCP_SYNC_MAGIC) {
        uint8_t crc_dummy = 0;
        (void)rx_u8_fast(&crc_dummy, byte_wait);
    }
    return pending;
}

/* Drain up to req_16b*16 bytes from ESP8266 Stream-1 RX ring in ONE frame!
 * Sends 7-byte 0xA6 short request; firmware/emulator replies with 0xA6 (<=255 B)
 * or 0xA5 NO_CRC (>255 B, up to 768 B). Returns remaining ring fullness (64 B units). */
static uint8_t ucp_umx_drain_one(SpiRamRing *ring, uint8_t req_16b, uint16_t *out_s1_bytes) {
    uart_rx_flush_all();
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_UMX_IO);
    tx_u8(4);
    tx_u8(UCP_UMX_OP_DRAIN);
    tx_u8(1);
    tx_u8(req_16b);
    tx_u8(0);

    uint8_t magic = 0, op = 0, flags = 0;
    uint16_t rlen = 0;
    for (uint8_t sk = 0; sk < 16; sk++) {
        if (!rx_u8_fast(&magic, 24000u)) { if (g_p_nosync < 255u) g_p_nosync++; return 0; }
        if (magic == UCP_SYNC_MAGIC || magic == UCP_SYNC_SHORT) break;
    }
    if (magic == UCP_SYNC_MAGIC) {
        uint8_t seq = 0, lo = 0, hi = 0;
        if (!rx_u8_fast(&op, 2500u) || !rx_u8_fast(&seq, 2500u) ||
            !rx_u8_fast(&flags, 2500u) || !rx_u8_fast(&lo, 2500u) ||
            !rx_u8_fast(&hi, 2500u)) return 0;
        rlen = (uint16_t)lo | ((uint16_t)hi << 8);
    } else if (magic == UCP_SYNC_SHORT) {
        uint8_t l8 = 0;
        if (!rx_u8_fast(&op, 2500u) || !rx_u8_fast(&l8, 2500u)) return 0;
        rlen = l8;
        flags = UCP_FLAG_NO_CRC;
    } else {
        if (g_p_nosync < 255u) g_p_nosync++;
        return 0;
    }
    g_p_b0 = op;
    g_p_b1 = (uint8_t)(rlen & 0xFFu);

    if (op != UCP_RSP_UMX_IO || rlen < 6) {
        uint8_t d = 0;
        while (rlen--) (void)rx_u8_fast(&d, 2500u);
        if (magic == UCP_SYNC_MAGIC && !(flags & UCP_FLAG_NO_CRC)) (void)rx_u8_fast(&d, 2500u);
        return 0;
    }

    uint8_t rhdr[6];
    for (uint8_t i = 0; i < 6; i++) {
        if (!rx_u8_fast(&rhdr[i], 2500u)) return 0;
    }
    uint8_t ev_type = rhdr[1];
    uint8_t pending = rhdr[5];
    uint16_t dlen   = (uint16_t)(rlen - 6u);

    if (ev_type == UCP_UMX_TYPE_DATA && ring != 0 && dlen > 0) {
        uint32_t free_sp = SPIRAM_SIZE - ring->count;
        if ((uint32_t)dlen <= free_sp) {
            uint32_t wh = ring->write_head;
            spiram_seq_write_begin(wh);
            for (uint16_t i = 0; i < dlen; i++) {
                uint8_t b = 0;
                if (!rx_u8_fast(&b, 2500u)) {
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
            while (dlen--) (void)rx_u8_fast(&d, 2500u);
        }
    } else {
        uint8_t d = 0;
        while (dlen--) (void)rx_u8_fast(&d, 2500u);
    }
    if (magic == UCP_SYNC_MAGIC && !(flags & UCP_FLAG_NO_CRC)) {
        uint8_t crc_dummy = 0;
        (void)rx_u8_fast(&crc_dummy, 2500u);
    }
    return pending;
}

/* Parse a Stream-1 OP_DRAIN reply already buffered in g_uart_isr_q[256] (zero blocking!). */
static uint8_t ucp_umx_drain_finish(SpiRamRing *ring, uint16_t *out_s1_bytes) {
    uint8_t magic = 0, op = 0, flags = 0;
    uint16_t rlen = 0;
    for (uint8_t sk = 0; sk < 16; sk++) {
        if (!rx_u8_fast(&magic, 4000u)) { if (g_p_nosync < 255u) g_p_nosync++; return 0; }
        if (magic == UCP_SYNC_MAGIC || magic == UCP_SYNC_SHORT) break;
    }
    if (magic == UCP_SYNC_MAGIC) {
        uint8_t seq = 0, lo = 0, hi = 0;
        if (!rx_u8_fast(&op, 1500u) || !rx_u8_fast(&seq, 1500u) ||
            !rx_u8_fast(&flags, 1500u) || !rx_u8_fast(&lo, 1500u) ||
            !rx_u8_fast(&hi, 1500u)) return 0;
        rlen = (uint16_t)lo | ((uint16_t)hi << 8);
    } else if (magic == UCP_SYNC_SHORT) {
        uint8_t l8 = 0;
        if (!rx_u8_fast(&op, 1500u) || !rx_u8_fast(&l8, 1500u)) return 0;
        rlen = l8;
        flags = UCP_FLAG_NO_CRC;
    } else {
        return 0;
    }
    if (op != UCP_RSP_UMX_IO || rlen < 6) {
        uint8_t d = 0;
        while (rlen--) (void)rx_u8_fast(&d, 1500u);
        if (magic == UCP_SYNC_MAGIC && !(flags & UCP_FLAG_NO_CRC)) (void)rx_u8_fast(&d, 1500u);
        return 0;
    }
    uint8_t rhdr[6];
    for (uint8_t i = 0; i < 6; i++) {
        if (!rx_u8_fast(&rhdr[i], 1500u)) return 0;
    }
    uint8_t ev_type = rhdr[1];
    uint8_t pending = rhdr[5];
    uint16_t dlen   = (uint16_t)(rlen - 6u);
    if (ev_type == UCP_UMX_TYPE_DATA && ring != 0 && dlen > 0) {
        uint32_t free_sp = SPIRAM_SIZE - ring->count;
        if ((uint32_t)dlen <= free_sp) {
            uint32_t wh = ring->write_head;
            spiram_seq_write_begin(wh);
            for (uint16_t i = 0; i < dlen; i++) {
                uint8_t b = 0;
                if (!rx_u8_fast(&b, 1500u)) {
                    spiram_seq_end();
                    if (g_p_nosync < 255u) g_p_nosync++;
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
            while (dlen--) (void)rx_u8_fast(&d, 1500u);
        }
    } else {
        uint8_t d = 0;
        while (dlen--) (void)rx_u8_fast(&d, 1500u);
    }
    if (magic == UCP_SYNC_MAGIC && !(flags & UCP_FLAG_NO_CRC)) {
        uint8_t crc_dummy = 0;
        (void)rx_u8_fast(&crc_dummy, 1500u);
    }
    return pending;
}

/* Non-blocking kick of <=224 B OP_DRAIN in top blanking (lines 9..35); video_ccc.S catches all
 * <=233 reply bytes losslessly into g_uart_isr_q[256] during active scanlines! */
static void ucp_umx_drain_kick(uint8_t req_16b) {
    if (req_16b > 14u) req_16b = 14u; /* 224 B + 9 B framing = 233 B < 255 B ring! */
    uart_rx_flush_all();
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_UMX_IO);
    tx_u8(4);
    tx_u8(UCP_UMX_OP_DRAIN);
    tx_u8(1);
    tx_u8(req_16b);
    tx_u8(0);
    g_active_drain_pend = 1;
}

/* Top-blanking UMX v1 OP_POLL: streams directly to SPI RAM while line < 38, then hands
 * off any remaining tail bytes (<=120 B) to video_ccc.S active-line catch in g_uart_isr_q! */
static uint8_t ucp_umx_poll_top(SpiRamRing *ring, uint16_t *out_s1_bytes) {
    uart_rx_flush_all();
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_UMX_IO);
    tx_u8(4);
    tx_u8(UCP_UMX_OP_POLL);
    tx_u8(0);
    tx_u8(0);
    tx_u8(0);

    uint8_t magic = 0, op = 0, rlen = 0;
    for (uint8_t sk = 0; sk < 16; sk++) {
        if (!rx_u8_fast(&magic, 20000u)) return 0;
        if (magic == UCP_SYNC_MAGIC || magic == UCP_SYNC_SHORT) break;
    }
    if (magic == UCP_SYNC_MAGIC) {
        uint8_t seq = 0, flags = 0, lo = 0, hi = 0;
        if (!rx_u8_fast(&op, 2500u) || !rx_u8_fast(&seq, 2500u) ||
            !rx_u8_fast(&flags, 2500u) || !rx_u8_fast(&lo, 2500u) ||
            !rx_u8_fast(&hi, 2500u)) return 0;
        rlen = lo;
    } else if (magic == UCP_SYNC_SHORT) {
        if (!rx_u8_fast(&op, 2500u) || !rx_u8_fast(&rlen, 2500u)) return 0;
    } else {
        return 0;
    }
    if (op != UCP_RSP_UMX_IO || rlen < 6) {
        uint8_t d = 0;
        while (rlen--) (void)rx_u8_fast(&d, 2500u);
        if (magic == UCP_SYNC_MAGIC) (void)rx_u8_fast(&d, 2500u);
        return 0;
    }
    uint8_t rhdr[6];
    for (uint8_t i = 0; i < 6; i++) {
        if (!rx_u8_fast(&rhdr[i], 2500u)) return 0;
    }
    uint8_t ev_type   = rhdr[1];
    uint8_t stream_id = rhdr[2];
    uint8_t pending   = rhdr[5];
    uint16_t dlen     = (uint16_t)(rlen - 6u);

    if (ev_type == UCP_UMX_TYPE_DATA && stream_id == 1 && ring != 0 && dlen > 0) {
        uint32_t free_sp = SPIRAM_SIZE - ring->count;
        if ((uint32_t)dlen <= free_sp) {
            uint32_t wh = ring->write_head;
            uint16_t written = 0;
            spiram_seq_write_begin(wh);
            while (written < dlen) {
                /* Release SPI RAM cleanly before Row-0 prefetch at line 40! */
                if (read_scanline_atomic() >= 38u) break;
                uint8_t b = 0;
                if (!rx_u8_fast(&b, 2500u)) {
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
                written++;
            }
            spiram_seq_end();
            if (wh >= SPIRAM_SIZE) wh -= SPIRAM_SIZE;
            ring->write_head = wh;
            ring->count += written;
            if (out_s1_bytes) *out_s1_bytes += written;
            if (written < dlen) {
                g_poll_tail_rem = (uint16_t)(dlen - written);
                g_poll_tail_crc = (magic == UCP_SYNC_MAGIC) ? 1u : 0u;
                return pending;
            }
        } else {
            uint8_t d = 0;
            while (dlen--) (void)rx_u8_fast(&d, 2500u);
        }
    } else {
        uint8_t d = 0;
        while (dlen--) (void)rx_u8_fast(&d, 2500u);
    }
    if (magic == UCP_SYNC_MAGIC) {
        uint8_t crc_dummy = 0;
        (void)rx_u8_fast(&crc_dummy, 2500u);
    }
    return pending;
}

/* Flush any deferred top-blanking SRAM bytes + active-video caught bytes into SPI RAM!
 * Strictly requires bottom VBLANK (lines 192..245) so SPIRAM_CS can NEVER collide with
 * line-40 Row-0 prefetch or VSYNC even after a heavy Field 1 keyframe! */
static uint8_t coproc_flush_active_catch(SpiRamRing *ring, uint16_t *out_s1_bytes) {
    uint16_t sl = read_scanline_atomic();
    if (sl < 192u || sl > 245u) return 0;
    uint8_t rem = 0;
    if (g_top_staged_len > 0) {
        uint8_t dlen = g_top_staged_len;
        g_top_staged_len = 0;
        if (ring != 0 && (uint32_t)dlen <= (SPIRAM_SIZE - ring->count)) {
            uint32_t wh = ring->write_head;
            spiram_seq_write_begin(wh);
            for (uint8_t i = 0; i < dlen; i++) {
                if (wh == SPIRAM_SIZE) {
                    spiram_seq_end();
                    wh = 0;
                    spiram_seq_write_begin(0);
                }
                spiram_write_byte_fast(g_s0_buf[i]);
                wh++;
            }
            spiram_seq_end();
            if (wh >= SPIRAM_SIZE) wh -= SPIRAM_SIZE;
            ring->write_head = wh;
            ring->count += dlen;
            if (out_s1_bytes) *out_s1_bytes += dlen;
            if (dlen >= g_umx_inflight_bytes) g_umx_inflight_bytes = 0;
            else g_umx_inflight_bytes -= dlen;
            g_umx_idle_frames = 0;
        }
    }
    if (g_active_drain_pend) {
        g_active_drain_pend = 0;
        uint16_t prev = out_s1_bytes ? *out_s1_bytes : 0;
        rem = ucp_umx_drain_finish(ring, out_s1_bytes);
        g_last_s1_rem = rem;
        uint16_t got = out_s1_bytes ? (uint16_t)(*out_s1_bytes - prev) : 0;
        if (got > 0) {
            if (got >= g_umx_inflight_bytes) g_umx_inflight_bytes = 0;
            else g_umx_inflight_bytes -= got;
            g_umx_idle_frames = 0;
        }
    }
    if (g_poll_tail_rem > 0) {
        uint16_t dlen = g_poll_tail_rem;
        uint8_t has_crc = g_poll_tail_crc;
        g_poll_tail_rem = 0;
        g_poll_tail_crc = 0;
        if (ring != 0 && (uint32_t)dlen <= (SPIRAM_SIZE - ring->count)) {
            uint32_t wh = ring->write_head;
            spiram_seq_write_begin(wh);
            for (uint16_t i = 0; i < dlen; i++) {
                uint8_t b = 0;
                if (!rx_u8_fast(&b, 1500u)) {
                    spiram_seq_end();
                    return rem;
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
            while (dlen--) (void)rx_u8_fast(&d, 1500u);
        }
        if (has_crc) {
            uint8_t d = 0;
            (void)rx_u8_fast(&d, 1500u);
        }
    }
    return rem;
}

static void wait_one_frame_edge(void);

static uint8_t s0_next_byte(uint8_t *out, uint16_t timeout_ms) {
    uint16_t max_frames = (timeout_ms + 16u) / 17u;
    if (max_frames == 0) max_frames = 1;
    uint8_t pull_cooldown = 0;
    while (g_s0_pos >= g_s0_len) {
        if (max_frames == 0) return 0;
        wait_one_frame_edge();
        max_frames--;
        (void)ucp_umx_poll_one(0, 0);
        if (g_s0_pos < g_s0_len) goto got_byte;
        /* Only send 0x21 pull AFTER chunk 0 has arrived (server auto-sends chunk 0
         * when SEARCH/THUMB/PLAY completes; never spam 0x21 while yt-dlp is running!) */
        if (g_s0_got_chunk && pull_cooldown == 0) {
            uint8_t pull[2] = { UCP_UMX_CTRL_S0_PULL, 1 };
            (void)ucp_umx_send(0, pull, 2);
            pull_cooldown = 15; /* ~250 ms retry only if a UDP packet drops */
        }
        if (pull_cooldown > 0) pull_cooldown--;
    }
got_byte:
    *out = g_s0_buf[g_s0_pos++];
    return 1;
}

/* Direct UNOS-style binary baud switch (0xA5, NO_CRC | NO_ACK):
 * Sends 14-byte SET_BAUD, drains AVR TX shift register (TXC0), then waits
 * 4 NTSC frames (~67 ms, exact scanline-timed!) so ESP8266 finishes
 * uart_wait_tx_done + 2 ms shift drain + uart_set_baudrate() cleanly. */
static void ucp_switch_baud_direct(uint32_t baud) {
    uint8_t pkt[14] = {
        UCP_SYNC_MAGIC, UCP_CMD_SET_BAUD, 0x01u,
        (uint8_t)(UCP_FLAG_NO_CRC | UCP_FLAG_NO_ACK),
        8u, 0u,
        (uint8_t)(baud & 0xFFu),
        (uint8_t)((baud >> 8) & 0xFFu),
        (uint8_t)((baud >> 16) & 0xFFu),
        (uint8_t)((baud >> 24) & 0xFFu),
        0, 0, 0, 0
    };
    wait_uart_safe_window();
    uart_rx_flush_all();
    UCSR0A |= (1 << TXC0);
    for (uint8_t i = 0; i < sizeof(pkt); i++) tx_u8(pkt[i]);
    while (!(UCSR0A & (1 << TXC0))) { }
    for (uint8_t f = 0; f < 4u; f++) wait_one_frame_edge();
}

static uint8_t ucp_crc8_step(uint8_t crc, uint8_t b) {
    crc ^= b;
    for (uint8_t i = 0; i < 8u; i++) {
        crc = (crc & 1u) ? (uint8_t)((crc >> 1) ^ 0x8Cu) : (uint8_t)(crc >> 1);
    }
    return crc;
}


/* Open-drain PA7 helpers (matches custom-firmware/client/un_minimal_avr.S):
 * pa7_drive(0) releases PA7 as floating input WITHOUT pull-up;
 * pa7_drive(1) drives PA7 LOW. */
static inline void pa7_drive(uint8_t low) {
    PORTA &= (uint8_t)~(1 << PA7);
    if (low) DDRA |= (1 << PA7);
    else     DDRA &= (uint8_t)~(1 << PA7);
}

static inline uint8_t pa7_high(void) {
    return (PINA & (1 << PA7)) ? 1u : 0u;
}

/* Exact NTSC frame wait (1 frame = 262 lines = 16.65 ms; immune to active-video ISR load!).
 * _delay_ms() stretches ~3x while TIMER1_COMPA_vect renders 144 active lines, which would
 * push a 40 ms PA7 pulse past un_trigger_sample()'s 100 ms maximum! */
static void wait_one_frame_edge(void) {
    while (read_scanline_atomic() != 192u) { }
    while (read_scanline_atomic() == 192u) { }
}

static void drain_rx_frames(uint16_t frames) {
    while (frames--) {
        while (read_scanline_atomic() != 192u) {
            if (UCSR0A & (1 << RXC0)) { uint8_t d = UDR0; (void)d; }
        }
        while (read_scanline_atomic() == 192u) {
            if (UCSR0A & (1 << RXC0)) { uint8_t d = UDR0; (void)d; }
        }
    }
}

/* Poll UMX once at entry baud (blocking with generous timeout) to tick lwIP recvfrom/retries
 * and inspect connected flag (rhdr[4]) + ev_type (rhdr[1]) + stream_id (rhdr[2]). */
static uint8_t ucp_umx_poll_entry(uint8_t *out_conn, uint8_t *out_ev, uint8_t *out_sid) {
    wait_uart_safe_window();
    uart_rx_flush_all();
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_UMX_IO);
    tx_u8(4);
    tx_u8(UCP_UMX_OP_POLL);
    tx_u8(0); tx_u8(0); tx_u8(0);

    uint8_t m = 0, op = 0, rlen = 0, d = 0;
    for (uint8_t sk = 0; sk < 12; sk++) {
        if (!rx_u8_timeout(&m, 120)) return 0;
        if (m == UCP_SYNC_SHORT) break;
    }
    if (m != UCP_SYNC_SHORT) return 0;
    if (!rx_u8_timeout(&op, 40) || op != UCP_RSP_UMX_IO) return 0;
    if (!rx_u8_timeout(&rlen, 40) || rlen < 6) return 0;
    uint8_t rhdr[6];
    for (uint8_t i = 0; i < 6; i++) {
        if (!rx_u8_timeout(&rhdr[i], 40)) return 0;
    }
    rlen = (uint8_t)(rlen - 6u);
    while (rlen--) (void)rx_u8_timeout(&d, 40);
    if (out_ev)   *out_ev   = rhdr[1];
    if (out_sid)  *out_sid  = rhdr[2];
    if (out_conn) *out_conn = rhdr[4];
    return 1u;
}

/* Pure-binary zero-AT 600 ms no-TLS PA7 entry (500..900 ms uncp_sample() band).
 * Works identically on real ESP8266 hardware, desktop cuzebox-ex, and /try/ coproc-20261222g,
 * keeping mbedTLS closed so ~34 KiB DRAM remains free for UMX1 + 8 KiB Stream-1 ring! */
static uint8_t pa7_enter_notls(void) {
    uart_set_1x(UBRR_9600_1X);
    pa7_drive(0);
    /* Wait >=133 ms (8 NTSC frames) with PA7 continuously HIGH to arm uncp_sample() */
    uint8_t hi = 0;
    for (uint8_t f = 0; f < 30u && hi < 8u; f++) {
        wait_one_frame_edge();
        if (pa7_high()) hi++; else hi = 0;
    }
    if (hi < 8u) return 0u;

    /* Drive PA7 LOW for 36 NTSC frames (~600 ms, dead-center of 500..900 ms band) */
    pa7_drive(1);
    for (uint8_t f = 0; f < 36u; f++) wait_one_frame_edge();
    pa7_drive(0);

    /* 1. Wait up to ~5 ms (80 scanlines) for AVR's release edge to rise HIGH.
     *    Uses g_scanline (63.5 us/line) instead of _delay_ms() so active video ISR never skews timing! */
    uint16_t prev_sl = read_scanline_atomic();
    uint8_t rose = 0;
    for (uint8_t lines = 0; lines < 80u; ) {
        if (pa7_high()) { rose = 1; break; }
        uint16_t sl = read_scanline_atomic();
        if (sl != prev_sl) { prev_sl = sl; lines++; }
    }
    if (!rose) return 0u;

    /* 2. Detect ESP8266's 40 ms UN_PA7_ACK_MS LOW pulse (>=1 ms LOW, then >=0.5 ms HIGH) */
    uint8_t low_lines = 0, hi_lines = 0, got_low = 0, got_high = 0;
    for (uint16_t lines = 0; lines < 9000u; ) {
        uint16_t sl = read_scanline_atomic();
        if (sl == prev_sl) continue;
        prev_sl = sl;
        lines++;
        uint8_t h = pa7_high();
        if (!got_low) {
            if (!h) {
                if (++low_lines >= 16u) got_low = 1; /* >=1.0 ms continuous LOW */
            } else {
                low_lines = 0;
            }
        } else {
            if (h) {
                if (++hi_lines >= 8u) { got_high = 1; break; } /* >=0.5 ms continuous HIGH */
            } else {
                hi_lines = 0;
            }
        }
    }
    if (!got_high) return 0u;

    /* Assert PA7 LOW (READY) and consume 0x7E-framed UN_ENTERED (0x80,'U','N') */
    wait_one_frame_edge();
    uart_rx_flush_all();
    pa7_drive(1);

    uint8_t st = 0;
    for (uint8_t t = 0; t < 64u; t++) {
        uint8_t b = 0;
        if (!rx_u8_timeout(&b, 120)) break;
        if (b == 0x7Eu) {
            if (st == 4u) return 1u;
            st = 1u;
        } else if (st == 1u && b == 0x80u) st = 2u;
        else if (st == 2u && b == 'U')     st = 3u;
        else if (st == 3u && b == 'N')     st = 4u;
    }
    pa7_drive(0);
    return 0u;
}

/* Send 0x7E-framed PA7 UN_SET_BAUD (type 9) so BOTH UART baud AND un_session.tx_batch
 * update together on real ESP8266, desktop cuzebox-ex, and /try/ web emulator! */
static uint8_t un_crc8_upd(uint8_t crc, uint8_t b) {
    crc ^= b;
    for (uint8_t i = 0; i < 8u; i++) {
        crc = (uint8_t)((crc << 1) ^ ((crc & 0x80u) ? 0x07u : 0u));
    }
    return crc;
}

static void un_tx_esc(uint8_t b) {
    if (b == 0x7Eu || b == 0x7Du) {
        tx_u8(0x7Du);
        b ^= 0x20u;
    }
    tx_u8(b);
}

static uint8_t un_set_baud_pa7(uint32_t baud) {
    uint8_t body[5];
    body[0] = 9u; /* UN_SET_BAUD */
    body[1] = (uint8_t)(baud & 0xFFu);
    body[2] = (uint8_t)((baud >> 8) & 0xFFu);
    body[3] = (uint8_t)((baud >> 16) & 0xFFu);
    body[4] = (uint8_t)((baud >> 24) & 0xFFu);
    uint8_t crc = 0;
    wait_uart_safe_window();
    uart_rx_flush_all();
    tx_u8(0x7Eu);
    for (uint8_t i = 0; i < 5u; i++) {
        un_tx_esc(body[i]);
        crc = un_crc8_upd(crc, body[i]);
    }
    un_tx_esc(crc);
    tx_u8(0x7Eu);

    /* Wait for 0x7E 0x89 (UN_SET_BAUD_REPLY) ... closing 0x7E */
    uint8_t st = 0, b = 0;
    for (uint8_t t = 0; t < 32u; t++) {
        if (!rx_u8_timeout(&b, 120)) break;
        if (b == 0x7Eu) {
            if (st == 2u) {
                /* Wait ~33 ms (2 NTSC frames) so ESP8266 TX FIFO drains + switches baud */
                drain_rx_frames(2u);
                return 1u;
            }
            st = 1u;
        } else if (st == 1u) {
            st = (b == 0x89u) ? 2u : 0u;
        }
    }
    return 0u;
}

/* Send minimal 3-byte 0xA6 COPROC_CMD_PING (0x01) and capture ext_caps (byte 3 of PONG) */
static uint8_t ucp_ping_bin(void) {
    wait_uart_safe_window();
    uart_rx_flush_all();
    tx_u8(UCP_SYNC_SHORT);
    tx_u8(UCP_CMD_PING);
    tx_u8(0x00u);
    uint8_t m = 0, op = 0, rlen = 0, d = 0;
    for (uint8_t sk = 0; sk < 16; sk++) {
        if (!rx_u8_timeout(&m, 160)) return 0;
        if (m == UCP_SYNC_SHORT) break;
    }
    if (m != UCP_SYNC_SHORT) return 0;
    if (!rx_u8_timeout(&op, 40) || !rx_u8_timeout(&rlen, 40)) return 0;
    for (uint8_t i = 0; i < rlen; i++) {
        if (!rx_u8_timeout(&d, 40)) return 0;
        if (op == UCP_RSP_PONG && i == 3u) g_ext_caps = d;
    }
    return (op == UCP_RSP_PONG || op == UCP_RSP_ACK) ? 1u : 0u;
}

/* Enable Stream-1 RX ring (COPROC_UMX_OP_S1_CFG = 8) on UMX v2 firmware/emulators */
static uint8_t ucp_umx_s1_cfg_bin(uint8_t flags) {
    uint8_t pl[4] = { UCP_UMX_OP_S1_CFG, 1u, flags, 0u };
    wait_uart_safe_window();
    uart_rx_flush_all();
    ucp_send_short(UCP_CMD_UMX_IO, pl, 4);
    uint8_t m = 0, op = 0, rlen = 0, st = 0xFF, d = 0;
    for (uint8_t sk = 0; sk < 8; sk++) {
        if (!rx_u8_timeout(&m, 160)) return 0;
        if (m == UCP_SYNC_SHORT) break;
    }
    if (m != UCP_SYNC_SHORT) return 0;
    if (!rx_u8_timeout(&op, 40) || op != UCP_RSP_UMX_IO) return 0;
    if (!rx_u8_timeout(&rlen, 40) || rlen < 6) return 0;
    if (!rx_u8_timeout(&st, 40)) return 0;
    rlen--;
    while (rlen--) (void)rx_u8_timeout(&d, 40);
    return (st == 0) ? 1u : 0u;
}

/* Send binary 0xA6 COPROC_CMD_UMX_IO(OP_START = 5) with 42-byte coproc_umx_start_t */
static uint8_t ucp_umx_start_bin(void) {
    static const uint8_t key[32] PROGMEM = {
        0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff,
        0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff
    };
    uint8_t pl[46];
    pl[0] = UCP_UMX_OP_START;
    pl[1] = 0;
    pl[2] = 0;
    pl[3] = 0;
    /* coproc_umx_start_t (42 B packed): sid_le32, port_le16, ip[4], key[32] */
    pl[4] = (uint8_t)(UZENETTUBE_UMX_SID_U32 & 0xFFu);
    pl[5] = (uint8_t)((UZENETTUBE_UMX_SID_U32 >> 8) & 0xFFu);
    pl[6] = (uint8_t)((UZENETTUBE_UMX_SID_U32 >> 16) & 0xFFu);
    pl[7] = (uint8_t)((UZENETTUBE_UMX_SID_U32 >> 24) & 0xFFu);
    pl[8] = (uint8_t)(UZENETTUBE_UMX_PORT_U16 & 0xFFu);
    pl[9] = (uint8_t)((UZENETTUBE_UMX_PORT_U16 >> 8) & 0xFFu);
    pl[10] = UZENETTUBE_UMX_IP0;
    pl[11] = UZENETTUBE_UMX_IP1;
    pl[12] = UZENETTUBE_UMX_IP2;
    pl[13] = UZENETTUBE_UMX_IP3;
    for (uint8_t i = 0; i < 32u; i++) pl[14u + i] = pgm_read_byte(&key[i]);

    wait_uart_safe_window();
    uart_rx_flush_all();
    ucp_send_short(UCP_CMD_UMX_IO, pl, sizeof(pl));

    g_start_diag = 0xF1u;
    uint8_t m = 0, op = 0, rlen = 0, st = 0xFF, d = 0;
    for (uint8_t sk = 0; sk < 16; sk++) {
        if (!rx_u8_timeout(&m, 220)) return 0;
        if (m == UCP_SYNC_SHORT) break;
    }
    if (m != UCP_SYNC_SHORT) return 0;
    g_start_diag = 0xF2u;
    if (!rx_u8_timeout(&op, 60) || op != UCP_RSP_UMX_IO) return 0;
    g_start_diag = 0xF3u;
    if (!rx_u8_timeout(&rlen, 60) || rlen < 6) return 0;
    if (!rx_u8_timeout(&st, 60)) return 0;
    rlen--;
    while (rlen--) (void)rx_u8_timeout(&d, 60);
    g_start_diag = st;
    return (st == 0) ? 1u : 0u;
}

/* Send binary 0xA6 COPROC_CMD_UMX_IO(OP_OPEN = 1) for a logical stream */
static uint8_t ucp_umx_open_stream_bin(uint8_t stream_id, uint8_t svc_type, const char *name_P, uint8_t nlen) {
    uint8_t pl[12];
    if (nlen > 8u) nlen = 8u;
    pl[0] = UCP_UMX_OP_OPEN;
    pl[1] = stream_id;
    pl[2] = svc_type;
    pl[3] = 0;
    for (uint8_t i = 0; i < nlen; i++) pl[4u + i] = pgm_read_byte(&name_P[i]);

    wait_uart_safe_window();
    uart_rx_flush_all();
    ucp_send_short(UCP_CMD_UMX_IO, pl, (uint8_t)(4u + nlen));

    uint8_t m = 0, op = 0, rlen = 0, st = 0xFF, d = 0;
    for (uint8_t sk = 0; sk < 8; sk++) {
        if (!rx_u8_timeout(&m, 160)) return 0;
        if (m == UCP_SYNC_SHORT) break;
    }
    if (m != UCP_SYNC_SHORT) return 0;
    if (!rx_u8_timeout(&op, 40) || op != UCP_RSP_UMX_IO) return 0;
    if (!rx_u8_timeout(&rlen, 40) || rlen < 6) return 0;
    if (!rx_u8_timeout(&st, 40)) return 0;
    rlen--;
    while (rlen--) (void)rx_u8_timeout(&d, 40);
    return (st == 0) ? 1u : 0u;
}

/* Configure Stream-0 MTU (184 B) and UMX v2 Stream-1 batching (12 chunks) once baud is locked.
 * Returns 1 if ESP8266 accepted OP_SEND (proving UMX TX works end-to-end at this baud!), 0 otherwise. */
static uint8_t coproc_send_init_ctrl(uint8_t batch_chunks) {
    uint8_t mtu_pkt[2] = { UCP_UMX_CTRL_S0_MTU, 184u };
    if (!ucp_umx_send(0, mtu_pkt, 2) && !ucp_umx_send(0, mtu_pkt, 2)) return 0u;
    if (g_umx_v2) {
        uint8_t bat_pkt[2] = { 0x24u, batch_chunks };
        if (!ucp_umx_send(0, bat_pkt, 2)) (void)ucp_umx_send(0, bat_pkt, 2);
    }
    return 1u;
}

void coproc_init(void) {
    /* Real Uzebox ESP8266 hardware pins (strictly open-drain, matching UNTool/esp_hw.c):
     *   PA7 = ESP8266 GPIO0 / PA7 binary entry & flow control (open-drain, released)
     *   PD3 = ESP8266 RST (open-drain input, never drive 5V push-pull into 3.3V!) */
    pa7_drive(0);
    DDRD  &= (uint8_t)~(1 << PD3);
    PORTD &= (uint8_t)~(1 << PD3);

    g_uart_isr_catch_en = 0;
    uart_rx_flush_all();
    g_ucp_ready = 0;
    g_turbo_358 = 0;
    g_baud_tier = 0;
    g_umx_v2 = 0;
    g_ext_caps = 0;
    g_coproc_err = 1;
    g_coproc_diag = 0;
    g_wifi_ip = 0xFF;
    g_umx_inflight = 0;
    g_umx_idle_frames = 0;
    g_s0_pos = g_s0_len = 0;
    g_s0_got_chunk = 0;

    /* 1. Primary path (Pure-Binary One-Shot Open v2 via un_coproc_boot.h @ 895K):
     *    3ms UART BREAK + SHORT_ACK + 1024 B arena (leaves full DRAM for umx_ctx + umx_evq).
     *    Works identically on real ESP8266, desktop cuzebox-ex, and web /try/ with zero AT! */
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open_exact(UCP_BAUD_895K, 1024u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br == UCP_BOOT_OK) {
        g_ext_caps = pong.ext_caps;
        g_coproc_diag |= 0x03u; /* BIN_OPEN + COPROC_OK */
        g_baud_tier = 1;
        uart_set_1x(UBRR_895K_1X);
        uart_rx_flush_all();
        g_uart_isr_catch_en = 1;
    } else {
        /* 2. Fallback path: Pure-Binary Zero-AT 600 ms No-TLS PA7 Entry -> 895K */
        if (!pa7_enter_notls()) {
            g_start_diag = br;
            g_coproc_err = 1;
            return;
        }
        g_coproc_diag |= 0x01u; /* PA7_OK */
        wait_one_frame_edge();
        uart_rx_flush_all();
        g_uart_isr_catch_en = 1;
        if (!un_set_baud_pa7(UZENETTUBE_SAFE_BAUD)) {
            ucp_switch_baud_direct(UZENETTUBE_SAFE_BAUD);
        }
        uart_set_1x(UBRR_895K_1X);
        uart_rx_flush_all();

        uint8_t fast_ok = 0;
        for (uint8_t t = 0; t < 3u && !fast_ok; t++) {
            if (ucp_ping_bin()) fast_ok = 1;
        }
        if (!fast_ok) {
            g_coproc_err = 4; /* ERR: UCP LINK PROBE FAIL */
            return;
        }
        g_coproc_diag |= 0x02u; /* COPROC_OK */
        g_baud_tier = 1;
    }

    /* 4. Pure Binary UMX1 Start via 0xA6 COPROC_CMD_UMX_IO(OP_START = 5, 42 B struct) @ 895K */
    uint8_t start_ok = ucp_umx_start_bin();
    if (!start_ok) {
        drain_rx_frames(10u);
        start_ok = ucp_umx_start_bin();
    }
    if (!start_ok) {
        if (ucp_ping_bin()) g_coproc_diag |= 0x40u;
        g_coproc_err = 2; /* ERR: UMX OP_START FAILED */
        return;
    }
    g_coproc_diag |= 0x04u; /* OP_START_OK */

    /* 5. Wait for real WAN UMX_HELLO_OK (connected==1) via OP_POLL (handles cold-boot DHCP up to ~6 s) */
    uint8_t wan_conn = 0, ev = 0, sid = 0;
    for (uint8_t attempt = 0; attempt < 3u && !wan_conn; attempt++) {
        if (attempt > 0) (void)ucp_umx_start_bin();
        for (uint8_t p = 0; p < 20u && !wan_conn; p++) {
            drain_rx_frames(6u); /* 100 ms */
            (void)ucp_umx_poll_entry(&wan_conn, &ev, &sid);
        }
    }
    if (!wan_conn) {
        g_coproc_err = 5; /* ERR: NO WAN HELLO_OK (UDP 8444 unreachable or no WiFi) */
        return;
    }

    /* 6. Open ctrl (0) and av (1) streams and wait for WAN UMX_OPEN_OK (0x82) on both */
    uint8_t o0 = ucp_umx_open_stream_bin(0, UCP_UMX_SVC_RPC,   PSTR("ctrl"), 4);
    uint8_t o1 = ucp_umx_open_stream_bin(1, UCP_UMX_SVC_AUDIO, PSTR("av"),   2);
    if (!o0 || !o1) {
        g_coproc_err = 3; /* ERR: UMX OP_OPEN FAILED */
        return;
    }
    uint8_t open_mask = 0;
    for (uint8_t p = 0; p < 40u && open_mask != 0x03u; p++) {
        drain_rx_frames(2u); /* 33 ms */
        ev = 0; sid = 0;
        if (ucp_umx_poll_entry(&wan_conn, &ev, &sid)) {
            if (ev == 0x82u && sid < 2u) open_mask |= (uint8_t)(1u << sid);
        }
    }
    g_coproc_diag |= 0x20u; /* OP_OPEN_OK */

    /* Keep Stream-1 ring disabled on boot to preserve +8 KiB ESP8266 lwIP/Wi-Fi RX heap! */
    g_umx_v2 = 0;
    g_ucp_ready = 1;
    g_coproc_err = 0;
    (void)coproc_send_init_ctrl(3u);
}

void coproc_send_raw(const uint8_t *frame, uint16_t len) {
    if (!g_ucp_ready) return;
    g_s0_pos = 0;
    g_s0_len = 0;
    g_s0_got_chunk = 0;
    g_p_nosync = g_p_empty = g_p_s0 = g_p_sret = g_p_dor = g_p_b0 = g_p_b1 = 0;
    uint16_t off = 0;
    while (off < len) {
        uint8_t chunk = (uint8_t)((len - off > 32) ? 32 : (len - off));
        /* If stream 0 is still UMX_ST_OPENING waiting on WAN UMX_OPEN_OK, tick UMX once per frame */
        for (uint8_t retry = 0; retry < 18u; retry++) {
            if (ucp_umx_send(0, frame + off, chunk)) break;
            if (g_p_sret < 255u) g_p_sret++;
            wait_one_frame_edge();
            (void)ucp_umx_poll_one(0, 0);
        }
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
        if (!s0_next_byte(&b, 1200)) return 0;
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
    g_umx_inflight_bytes = 0;
    g_umx_idle_frames = 0;
    g_active_drain_pend = 0;
    g_top_staged_len = 0;
    g_poll_tail_rem = 0;
    /* Dynamically enable UMX v2 Stream-1 RX ring ONLY during active video playback
     * (keeps ESP8266 heap free in menus, unlocks OP_DRAIN 25-35 KB/s @ 895 Kbaud!). */
    if ((g_ext_caps & 0x80u) && !g_umx_v2) {
        if (ucp_umx_s1_cfg_bin(UCP_UMX_S1_RING)) {
            g_umx_v2 = 1;
            uint8_t bat_pkt[2] = { 0x24u, 8u };
            (void)ucp_umx_send(0, bat_pkt, 2);
        }
    }
}

void coproc_exit_stream_mode(void) {
    (void)coproc_flush_active_catch(0, 0);
    g_umx_inflight = 0;
    g_umx_inflight_bytes = 0;
    g_umx_idle_frames = 0;
    if (g_umx_v2) {
        (void)ucp_umx_s1_cfg_bin(0u); /* free ESP8266 S1 ring cleanly */
        g_umx_v2 = 0;
    }
    _delay_ms(20);
    for (uint8_t i = 0; i < 8; i++) {
        if (ucp_umx_poll_one(0, 0) == 0) break;
    }
    g_s0_pos = 0;
    g_s0_len = 0;
}

void coproc_set_stream_rate(uint8_t kbps) {
    if (!g_ucp_ready) return;
    if (g_active_drain_pend || g_poll_tail_rem > 0) return;
    uint16_t sl = read_scanline_atomic();
    if ((sl >= 192u && sl <= 248u) || (sl >= 9u && sl <= 32u)) {
        uint8_t pkt[2] = { UCP_UMX_CTRL_RATE, kbps };
        ucp_umx_send_now(0, pkt, 2);
    }
}

uint16_t uart_burst_flush_catch(SpiRamRing *ring) {
    if (!g_ucp_ready) return 0;
    uint16_t got = 0;
    (void)coproc_flush_active_catch(ring, &got);
    return got;
}

uint16_t uart_burst_vblank_poll(
    UartBurstState *st,
    SpiRamRing *ring,
    uint8_t requested_cmd
) {
    if (!g_ucp_ready) return 0;

    /* ALWAYS commit any active-video caught bytes from g_uart_isr_q[256] first! */
    uint16_t got = 0;
    uint8_t rem = coproc_flush_active_catch(ring, &got);
    if (rem == 0) rem = g_last_s1_rem;
    g_last_s1_rem = 0;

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
        return got;
    }

    /* Hysteresis watermark for 120 KiB ring: pause credit pulls above 112 KiB */
    if (ring->count >= SPIRAM_HIGH_WATERMARK) {
        st->holding = 1;
    } else if (ring->count <= SPIRAM_RESUME_WATERMARK) {
        st->holding = 0;
    }
    if (st->holding) return got;

    uint8_t is_prebuf = (requested_cmd == CMD_BURST_1536) ? 1 : 0;
    uint8_t want = g_umx_v2 ? 16u : 3u;

    if (g_umx_v2) {
        uint16_t sl = read_scanline_atomic();
        if (sl >= 192u && sl <= 226u) {
            uint8_t req_16b;
            if (sl <= 204u) {
                /* Full bottom VBLANK: 240 B (0xA6 short frame, ~44 lines -> finishes <= sl 248,
                 * leaving >=14 scanlines margin before VSYNC lines 0..8!) */
                if (g_baud_tier >= 3)      req_16b = (requested_cmd == CMD_BURST_512) ? 32u : 48u;
                else if (g_baud_tier == 2) req_16b = (requested_cmd == CMD_BURST_512) ? 24u : 36u;
                else                       req_16b = 15u; /* 240 B = 0xA6 short frame! */
            } else if (sl <= 216u) {
                /* Field 1 light decode tail (lines 205..216): pull 176 B (~32 lines -> <= sl 248) */
                req_16b = 11u;
            } else {
                /* Field 1 medium decode tail (lines 217..226): pull 112 B (~21 lines -> <= sl 247) */
                req_16b = 7u;
            }
            uint16_t prev = got;
            rem = ucp_umx_drain_one(ring, req_16b, &got);
            uint16_t dgot = (uint16_t)(got - prev);
            if (dgot > 0) {
                if (dgot >= g_umx_inflight_bytes) g_umx_inflight_bytes = 0;
                else g_umx_inflight_bytes -= dgot;
                g_umx_idle_frames = 0;
            } else if (g_umx_inflight_bytes > 0) {
                g_umx_idle_frames++;
                uint8_t idle_limit = is_prebuf ? 30u : 60u;
                if (g_umx_idle_frames >= idle_limit) {
                    g_umx_inflight_bytes = 0;
                    g_umx_idle_frames = 0;
                }
            }
        }
        /* Exact byte-level sliding-window credit control (strictly <= 4,960 B = 20 chunks in flight,
         * asking <= 4 chunks per burst -> smooth 992 B bursts, < 62% of ESP8266 8 KiB ring!). */
        uint16_t ring_bytes = (uint16_t)rem << 6;
        uint16_t in_pipe_bytes = (ring_bytes > g_umx_inflight_bytes) ? ring_bytes : g_umx_inflight_bytes;
        if (in_pipe_bytes <= 3968u && ring->count < SPIRAM_HIGH_WATERMARK) {
            uint8_t ask = (uint8_t)((4960u - in_pipe_bytes) / 248u);
            if (ask > 4u) ask = 4u;
            if (ask > 0u) {
                uint16_t sl2 = read_scanline_atomic();
                if (sl2 >= 192u && sl2 <= 254u) {
                    uint8_t cred[2] = { UCP_UMX_CTRL_CREDIT, ask };
                    ucp_umx_send_now(0, cred, 2);
                    g_umx_inflight_bytes = (uint16_t)(in_pipe_bytes + (uint16_t)ask * 248u);
                    g_umx_idle_frames = 0;
                } else {
                    while (sl2 > 254u || sl2 < 9u) sl2 = read_scanline_atomic();
                    if (sl2 >= 9u && sl2 <= 28u) {
                        uint8_t cred[2] = { UCP_UMX_CTRL_CREDIT, ask };
                        ucp_umx_send_now(0, cred, 2);
                        g_umx_inflight_bytes = (uint16_t)(in_pipe_bytes + (uint16_t)ask * 248u);
                        g_umx_idle_frames = 0;
                    }
                }
            }
        }
        if (got > 0) st->bursts_ok++;
        return got;
    }

    uint8_t max_rx;
    uint16_t sl_cutoff;
    if (g_baud_tier >= 3) {
        max_rx    = (requested_cmd == CMD_BURST_512) ? 2 : 4;
        sl_cutoff = 238u;
    } else if (g_baud_tier == 2) {
        max_rx    = (requested_cmd == CMD_BURST_512) ? 1 : 2;
        sl_cutoff = 234u;
    } else {
        max_rx    = 1;
        sl_cutoff = 212u;
    }
    uint8_t drained = 0;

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
            if (sl > 248u || sl < 9u) {
                while (sl > 248u || sl < 9u) sl = read_scanline_atomic();
            }
            if ((sl >= 192u && sl <= 248u) || (sl >= 9u && sl <= 32u)) {
                uint8_t cred[2] = { UCP_UMX_CTRL_CREDIT, ask };
                ucp_umx_send_now(0, cred, 2);
                g_umx_inflight = (uint8_t)(in_pipe + ask);
                g_umx_idle_frames = 0;
            }
        }
    }

    if (got > 0) st->bursts_ok++;
    return got;
}

/*
 * Zero-Border Top-Blanking Burst (lines 9..39) + Active-Video In-Scanline SRAM Catch:
 *   - Uses the 31 completely free top-letterbox scanlines (lines 9..39) for a second
 *     UART->SPI RAM transfer (+144 B @ 895K)!
 *   - Then kicks a non-blocking 192 B OP_DRAIN right before line 38; video_ccc.S catches
 *     all <=201 bytes losslessly into g_uart_isr_q[256] during active video (lines 38..76),
 *     committed to SPI RAM at line 192!
 */
uint16_t uart_burst_top_blank_poll(
    UartBurstState *st,
    SpiRamRing *ring,
    uint8_t requested_cmd
) {
    if (!g_ucp_ready || st->holding) return 0;
    if (requested_cmd == CMD_STOP || requested_cmd == CMD_SEEK_FWD ||
        requested_cmd == CMD_SEEK_BACK || requested_cmd == CMD_PAUSE ||
        requested_cmd == CMD_RESUME || requested_cmd == CMD_HOLD) {
        return 0;
    }
    if (ring->count >= SPIRAM_HIGH_WATERMARK) {
        st->holding = 1;
        return 0;
    }
    uint16_t sl = read_scanline_atomic();
    if (sl < 9u || sl > 35u) return 0;

    uint16_t got = 0;
    if (g_umx_v2) {
        /* Immediately kick non-blocking 224 B OP_DRAIN (7 B TX = 1.2 scanlines, ZERO SPI bus usage!):
         * 224 B + 9 B framing = 233 B arrives cleanly during top/active lines into g_uart_isr_q[256]
         * and commits to SPI RAM in 3 scanlines at line 192 — works on 100% of fields even after
         * Field 0 ADPCM decode or heavy Field 1 keyframe decode! */
        if (!g_active_drain_pend && g_top_staged_len == 0 &&
            (ring->count + 256u) <= SPIRAM_HIGH_WATERMARK) {
            ucp_umx_drain_kick(14u);
        }
        return 0;
    }

    /* Legacy UMX v1: pull a second 248 B OP_POLL starting at line 9..20 (tail caught in SRAM!) */
    if (sl <= 20u && (ring->count + 256u) <= SPIRAM_HIGH_WATERMARK) {
        uint16_t prev = got;
        (void)ucp_umx_poll_top(ring, &got);
        if (got > prev || g_poll_tail_rem > 0) {
            if (g_umx_inflight > 0) g_umx_inflight--;
            g_umx_idle_frames = 0;
            st->bursts_ok++;
        }
    }
    return got;
}

#else
/* Configure Stream-0 MTU (184 B) and UMX v2 Stream-1 batching (12 chunks) once baud is locked.
 * Returns 1 if ESP8266 accepted OP_SEND (proving UMX TX works end-to-end at this baud!), 0 otherwise. */
static uint8_t coproc_send_init_ctrl(uint8_t batch_chunks) {
    uint8_t mtu_pkt[2] = { UCP_UMX_CTRL_S0_MTU, 184u };
    if (!ucp_umx_send(0, mtu_pkt, 2) && !ucp_umx_send(0, mtu_pkt, 2)) return 0u;
    if (g_umx_v2) {
        uint8_t bat_pkt[2] = { 0x24u, batch_chunks };
        if (!ucp_umx_send(0, bat_pkt, 2)) (void)ucp_umx_send(0, bat_pkt, 2);
    }
    return 1u;
}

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
uint8_t coproc_status_code(void) { return 0; }
uint8_t coproc_baud_tier(void) { return 0; }
uint8_t coproc_has_umx_v2(void) { return 0; }
uint8_t coproc_diag_bits(void) { return 0; }
uint8_t coproc_start_diag(void) { return 0; }
uint8_t coproc_ban_cnt(void) { return 0; }
uint8_t coproc_ban_b0(void)  { return 0; }
uint8_t coproc_ban_b1(void)  { return 0; }
uint8_t coproc_wifi_ip(void) { return 1; }
void coproc_get_poll_diag(uint8_t out[6]) { for (uint8_t i=0;i<6;i++) out[i]=0; }
void coproc_set_stream_rate(uint8_t kbps) { (void)kbps; }
uint16_t uart_burst_flush_catch(SpiRamRing *ring) { (void)ring; return 0; }
uint16_t uart_burst_top_blank_poll(
    UartBurstState *st,
    SpiRamRing *ring,
    uint8_t requested_cmd
) {
    (void)st; (void)ring; (void)requested_cmd;
    return 0;
}
volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[256];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;
volatile uint8_t g_uart_mid0 = 0;
volatile uint8_t g_uart_mid1 = 0;
volatile uint8_t g_uart_mid2 = 0;
volatile uint8_t g_uart_mid_mask = 0;
#endif
