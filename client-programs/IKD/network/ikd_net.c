/* Uzenet UART-v4 two-player deterministic lockstep adapter for IKD:
 * - Binary PA7 entry strictly at 9600 bps (official Uzenet module startup baud)
 * - Live UN_SET_BAUD(115200) with 34 ms flow-paused settle window
 * - PD1 idle-high TX guard before disabling USART0
 * - Warm UM_CANCEL session reuse across matches
 * - UE_NOT_READY (code 3) UM_START retry for UzeNet-only / deferred saved links
 * - UM_STATUS_TEXT v2 connecting/matchmaking and failure diagnostics
 * - UM_DISPLAY_NAME seat display name queries + UM_BARRIER(1) lobby fence
 * - UM_EXCHANGE redundant 1-byte lockstep (UM_AUTO_DELAY | 4, rollback=0)
 * - Periodic compact 4-byte UM_CHECK state hash verification every 64 frames
 * Shared transport sources: uzenet-main/custom-firmware (GPL-3.0-or-later).
 */
#include "ikd_net.h"
#include "ikd_net_compat.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include <string.h>

#ifdef IKD_NET_HOST_TEST
#include "host_platform.h"
#else
#include <uzebox.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include "uzenet_rom_identity.h"
#ifndef IKD_ROM_BUILD
#define IKD_ROM_BUILD 2026122301UL
#endif
UZENET_ROM_IDENTITY_DEFINE(ikd_rom_identity, "IKDTANK1", IKD_ROM_BUILD);
#endif

#ifndef UART_RX_BUFFER_SIZE
#define UART_RX_BUFFER_SIZE 64u
#endif

#define IKD_UBRR_9600   0u   /* UBRR0H=1, UBRR0L=116 (372 => 9600 bps) */
#define IKD_UBRR_115200 30u  /* 28636360 / (8 * 31) = 115469.2 bps */

#define IKD_STATUS_COLS 24u
#define IKD_STATUS_ROWS 2u
#define IKD_STATUS_MAX  45u
#define IKD_NAME_MAX    16u

enum {
    IKD_SUB_NONE = 0,
    IKD_SUB_BAUD_REQ,
    IKD_SUB_BAUD_SETTLE,
    IKD_SUB_START_RETRY,
    IKD_SUB_NAMES,
    IKD_SUB_BARRIER,
    IKD_SUB_FAIL_STATUS
};

#define IKD_F_UART_ON      0x01u
#define IKD_F_NO_STATUS    0x04u
#define IKD_F_WANT_STATUS  0x08u
#define IKD_F_HAS_STATUS   0x10u
#define IKD_F_BAUD_DONE    0x20u
#define IKD_F_MATCH_SENT   0x40u

static struct {
    UnMinimal serial;
    uint8_t request[26];
    char status_text[IKD_STATUS_MAX + 1u];
    char names[2][IKD_NAME_MAX + 1u];
    uint32_t seed;
    uint32_t check_hash;
    uint16_t started;
    uint16_t sent_at;
    uint16_t last_poll;
    uint16_t waiting_since;
    uint16_t wait_field;
    uint16_t step_count;
    uint8_t status;
    uint8_t seat;
    uint8_t op;
    uint8_t ubrr;
    uint8_t sub;
    uint8_t error;
    uint8_t entry_tries;
    uint8_t last_sphase;
    uint8_t st_off;
    uint8_t flags;
    uint8_t name_seat;
    uint8_t ex_sampled;
    uint8_t ex_ready;
    uint8_t ex_wait;
    uint8_t local_pad;
    uint8_t p0_pad;
    uint8_t p1_pad;
    uint8_t check_due;
} net;

static uint8_t net_saved_ubrr;
static uint8_t net_saved_valid;

static uint16_t fields(void) {
    uint16_t a, b = GetVsyncCounter();
    do {
        a = b;
        b = GetVsyncCounter();
    } while (a != b);
    return a;
}

static uint16_t now(void) {
    return (uint16_t)(fields() * 17u);
}

