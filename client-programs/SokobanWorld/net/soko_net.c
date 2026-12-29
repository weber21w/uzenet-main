/*
 * soko_net.c — Compact UzeNet Online 2-Player Co-op Client over Mode 2 HSYNC UART0
 *
 * Drives un_minimal_avr.S directly (UM_START + UM_DEFER + UM_EXCHANGE, 1 B/seat x 2 seats)
 * with ZERO static BSS: the entire 122-byte SokoNetState lives inside reserved
 * ram_tiles[256..383] (RAM tiles 4..5), matching soundMixerPce.s Mode 2!
 */
#include <avr/pgmspace.h>
#include <stddef.h>
#include <string.h>
#include <uzebox.h>

#include "../soko_coop.h"
#include "../pce_audio/pce_audio.h"
#include "un_minimal.h"

#define T_BLANKT 129u
enum { NP_ENTER = 1, NP_CONNECT, NP_WAIT, NP_ROOM, NP_RUN, NP_CANCEL, NP_FAIL };

/* Canonical 20-byte UzeNet release identity (UZROMID1 | SOKOCOP1 | build=3 LE32)
 * shared directly with UM_START setup[3..22] so identity and wire args stay in sync. */
static const uint8_t k_uzromid1[28] PROGMEM = {
    'U','Z','R','O','M','I','D','1',
    'S','O','K','O','C','O','P','1', 3,0,0,0,
    3,0,0,0, 1u, 2u, (uint8_t)(1u | UM_DEFER), (uint8_t)(UM_AUTO_DELAY | 2u)
};

typedef struct {
    volatile uint8_t rx[32];    /* +0   = ram_tiles + 256 (UN_RX_BUF) */
    volatile uint8_t tx[8];     /* +32  = ram_tiles + 288 (UN_TX_BUF) */
    volatile uint8_t rx_head;   /* +40  = ram_tiles + 296 (UN_RX_HEAD) */
    volatile uint8_t rx_tail;   /* +41  = ram_tiles + 297 */
    volatile uint8_t tx_head;   /* +42  = ram_tiles + 298 (UN_TX_HEAD) */
    volatile uint8_t tx_tail;   /* +43  = ram_tiles + 299 (UN_TX_TAIL) */
    UnMinimal serial;           /* +44..85  (42 B) */
    uint8_t setup[25];          /* +86..110 (25 B) */
    uint8_t body[6];            /* +111..116 (6 B: 1-byte UM_EXCHANGE = 5 B) */
    uint8_t phase;              /* +117: NP_* */
    uint8_t seat;               /* +118: 1=P1, 2=P2 */
    uint8_t pending_meta;       /* +119: latched retry/next/prev bits */
    uint8_t tried_lan;          /* +120: 1 after the LAN room fallback */
} SokoNetState;

typedef char soko_net_layout_check[(
    offsetof(SokoNetState, rx)      == 0  &&
    offsetof(SokoNetState, tx)      == 32 &&
    offsetof(SokoNetState, rx_head) == 40 &&
    offsetof(SokoNetState, tx_head) == 42 &&
    offsetof(SokoNetState, tx_tail) == 43 &&
    sizeof(SokoNetState) <= 128
) ? 1 : -1];

#define NET() ((SokoNetState *)&ram_tiles[256])

static uint16_t net_ms(void) { return (uint16_t)(GetVsyncCounter() * 17u); }
static void __attribute__((noinline)) net_flow(SokoNetState *n) {
    um_flow(&n->serial, (uint8_t)((n->rx_tail - n->rx_head - 1u) & 31u));
}

/* Single board hook called by un_minimal_avr.S um_poll(): enqueue into Mode 2 TX ring */
uint8_t um_write(uint8_t byte) {
    SokoNetState *n = NET();
    uint8_t next = (uint8_t)((n->tx_head + 1u) & 7u);
    if (next == n->tx_tail) return 0u;
    n->tx[n->tx_head] = byte;
    n->tx_head = next;
    return 1u;
}

static void __attribute__((noinline)) net_send_ex(SokoNetState *n, uint8_t sample) {
    if (n->serial.pending || n->serial.length) return;
    n->body[2] = UM_EXCHANGE;
    n->body[3] = sample;
    if (um_request(&n->serial, n->body, 1u)) {
        n->phase = NP_WAIT;
        n->pending_meta = 0u;
    }
}

static void __attribute__((noinline)) net_tx_pgm(const char *p) {
    u8 b;
    while ((b = pgm_read_byte(p++)) != 0u) {
        while (!um_write(b)) SokoWaitVsync(1u);
    }
}

static void __attribute__((noinline)) net_exit_bin(SokoNetState *n) {
    net_tx_pgm(PSTR("\x7E\x03\x09\x7E"));
    SokoWaitVsync(4u);
    um_abort(&n->serial);
    SokoWaitVsync(2u);
}

static void __attribute__((noinline)) net_begin(SokoNetState *n) {
    n->phase = NP_ENTER;
    um_start(&n->serial, net_ms(), 10u, 2u);
}

static void __attribute__((noinline)) net_fail(SokoNetState *n) {
    n->phase = NP_FAIL;
    um_abort(&n->serial);
}

