/* Uzenet UART v4 controlled client: binary PA7 entry (9600 bps with cold-boot
 * UM_LOW_ACK retries), live UN_SET_BAUD(149148, max_batch=12) with automatic
 * 5-byte 115200 bps fallback, warm UM_CANCEL session reuse, UM_STATUS_TEXT v2,
 * and independent input streaming via UM_BURST(UM_BURST_INPUT). */
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif
#include "columns_network.h"
#include "columns_netplay.h"
#include "columns_uart.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "data/columns_net_compat.h"

#define CN_STATUS_COLS 22u
#define CN_STATUS_ROWS 2u
#define CN_STATUS_MAX  45u

typedef struct {
    UnMinimal serial;
    ColumnsNetplay play;
    u8 request[26];
    u32 seed, tx_frame, rx_frame;
    u16 last_peer, sent_at;
    u8 phase, op, error, ready, dirty;
    u8 last_sphase, retries, baud_fb;
    u8 no_status, want_status, st_off;
    char *name_dst;
    u8 name_max, name_seat, name_done;
    u8 pushed_seat, pushed_len;
} ColumnsNetworkState;
static ColumnsNetworkState net;
static u8 net_saved_ubrr;
static u8 net_has_status;
static u8 net_st_hash;
static u8 net_st_rev;
static u8 net_last_error;

static const u8 cn_start_cfg[23] PROGMEM = {
    UM_START, 'C','O','L','U','N','E','T','1',
    (u8)COLUMNS_NET_COMPAT, (u8)(COLUMNS_NET_COMPAT >> 8),
    (u8)(COLUMNS_NET_COMPAT >> 16), (u8)(COLUMNS_NET_COMPAT >> 24),
    0, 0, 0, 0, 1, 2, 2, 0, 0,
    (u8)(UM_START_OPT_INPUT_SLIM | UM_START_OPT_NAME_PUSH | UM_START_OPT_UPPERCASE_NAME)
};

/* Status text borrows net.play.local+remote (64 bytes), which is unused
 * before CN_ROOM and after leaving CN_PLAY on error. */
static char *status_buf(void) { return (char *)net.play.local; }
static u16 now(void) { return GetVsyncCounter(); }
static u16 __attribute__((noinline)) now_ms(u16 frames) { return (u16)(frames * 17u); }

static void __attribute__((noinline)) fail_final(u8 err) {
    um_flow(&net.serial, 0);
    net.error = err;
    net_last_error = err;
    net.phase = CN_ERROR;
    net_st_rev++;
}
static void fail(u8 err) {
    if (net.phase == CN_ERROR || net.phase == CN_FAIL_STATUS) return;
    if (net.serial.phase == UM_READY && !net.no_status &&
        (net.phase != CN_ENTER || net.op == 0u) &&
        !net.serial.pending && !net.serial.length) {
        net.error = err;
        net_last_error = err;
        net.op = 0u;
        net.st_off = 0u;
        net_has_status = 0u;
        net.want_status = 1u;
        net.phase = CN_FAIL_STATUS;
        net.sent_at = now();
        net_st_rev++;
        return;
    }
    fail_final(err);
}
u8 um_write(u8 byte) { return (u8)(UartSendChar(byte) == 0); }

static u8 __attribute__((noinline)) request(u8 op, const u8 *args, u8 count) {
    if (net.serial.pending || net.serial.length) return 0;
    net.request[2] = op;
    if (count) memcpy(net.request + 3, args, count);
    if (!um_request(&net.serial, net.request, count)) return 0;
    net.op = op;
    net.sent_at = now();
    net.serial.since = now_ms(net.sent_at);
    return 1;
}
static void __attribute__((noinline)) send_status(void) {
    u8 args[4] = {CN_STATUS_COLS, CN_STATUS_ROWS,
                  (u8)(UM_TXT_WAIT_OPPONENT | UM_TXT_PREFER_NAME), net.st_off};
    request(UM_STATUS_TEXT, args, 4u);
}
static u8 __attribute__((noinline)) send_start(u16 time) {
    if (net.serial.pending || net.serial.length) return 0u;
#ifdef __AVR__
    memcpy_P(net.request + 2, cn_start_cfg, sizeof(cn_start_cfg));
#else
    memcpy(net.request + 2, cn_start_cfg, sizeof(cn_start_cfg));
#endif
    if (!um_request(&net.serial, net.request, 22u)) return 0u;
    net.op = UM_START;
    net.sent_at = time;
    net.serial.since = now_ms(time);
    net.phase = CN_MATCH;
    return 1u;
}
static u8 __attribute__((noinline)) start_baud(u8 fallback) {
    if (!um_set_baud_cap(&net.serial, net.request,
                         fallback ? 115200UL : 149148UL,
                         fallback ? 0u : 12u)) return 0u;
    net.baud_fb = fallback;
    net.op = fallback ? 4u : 2u;
    net.sent_at = now();
    net.serial.since = now_ms(net.sent_at);
    return 1u;
}