uint8_t um_write(uint8_t byte) {
    return UartSendChar(byte) == 0;
}

void um_drive(uint8_t low) {
#ifdef IKD_NET_HOST_TEST
    host_um_drive(low);
#else
    PORTA &= (uint8_t)~_BV(PA7);
    if (low) DDRA |= _BV(PA7);
    else DDRA &= (uint8_t)~_BV(PA7);
#endif
}

uint8_t um_pin(void) {
#ifdef IKD_NET_HOST_TEST
    return host_um_pin();
#else
    return (PINA & _BV(PA7)) != 0;
#endif
}

static void uart_cfg(uint8_t ubrr, uint8_t enable_rxtx) {
#ifdef IKD_NET_HOST_TEST
    host_uart_cfg(ubrr, enable_rxtx);
    InitUartRxBuffer();
    InitUartTxBuffer();
    if (enable_rxtx) net.flags |= IKD_F_UART_ON;
    else net.flags &= (uint8_t)~IKD_F_UART_ON;
#else
    uint8_t saved = SREG;
    cli();
    /* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
     * sees a spurious low break during PA7 entry or baud switch. */
    PORTD |= _BV(PD1);
    DDRD |= _BV(PD1);
    UCSR0B = 0;
    while (UCSR0A & _BV(RXC0)) {
        uint8_t b = UDR0;
        (void)b;
    }
    UCSR0A = _BV(U2X0);
    UBRR0H = (uint8_t)!ubrr;
    UBRR0L = ubrr ? ubrr : 116u;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    InitUartRxBuffer();
    InitUartTxBuffer();
    if (enable_rxtx) {
        UCSR0B = _BV(RXEN0) | _BV(TXEN0);
        net.flags |= IKD_F_UART_ON;
    } else {
        net.flags &= (uint8_t)~IKD_F_UART_ON;
    }
    SREG = saved;
#endif
}

static void esp_reset(void) {
    /* Release PA7 before asserting ESP reset so GPIO0 stays high. */
    um_drive(0);
#ifndef IKD_NET_HOST_TEST
    PORTD |= _BV(PD1);
    DDRD |= _BV(PD1);
    UCSR0B = 0;
    net.flags &= (uint8_t)~IKD_F_UART_ON;
    PORTD &= (uint8_t)~_BV(PD3);
    DDRD |= _BV(PD3);
    WaitVsync(2);
    DDRD &= (uint8_t)~_BV(PD3);
#else
    host_esp_reset();
    net.flags &= (uint8_t)~IKD_F_UART_ON;
#endif
}

static void flow(void) {
#ifndef IKD_NET_HOST_TEST
    uint8_t saved = SREG;
    cli();
#endif
    /* uart2_rx_in releases PA7 in hardware on every RX byte. Resetting ready=0
     * ensures um_flow reasserts PA7 LOW whenever the ring is drained. */
    net.serial.ready = 0;
    if (net.sub == IKD_SUB_BAUD_SETTLE || net.ex_ready) {
        um_flow(&net.serial, 0u);
    } else {
        um_flow(&net.serial, UartUnreadCount() ? 0u : (uint8_t)(UART_RX_BUFFER_SIZE - 1u));
    }
#ifndef IKD_NET_HOST_TEST
    SREG = saved;
#endif
}

static void fail_final(uint8_t code) {
    net.error = code;
    net.sub = IKD_SUB_NONE;
    net.ex_ready = 0;
    um_abort(&net.serial);
    net_saved_ubrr = 0;
    net_saved_valid = 0;
    um_session_reusable = 0;
    net.status = IKD_NET_ERROR;
}

static void fail_with_status(uint8_t code) {
    if (net.status == IKD_NET_ERROR) return;
    if (net.serial.phase == UM_READY && !(net.flags & IKD_F_NO_STATUS) &&
        net.sub != IKD_SUB_FAIL_STATUS && !net.serial.pending && !net.serial.length) {
        net.error = code;
        net.ex_ready = 0;
        net.status_text[0] = '\0';
        net.flags &= (uint8_t)~IKD_F_HAS_STATUS;
        net.flags |= IKD_F_WANT_STATUS;
        net.st_off = 0u;
        net.sub = IKD_SUB_FAIL_STATUS;
        net.sent_at = now();
        return;
    }
    fail_final(code);
}

