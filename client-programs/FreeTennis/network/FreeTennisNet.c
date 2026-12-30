/* Uzenet UART-v4 lockstep adapter for FreeTennis Coprocessor Edition:
 * - Binary PA7 entry (9600 bps with cold-boot retries and 115200 fallback)
 * - Live UN_SET_BAUD(894886, max_batch=12) with 149148 & 115200 fallback
 * - PD1 idle-high TX guard before disabling USART0
 * - Warm UM_CANCEL_WAIT session reuse across matches
 * - UE_NOT_READY (code 3) retry backoff for deferred/UzeNet-only saved links
 * - UM_STATUS_TEXT v2 live lobby and disconnect diagnostics
 * - Deterministic 2-seat UM_EXCHANGE lockstep (2 B/seat, non-blocking poll)
 * - Idle-boundary 0x7E/0xA5 coprocessor muxing for 16-color 3D online rendering
 * - Embedded UZROMID1 marker ("FREETEN1", FT_ROM_BUILD)
 * Shared transport sources: uzenet-main/custom-firmware (GPL-3.0-or-later).
 */
#include "FreeTennisNet.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "uzenet_rom_identity.h"
#include "../coproc/ft_config.h"
#include "../coproc/ft_coproc.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#endif
#include <string.h>

UZENET_ROM_IDENTITY_DEFINE(ft_rom_identity, "FREETEN1", FT_ROM_BUILD);

extern volatile uint16_t g_scanline;
extern uint16_t ft_vblank_counter(void);
extern void     ft_wait_vblank(void);

#define FT_UBRR_9600   0u   /* UBRR0 = 372 => 9,609 bps */
#define FT_UBRR_895K   3u   /* 894,886 bps (high-speed online coproc) */
#define FT_UBRR_149148 23u  /* 149,148 bps */
#define FT_UBRR_115200 30u  /* 115,469 bps */
#define FT_STATUS_COLS 24u
#define FT_STATUS_ROWS 2u
#define FT_STATUS_MAX  33u

enum {
    FT_SUB_NONE = 0,
    FT_SUB_BAUD_TURBO,
    FT_SUB_BAUD_FAST,
    FT_SUB_BAUD_FALL,
    FT_SUB_BAUD_SETTLE,
    FT_SUB_START_RETRY,
    FT_SUB_EXCH_RETRY,
    FT_SUB_FAIL_STATUS
};

#define FT_F_UART_ON      0x01u
#define FT_F_ENTRY_115200 0x02u
#define FT_F_NO_STATUS    0x04u
#define FT_F_WANT_STATUS  0x08u
#define FT_F_HAS_STATUS   0x10u
#define FT_F_BAUD_DONE    0x20u

static struct {
    UnMinimal serial;
    uint8_t   request[26];
    char      status[34];
    uint16_t  tx_sample;
    uint16_t  rx_pads[2];
    uint8_t   phase, seat, op, tx_queued, rx_ready, ready;
    uint8_t   ubrr, sub, error, entry_tries, last_sphase, st_off, flags;
    uint16_t  sent_at, started, last_poll, step_since;
    uint32_t  compatibility;
} net;

static uint8_t          net_saved_ubrr;
static volatile uint8_t uart_rx_faults;

#ifdef __AVR__
static uint16_t now_ms(void) { return (uint16_t)(ft_vblank_counter() * 17u); }

static uint8_t ft_net_vblank_safe(void) {
    uint16_t a, b;
    do { a = g_scanline; b = g_scanline; } while (a != b);
    return (a >= VBLANK_LINE || (a >= 9u && a < PA7_GUARD_LINE)) ? 1u : 0u;
}

uint8_t um_write(uint8_t b) { ft_uart_tx_u8(b); return 1u; }

void um_drive(uint8_t low) {
    PORTA &= (uint8_t)~_BV(PA7);
    if (low) DDRA |= _BV(PA7);
    else     DDRA &= (uint8_t)~_BV(PA7);
}

uint8_t um_pin(void) { return (PINA & _BV(PA7)) != 0u; }

static uint16_t ubrr_u16(uint8_t ubrr) { return ubrr ? (uint16_t)ubrr : UBRR_9600; }

