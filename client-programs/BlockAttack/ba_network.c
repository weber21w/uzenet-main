/* Uzenet UART v4: binary PA7 entry (9600 bps with cold-boot UM_LOW_ACK
 * retries), live UN_SET_BAUD(149148, max_batch=12) with automatic 5-byte
 * 115200 bps fallback, warm UM_CANCEL session reuse, UM_STATUS_TEXT v2,
 * and independent input streaming. */
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#endif
#include "ba_network.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "data/ba_net_compat.h"

#define BA_NET_FAST_UBRR   23u
#define BA_NET_FALL_UBRR   30u
#define BA_NET_STATUS_COLS 18u
#define BA_NET_STATUS_ROWS 2u
#define BA_NET_STATUS_MAX  37u

enum { BA_NET_FAIL_STATUS = BA_NET_ERROR + 1 };

typedef struct {
    UnMinimal serial;
    u8 request[26], tx[BA_NET_PACKET], rx[BA_NET_PACKET];
    u32 seed, tx_frame, rx_frame;
    u16 last_peer, sent_at, fence_at, poll_at;
    u8 phase, op, error, tx_length, ready, dirty;
    u8 last_sphase, retries, baud_fb;
    u8 no_status, want_status, st_off;
} BA_Network;
static BA_Network net;
static u8 net_saved_ubrr;
static u8 net_has_status;
static u8 net_st_hash;
static u8 net_st_rev;
static u8 net_last_error;
static char net_status_text[BA_NET_STATUS_MAX + 1u];

static const u8 ba_start_cfg[23] PROGMEM = {
    UM_START, 'B','L','K','A','T','K','0','1',
    (u8)BA_NET_COMPAT, (u8)(BA_NET_COMPAT >> 8),
    (u8)(BA_NET_COMPAT >> 16), (u8)(BA_NET_COMPAT >> 24),
    0, 0, 0, 0, 1, 2, 3, 0, 0, UM_START_OPT_INPUT_SLIM
};
static u16 now(void) { return GetVsyncCounter(); }
static u16 __attribute__((noinline)) now_ms(u16 frames) { return (u16)(frames * 17u); }
static void __attribute__((noinline)) fail_final(u8 err) {
    um_flow(&net.serial, 0);
    net.error = err;
    net_last_error = err;
    net.phase = BA_NET_ERROR;
    net_st_rev++;
}
static void fail(u8 err) {
    if (net.phase == BA_NET_ERROR || net.phase == BA_NET_FAIL_STATUS) return;
    if (net.serial.phase == UM_READY && !net.no_status &&
        (net.phase != BA_NET_ENTER || net.op == 0u) &&
        !net.serial.pending && !net.serial.length) {
        net.error = err;
        net_last_error = err;
        net.op = 0u;
        net.st_off = 0u;
        net_has_status = 0u;
        net.want_status = 1u;
        net.phase = BA_NET_FAIL_STATUS;
        net.sent_at = now();
        net_st_rev++;
        return;
    }
    fail_final(err);
}
u8 um_write(u8 byte) { return (u8)(UartSendChar(byte) == 0); }
static void uart_init(u8 ubrr, u8 enable_rxtx) {
#ifdef __AVR__
    /* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
     * sees a low break during PA7 entry or baud switch. */
    PORTD |= _BV(PD1);
    DDRD |= _BV(PD1);
    UCSR0B = 0;
    UCSR0A = _BV(U2X0);
    if (!ubrr) { UBRR0H = 1; UBRR0L = 116; }
    else { UBRR0H = 0; UBRR0L = ubrr; }
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    InitUartRxBuffer();
    InitUartTxBuffer();
    if (enable_rxtx) UCSR0B = _BV(RXEN0) | _BV(TXEN0);
#else
    (void)ubrr; (void)enable_rxtx;
#endif
}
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
    u8 args[4] = {BA_NET_STATUS_COLS, BA_NET_STATUS_ROWS,
                  (u8)(UM_TXT_WAIT_OPPONENT | UM_TXT_PREFER_NAME), net.st_off};
    request(UM_STATUS_TEXT, args, 4u);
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
void BA_NetworkBegin(void) {
    u8 ubrr = um_session_reusable ? net_saved_ubrr : 0u;
    memset(&net, 0, sizeof(net));
    net_has_status = 0u;
    net_last_error = 0u;
    net_st_rev++;
    net.phase = BA_NET_ENTER;
    net.sent_at = now();
    if (ubrr == BA_NET_FAST_UBRR || ubrr == BA_NET_FALL_UBRR) {
        uart_init(ubrr, 1u);
        net.baud_fb = (u8)(ubrr == BA_NET_FALL_UBRR);
        net.op = 0u;
        um_reconnect(&net.serial, (u16)(net.sent_at * 17u), 13u, 2u);
    } else {
        um_session_reusable = 0u;
        uart_init(0u, 0u);
        net.op = 1u;
        um_start(&net.serial, (u16)(net.sent_at * 17u), 13u, 2u);
    }
    net.last_sphase = net.serial.phase;
}
u8 BA_NetworkPhase(void) {
    return net.phase == BA_NET_FAIL_STATUS ? BA_NET_MATCH : net.phase;
}
u8 BA_NetworkError(void) { return net_last_error; }
u32 BA_NetworkSeed(void) { return net.seed; }
const char *BA_NetworkStatusText(void) {
    return net_has_status ? net_status_text : (const char *)0;
}
u8 BA_NetworkStatusRev(void) { return net_st_rev; }
void BA_NetworkLoaded(void) {
    if (net.phase == BA_NET_ROOM) { net.phase = BA_NET_FENCE; net.fence_at = now(); }
}

