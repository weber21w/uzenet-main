/*
 * swos_net.c - UzeNet UART-v4 reliable PA7 2P online adapter for UzeSWOS ("UZESWOS1").
 *
 * Mirrors ArduGolf's proven UzeNet v4 + idle-boundary 0x7E/0xA5 coprocessor muxing:
 *   - Binary PA7 entry (9600 bps with cold-boot retries and 115200 fallback)
 *   - Live UN_SET_BAUD(894886, max_batch=12) with 149148 / 115200 fallbacks
 *   - Hardware scanline-44 ISR PA7 pause so active 4bpp video never collides with RX
 *   - Warm UM_CANCEL session reuse across matches
 *   - UM_STATUS_TEXT v2 room code / waiting diagnostics
 *   - Compact 8-byte bidirectional lockstep packets (SWOS_NET_PKT_TYPE = 0x53)
 */
#include "swos_net.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "../coproc/swos_config.h"
#include "../coproc/swos_coproc.h"

#include <avr/io.h>
#include <avr/interrupt.h>
#include <string.h>

extern volatile uint16_t g_scanline;
extern uint16_t swos_vblank_counter(void);
extern void     swos_wait_vblank(void);

#define SWOS_UBRR_9600   0u
#define SWOS_UBRR_895K   3u   /* 894,886 bps */
#define SWOS_UBRR_149148 23u  /* 149,148 bps */
#define SWOS_UBRR_115200 30u  /* 115,469 bps */
#define SWOS_STATUS_COLS 20u
#define SWOS_STATUS_ROWS 2u
#define SWOS_STATUS_MAX  33u

enum {
    SN_SUB_NONE = 0,
    SN_SUB_BAUD_TURBO,
    SN_SUB_BAUD_FALL,
    SN_SUB_BAUD_SETTLE,
    SN_SUB_START_RETRY
};

#define SN_F_UART_ON      0x01u
#define SN_F_ENTRY_115200 0x02u
#define SN_F_NO_STATUS    0x04u
#define SN_F_WANT_STATUS  0x08u
#define SN_F_HAS_STATUS   0x10u
#define SN_F_BAUD_DONE    0x20u

static struct {
    UnMinimal serial;
    uint8_t request[26];
    union {
        struct { uint8_t tx[SWOS_NET_PKT_LEN], rx[SWOS_NET_PKT_LEN]; } msg;
        char status[34];
    } buf;
    uint8_t phase, seat, op, tx_length, tx_stage, rx_offset, rx_ready, reading, ready;
    uint8_t ubrr, sub, error, entry_tries, last_sphase, st_off, flags;
    uint16_t sent_at, started, last_read;
    uint32_t compatibility;
} net;

static uint8_t net_saved_ubrr;
static volatile uint8_t uart_rx_faults;

static uint16_t now_ms(void) { return (uint16_t)(swos_vblank_counter() * 17u); }

uint8_t um_write(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
    return 1u;
}

void um_drive(uint8_t low) {
    PORTA &= (uint8_t)~_BV(PA7);
    if (low) DDRA |= _BV(PA7);
    else     DDRA &= (uint8_t)~_BV(PA7);
}

uint8_t um_pin(void) { return (PINA & _BV(PA7)) != 0u; }

static uint16_t ubrr_u16(uint8_t ubrr) { return ubrr ? (uint16_t)ubrr : UBRR_9600; }

static void uart_cfg(uint8_t ubrr, uint8_t enable_rxtx) {
    uart_rx_faults = 0u;
    swos_uart_cfg_ubrr(ubrr_u16(ubrr), enable_rxtx);
    g_uart_isr_catch_en = enable_rxtx ? 1u : 0u;
    if (enable_rxtx) net.flags |= SN_F_UART_ON;
    else             net.flags &= (uint8_t)~SN_F_UART_ON;
}