static void uart_cfg(uint8_t ubrr, uint8_t enable_rxtx) {
    uart_rx_faults = 0u;
    ft_uart_cfg_ubrr(ubrr_u16(ubrr), enable_rxtx);
    g_uart_isr_catch_en = enable_rxtx ? 1u : 0u;
    if (enable_rxtx) net.flags |= FT_F_UART_ON;
    else             net.flags &= (uint8_t)~FT_F_UART_ON;
}

static void esp_reset(void) {
    um_drive(0u);
    g_uart_isr_catch_en = 0u;
    PORTD |= _BV(PD1); DDRD |= _BV(PD1);
    UCSR0B = 0u;
    net.flags &= (uint8_t)~FT_F_UART_ON;
    PORTD &= (uint8_t)~_BV(PD3); DDRD |= _BV(PD3);
    ft_wait_vblank(); ft_wait_vblank();
    DDRD &= (uint8_t)~_BV(PD3);
}

static uint8_t ft_rx_empty(void) { return ft_uart_rx_count() == 0u; }

static int16_t ft_rx_read(void) {
    if (net.serial.phase == UM_READY && (UCSR0A & _BV(DOR0))) uart_rx_faults = 1u;
    return ft_uart_rx_pop();
}

static void flow(void) {
    uint8_t saved = SREG;
    cli();
    if (net.sub == FT_SUB_BAUD_SETTLE || !ft_net_vblank_safe()) {
        um_flow(&net.serial, 0u);
    } else {
        uint8_t cnt = ft_uart_rx_count();
        uint8_t free_b = (cnt < 240u) ? (uint8_t)(240u - cnt) : 0u;
        um_flow(&net.serial, free_b);
    }
    SREG = saved;
}

void ft_net_isr_pause_if_active(void) {
    if (net.phase && net.serial.phase >= UM_ENTRY && net.serial.phase <= UM_READY) {
        um_drive(0u);
        net.serial.ready = 0u;
    }
}
#else
static uint16_t now_ms(void) { return 0u; }
static uint8_t  ft_net_vblank_safe(void) { return 1u; }
uint8_t um_write(uint8_t b) { (void)b; return 1u; }
void    um_drive(uint8_t low) { (void)low; }
uint8_t um_pin(void) { return 1u; }
static uint16_t ubrr_u16(uint8_t ubrr) { return ubrr ? (uint16_t)ubrr : UBRR_9600; }
static void     uart_cfg(uint8_t u, uint8_t e) { (void)u; (void)e; }
static void     esp_reset(void) {}
static uint8_t  ft_rx_empty(void) { return 1u; }
static int16_t  ft_rx_read(void) { return -1; }
static void     flow(void) {}
void            ft_net_isr_pause_if_active(void) {}
#endif

static void accept(uint8_t n);

static void fail_final(uint8_t code) {
    net.error = code;
    net.sub = FT_SUB_NONE;
    um_abort(&net.serial);
    net_saved_ubrr = 0u;
    um_session_reusable = 0u;
    net.phase = FT_NET_ERROR;
}

static void fail_with_status(uint8_t code) {
    if (net.phase == FT_NET_ERROR) return;
    if (net.serial.phase == UM_READY && !(net.flags & FT_F_NO_STATUS) &&
        net.sub != FT_SUB_FAIL_STATUS && !uart_rx_faults &&
        !net.serial.pending && !net.serial.length) {
        net.error = code;
        net.tx_queued = net.rx_ready = 0u;
        net.status[0] = '\0';
        net.flags &= (uint8_t)~FT_F_HAS_STATUS;
        net.flags |= FT_F_WANT_STATUS;
        net.st_off = 0u;
        net.sub = FT_SUB_FAIL_STATUS;
        net.sent_at = now_ms();
        return;
    }
    fail_final(code);
}

void ft_net_fail(void) { fail_final(24u); }

static uint8_t send_req(uint8_t op, const uint8_t *p, uint8_t n) {
    if (net.serial.pending || net.serial.length) return 0u;
    net.request[2] = op;
    if (n) memcpy(net.request + 3, p, n);
    if (!um_request(&net.serial, net.request, n)) return 0u;
    net.op = op;
    net.sent_at = net.serial.since = now_ms();
    return 1u;
}