static uint8_t send_req(uint8_t op, const uint8_t *args, uint8_t n) {
    if (net.serial.pending || net.serial.length) return 0u;
    net.request[2] = op;
    if (n) memcpy(net.request + 3, args, n);
    if (!um_request(&net.serial, net.request, n)) return 0u;
    net.op = op;
    net.sent_at = net.serial.since = now();
    um_poll(&net.serial, net.sent_at, 16u);
    return 1u;
}

static uint8_t send_start(void) {
    uint8_t p[21];
    memcpy(p, "IKDTANK1", 8);
    uint32_t compat = IKD_NET_COMPAT;
    for (uint8_t i = 0; i < 4u; ++i) p[8u + i] = (uint8_t)(compat >> (8u * i));
    memset(p + 12, 0, 4); /* Room 0 = public automatch */
    p[16] = 1u;           /* 1 local seat */
    p[17] = 2u;           /* 2 total seats */
    p[18] = 0x81u;        /* redundant input + 1 byte/seat, non-deferred */
    p[19] = (uint8_t)(UM_AUTO_DELAY | 4u);
    p[20] = 0u;           /* strict lockstep (rollback window = 0) */
    if (!send_req(UM_START, p, 21u)) return 0u;
    net.flags |= IKD_F_MATCH_SENT;
    return 1u;
}

static uint8_t send_status_text(void) {
    uint8_t p[4] = {
        IKD_STATUS_COLS,
        IKD_STATUS_ROWS,
        (uint8_t)(UM_TXT_WAIT_OPPONENT | UM_TXT_PREFER_NAME | UM_TXT_SHOW_CODE),
        net.st_off
    };
    return send_req(UM_STATUS_TEXT, p, 4u);
}

static uint8_t start_baud_115200(void) {
    if (!um_set_baud(&net.serial, net.request, 115200UL)) return 0u;
    net.sub = IKD_SUB_BAUD_REQ;
    net.sent_at = net.serial.since = now();
    um_poll(&net.serial, net.sent_at, 16u);
    return 1u;
}

static void init_default_names(void) {
    memcpy(net.names[0], "P1 RED", 7);
    memcpy(net.names[1], "P2 BLUE", 8);
}

static void retry_cold_entry(uint16_t time, uint8_t reset_module) {
    net.entry_tries++;
    if (reset_module) {
        esp_reset();
    }
    /* 9600 bps is the sole official startup baud for a provisioned Uzenet module. */
    net.ubrr = IKD_UBRR_9600;
    uart_cfg(IKD_UBRR_9600, 0u);
    um_start(&net.serial, time, 13u, 2u);
    net.last_sphase = net.serial.phase;
}

static void handle_status_text(uint8_t status, uint8_t n, const uint8_t *v) {
    if ((status & UM_OK) && n >= 7u && v[6] == net.st_off) {
        uint8_t total = v[5] > IKD_STATUS_MAX ? IKD_STATUS_MAX : v[5];
        uint8_t chunk = (uint8_t)(n - 7u);
        uint8_t off = net.st_off;
        for (uint8_t i = 0; i < chunk && off < total; ++i) {
            uint8_t c = v[7u + i];
            if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
            else if (c != '\n' && (c < 32u || c > 95u)) c = ' ';
            net.status_text[off++] = (char)c;
        }
        net.status_text[off] = '\0';
        if (chunk && off < total) {
            net.st_off = off;
            net.flags |= IKD_F_WANT_STATUS;
            return;
        }
        net.st_off = 0u;
        net.flags &= (uint8_t)~IKD_F_WANT_STATUS;
        if (net.status_text[0]) net.flags |= IKD_F_HAS_STATUS;
    } else {
        net.flags |= IKD_F_NO_STATUS;
        net.flags &= (uint8_t)~IKD_F_WANT_STATUS;
        net.st_off = 0u;
    }
    if (net.sub == IKD_SUB_FAIL_STATUS) fail_final(net.error);
}