void ColumnsNetworkBegin(void) {
    u8 ubrr = um_session_reusable ? net_saved_ubrr : 0u;
    memset(&net, 0, sizeof(net));
    net_has_status = 0u;
    net_last_error = 0u;
    net_st_rev++;
    net.phase = CN_ENTER;
    net.sent_at = now();
    if (ubrr == COLUMNS_UART_UBRR_149148 || ubrr == COLUMNS_UART_UBRR_115200) {
        ColumnsUartConfigure(ubrr, 1u);
        net.baud_fb = (u8)(ubrr == COLUMNS_UART_UBRR_115200);
        net.op = 0u;
        um_reconnect(&net.serial, now_ms(net.sent_at), 13u, 2u);
    } else {
        um_session_reusable = 0u;
        ColumnsUartConfigure(COLUMNS_UART_UBRR_9600, 0u);
        net.op = 1u;
        um_start(&net.serial, now_ms(net.sent_at), 13u, 2u);
    }
    net.last_sphase = net.serial.phase;
}
u8 ColumnsNetworkPhase(void) { return net.phase; }
u8 ColumnsNetworkError(void) { return net_last_error; }
const char *ColumnsNetworkStatusText(void) {
    return net_has_status ? status_buf() : (const char *)0;
}
u8 ColumnsNetworkStatusRev(void) { return net_st_rev; }
u8 ColumnsNetworkSeat(void) { return net.play.seat; }
u32 ColumnsNetworkSeed(void) { return net.seed; }
void ColumnsNetworkLoaded(void) {
    if (net.phase == CN_ROOM) { net.phase = CN_FENCE; net.last_peer = now(); }
}
u8 ColumnsNetworkFetchName(u8 seat, char *out, u8 max_len) {
    out[0] = 0;
    if (net.phase != CN_ROOM || net.serial.phase != UM_READY || !max_len) return 0u;
    if (max_len > 20u) max_len = 20u;
    if (net.pushed_len && net.pushed_seat == seat) {
        const char *src = (const char *)(net.play.remote);
        u8 cnt = net.pushed_len > max_len ? max_len : net.pushed_len;
        memcpy(out, src, cnt);
        out[cnt] = 0;
        return (u8)(out[0] != 0);
    }
    net.name_dst = out;
    net.name_max = max_len;
    net.name_seat = seat;
    net.name_done = 0u;
    u16 start = now(), last = (u16)(start - 4u);
    while (!net.name_done && (u16)(now() - start) < 60u) {
        ColumnsNetworkPoll();
        if (net.phase != CN_ROOM || net.serial.phase != UM_READY) break;
        u16 t = now();
        if (!net.serial.pending && !net.serial.length && !net.op && (u16)(t - last) >= 4u) {
            u8 args[2] = {seat, max_len};
            if (request(UM_DISPLAY_NAME, args, 2u)) last = t;
        }
    }
    net.name_dst = (char *)0;
    /* Wait briefly for any in-flight UM_DISPLAY_NAME reply/TX to finish before returning. */
    u16 drain = now();
    while ((net.serial.pending || net.serial.length) && (u16)(now() - drain) < 12u)
        ColumnsNetworkPoll();
    if (net.serial.pending) { net.serial.pending = 0u; net.serial.length = 0u; net.op = 0u; }
    return (u8)(net.name_done == 1u && out[0] != 0);
}