static uint8_t send_start(void) {
    uint8_t p[21];
    memcpy(p, "FREETEN1", 8u);
    uint32_t compat = net.compatibility;
    for (uint8_t i = 0u; i < 4u; i++) p[8u + i] = (uint8_t)(compat >> (8u * i));
    memset(p + 12, 0, 4u);
    p[16] = 1u;          /* 1 local seat */
    p[17] = 2u;          /* 2 total seats */
    p[18] = 0x80u | 2u;  /* redundant lockstep, 2 bytes per seat (non-deferred!) */
    p[19] = 0u;          /* 0 step delay (direct lockstep incl. step-0 setup) */
    p[20] = 0u;
    return send_req(UM_START, p, 21u);
}

static uint8_t send_status_text(void) {
    uint8_t p[4] = {
        FT_STATUS_COLS, FT_STATUS_ROWS,
        (uint8_t)(UM_TXT_WAIT_OPPONENT | UM_TXT_PREFER_NAME | UM_TXT_SHOW_CODE),
        net.st_off
    };
    return send_req(UM_STATUS_TEXT, p, 4u);
}

static uint8_t start_baud(uint8_t tier) {
    uint32_t baud = (tier == 0u) ? 894886UL : (tier == 1u ? 149148UL : 115200UL);
    uint8_t  cap  = (tier <= 1u) ? 12u : 0u;
    uint8_t  sub  = (tier == 0u) ? FT_SUB_BAUD_TURBO : (tier == 1u ? FT_SUB_BAUD_FAST : FT_SUB_BAUD_FALL);
    if (!um_set_baud_cap(&net.serial, net.request, baud, cap)) return 0u;
    net.sub = sub;
    net.sent_at = net.serial.since = now_ms();
    return 1u;
}

void ft_net_begin(uint32_t compatibility) {
    UZENET_ROM_IDENTITY_KEEP(ft_rom_identity);
    uint8_t reuse_ubrr = um_session_reusable ? net_saved_ubrr : 0u;
    memset(&net, 0, sizeof(net));
    net.compatibility = compatibility;
    net.phase = FT_NET_ENTER;
    net.started = net.last_poll = now_ms();
    if (reuse_ubrr == FT_UBRR_895K || reuse_ubrr == FT_UBRR_149148 || reuse_ubrr == FT_UBRR_115200) {
        net.ubrr = reuse_ubrr;
        net.flags = FT_F_BAUD_DONE;
        uart_cfg(reuse_ubrr, 1u);
        um_reconnect(&net.serial, net.started, 13u, 3u);
    } else {
        um_session_reusable = 0u;
        net_saved_ubrr = 0u;
        net.ubrr = FT_UBRR_9600;
        uart_cfg(FT_UBRR_9600, 0u);
        um_start(&net.serial, net.started, 13u, 3u);
    }
    net.last_sphase = net.serial.phase;
}

uint8_t     ft_net_phase(void)       { return net.phase; }
uint8_t     ft_net_seat(void)        { return net.seat; }
uint8_t     ft_net_error(void)       { return net.error; }
uint8_t     ft_net_reusable(void)    { return um_session_reusable; }
uint16_t    ft_net_active_ubrr(void) { return ubrr_u16(net.ubrr); }

const char *ft_net_status_text(void) {
    return (net.flags & FT_F_HAS_STATUS) ? net.status : (const char *)0;
}

uint8_t ft_net_step_pending(void) {
    return net.tx_queued;
}

uint8_t ft_net_submit_pad(uint16_t my_sample) {
    if (net.phase != FT_NET_PLAY || net.tx_queued || net.rx_ready) return 0u;
    net.tx_sample  = my_sample;
    net.tx_queued  = 1u;
    net.step_since = now_ms();
    net.last_poll  = (uint16_t)(net.step_since - 30u); /* send immediately */
    return 1u;
}

uint8_t ft_net_take_step(uint16_t out_pads[2]) {
    if (!net.rx_ready) return 0u;
    out_pads[0] = net.rx_pads[0];
    out_pads[1] = net.rx_pads[1];
    net.rx_ready = 0u;
    return 1u;
}