static void accept(uint8_t n) {
    const uint8_t *v = net.serial.rx.data;
    if (net.sub == IKD_SUB_BAUD_REQ) {
        if (n == 6u && v[0] == UN_SET_BAUD_REPLY) {
            net.ubrr = IKD_UBRR_115200;
            net.sub = IKD_SUB_BAUD_SETTLE;
            net.sent_at = now();
            flow();
            return;
        }
        if (n == 3u && v[0] == UN_ERROR && v[1] == UN_SET_BAUD) {
            /* Firmware/emulator does not support live UN_SET_BAUD; continue cleanly
             * at the already-active entry baud without aborting the session. */
            net.sub = IKD_SUB_NONE;
            net.flags |= IKD_F_BAUD_DONE;
            return;
        }
        if (n == 11u && v[0] == 0x80u) return;
        fail_final(IKD_NET_ERR_BAUD);
        return;
    }

    if (n == 11u && v[0] == 0x80u) return;
    if (n < 3u || v[0] != UM_REPLY) {
        if (net.sub == IKD_SUB_FAIL_STATUS) fail_final(net.error);
        else fail_final(IKD_NET_ERR_PROTOCOL);
        return;
    }

    uint8_t status = (uint8_t)(v[2] & (uint8_t)~UM_OOB);
    if (net.op == UM_STATUS_TEXT) {
        handle_status_text(status, n, v);
        return;
    }

    if (status & (UM_ERROR | UM_REPAIR)) {
        if (net.op == UM_DISPLAY_NAME && net.sub == IKD_SUB_NAMES) {
            net.sub = IKD_SUB_BARRIER;
            net.started = now();
            return;
        }
        uint8_t code = ((status & UM_ERROR) && n == 4u && v[3]) ? v[3] : IKD_NET_ERR_PROTOCOL;
        if ((net.op == UM_START || net.op == UM_POLL) && (status & UM_ERROR) &&
            code == 3u && (uint16_t)(now() - net.started) < 30000u) {
            net.sub = IKD_SUB_START_RETRY;
            net.sent_at = now();
            if (!(net.flags & IKD_F_NO_STATUS)) {
                net.st_off = 0u;
                net.flags |= IKD_F_WANT_STATUS;
            }
            return;
        }
        fail_with_status(code);
        return;
    }

    if (!(status & UM_OK)) {
        if (status || n != 3u) {
            fail_final(IKD_NET_ERR_PROTOCOL);
            return;
        }
        if (net.status == IKD_NET_CONNECTING && net.sub == IKD_SUB_NONE &&
            !(net.flags & IKD_F_NO_STATUS)) {
            net.st_off = 0u;
            net.flags |= IKD_F_WANT_STATUS;
        } else if (net.op == UM_EXCHANGE || net.op == UM_CHECK) {
            net.ex_wait = 1u;
            net.wait_field = fields();
        }
        return;
    }

    switch (net.op) {
    case UM_START:
    case UM_POLL:
        if (n != 10u || (v[3] != 1u && v[3] != 2u) || v[4] != 3u || v[5] != 1u) {
            fail_final(IKD_NET_ERR_PROTOCOL);
            break;
        }
        net.seat = (uint8_t)(v[3] - 1u);
        memcpy(&net.seed, v + 6, 4);
        if (!net.seed) net.seed = 0x1a2b3c4dUL;
        net.sub = IKD_SUB_NAMES;
        net.name_seat = 0u;
        net.started = now();
        net.last_poll = net.started;
        net.flags &= (uint8_t)~(IKD_F_WANT_STATUS | IKD_F_HAS_STATUS);
        break;

    case UM_DISPLAY_NAME:
        if (n >= 5u && v[3] == net.name_seat && v[4] <= IKD_NAME_MAX && n == (uint8_t)(5u + v[4])) {
            uint8_t len = v[4];
            if (len > 0u) {
                for (uint8_t i = 0; i < len; ++i) {
                    uint8_t c = v[5u + i];
                    if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
                    else if (c < 32u || c > 95u) c = ' ';
                    net.names[net.name_seat][i] = (char)c;
                }
                net.names[net.name_seat][len] = '\0';
            }
            net.name_seat++;
            if (net.name_seat >= 2u) {
                net.sub = IKD_SUB_BARRIER;
                net.started = now();
            }
        } else {
            net.sub = IKD_SUB_BARRIER;
            net.started = now();
        }
        break;

    case UM_BARRIER:
        if (n != 3u) {
            fail_final(IKD_NET_ERR_PROTOCOL);
            break;
        }
        net.sub = IKD_SUB_NONE;
        net.status = IKD_NET_READY;
        net.waiting_since = now();
        net.step_count = 0u;
        net.ex_sampled = net.ex_ready = net.ex_wait = 0u;
        net.check_due = 0u;
        break;

    case UM_EXCHANGE:
        if (n != 5u) {
            fail_final(IKD_NET_ERR_PROTOCOL);
            break;
        }
        net.p0_pad = v[3];
        net.p1_pad = v[4];
        net.ex_ready = 1u;
        net.ex_wait = 0u;
        net.waiting_since = now();
        break;

    case UM_CHECK:
        if (n != 3u) {
            fail_final(IKD_NET_ERR_PROTOCOL);
            break;
        }
        net.check_due = 0u;
        break;

    default:
        fail_final(IKD_NET_ERR_PROTOCOL);
        break;
    }
}