static void esp_reset(void) {
    um_drive(0u);
    g_uart_isr_catch_en = 0u;
    PORTD |= _BV(PD1); DDRD |= _BV(PD1);
    UCSR0B = 0u; net.flags &= (uint8_t)~SN_F_UART_ON;
    PORTD &= (uint8_t)~_BV(PD3); DDRD |= _BV(PD3);
    swos_wait_vblank(); swos_wait_vblank();
    DDRD &= (uint8_t)~_BV(PD3);
}

static int16_t net_rx_read(void) {
    if (net.serial.phase == UM_READY && (UCSR0A & _BV(DOR0))) uart_rx_faults = 1u;
    return swos_uart_rx_read();
}

static void flow(void) {
    uint8_t saved = SREG; cli();
    if (net.sub == SN_SUB_BAUD_SETTLE || !swos_vblank_safe()) {
        um_flow(&net.serial, 0u);
    } else {
        uint8_t cnt = swos_uart_rx_count();
        uint8_t free_b = (cnt < 63u) ? (uint8_t)(63u - cnt) : 0u;
        um_flow(&net.serial, free_b);
    }
    SREG = saved;
}

void swos_net_isr_pause_if_active(void) {
    if (net.phase && net.serial.phase >= UM_ENTRY && net.serial.phase <= UM_READY) {
        um_drive(0u);
        net.serial.ready = 0u;
    }
}

uint8_t swos_net_coproc_idle(void) {
    return (net.phase >= SWOS_NET_MATCH && net.phase <= SWOS_NET_PLAY &&
            (net.flags & SN_F_BAUD_DONE) && net.sub == SN_SUB_NONE &&
            net.serial.phase == UM_READY && !net.serial.pending &&
            !net.serial.length && !uart_rx_faults) ? 1u : 0u;
}

uint16_t swos_net_active_ubrr(void) { return ubrr_u16(net.ubrr); }

static void accept(uint8_t n);

void swos_net_pause_for_coproc(void) {
    if (!net.phase) return;
    while (net.serial.length) um_poll(&net.serial, now_ms(), 32u);
    um_flow(&net.serial, 0u);
    for (uint16_t spin = 0u; spin < 600u; spin++) {
        int16_t b = net_rx_read();
        if (b >= 0) {
            uint8_t n = um_byte(&net.serial, (uint8_t)b);
            if (n) accept(n);
            spin = 0u;
        }
    }
}

static void fail_final(uint8_t code) {
    net.error = code; net.sub = SN_SUB_NONE;
    um_abort(&net.serial);
    net_saved_ubrr = 0u; um_session_reusable = 0u;
    net.phase = SWOS_NET_ERROR;
}

static uint8_t request(uint8_t op, const uint8_t *p, uint8_t n) {
    if (net.serial.pending || net.serial.length) return 0u;
    net.request[2] = op;
    if (n) memcpy(net.request + 3, p, n);
    if (!um_request(&net.serial, net.request, n)) return 0u;
    net.op = op; net.sent_at = net.serial.since = now_ms(); return 1u;
}

static uint8_t send_start(void) {
    uint8_t p[21];
    memcpy(p, "UZESWOS1", 8u);
    uint32_t compat = net.compatibility;
    for (uint8_t i = 0u; i < 4u; i++) p[8u + i] = (uint8_t)(compat >> (8u * i));
    memset(p + 12u, 0, 4u);
    p[16] = 1u; p[17] = 2u; p[18] = 2u; p[19] = 0u; p[20] = 0u;
    return request(UM_START, p, 21u);
}

static uint8_t send_status_text(void) {
    uint8_t p[4] = {
        SWOS_STATUS_COLS, SWOS_STATUS_ROWS,
        (uint8_t)(UM_TXT_WAIT_OPPONENT | UM_TXT_PREFER_NAME | UM_TXT_SHOW_CODE),
        net.st_off
    };
    return request(UM_STATUS_TEXT, p, 4u);
}