uint8_t ft_net_coproc_idle(void) {
    return (net.phase >= FT_NET_MATCH && net.phase <= FT_NET_PLAY &&
            (net.flags & FT_F_BAUD_DONE) && net.sub == FT_SUB_NONE &&
            net.serial.phase == UM_READY && !net.serial.pending &&
            !net.serial.length && !uart_rx_faults) ? 1u : 0u;
}

void ft_net_pause_for_coproc(void) {
    if (!net.phase) return;
    while (net.serial.length) um_poll(&net.serial, now_ms(), 32u);
    um_flow(&net.serial, 0u);
    for (uint16_t spin = 0u; spin < 600u; spin++) {
        int16_t b = ft_rx_read();
        if (b >= 0) {
            uint8_t n = um_byte(&net.serial, (uint8_t)b);
            if (n) accept(n);
            spin = 0u;
        }
    }
}

static void handle_status_text(uint8_t status, uint8_t n, const uint8_t *v) {
    if ((status & UM_OK) && n >= 7u && v[6] == net.st_off) {
        uint8_t total = (v[5] > FT_STATUS_MAX) ? FT_STATUS_MAX : v[5];
        uint8_t chunk = (uint8_t)(n - 7u);
        uint8_t off = net.st_off;
        for (uint8_t i = 0u; i < chunk && off < total; i++) {
            uint8_t c = v[7u + i];
            if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
            else if (c != '\n' && (c < 32u || c > 126u)) c = ' ';
            net.status[off++] = (char)c;
        }
        net.status[off] = '\0';
        if (chunk && off < total) {
            net.st_off = off;
            net.flags |= FT_F_WANT_STATUS;
            return;
        }
        net.st_off = 0u;
        net.flags &= (uint8_t)~FT_F_WANT_STATUS;
        if (net.status[0]) net.flags |= FT_F_HAS_STATUS;
    } else {
        net.flags |= FT_F_NO_STATUS;
        net.flags &= (uint8_t)~FT_F_WANT_STATUS;
        net.st_off = 0u;
    }
    if (net.sub == FT_SUB_FAIL_STATUS) fail_final(net.error);
}