void IKDNet_Init(void) {
    um_drive(0);
    memset(&net, 0, sizeof(net));
    init_default_names();
    uart_cfg(IKD_UBRR_9600, 0u);
    net.status = IKD_NET_OFF;
}

void IKDNet_Start(void) {
#ifndef IKD_NET_HOST_TEST
    UZENET_ROM_IDENTITY_KEEP(ikd_rom_identity);
    if ((DDRD & _BV(PD3)) && !(PORTD & _BV(PD3))) {
        um_session_reusable = 0;
        net_saved_ubrr = 0;
        net_saved_valid = 0;
    }
#endif
    uint8_t reuse = (um_session_reusable && net_saved_valid) ? 1u : 0u;
    uint8_t reuse_ubrr = reuse ? net_saved_ubrr : 0u;
    memset(&net, 0, sizeof(net));
    init_default_names();
    net.status = IKD_NET_CONNECTING;
    net.started = net.last_poll = net.waiting_since = now();
    if (reuse) {
        net.ubrr = reuse_ubrr;
        net.flags = IKD_F_BAUD_DONE;
        uart_cfg(reuse_ubrr, 1u);
        um_reconnect(&net.serial, net.started, 13u, 2u);
    } else {
        um_session_reusable = 0;
        net_saved_ubrr = 0;
        net_saved_valid = 0;
        net.ubrr = IKD_UBRR_9600;
        uart_cfg(IKD_UBRR_9600, 0u);
        um_start(&net.serial, net.started, 13u, 2u);
    }
    net.last_sphase = net.serial.phase;
}

void IKDNet_Stop(void) {
    if (net.status == IKD_NET_OFF) {
        um_drive(0);
        return;
    }
    if (net.status != IKD_NET_ERROR &&
        (net.flags & IKD_F_BAUD_DONE) &&
        net.sub != IKD_SUB_BAUD_REQ &&
        net.sub != IKD_SUB_BAUD_SETTLE &&
        net.serial.phase == UM_READY &&
        UM_CANCEL_KERNEL(&net.serial, (uint8_t)(UART_RX_BUFFER_SIZE - 1u))) {
        net_saved_ubrr = net.ubrr;
        net_saved_valid = 1u;
        uart_cfg(net.ubrr, 0u);
        net.status = IKD_NET_OFF;
        return;
    }
    net_saved_ubrr = 0;
    net_saved_valid = 0;
    um_session_reusable = 0;
    um_abort(&net.serial);
    esp_reset();
    uart_cfg(IKD_UBRR_9600, 0u);
    net.status = IKD_NET_OFF;
}