static void handle_status_text(u8 status, u8 length, const u8 *v) {
    char *buf = status_buf();
    if ((status & UM_OK) && length >= 7u && v[6] == net.st_off) {
        u8 total = v[5] > CN_STATUS_MAX ? CN_STATUS_MAX : v[5];
        u8 chunk = (u8)(length - 7u);
        u8 off = net.st_off;
        u8 i;
        for (i = 0u; i < chunk && off < total; i++) {
            u8 c = v[7u + i];
            if (c >= 'a' && c <= 'z') c = (u8)(c - ('a' - 'A'));
            buf[off++] = (char)c;
        }
        buf[off] = 0;
        if (chunk && off < total) {
            net.st_off = off;
            net.want_status = 1u;
            net.op = 0u;
            return;
        }
        net.st_off = 0u;
        net.want_status = 0u;
        if (buf[0]) {
            u8 h = 1u;
            for (i = 0u; i < off; i++) h = (u8)((h << 1) ^ (u8)buf[i]);
            if (!net_has_status || h != net_st_hash) {
                net_has_status = 1u;
                net_st_hash = h;
                net_st_rev++;
            }
        }
    } else {
        net.no_status = 1u;
        net.st_off = 0u;
        net.want_status = 0u;
    }
    net.op = 0u;
    if (net.phase == CN_FAIL_STATUS) fail_final(net.error);
}

static void accept(u8 length) {
    u8 *v = net.serial.rx.data, status = v[2];
    if (net.phase == CN_ENTER && (net.op == 2u || net.op == 4u)) {
        if (v[0] == UN_SET_BAUD_REPLY && length == 6u) {
            net.op = 3u; net.sent_at = now(); um_flow(&net.serial, 0); return;
        }
        if (v[0] == UN_ERROR && v[1] == UN_SET_BAUD && net.op == 2u && start_baud(1u)) return;
        fail_final(2u); return;
    }
    if (v[0] == UN_NAME_FRAME && length >= 3u) {
        u8 cnt = v[2];
        if (cnt > 20u) cnt = 20u;
        if ((u8)(3u + cnt) <= length && net.phase < CN_PLAY) {
            char *dst = (char *)(net.play.remote);
            net.pushed_seat = v[1];
            net.pushed_len = cnt;
            memcpy(dst, v + 3, cnt);
            dst[cnt] = 0;
            if (net.name_dst && net.name_seat == v[1]) {
                u8 c = cnt > net.name_max ? net.name_max : cnt;
                memcpy(net.name_dst, dst, c);
                net.name_dst[c] = 0;
                net.name_done = 1u;
            }
        }
        return;
    }
    if (v[0] == UN_INPUT_SLIM_FRAME) {
        if (length < 4u || (v[1] & UM_ERROR) || !(v[1] & UM_OK)) {
            fail((length >= 3u && (v[1] & UM_ERROR) && v[2]) ? v[2] : 7u); return;
        }
        u8 count = (u8)((length - 4u) / 2u);
        if (length != (u8)(4u + 2u * count)) { fail(7u); return; }
        if (net.play.tx_length && (s8)(v[2] - (u8)net.tx_frame) > 0) { net.tx_frame++; net.play.tx_length = 0u; }
        if (net.phase == CN_PLAY) {
            u8 rx[CN_PACKET];
            for (u8 i = 0u; i < count; i++) {
                if ((u8)(v[3] + i) != (u8)net.rx_frame) continue;
                if ((u16)(net.play.received - net.play.tick) >= CN_QUEUE) break;
                rx[0] = (u8)net.rx_frame; rx[1] = (u8)(net.rx_frame >> 8); memcpy(rx + 2, v + 4u + 2u * i, 2);
                if (!CN_Receive(&net.play, rx, CN_PACKET)) { fail(7u); return; }
                net.rx_frame++; net.last_peer = now(); net.dirty = 1u;
            }
        }
        return;
    }
    if (v[0] != UM_REPLY || length < 3u) { fail(4u); return; }
    status = (u8)(status & (u8)~UM_OOB);
    if (net.op == UM_STATUS_TEXT) {
        handle_status_text(status, length, v);
        return;
    }
    if (net.op == UM_DISPLAY_NAME) {
        if ((status & UM_OK) && length >= 5u && v[3] == net.name_seat && net.name_dst) {
            u8 cnt = v[4];
            if (cnt > net.name_max) cnt = net.name_max;
            if ((u8)(5u + cnt) > length) cnt = (u8)(length - 5u);
            memcpy(net.name_dst, v + 5, cnt);
            net.name_dst[cnt] = 0;
            net.name_done = 1u;
        } else if (status & (UM_ERROR | UM_REPAIR)) {
            net.name_done = 2u;
        }
        net.op = 0u;
        return;
    }
    if (status & (UM_ERROR | UM_REPAIR)) {
        u8 err = (length >= 4u && (status & UM_ERROR) && v[3]) ? v[3] : 4u;
        /* Retry transient UE_NOT_READY (3) while ESP finishes Wi-Fi/TLS boot. */
        if (net.op == UM_START && err == 3u && net.retries < 64u) {
            net.retries++;
            net.ready = 0xFFu;
            net.last_peer = now();
            net.op = 0u;
            if (!net.no_status) { net.st_off = 0u; net.want_status = 1u; }
            return;
        }
        fail(err); return;
    }
    if (!(status & UM_OK)) {
        if (status) { fail(5u); return; } /* Empty WAIT is polled with a new tag. */
        if (net.phase == CN_MATCH && !net.ready) {
            net.last_peer = now();
            if (!net.no_status) { net.st_off = 0u; net.want_status = 1u; }
        }
        net.op = 0u;
        return;
    }
    if (net.op == UM_START || net.op == UM_POLL) {
        if (length != 10u || (v[3] != 1u && v[3] != 2u) || v[4] != 3u || v[5] != 2u) { fail(6u); return; }
        memcpy(&net.seed, v + 6, 4); net.ready = v[3];
        net_has_status = 0u; net.want_status = 0u;
    } else if (net.op == UM_BARRIER) {
        if (length != 3u) { fail(6u); return; }
        net.phase = CN_PLAY; net.last_peer = now(); net.dirty = 1u;
    } else { fail(6u); return; }
    net.op = 0u;
}