static void accept(uint8_t n) {
    uint8_t *v = net.serial.rx.data;
    if (net.sub == FT_SUB_BAUD_TURBO || net.sub == FT_SUB_BAUD_FAST || net.sub == FT_SUB_BAUD_FALL) {
        if (n == 6u && v[0] == UN_SET_BAUD_REPLY) {
            net.ubrr = (net.sub == FT_SUB_BAUD_TURBO) ? FT_UBRR_895K :
                       (net.sub == FT_SUB_BAUD_FAST ? FT_UBRR_149148 : FT_UBRR_115200);
            net.sub = FT_SUB_BAUD_SETTLE;
            net.sent_at = now_ms();
            flow();
            return;
        }
        if (n == 3u && v[0] == UN_ERROR && v[1] == UN_SET_BAUD) {
            if (net.sub == FT_SUB_BAUD_TURBO) {
                if (!start_baud(1u)) fail_final(23u);
                return;
            }
            if (net.sub == FT_SUB_BAUD_FAST) {
                if (!start_baud(2u)) fail_final(23u);
                return;
            }
            if (net.ubrr == FT_UBRR_115200) {
                net.sub = FT_SUB_NONE;
                net.flags |= FT_F_BAUD_DONE;
                return;
            }
            fail_final(23u);
            return;
        }
        if (n == 11u && v[0] == 0x80u) return;
        fail_final(23u);
        return;
    }
    if (n == 11u && v[0] == 0x80u) return;
    if (n < 3u || v[0] != UM_REPLY) {
        if (net.sub == FT_SUB_FAIL_STATUS) fail_final(net.error);
        else fail_final(24u);
        return;
    }
    uint8_t status = (uint8_t)(v[2] & (uint8_t)~UM_OOB);
    if (net.op == UM_STATUS_TEXT) { handle_status_text(status, n, v); return; }
    if (status & (UM_ERROR | UM_REPAIR)) {
        uint8_t code = ((status & UM_ERROR) && n == 4u && v[3]) ? v[3] : 24u;
        if ((net.op == UM_START || net.op == UM_POLL) && (status & UM_ERROR) && code == 3u &&
            (uint16_t)(now_ms() - net.started) < 30000u) {
            net.sub = FT_SUB_START_RETRY;
            net.sent_at = now_ms();
            if (!(net.flags & FT_F_NO_STATUS)) { net.st_off = 0u; net.flags |= FT_F_WANT_STATUS; }
            return;
        }
        if (net.op == UM_EXCHANGE && (status & UM_ERROR) && code == 3u &&
            (uint16_t)(now_ms() - net.step_since) < 12000u) {
            net.sub = FT_SUB_EXCH_RETRY;
            net.sent_at = now_ms();
            return;
        }
        fail_with_status(code);
        return;
    }
    if (!(status & UM_OK)) {
        if (status || n != 3u) { fail_final(24u); return; }
        if (net.phase == FT_NET_MATCH && !net.ready && !(net.flags & FT_F_NO_STATUS)) {
            net.st_off = 0u;
            net.flags |= FT_F_WANT_STATUS;
        }
        /* For UM_EXCHANGE, status==0 means waiting for peer sample; keep tx_queued=1! */
        return;
    }

    switch (net.op) {
        case UM_START:
        case UM_POLL:
            if (n != 10u || (v[3] != 1u && v[3] != 2u) || v[4] != 3u || v[5] != 2u) {
                fail_final(24u);
                break;
            }
            net.seat = (uint8_t)(v[3] - 1u);
            net.ready = 1u;
            net.sub = FT_SUB_NONE;
            net.flags &= (uint8_t)~(FT_F_WANT_STATUS | FT_F_HAS_STATUS);
            break;

        case UM_BARRIER:
            if (n != 3u) { fail_final(24u); break; }
            net.flags &= (uint8_t)~(FT_F_WANT_STATUS | FT_F_HAS_STATUS);
            net.tx_queued = 0u;
            net.rx_ready  = 0u;
            net.phase = FT_NET_PLAY;
            break;

        case UM_EXCHANGE:
            if (n != 7u) { fail_final(24u); break; }
            net.rx_pads[0] = (uint16_t)v[3] | ((uint16_t)v[4] << 8);
            net.rx_pads[1] = (uint16_t)v[5] | ((uint16_t)v[6] << 8);
            net.tx_queued  = 0u;
            net.rx_ready   = 1u;
            net.sub        = FT_SUB_NONE;
            break;

        default:
            fail_final(24u);
            break;
    }
}

static void retry_cold_entry(uint16_t time, uint8_t baud_mismatch) {
    net.entry_tries++;
    if (baud_mismatch) {
        net.flags ^= FT_F_ENTRY_115200;
        esp_reset();
    }
    net.ubrr = (net.flags & FT_F_ENTRY_115200) ? FT_UBRR_115200 : FT_UBRR_9600;
    uart_cfg(net.ubrr, 0u);
    um_start(&net.serial, time, 13u, 3u);
    net.last_sphase = net.serial.phase;
}