static uint8_t start_baud(uint8_t fallback) {
    uint32_t baud = fallback ? 115200UL : 894886UL;
    uint8_t  cap  = fallback ? 0u : 12u;
    if (!um_set_baud_cap(&net.serial, net.request, baud, cap)) return 0u;
    net.sub = fallback ? SN_SUB_BAUD_FALL : SN_SUB_BAUD_TURBO;
    net.sent_at = net.serial.since = now_ms();
    return 1u;
}

void swos_net_begin(uint32_t compatibility) {
    uint8_t reuse_ubrr = um_session_reusable ? net_saved_ubrr : 0u;
    memset(&net, 0, sizeof(net));
    net.compatibility = compatibility;
    net.phase = SWOS_NET_ENTER;
    net.started = net.last_read = now_ms();
    if (reuse_ubrr == SWOS_UBRR_895K || reuse_ubrr == SWOS_UBRR_149148 || reuse_ubrr == SWOS_UBRR_115200) {
        net.ubrr = reuse_ubrr; net.flags = SN_F_BAUD_DONE;
        uart_cfg(reuse_ubrr, 1u);
        um_reconnect(&net.serial, net.started, 13u, 3u);
    } else {
        um_session_reusable = 0u; net_saved_ubrr = 0u;
        net.ubrr = SWOS_UBRR_9600;
        uart_cfg(SWOS_UBRR_9600, 0u);
        um_start(&net.serial, net.started, 13u, 3u);
    }
    net.last_sphase = net.serial.phase;
}

uint8_t     swos_net_phase(void) { return net.phase; }
uint8_t     swos_net_seat(void)  { return net.seat; }
uint8_t     swos_net_busy(void)  { return net.tx_length; }
uint8_t     swos_net_error(void) { return net.error; }
const char *swos_net_status_text(void) { return (net.flags & SN_F_HAS_STATUS) ? net.buf.status : (const char *)0; }

uint8_t swos_net_send(const uint8_t p[SWOS_NET_PKT_LEN]) {
    if (net.phase != SWOS_NET_PLAY || net.sub != SN_SUB_NONE || net.tx_length) return 0u;
    memcpy(net.buf.msg.tx, p, SWOS_NET_PKT_LEN);
    net.tx_length = SWOS_NET_PKT_LEN;
    net.tx_stage  = 0u;
    return 1u;
}

uint8_t swos_net_receive(uint8_t p[SWOS_NET_PKT_LEN]) {
    if (!net.rx_ready || net.sub != SN_SUB_NONE) return 0u;
    memcpy(p, net.buf.msg.rx, SWOS_NET_PKT_LEN);
    net.rx_ready = net.rx_offset = 0u;
    return 1u;
}

static void handle_status_text(uint8_t status, uint8_t n, const uint8_t *v) {
    if ((status & UM_OK) && n >= 7u && v[6] == net.st_off) {
        uint8_t total = v[5] > SWOS_STATUS_MAX ? SWOS_STATUS_MAX : v[5];
        uint8_t chunk = (uint8_t)(n - 7u), off = net.st_off;
        for (uint8_t i = 0u; i < chunk && off < total; i++) {
            uint8_t c = v[7u + i];
            if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
            else if (c != '\n' && (c < 32u || c > 126u)) c = ' ';
            net.buf.status[off++] = (char)c;
        }
        net.buf.status[off] = '\0';
        if (chunk && off < total) {
            net.st_off = off; net.flags |= SN_F_WANT_STATUS;
            return;
        }
        net.st_off = 0u; net.flags &= (uint8_t)~SN_F_WANT_STATUS;
        if (net.buf.status[0]) net.flags |= SN_F_HAS_STATUS;
    } else {
        net.flags |= SN_F_NO_STATUS;
        net.flags &= (uint8_t)~SN_F_WANT_STATUS;
        net.st_off = 0u;
    }
}