static void __attribute__((noinline)) net_pump(SokoNetState *n) {
    uint16_t now = net_ms();
    net_flow(n);
    um_poll(&n->serial, now, 12u);
    if (n->serial.phase == UM_FAULT) { n->phase = NP_FAIL; return; }
    if (n->serial.phase == UM_READY && n->phase != NP_CANCEL) {
        if (n->phase == NP_ENTER) {
            if (!um_request(&n->serial, n->setup, 21u)) { net_fail(n); return; }
            n->phase = NP_CONNECT;
            n->serial.since = now;
        } else if (!n->serial.pending) {
            n->serial.since = now;
        } else if ((uint16_t)(now - n->serial.since) >= 250u) {
            if (um_retry(&n->serial)) n->serial.since = now;
        }
    }
    while (n->phase != NP_ROOM && n->phase != NP_RUN && n->phase != NP_FAIL) {
        if (n->rx_head == n->rx_tail) break;
        uint8_t b = n->rx[n->rx_tail];
        n->rx_tail = (uint8_t)((n->rx_tail + 1u) & 31u);
        uint8_t rn = um_byte(&n->serial, b);
        if (!rn) continue;
        const uint8_t *d = n->serial.rx.data;
        if (n->phase == NP_CANCEL) {
            if (rn == 2u && d[0] == UN_CANCEL_REPLY && d[1]) n->phase = NP_FAIL;
            continue;
        }
        if (d[0] != UM_REPLY) continue;
        if ((d[2] & (UM_OK | UM_REPAIR | UM_ERROR)) != UM_OK) {
            if (n->phase == NP_CONNECT && (d[2] & UM_ERROR) && rn >= 4u && d[3] == 3u && !n->tried_lan) {
                /* No online link after the firmware's 30 s wait (UM_DEFER): select the
                 * LAN room. Short binary frame inside this session, so no NUL bytes:
                 * 0xA6, COPROC_CMD_SYS_CTL, length 2, COPROC_SYS_ROOM_CTL, AUTO (slot 0).
                 * The exit that follows frees the memory it used. */
                n->tried_lan = 1u;
                net_tx_pgm(PSTR("\x7E\xA6\x5A\x02\x0E\x03"));
                net_exit_bin(n);
                SokoWaitVsync(6u);
                n->rx_tail = n->rx_head;
                net_begin(n);
                break;
            }
            net_fail(n);
            break;
        }
        if (n->phase == NP_CONNECT && rn == 10u && d[4] == 3u && d[5] == 1u && (d[3] == 1u || d[3] == 2u)) {
            n->seat = (d[3] & 1u) ? 1u : 2u;
            n->phase = NP_ROOM;
        } else if (n->phase == NP_WAIT && rn == 5u) {
            n->phase = NP_RUN;
        } else {
            net_fail(n);
        }
    }
    net_flow(n);
}

u8 __attribute__((noinline)) SokoNetConnect(void) {
    SokoNetState *n = NET();
    memset(n, 0, sizeof(*n));
    PceAudioSuspendForNet();
    if (!musicoff && musicplaying) StartMusicTrack(tracknum);

    /* Room setup: "SOKOCOP1", ver=1, build=1, local=1, all=2, width=1|UM_DEFER, delay=AUTO|2 */
    n->setup[2] = UM_START;
    memcpy_P(&n->setup[3], k_uzromid1 + 8u, 20u);
    net_begin(n);

    FillScreen(T_BLANKT);
    DrawMenu(5u, 9u, 19u, 6u);
    static const char k_ns[] PROGMEM =
        "\x07\x0A" "UZENET3COOP\0\x07\x0C" "CONNECTING\0\x07\x0E" "SELECT3CANCEL\0";
    SokoPrintPacked(k_ns);

    u8 shown = 0u;
    while (true) {
        FillPad();
        if (((u16)(padstate & (u16)~oldpadstate)) & (BTN_SELECT | BTN_START)) {
            SokoNetDisconnect();
            return 0u;
        }
        net_pump(n);
        if (n->phase == NP_CONNECT && !shown) { shown = 1u; print(7u, 12u, PSTR("WAIT3PEER3")); }
        else if (n->phase == NP_ROOM) { net_send_ex(n, 0u); return n->seat; }
        else if (n->phase == NP_FAIL) {
            print(7u, 12u, PSTR("NET3ERROR3"));
            SokoWaitVsync(60u);
            SokoNetDisconnect();
            return 0u;
        }
        SokoWaitVsync(1u);
    }
}

u8 __attribute__((noinline)) SokoNetStep(u8 local_in, u8 *out0, u8 *out1) {
    SokoNetState *n = NET();
    n->pending_meta |= (u8)(local_in & (COOP_IN_RETRY | COOP_IN_NEXT | COOP_IN_PREV));
    net_pump(n);
    if (n->phase == NP_FAIL) return 0u;
    if (n->phase == NP_ROOM || n->phase == NP_RUN) {
        u8 ret = (n->phase == NP_RUN) ? 1u : 2u;
        if (ret == 1u) { *out0 = n->serial.rx.data[3]; *out1 = n->serial.rx.data[4]; }
        net_send_ex(n, (u8)((local_in & 0x1Fu) | n->pending_meta));
        return ret;
    }
    return 2u;
}

void __attribute__((noinline)) SokoNetDisconnect(void) {
    SokoNetState *n = NET();
    n->phase = NP_CANCEL;
    for (uint8_t f = 0u; n->serial.phase == UM_READY && f < 45u; f++) {
        if (!n->serial.length && (f & 7u) == 0u) um_cancel(&n->serial, n->body);
        net_pump(n);
        if (n->phase == NP_FAIL && !n->serial.length) break;
        SokoWaitVsync(1u);
    }
    net_exit_bin(n);
    PceAudioResumeAfterNet();
    if (!musicoff && musicplaying) StartMusicTrack(tracknum);
}