static void handle_status_text(u8 status, u8 length, const u8 *v) {
    if ((status & UM_OK) && length >= 7u && v[6] == net.st_off) {
        u8 total = v[5] > BA_NET_STATUS_MAX ? BA_NET_STATUS_MAX : v[5];
        u8 chunk = (u8)(length - 7u);
        u8 off = net.st_off;
        u8 i;
        for (i = 0u; i < chunk && off < total; i++) {
            u8 c = v[7u + i];
            if (c >= 'a' && c <= 'z') c = (u8)(c - ('a' - 'A'));
            net_status_text[off++] = (char)c;
        }
        net_status_text[off] = 0;
        if (chunk && off < total) {
            net.st_off = off;
            net.want_status = 1u;
            net.op = 0u;
            return;
        }
        net.st_off = 0u;
        net.want_status = 0u;
        if (net_status_text[0]) {
            u8 h = 1u;
            for (i = 0u; i < off; i++) h = (u8)((h << 1) ^ (u8)net_status_text[i]);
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
    if (net.phase == BA_NET_FAIL_STATUS) fail_final(net.error);
}

static void accept(BA_Async *play, u8 length) {
    u8 *v = net.serial.rx.data, status = v[2];
    if (net.phase == BA_NET_ENTER && (net.op == 2u || net.op == 4u)) {
        if (v[0] == UN_SET_BAUD_REPLY && length == 6u) {
            net.op = 3u; net.sent_at = now(); um_flow(&net.serial, 0); return;
        }
        if (v[0] == UN_ERROR && v[1] == UN_SET_BAUD && net.op == 2u && start_baud(1u)) return;
        fail_final(2u); return;
    }
    if (v[0] == UN_INPUT_SLIM_FRAME) {
        if (length < 4u || (v[1] & UM_ERROR) || !(v[1] & UM_OK)) {
            fail((length >= 3u && (v[1] & UM_ERROR) && v[2]) ? v[2] : 7u); return;
        }
        u8 count = (u8)((length - 4u) / 3u);
        if (length != (u8)(4u + count * 3u)) { fail(7u); return; }
        if (net.tx_length && (s8)(v[2] - (u8)net.tx_frame) > 0) { net.tx_frame++; net.tx_length = 0u; }
        if (net.phase == BA_NET_PLAY) {
            for (u8 i = 0u; i < count; i++) {
                if ((u8)(v[3] + i) != (u8)net.rx_frame) continue;
                if ((u16)(play->received - play->played) >= BA_ASYNC_REMOTE) break;
                net.rx[0] = (u8)net.rx_frame; net.rx[1] = (u8)(net.rx_frame >> 8); memcpy(net.rx + 2, v + 4u + i * 3u, 3);
                if (!BA_AsyncReceive(play, net.rx, BA_NET_PACKET)) { fail(7u); return; }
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
    if (status & (UM_ERROR | UM_REPAIR)) {
        fail((length >= 4u && (status & UM_ERROR) && v[3]) ? v[3] : 4u); return;
    }
    if (!(status & UM_OK)) {
        if (status) { fail(5u); return; }
        if (net.phase == BA_NET_MATCH && !net.ready) {
            net.poll_at = now();
            if (!net.no_status) { net.st_off = 0u; net.want_status = 1u; }
        }
        net.op = 0u;
        return;
    }
    if (net.op == UM_START || net.op == UM_POLL) {
        if (length != 10u || (v[3] != 1u && v[3] != 2u) || v[4] != 3u || v[5] != 3u) { fail(6u); return; }
        memcpy(&net.seed, v + 6, 4); net.ready = v[3];
        net_has_status = 0u; net.want_status = 0u;
    } else if (net.op == UM_BARRIER) {
        if (length != 3u) { fail(6u); return; }
        net.phase = BA_NET_PLAY; net.last_peer = now(); net.dirty = 1u;
    } else { fail(6u); return; }
    net.op = 0u;
}
void BA_NetworkPoll(BA_Async *play) {
    if (!net.phase || net.phase == BA_NET_ERROR) return;
    u16 time = now();
    if (net.phase == BA_NET_ENTER && net.op == 3u) {
        um_flow(&net.serial, 0);
        if ((u16)(time - net.sent_at) >= 2u) {
            uart_init(net.baud_fb ? BA_NET_FALL_UBRR : BA_NET_FAST_UBRR, 1u);
            net.op = 0u;
        }
        return;
    }
    if (net.phase == BA_NET_FENCE && (u16)(time - net.fence_at) > 300u) { fail(8u); return; }
    um_flow(&net.serial, (u8)(63u - UartUnreadCount()));
    um_poll(&net.serial, (u16)(time * 17u), 32u);
    if (net.serial.phase == UM_FAULT) {
        if (net.phase == BA_NET_ENTER && net.op == 1u &&
            net.last_sphase == UM_LOW_ACK && net.retries < 5u) {
            net.retries++;
            uart_init(0u, 0u);
            um_start(&net.serial, (u16)(time * 17u), 13u, 2u);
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
        s16 byte = UartReadChar(); if (byte < 0) break;
        u8 length = um_byte(&net.serial, (u8)byte);
        if (length) accept(play, length);
        if (net.phase == BA_NET_ERROR) return;
    }
    um_flow(&net.serial, (u8)(net.phase == BA_NET_ENTER && net.op == 3u ? 0u : (63u - UartUnreadCount())));
    time = now();
    if (net.phase == BA_NET_FAIL_STATUS && (u16)(time - net.sent_at) >= 24u) {
        fail_final(net.error); return;
    }
    if (net.serial.pending) {
        u16 limit = (net.phase == BA_NET_ENTER && (net.op == 2u || net.op == 4u)) ? 120u : 300u;
        if ((u16)(time - net.sent_at) > limit) {
            if (net.phase == BA_NET_ENTER) fail_final(2u);
            else fail(3u);
            return;
        }
        if ((u16)((u16)(time * 17u) - net.serial.since) >= 255u && um_retry(&net.serial))
            net.serial.since = (u16)(time * 17u);
        return;
    }
    if (net.serial.length || net.serial.phase != UM_READY) return;
    if (net.phase == BA_NET_FAIL_STATUS) {
        if (net.want_status) send_status();
        return;
    }
    if (net.phase == BA_NET_ENTER) {
        if (net.op == 1u) {
            start_baud(0u);
            return;
        }
        if (net.op != 0u) return;
#ifdef __AVR__
        memcpy_P(net.request + 2, ba_start_cfg, sizeof(ba_start_cfg));
#else
        memcpy(net.request + 2, ba_start_cfg, sizeof(ba_start_cfg));
#endif
        if (um_request(&net.serial, net.request, 22u)) {
            net.op = UM_START; net.sent_at = time; net.serial.since = now_ms(time);
            net.phase = BA_NET_MATCH;
        }
    } else if (net.phase == BA_NET_MATCH) {
        if (net.ready) {
            BA_AsyncInit(play, net.ready); net.phase = BA_NET_ROOM;
        } else if (net.want_status && !net.no_status) {
            send_status();
        } else if ((u16)(time - net.poll_at) >= 6u) {
            request(UM_POLL, 0, 0);
        }
    } else if (net.phase == BA_NET_FENCE) {
        u8 label = 1; request(UM_BARRIER, &label, 1);
    } else if (net.phase == BA_NET_PLAY) {
        if (play->failed || (play->done != 3u && (u16)(time - net.last_peer) > 300u)) { fail(8u); return; }
        if (!net.tx_length) {
            net.tx_length = BA_AsyncFlush(play, net.tx);
            if (net.tx_length) net.dirty = 1u;
        }
        if (net.dirty || (net.tx_length && (u16)(time - net.sent_at) >= 2u)) {
            u8 cnt = net.tx_length ? 1u : 0u;
            net.request[0] = UN_INPUT_SLIM_WRITE;
            net.request[1] = (u8)net.rx_frame;
            net.request[2] = (u8)net.tx_frame;
            if (cnt) memcpy(net.request + 3, net.tx + 2, 3);
            if (um_datagram(&net.serial, net.request, (u8)(2u + cnt * 3u))) {
                net.dirty = 0u; net.sent_at = time;
                um_poll(&net.serial, now_ms(time), 32u);
            }
        }
    }
}
void BA_NetworkWaitVsync(BA_Async *play, u8 frames) {
    u16 start = now();
    while ((u16)(now() - start) < frames) BA_NetworkPoll(play);
}
void BA_NetworkClose(void) {
    if (!net.phase) return;
    u8 baud_ready = (u8)(net.phase != BA_NET_ENTER || net.op == 0u);
#ifdef __AVR__
    if (baud_ready && UM_CANCEL_KERNEL(&net.serial, 63u)) {
        net_saved_ubrr = net.baud_fb ? BA_NET_FALL_UBRR : BA_NET_FAST_UBRR;
        net.phase = BA_NET_OFF;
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
    uart_init(0u, 0u);
    net.phase = BA_NET_OFF;
}