void ColumnsNetworkPoll(void) {
    if (!net.phase || net.phase == CN_ERROR) return;
    u16 time = now();
    if (net.phase == CN_ENTER && net.op == 3u) {
        um_flow(&net.serial, 0);
        if ((u16)(time - net.sent_at) >= 2u) {
            ColumnsUartConfigure(net.baud_fb ? COLUMNS_UART_UBRR_115200 : COLUMNS_UART_UBRR_149148, 1u);
            net.op = 0u;
        }
        return;
    }
    if (net.phase == CN_FENCE && (u16)(time - net.last_peer) > 300u) { fail(8u); return; }
    um_flow(&net.serial, (u8)(63u - UartUnreadCount()));
    um_poll(&net.serial, now_ms(time), 32u);
    if (net.serial.phase == UM_FAULT) {
        if (net.phase == CN_ENTER && net.op == 1u &&
            net.last_sphase == UM_LOW_ACK && net.retries < 5u) {
            net.retries++;
            ColumnsUartConfigure(COLUMNS_UART_UBRR_9600, 0u);
            um_start(&net.serial, now_ms(time), 13u, 2u);
            net.last_sphase = net.serial.phase;
            return;
        }
        fail_final(1u); return;
    }
    net.last_sphase = net.serial.phase;
#ifdef __AVR__
    if (net.serial.phase >= UM_ENTRY && net.serial.phase <= UM_READY)
        UCSR0B = _BV(RXEN0) | _BV(TXEN0);
#endif
    u8 budget = 64;
    while (budget-- && !IsUartRxBufferEmpty()) {
        s16 byte = UartReadChar();
        if (byte < 0) break;
        u8 length = um_byte(&net.serial, (u8)byte);
        if (length) accept(length);
        if (net.phase == CN_ERROR) return;
    }
    um_flow(&net.serial, (u8)(net.phase == CN_ENTER && net.op == 3u ? 0u : (63u - UartUnreadCount())));
    /* Reply processing may cross a VSync and refresh last_peer. */
    time = now();
    if (net.phase == CN_FAIL_STATUS && (u16)(time - net.sent_at) >= 24u) {
        fail_final(net.error); return;
    }
    if (net.serial.pending) {
        /* If an older emulator silently ignores 6-byte UN_SET_BAUD(149148),
         * fall back to 5-byte 115200 after ~765 ms before failing. */
        if (net.phase == CN_ENTER && net.op == 2u && (u16)(time - net.sent_at) >= 45u) {
            net.serial.pending = 0u;
            net.serial.length = 0u;
            if (!start_baud(1u)) fail_final(2u);
            return;
        }
        u16 limit = (net.phase == CN_ENTER && (net.op == 2u || net.op == 4u)) ? 120u : 300u;
        if ((u16)(time - net.sent_at) > limit) {
            if (net.phase == CN_ENTER) fail_final(2u);
            else fail(3u);
            return;
        }
        if ((u16)(now_ms(time) - net.serial.since) >= 255u && um_retry(&net.serial))
            net.serial.since = now_ms(time);
        return;
    }
    if (net.serial.length || net.serial.phase != UM_READY) return;
    if (net.phase == CN_FAIL_STATUS) {
        if (net.want_status) send_status();
        return;
    }
    if (net.phase == CN_ENTER) {
        if (net.op == 1u) {
            start_baud(0u);
            return;
        }
        if (net.op != 0u) return;
        net.retries = 0u;
        send_start(time);
    } else if (net.phase == CN_MATCH) {
        if (net.ready == 1u || net.ready == 2u) {
            u8 seat = (u8)(net.ready - 1u);
            net_has_status = 0u;
            CN_Init(&net.play, seat);
            net.phase = CN_ROOM;
        } else if (net.want_status && !net.no_status) {
            send_status();
        } else if (net.ready == 0xFFu) {
            if ((u16)(time - net.last_peer) >= 15u) {
                net.ready = 0u;
                send_start(time);
            }
        } else if ((u16)(time - net.last_peer) >= 6u) {
            request(UM_POLL, 0, 0);
        }
    } else if (net.phase == CN_FENCE) {
        u8 label = 1; request(UM_BARRIER, &label, 1);
    } else if (net.phase == CN_PLAY) {
        if (net.play.failed || ((u16)(time - net.last_peer) > 300u)) { fail(8u); return; }
        u8 had_tx = net.play.tx_length;
        CN_Flush(&net.play);
        if (!had_tx && net.play.tx_length) net.dirty = 1u;
        if (net.dirty || (net.play.tx_length && (u16)(time - net.sent_at) >= 2u)) {
            u8 cnt = net.play.tx_length ? 1u : 0u;
            net.request[0] = UN_INPUT_SLIM_WRITE;
            net.request[1] = (u8)net.rx_frame;
            net.request[2] = (u8)net.tx_frame;
            if (cnt) memcpy(net.request + 3, net.play.tx + 2, 2);
            if (um_datagram(&net.serial, net.request, (u8)(2u + cnt * 2u))) {
                net.dirty = 0u; net.sent_at = time;
                um_poll(&net.serial, now_ms(time), 32u);
            }
        }
    }
}
u8 ColumnsNetworkLocal(u16 record, u16 *accepted) {
    if (net.phase != CN_PLAY) return 0;
    if (!(record & CN_FINAL)) record |= CN_Effects(&net.play);
    if (!CN_Capture(&net.play, record) || !CN_Accept(&net.play, net.play.seat, record)) { fail(7u); return 0; }
    CN_Flush(&net.play); *accepted = record; return 1;
}
u8 ColumnsNetworkRemote(u16 *record) {
    if (net.phase != CN_PLAY || !CN_Remote(&net.play, record)) return 0;
    if (!CN_Accept(&net.play, net.play.seat ^ 1u, *record)) { fail(7u); return 0; }
    return 1;
}
void ColumnsNetworkOffer(u8 source, u8 garbage, u8 curse) {
    if (net.phase == CN_PLAY) CN_Offer(&net.play, source, garbage, curse);
}
void ColumnsWaitVsync(u8 frames) {
    u16 start = GetVsyncCounter();
    while ((u16)(GetVsyncCounter() - start) < frames) ColumnsNetworkPoll();
}
void ColumnsNetworkClose(void) {
    if (!net.phase) return;
    u8 baud_ready = (u8)(net.phase != CN_ENTER || net.op == 0u);
#ifdef __AVR__
    if (baud_ready && UM_CANCEL_KERNEL(&net.serial, 63u)) {
        net_saved_ubrr = net.baud_fb ? COLUMNS_UART_UBRR_115200 : COLUMNS_UART_UBRR_149148;
        net.phase = CN_OFF;
        return;
    }
#else
    (void)baud_ready;
#endif
    net_saved_ubrr = 0u;
    um_abort(&net.serial);
#ifdef __AVR__
    UCSR0B = 0;
    PORTD &= (u8)~_BV(PD3); DDRD |= _BV(PD3); WaitVsync(2); DDRD &= (u8)~_BV(PD3);
#endif
    ColumnsUartConfigure(COLUMNS_UART_UBRR_9600, 0u);
    net.phase = CN_OFF;
}