void IKDNet_Poll(void) {
    if (net.status == IKD_NET_OFF || net.status == IKD_NET_ERROR) return;
    uint16_t time = now();

    if (net.sub == IKD_SUB_BAUD_SETTLE) {
        flow();
        if ((uint16_t)(time - net.sent_at) >= 34u) {
            uart_cfg(net.ubrr, 1u);
            net.sub = IKD_SUB_NONE;
            net.flags |= IKD_F_BAUD_DONE;
            flow();
        }
        return;
    }

    flow();
    um_poll(&net.serial, time, 16u);

    if (net.status == IKD_NET_CONNECTING && !(net.flags & IKD_F_UART_ON) &&
        net.serial.phase >= UM_LOW_ACK && net.serial.phase <= UM_READY) {
        uart_cfg(IKD_UBRR_9600, 1u);
    }

    if (!net.ex_ready) {
        for (uint8_t budget = 64u; budget-- && UartUnreadCount();) {
            int16_t b = UartReadChar();
            if (b < 0) break;
            uint8_t n = um_byte(&net.serial, (uint8_t)b);
            if (n) accept(n);
            if (net.status == IKD_NET_ERROR || net.sub == IKD_SUB_BAUD_SETTLE || net.ex_ready) break;
        }
    }
    flow();
    time = now();
    if (net.status == IKD_NET_ERROR) return;

    if (net.serial.phase == UM_FAULT) {
        if (net.status == IKD_NET_CONNECTING && !(net.flags & IKD_F_BAUD_DONE) &&
            net.sub == IKD_SUB_NONE && net.entry_tries < 5u) {
            retry_cold_entry(time, (uint8_t)(net.last_sphase >= UM_ENTRY));
            return;
        }
        if (net.sub == IKD_SUB_FAIL_STATUS) fail_final(net.error);
        else fail_final(IKD_NET_ERR_MODULE);
        return;
    }
    net.last_sphase = net.serial.phase;

    if (net.sub == IKD_SUB_FAIL_STATUS && (uint16_t)(time - net.sent_at) >= 600u) {
        fail_final(net.error);
        return;
    }

    if (net.status == IKD_NET_READY && net.sub != IKD_SUB_FAIL_STATUS &&
        net.ex_sampled && (uint16_t)(time - net.waiting_since) >= 12000u) {
        fail_with_status(IKD_NET_ERR_TIMEOUT);
        return;
    }

    if (net.serial.pending) {
        if (net.sub == IKD_SUB_BAUD_REQ && (uint16_t)(time - net.sent_at) >= 1500u) {
            net.serial.pending = net.serial.length = 0;
            net.sub = IKD_SUB_NONE;
            net.flags |= IKD_F_BAUD_DONE;
            return;
        }
        if ((uint16_t)(time - net.sent_at) >= 5000u) {
            if (net.sub == IKD_SUB_FAIL_STATUS) fail_final(net.error);
            else fail_final(IKD_NET_ERR_TIMEOUT);
            return;
        }
        if ((uint16_t)(time - net.serial.since) >= 250u && um_retry(&net.serial)) {
            net.serial.since = time;
        }
        return;
    }

    if (net.serial.length || net.serial.phase != UM_READY || net.ex_ready) return;

    if (net.sub == IKD_SUB_FAIL_STATUS) {
        if (net.flags & IKD_F_WANT_STATUS) {
            if (!send_status_text()) fail_final(net.error);
        } else {
            fail_final(net.error);
        }
        return;
    }

    if (net.status == IKD_NET_CONNECTING) {
        if (!(net.flags & IKD_F_BAUD_DONE)) {
            if (net.sub == IKD_SUB_NONE) start_baud_115200();
            return;
        }
        if (net.sub == IKD_SUB_NAMES) {
            if ((uint16_t)(time - net.started) >= 1200u) {
                net.sub = IKD_SUB_BARRIER;
                net.started = time;
            } else if ((uint16_t)(time - net.last_poll) >= 50u) {
                uint8_t p[2] = { net.name_seat, IKD_NAME_MAX };
                net.last_poll = time;
                send_req(UM_DISPLAY_NAME, p, 2u);
            }
            return;
        }
        if (net.sub == IKD_SUB_BARRIER) {
            if ((uint16_t)(time - net.started) >= 15000u) {
                fail_with_status(IKD_NET_ERR_TIMEOUT);
                return;
            }
            if ((uint16_t)(time - net.last_poll) >= 50u) {
                uint8_t label = 1u;
                net.last_poll = time;
                send_req(UM_BARRIER, &label, 1u);
            }
            return;
        }
        if ((net.flags & IKD_F_WANT_STATUS) && !(net.flags & IKD_F_NO_STATUS)) {
            send_status_text();
            return;
        }
        if (net.sub == IKD_SUB_START_RETRY) {
            if ((uint16_t)(time - net.sent_at) >= 350u) {
                net.sub = IKD_SUB_NONE;
                send_start();
            }
            return;
        }
        if (!(net.flags & IKD_F_MATCH_SENT)) {
            send_start();
        } else if ((uint16_t)(time - net.last_poll) >= 100u) {
            net.last_poll = time;
            send_req(UM_POLL, (const uint8_t *)0, 0u);
        }
        return;
    }

    /* IKD_NET_READY: service pending UM_CHECK before next UM_EXCHANGE. */
    if (net.check_due) {
        if (!net.ex_wait || fields() != net.wait_field) {
            net.ex_wait = 0u;
            uint8_t h[4];
            memcpy(h, &net.check_hash, 4);
            send_req(UM_CHECK, h, 4u);
        }
        return;
    }

    if (net.ex_sampled) {
        if (!net.ex_wait || fields() != net.wait_field) {
            net.ex_wait = 0u;
            send_req(UM_EXCHANGE, &net.local_pad, 1u);
        }
    }
}