static void accept(uint8_t n) {
    uint8_t *v = net.serial.rx.data;
    if (net.sub == SN_SUB_BAUD_TURBO || net.sub == SN_SUB_BAUD_FALL) {
        if (n == 6u && v[0] == UN_SET_BAUD_REPLY) {
            net.ubrr = (net.sub == SN_SUB_BAUD_TURBO) ? SWOS_UBRR_895K : SWOS_UBRR_115200;
            net.sub = SN_SUB_BAUD_SETTLE; net.sent_at = now_ms();
            flow();
            return;
        }
        if (n == 3u && v[0] == UN_ERROR && v[1] == UN_SET_BAUD) {
            if (net.sub == SN_SUB_BAUD_TURBO) { if (!start_baud(1u)) fail_final(23u); return; }
            net.sub = SN_SUB_NONE; net.flags |= SN_F_BAUD_DONE;
            return;
        }
        if (n == 11u && v[0] == 0x80u) return;
        fail_final(23u);
        return;
    }
    if (n == 11u && v[0] == 0x80u) return;
    if (n < 3u || v[0] != UM_REPLY) { fail_final(24u); return; }
    uint8_t status = (uint8_t)(v[2] & (uint8_t)~UM_OOB);
    if (net.op == UM_STATUS_TEXT) { handle_status_text(status, n, v); return; }
    if (status & (UM_ERROR | UM_REPAIR)) {
        uint8_t code = ((status & UM_ERROR) && n == 4u && v[3]) ? v[3] : 24u;
        if ((net.op == UM_START || net.op == UM_POLL) && (status & UM_ERROR) && code == 3u &&
            (uint16_t)(now_ms() - net.started) < 30000u) {
            net.sub = SN_SUB_START_RETRY; net.sent_at = now_ms();
            if (!(net.flags & SN_F_NO_STATUS)) { net.st_off = 0u; net.flags |= SN_F_WANT_STATUS; }
            return;
        }
        fail_final(code);
        return;
    }
    if (!(status & UM_OK)) {
        if (status || n != 3u) { fail_final(24u); return; }
        if (net.phase == SWOS_NET_MATCH && !net.ready && !(net.flags & SN_F_NO_STATUS)) {
            net.st_off = 0u; net.flags |= SN_F_WANT_STATUS;
        }
        return;
    }
    switch (net.op) {
    case UM_START:
    case UM_POLL:
        if (n != 10u || (v[3] != 1u && v[3] != 2u) || v[4] != 3u || v[5] != 2u) { fail_final(24u); break; }
        net.seat = (uint8_t)(v[3] - 1u); net.ready = 1u; net.sub = SN_SUB_NONE;
        net.flags &= (uint8_t)~(SN_F_WANT_STATUS | SN_F_HAS_STATUS);
        break;
    case UM_BARRIER:
        if (n != 3u) { fail_final(24u); break; }
        memset(&net.buf, 0, sizeof(net.buf));
        net.flags &= (uint8_t)~(SN_F_WANT_STATUS | SN_F_HAS_STATUS);
        net.phase = SWOS_NET_PLAY;
        break;
    case UM_CHAT_BEGIN:
        if (n != 3u) { fail_final(24u); break; }
        net.tx_stage = 1u;
        break;
    case UM_CHAT_WRITE:
        if (n != 3u) { fail_final(24u); break; }
        net.tx_stage = 2u;
        break;
    case UM_CHAT_STATUS:
        if (n != 4u || v[3] > 2u) { fail_final(24u); break; }
        if (!v[3] && net.tx_stage == 2u) net.tx_length = net.tx_stage = 0u;
        break;
    case UM_CHAT_READ:
    case UM_CHAT_NEXT:
        if (n == 3u) {
            if (net.op != UM_CHAT_NEXT || !net.reading || net.rx_offset != SWOS_NET_PKT_LEN) { fail_final(24u); break; }
            net.reading = 0u; net.rx_ready = 1u;
            break;
        }
        if (n < 9u || v[3] != (1u << (net.seat ^ 1u)) || v[4] != (1u << net.seat) ||
            v[5] != SWOS_NET_PKT_TYPE || v[6] != SWOS_NET_PKT_LEN ||
            v[7] != net.rx_offset || (uint8_t)(n - 8u) > (uint8_t)(SWOS_NET_PKT_LEN - net.rx_offset)) {
            fail_final(24u);
            break;
        }
        memcpy(net.buf.msg.rx + net.rx_offset, v + 8u, (uint8_t)(n - 8u));
        net.rx_offset = (uint8_t)(net.rx_offset + (n - 8u));
        net.reading = 1u;
        break;
    default:
        fail_final(24u);
        break;
    }
}