void ft_net_poll(void) {
    if (!net.phase || net.phase == FT_NET_ERROR) return;
    uint16_t time = now_ms();

    if (net.sub == FT_SUB_BAUD_SETTLE) {
        flow();
        if ((uint16_t)(time - net.sent_at) >= 34u) {
            uart_cfg(net.ubrr, 1u);
            net.sub = FT_SUB_NONE;
            net.flags |= FT_F_BAUD_DONE;
            flow();
        }
        return;
    }

    flow();
    um_poll(&net.serial, time, 16u);
    if (net.phase == FT_NET_ENTER && !(net.flags & FT_F_UART_ON) &&
        net.serial.phase >= UM_LOW_ACK && net.serial.phase <= UM_READY) {
        uart_cfg((net.flags & FT_F_ENTRY_115200) ? FT_UBRR_115200 : FT_UBRR_9600, 1u);
    }

    /* At 894,886 bps, drain PA7 bursts directly inside safe VBLANK, then release PA7 HIGH. */
    if (net.ubrr == FT_UBRR_895K && net.serial.phase == UM_READY && ft_net_vblank_safe()) {
        while (net.serial.length) um_poll(&net.serial, time, 32u);
        um_flow(&net.serial, 63u);
        uint16_t idle_spins = 0u;
        while (ft_net_vblank_safe() && idle_spins < 900u) {
            int16_t b = ft_rx_read();
            if (b >= 0) {
                idle_spins = 0u;
                uint8_t n = um_byte(&net.serial, (uint8_t)b);
                if (n) {
                    accept(n);
                    if (net.phase == FT_NET_ERROR || net.sub == FT_SUB_BAUD_SETTLE) {
                        um_flow(&net.serial, 0u);
                        return;
                    }
                    if (!net.serial.pending && net.serial.rx.count == 0u) break;
                }
            } else {
                idle_spins++;
            }
        }
        um_flow(&net.serial, 0u);
        for (uint16_t s = 0u; s < 600u; s++) {
            int16_t b = ft_rx_read();
            if (b >= 0) {
                s = 0u;
                uint8_t n = um_byte(&net.serial, (uint8_t)b);
                if (n) {
                    accept(n);
                    if (net.phase == FT_NET_ERROR || net.sub == FT_SUB_BAUD_SETTLE) return;
                }
            }
        }
    } else {
        for (uint8_t budget = 64u; budget && !ft_rx_empty(); budget--) {
            int16_t b = ft_rx_read();
            if (b < 0) break;
            uint8_t n = um_byte(&net.serial, (uint8_t)b);
            if (n) accept(n);
            if (net.phase == FT_NET_ERROR || net.sub == FT_SUB_BAUD_SETTLE) return;
        }
        flow();
    }
    time = now_ms();

    if (uart_rx_faults || net.serial.phase == UM_FAULT) {
        if (net.phase == FT_NET_ENTER && !(net.flags & FT_F_BAUD_DONE) &&
            net.sub == FT_SUB_NONE && net.entry_tries < 5u) {
            retry_cold_entry(time, (uint8_t)(uart_rx_faults || net.last_sphase >= UM_ENTRY));
            return;
        }
        if (net.sub == FT_SUB_FAIL_STATUS) fail_final(net.error);
        else fail_final(21u);
        return;
    }
    net.last_sphase = net.serial.phase;

    if (net.sub == FT_SUB_FAIL_STATUS && (uint16_t)(time - net.sent_at) >= 600u) {
        fail_final(net.error);
        return;
    }
    if (net.phase != FT_NET_PLAY && net.sub != FT_SUB_FAIL_STATUS &&
        (uint16_t)(time - net.started) > 60000u) {
        fail_final(22u);
        return;
    }
    if (net.phase == FT_NET_PLAY && net.tx_queued &&
        (uint16_t)(time - net.step_since) > 15000u) {
        fail_with_status(22u);
        return;
    }

    if (net.serial.pending) {
        if (net.sub == FT_SUB_BAUD_TURBO && (uint16_t)(time - net.sent_at) >= 750u) {
            net.serial.pending = net.serial.length = 0u;
            if (!start_baud(1u)) fail_final(23u);
            return;
        }
        if (net.sub == FT_SUB_BAUD_FAST && (uint16_t)(time - net.sent_at) >= 750u) {
            net.serial.pending = net.serial.length = 0u;
            if (!start_baud(2u)) fail_final(23u);
            return;
        }
        if (net.sub == FT_SUB_BAUD_FALL && (uint16_t)(time - net.sent_at) >= 2000u) {
            if (net.ubrr == FT_UBRR_115200) {
                net.serial.pending = net.serial.length = 0u;
                net.sub = FT_SUB_NONE;
                net.flags |= FT_F_BAUD_DONE;
                return;
            }
            fail_final(23u);
            return;
        }
        if ((uint16_t)(time - net.sent_at) > 5000u) {
            if (net.sub == FT_SUB_FAIL_STATUS) fail_final(net.error);
            else fail_final(22u);
            return;
        }
        if ((uint16_t)(time - net.serial.since) >= 250u && um_retry(&net.serial)) {
            net.serial.since = time;
        }
        return;
    }

    if (net.serial.length || net.serial.phase != UM_READY) return;

    if (net.sub == FT_SUB_FAIL_STATUS) {
        if (net.flags & FT_F_WANT_STATUS) {
            if (!send_status_text()) fail_final(net.error);
        } else {
            fail_final(net.error);
        }
        return;
    }

    if (net.phase == FT_NET_ENTER) {
        if (!(net.flags & FT_F_BAUD_DONE)) {
            if (net.sub == FT_SUB_NONE) start_baud(0u);
            return;
        }
        if (send_start()) {
            net.phase = FT_NET_MATCH;
            net.last_poll = time;
        }
    } else if (net.phase == FT_NET_MATCH) {
        if (net.ready) {
            uint8_t label = 1u;
            send_req(UM_BARRIER, &label, 1u);
        } else if ((net.flags & FT_F_WANT_STATUS) && !(net.flags & FT_F_NO_STATUS)) {
            send_status_text();
        } else if (net.sub == FT_SUB_START_RETRY) {
            if ((uint16_t)(time - net.sent_at) >= 350u) {
                net.sub = FT_SUB_NONE;
                send_start();
            }
        } else if ((uint16_t)(time - net.last_poll) >= 100u) {
            net.last_poll = time;
            send_req(UM_POLL, 0, 0u);
        }
    } else if (net.phase == FT_NET_PLAY) {
        if (net.sub == FT_SUB_EXCH_RETRY) {
            if ((uint16_t)(time - net.sent_at) < 250u) return;
            net.sub = FT_SUB_NONE;
        }
        if (net.tx_queued && (uint16_t)(time - net.last_poll) >= 20u) {
            uint8_t p[2] = { (uint8_t)(net.tx_sample & 0xFFu), (uint8_t)(net.tx_sample >> 8) };
            net.last_poll = time;
            send_req(UM_EXCHANGE, p, 2u);
        }
    }
}