bool IKDNet_Exchange(uint8_t local_pad, uint8_t *p0_pad, uint8_t *p1_pad) {
    if (net.status != IKD_NET_READY || net.sub != IKD_SUB_NONE) {
        IKDNet_Poll();
        return false;
    }
    if (!net.ex_sampled && !net.ex_ready) {
        net.local_pad = local_pad;
        net.ex_sampled = 1u;
        net.ex_wait = 0u;
        net.waiting_since = now();
    }
    uint16_t frame_start = fields();
    /* Service UART immediately within the current VSync window so steady-state
     * lockstep runs at 60 FPS with zero extra frame latency. */
    do {
        IKDNet_Poll();
        if (net.status != IKD_NET_READY || net.sub != IKD_SUB_NONE) return false;
        if (net.ex_ready && !net.serial.length) {
            *p0_pad = net.p0_pad;
            *p1_pad = net.p1_pad;
            net.ex_ready = 0u;
            net.ex_sampled = 0u;
            flow();
            return true;
        }
        if (net.ex_wait) return false;
    } while (fields() == frame_start);
    return false;
}

void IKDNet_CompleteStep(uint32_t state_hash) {
    if (net.status != IKD_NET_READY || net.sub != IKD_SUB_NONE) return;
    net.step_count++;
    if ((net.step_count & 63u) == 0u) {
        net.check_hash = state_hash;
        net.check_due = 1u;
        IKDNet_Poll();
    }
}

uint8_t IKDNet_Status(void) { return net.status; }
uint8_t IKDNet_LocalSeat(void) { return net.seat; }
uint8_t IKDNet_Error(void) { return net.error; }
uint32_t IKDNet_Seed(void) { return net.seed; }
const char *IKDNet_StatusText(void) {
    return (net.flags & IKD_F_HAS_STATUS) ? net.status_text : (const char *)0;
}
const char *IKDNet_PlayerName(uint8_t seat) {
    return net.names[seat & 1u];
}