static void retry_cold_entry(uint16_t time, uint8_t baud_mismatch) {
    net.entry_tries++;
    if (baud_mismatch) {
        net.flags ^= SN_F_ENTRY_115200;
        esp_reset();
    }
    net.ubrr = (net.flags & SN_F_ENTRY_115200) ? SWOS_UBRR_115200 : SWOS_UBRR_9600;
    uart_cfg(net.ubrr, 0u);
    um_start(&net.serial, time, 13u, 3u);
    net.last_sphase = net.serial.phase;
}

void swos_net_poll(void) {
    if (!net.phase || net.phase == SWOS_NET_ERROR) return;
    uint16_t time = now_ms();
    if (net.sub == SN_SUB_BAUD_SETTLE) {
        flow();
        if ((uint16_t)(time - net.sent_at) >= 34u) {
            uart_cfg(net.ubrr, 1u);
            net.sub = SN_SUB_NONE;
            net.flags |= SN_F_BAUD_DONE;
            flow();
        }
        return;
    }
    flow(); um_poll(&net.serial, time, 16u);
    if (net.phase == SWOS_NET_ENTER && !(net.flags & SN_F_UART_ON) &&
        net.serial.phase >= UM_LOW_ACK && net.serial.phase <= UM_READY) {
        uart_cfg((net.flags & SN_F_ENTRY_115200) ? SWOS_UBRR_115200 : SWOS_UBRR_9600, 1u);
    }

    if (net.ubrr == SWOS_UBRR_895K && net.serial.phase == UM_READY && swos_vblank_safe()) {
        while (net.serial.length) um_poll(&net.serial, time, 32u);
        um_flow(&net.serial, 63u);
        uint16_t idle = 0u;
        while (swos_vblank_safe() && idle < 900u) {
            int16_t b = net_rx_read();
            if (b >= 0) {
                idle = 0u;
                uint8_t n = um_byte(&net.serial, (uint8_t)b);
                if (n) {
                    accept(n);
                    if (net.phase == SWOS_NET_ERROR || net.sub == SN_SUB_BAUD_SETTLE) {
                        um_flow(&net.serial, 0u);
                        return;
                    }
                    if (!net.serial.pending && net.serial.rx.count == 0u) break;
                }
            } else {
                idle++;
            }
        }
        um_flow(&net.serial, 0u);
        for (uint16_t s = 0u; s < 600u; s++) {
            int16_t b = net_rx_read();
            if (b >= 0) {
                s = 0u;
                uint8_t n = um_byte(&net.serial, (uint8_t)b);
                if (n) {
                    accept(n);
                    if (net.phase == SWOS_NET_ERROR || net.sub == SN_SUB_BAUD_SETTLE) return;
                }
            }
        }
    } else {
        for (uint8_t budget = 64u; budget && swos_uart_rx_count() > 0u; budget--) {
            int16_t b = net_rx_read();
            if (b < 0) break;
            uint8_t n = um_byte(&net.serial, (uint8_t)b);
            if (n) accept(n);
            if (net.phase == SWOS_NET_ERROR || net.sub == SN_SUB_BAUD_SETTLE) return;
        }
        flow();
    }
    time = now_ms();

    if (uart_rx_faults || net.serial.phase == UM_FAULT) {
        if (net.phase == SWOS_NET_ENTER && !(net.flags & SN_F_BAUD_DONE) &&
            net.sub == SN_SUB_NONE && net.entry_tries < 5u) {
            retry_cold_entry(time, (uint8_t)(uart_rx_faults || net.last_sphase >= UM_ENTRY));
            return;
        }
        fail_final(21u);
        return;
    }
    net.last_sphase = net.serial.phase;

    if (net.phase != SWOS_NET_PLAY && (uint16_t)(time - net.started) > 60000u) {
        fail_final(22u); return;
    }
    if (net.serial.pending) {
        if (net.sub == SN_SUB_BAUD_TURBO && (uint16_t)(time - net.sent_at) >= 750u) {
            net.serial.pending = net.serial.length = 0u;
            if (!start_baud(1u)) fail_final(23u);
            return;
        }
        if (net.sub == SN_SUB_BAUD_FALL && (uint16_t)(time - net.sent_at) >= 2000u) {
            net.serial.pending = net.serial.length = 0u;
            net.sub = SN_SUB_NONE; net.flags |= SN_F_BAUD_DONE;
            return;
        }
        if ((uint16_t)(time - net.sent_at) > 5000u) { fail_final(22u); return; }
        if ((uint16_t)(time - net.serial.since) >= 250u && um_retry(&net.serial)) net.serial.since = time;
        return;
    }
    if (net.serial.length || net.serial.phase != UM_READY) return;
    if (net.phase == SWOS_NET_ENTER) {
        if (!(net.flags & SN_F_BAUD_DONE)) {
            if (net.sub == SN_SUB_NONE) start_baud(0u);
            return;
        }
        if (send_start()) { net.phase = SWOS_NET_MATCH; net.last_read = time; }
    } else if (net.phase == SWOS_NET_MATCH) {
        if (net.ready) {
            uint8_t label = 1u;
            request(UM_BARRIER, &label, 1u);
        } else if ((net.flags & SN_F_WANT_STATUS) && !(net.flags & SN_F_NO_STATUS)) {
            send_status_text();
        } else if (net.sub == SN_SUB_START_RETRY) {
            if ((uint16_t)(time - net.sent_at) >= 350u) { net.sub = SN_SUB_NONE; send_start(); }
        } else if ((uint16_t)(time - net.last_read) >= 100u) {
            net.last_read = time; request(UM_POLL, 0, 0u);
        }
    } else if (net.reading) {
        request(UM_CHAT_NEXT, 0, 0u);
    } else if (net.tx_length) {
        if (!net.tx_stage) {
            uint8_t p[3] = { (uint8_t)(1u << (net.seat ^ 1u)), SWOS_NET_PKT_TYPE, SWOS_NET_PKT_LEN };
            request(UM_CHAT_BEGIN, p, 3u);
        } else if (net.tx_stage == 1u) {
            request(UM_CHAT_WRITE, net.buf.msg.tx, SWOS_NET_PKT_LEN);
        } else {
            request(UM_CHAT_STATUS, 0, 0u);
        }
    } else if (!net.rx_ready && (uint16_t)(time - net.last_read) >= 34u) {
        net.last_read = time; request(UM_CHAT_READ, 0, 0u);
    }
}

void swos_net_close(void) {
    if (net.phase && net.phase != SWOS_NET_ERROR &&
        (net.flags & SN_F_BAUD_DONE) && net.sub == SN_SUB_NONE &&
        net.serial.phase == UM_READY &&
        (net.ubrr == SWOS_UBRR_895K || net.ubrr == SWOS_UBRR_149148 || net.ubrr == SWOS_UBRR_115200) &&
        UM_CANCEL_WAIT(&net.serial,
            swos_vblank_safe() ? (uint8_t)(63u - swos_uart_rx_count()) : 0u,
            net_rx_read(), now_ms(), swos_wait_vblank())) {
        net_saved_ubrr = net.ubrr;
        uart_cfg(net.ubrr, 1u);
        net.phase = SWOS_NET_OFF;
        return;
    }
    net_saved_ubrr = 0u; um_session_reusable = 0u;
    if (net.phase) {
        um_abort(&net.serial);
        esp_reset();
    }
    uart_cfg(SWOS_UBRR_9600, 0u);
    net.phase = SWOS_NET_OFF;
}