static void ft_net_cancel_wait_frame(void) {
    if (net.ubrr == FT_UBRR_895K && ft_net_vblank_safe()) {
        for (uint16_t s = 0u; s < 1400u && ft_net_vblank_safe(); s++) {
            ft_coproc_uart_pump();
            if (ft_uart_rx_count() >= 5u) break;
        }
        um_flow(&net.serial, 0u);
        for (uint16_t s = 0u; s < 400u; s++) ft_coproc_uart_pump();
    }
    ft_wait_vblank();
}

void ft_net_close(void) {
    if (net.phase && net.phase != FT_NET_ERROR &&
        (net.flags & FT_F_BAUD_DONE) &&
        (net.sub == FT_SUB_NONE || net.sub == FT_SUB_START_RETRY || net.sub == FT_SUB_EXCH_RETRY) &&
        net.serial.phase == UM_READY &&
        (net.ubrr == FT_UBRR_895K || net.ubrr == FT_UBRR_149148 || net.ubrr == FT_UBRR_115200) &&
        UM_CANCEL_WAIT(&net.serial,
            (ft_net_vblank_safe() && ft_uart_rx_count() < 240u) ? (uint8_t)(240u - ft_uart_rx_count()) : 0u,
            ft_rx_read(), now_ms(), ft_net_cancel_wait_frame())) {
        net_saved_ubrr = net.ubrr;
        /* Drain any trailing PA7 reply (e.g. duplicate cancel/status) so un_tx_used == 0
         * before entering idle-boundary 0xA5 coprocessor muxing! */
        uart_cfg(net.ubrr, 1u);
        for (uint8_t v = 0u; v < 3u; v++) {
            ft_wait_vblank();
            um_drive(1u);
            for (uint16_t s = 0u; s < 1600u && ft_net_vblank_safe(); s++) {
                (void)ft_rx_read();
            }
            um_drive(0u);
            for (uint16_t s = 0u; s < 400u; s++) (void)ft_rx_read();
        }
        ft_uart_rx_flush();
        net.phase = FT_NET_OFF;
        return;
    }
    net_saved_ubrr = 0u;
    um_session_reusable = 0u;
    if (net.phase) {
        um_abort(&net.serial);
        esp_reset();
    }
    uart_cfg(FT_UBRR_9600, 0u);
    net.phase = FT_NET_OFF;
}
