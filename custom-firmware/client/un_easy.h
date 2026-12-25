/*
 * Drop-in zero-round-trip UzeNet UART v4 (v6) AVR client helper.
 *
 * Wraps the entire v6 lifecycle in ~160 lines with zero dynamic allocation:
 *   - Bootloader 6 -> Game warm PA7 entry (no PD3 ESP reset unless probe times out)
 *   - UN_SET_BAUD with UN_SET_BAUD_FLAG_LINK_START (+ automatic 115200 fallback)
 *   - Single-shot 22-byte UM_START with UM_DEFER, UM_AUTO_DELAY, and v6 opts
 *     (INPUT_SLIM | STATUS_PUSH | NAME_PUSH | UPPERCASE_NAME [+ VOICE/OOB/SPECTATE])
 *   - Live zero-cost link quality (0..3) & direct P2P flag from UN_INPUT_SLIM_FRAME
 *   - Fire-and-forget pads (UN_INPUT_SLIM_WRITE), checks (UN_CHECK_WRITE), voice (UN_VOICE_WRITE)
 *   - Warm UM_CANCEL session reuse
 *
 * Requires -DUN_MINIMAL_STREAM_EXTENSIONS=1 and board callbacks:
 *   void    un_easy_uart_set(uint32_t baud);  // configure AVR USART0 (9600 or target)
 *   uint8_t un_easy_uart_free(void);          // free bytes in AVR RX ring (e.g. 63 - UartUnreadCount())
 *   int16_t un_easy_uart_read(void);          // next RX byte or -1 if empty
 *   void    un_easy_esp_reset(void);          // fallback PD3 reset only if warm PA7 probe fails
 * Optional callbacks (define macro before including if used):
 *   UN_EASY_ON_VOICE(status, talkers, data, len)
 *   UN_EASY_ON_OOB(peer, channel, total, offset, data, len)
 */
#ifndef UN_EASY_H
#define UN_EASY_H

#include <stdint.h>
#include <string.h>
#include "un_minimal.h"
#include "un_cancel.h"

#ifndef UN_EASY_RING_SIZE
#define UN_EASY_RING_SIZE 16u /* Power of 2, >= max_delay + 4 */
#endif
#ifndef UN_EASY_PAD_MAX
#define UN_EASY_PAD_MAX 4u    /* Max input width per seat (1..4) */
#endif

enum {
    UN_EASY_OFF = 0,
    UN_EASY_ENTER,
    UN_EASY_BAUD,
    UN_EASY_SETTLE,
    UN_EASY_MATCH,
    UN_EASY_PLAY,
    UN_EASY_ERROR
};

typedef struct {
    char     game_id[8];
    uint32_t compat;
    uint32_t room_key;
    uint8_t  local_seats;   /* 1 for normal player, 0 for live spectator */
    uint8_t  total_seats;   /* 2..4 */
    uint8_t  width;         /* 1..4 (OR with 0x80 for UR_REDUNDANT) */
    uint8_t  delay;         /* 0..8 fixed, or UM_AUTO_DELAY | max_delay */
    uint8_t  extra_opts;    /* Optional UM_START_OPT_VOICE_STREAM | UM_START_OPT_OOB_PUSH */
    uint32_t fast_baud;     /* e.g. UM_BAUD_149148 or UM_BAUD_255682 (0 => 115200) */
    uint8_t  max_batch;     /* Optional PA7 TX burst cap (0 => automatic) */
} UnEasyConfig;

typedef struct {
    UnMinimal    serial;
    UnEasyConfig cfg;
    uint8_t      req[26];
    uint32_t     seed;
    uint32_t     produced, accepted, consumed, remote_until;
    uint16_t     sent_at, upload_at, last_peer;
    uint8_t      phase, error, seat, local_mask, all_mask, width, delay;
    uint8_t      baud_fb, dirty, retries, last_sphase, warm_tried;
    uint8_t      link_quality, is_direct, status_phase;
    char         status_text[21];
    char         names[4][13];
    uint8_t      local_ring[UN_EASY_RING_SIZE][UN_EASY_PAD_MAX];
    uint8_t      remote_ring[UN_EASY_RING_SIZE][4u * UN_EASY_PAD_MAX];
} UnEasy;

void    un_easy_uart_set(uint32_t baud);
uint8_t un_easy_uart_free(void);
int16_t un_easy_uart_read(void);
void    un_easy_esp_reset(void);

static inline uint8_t un_easy_popcount(uint8_t m) {
    uint8_t c = 0u;
    while (m) { c += (uint8_t)(m & 1u); m >>= 1; }
    return c;
}

static inline void un_easy_fail(UnEasy *u, uint8_t err) {
    um_flow(&u->serial, 0u);
    u->error = err;
    u->phase = UN_EASY_ERROR;
}

static inline void un_easy_begin(UnEasy *u, const UnEasyConfig *cfg, uint16_t now_ms) {
    memset(u, 0, sizeof(*u));
    u->cfg = *cfg;
    if (!u->cfg.fast_baud) u->cfg.fast_baud = UM_BAUD_115200;
    u->width = (uint8_t)(u->cfg.width & 0x0Fu);
    u->sent_at = u->last_peer = now_ms;
    u->phase = UN_EASY_ENTER;
    if (um_session_reusable) {
        un_easy_uart_set(u->cfg.fast_baud);
        um_reconnect(&u->serial, now_ms, 13u, 2u);
        u->phase = UN_EASY_MATCH;
        u->warm_tried = 2u;
    } else {
        /* Warm BL6 handoff: probe PA7 at 9600 first without toggling PD3 ESP reset. */
        un_easy_uart_set(9600UL);
        um_start(&u->serial, now_ms, 13u, 2u);
    }
    u->last_sphase = u->serial.phase;
}

static inline uint8_t un_easy_send_start(UnEasy *u, uint16_t now_ms) {
    uint8_t *p = u->req;
    p[2] = UM_START;
    memcpy(p + 3, u->cfg.game_id, 8u);
    p[11] = (uint8_t)u->cfg.compat;        p[12] = (uint8_t)(u->cfg.compat >> 8);
    p[13] = (uint8_t)(u->cfg.compat >> 16); p[14] = (uint8_t)(u->cfg.compat >> 24);
    p[15] = (uint8_t)u->cfg.room_key;        p[16] = (uint8_t)(u->cfg.room_key >> 8);
    p[17] = (uint8_t)(u->cfg.room_key >> 16); p[18] = (uint8_t)(u->cfg.room_key >> 24);
    p[19] = u->cfg.local_seats;
    p[20] = u->cfg.total_seats;
    p[21] = (uint8_t)(u->cfg.width | UM_DEFER);
    p[22] = u->cfg.delay;
    p[23] = 0u;
    p[24] = (uint8_t)(UM_START_OPT_INPUT_SLIM | UM_START_OPT_STATUS_PUSH |
                      UM_START_OPT_NAME_PUSH | UM_START_OPT_UPPERCASE_NAME | u->cfg.extra_opts);
    if (!um_request(&u->serial, p, 22u)) return 0u;
    u->sent_at = u->serial.since = now_ms;
    return 1u;
}

static inline void un_easy_accept(UnEasy *u, uint8_t n, uint16_t now_ms) {
    const uint8_t *v = u->serial.rx.data;
    if (u->phase == UN_EASY_BAUD) {
        if (v[0] == UN_SET_BAUD_REPLY && n == 6u) {
            u->phase = UN_EASY_SETTLE;
            u->sent_at = now_ms;
            um_flow(&u->serial, 0u);
            return;
        }
        if (v[0] == UN_ERROR && v[1] == UN_SET_BAUD && !u->baud_fb && u->cfg.fast_baud != UM_BAUD_115200) {
            u->baud_fb = 1u;
            u->cfg.fast_baud = UM_BAUD_115200;
            u->cfg.max_batch = 0u;
            u->phase = UN_EASY_ENTER;
            return;
        }
        un_easy_fail(u, 2u);
        return;
    }
    if (v[0] == UN_STATUS_FRAME && n >= 5u) {
        u->status_phase = v[1];
        uint8_t tn = (uint8_t)(n - 5u);
        if (tn > 20u) tn = 20u;
        memcpy(u->status_text, v + 5u, tn);
        u->status_text[tn] = 0;
        u->last_peer = now_ms;
        return;
    }
    if (v[0] == UN_NAME_FRAME && n >= 3u) {
        uint8_t s = v[1], len = v[2];
        if (s < 4u && (uint8_t)(3u + len) <= n) {
            if (len > 12u) len = 12u;
            memcpy(u->names[s], v + 3u, len);
            u->names[s][len] = 0;
        }
        return;
    }
#ifdef UN_EASY_ON_VOICE
    if (v[0] == UN_VOICE_FRAME && n >= 3u) {
        UN_EASY_ON_VOICE(v[1], v[2], v + 3u, (uint8_t)(n - 3u));
        return;
    }
#endif
#ifdef UN_EASY_ON_OOB
    if (v[0] == UN_OOB_FRAME && n >= 5u) {
        UN_EASY_ON_OOB(v[1], v[2], v[3], v[4], v + 5u, (uint8_t)(n - 5u));
        return;
    }
#endif
    if (v[0] == UN_INPUT_SLIM_FRAME) {
        if (n < 4u || (v[1] & UM_ERROR) || !(v[1] & UM_OK)) {
            un_easy_fail(u, (n >= 3u && (v[1] & UM_ERROR) && v[2]) ? v[2] : 4u);
            return;
        }
        u->is_direct = (uint8_t)((v[1] & UN_SLIM_FLAG_DIRECT) != 0u);
        u->link_quality = (uint8_t)UN_SLIM_LQ(v[1]);
        uint8_t rseats = un_easy_popcount((uint8_t)(u->all_mask & (uint8_t)~u->local_mask));
        uint8_t stride = (uint8_t)(rseats * u->width);
        if (!stride) return;
        uint8_t count = (uint8_t)((n - 4u) / stride);
        if (n != (uint8_t)(4u + count * stride)) { un_easy_fail(u, 5u); return; }
        int8_t da = (int8_t)(v[2] - (uint8_t)u->accepted);
        if (u->local_mask && da > 0 && u->accepted + (uint8_t)da <= u->produced)
            u->accepted += (uint8_t)da;
        if (!u->local_mask && count &&
            ((u->consumed == u->remote_until && v[3] != (uint8_t)u->consumed) ||
             (uint8_t)(v[3] - (uint8_t)u->consumed) >= UN_EASY_RING_SIZE)) {
            u->consumed = u->remote_until = v[3];
        }
        int8_t db = (int8_t)(v[3] - (uint8_t)u->consumed);
        uint32_t first = (db < 0)
            ? ((u->consumed >= (uint8_t)(-db)) ? (u->consumed - (uint8_t)(-db)) : 0u)
            : (u->consumed + (uint8_t)db);
        for (uint8_t i = 0u; i < count; i++) {
            uint32_t f = first + i;
            if (f < u->consumed || f - u->consumed >= UN_EASY_RING_SIZE) continue;
            memcpy(u->remote_ring[f & (UN_EASY_RING_SIZE - 1u)], v + 4u + (uint16_t)i * stride, stride);
            if (f == u->remote_until) u->remote_until++;
        }
        u->last_peer = now_ms;
        return;
    }
    if (v[0] == UM_REPLY && u->phase == UN_EASY_MATCH) {
        if (n < 3u || (v[2] & (UM_ERROR | UM_REPAIR))) {
            un_easy_fail(u, (n >= 4u && (v[2] & UM_ERROR) && v[3]) ? v[3] : 4u);
            return;
        }
        if (!(v[2] & UM_OK)) return;
        if (n < 10u) { un_easy_fail(u, 5u); return; }
        u->local_mask = v[3];
        u->all_mask = v[4];
        u->width = v[5];
        memcpy(&u->seed, v + 6u, 4u);
        u->seat = 0u;
        if (u->local_mask) { for (uint8_t m = u->local_mask; !(m & 1u); m >>= 1) u->seat++; }
        /* Zero-RT auto-delay byte appended when UM_AUTO_DELAY was requested. */
        u->delay = (n >= 11u) ? v[10] : (uint8_t)(u->cfg.delay & 0x7Fu);
        u->produced = u->accepted = u->local_mask ? u->delay : 0u;
        u->consumed = u->remote_until = 0u;
        memset(u->local_ring, 0, sizeof(u->local_ring));
        u->phase = UN_EASY_PLAY;
        u->dirty = 1u;
        u->last_peer = now_ms;
    }
}

static inline void un_easy_poll(UnEasy *u, uint16_t now_ms) {
    if (u->phase == UN_EASY_OFF || u->phase == UN_EASY_ERROR) return;
    if (u->phase == UN_EASY_SETTLE) {
        um_flow(&u->serial, 0u);
        if ((uint16_t)(now_ms - u->sent_at) >= 34u) {
            un_easy_uart_set(u->cfg.fast_baud);
            u->phase = UN_EASY_MATCH;
        }
        return;
    }
    um_flow(&u->serial, un_easy_uart_free());
    um_poll(&u->serial, now_ms, 32u);
    if (u->serial.phase == UM_FAULT) {
        if (u->phase == UN_EASY_ENTER && u->retries < 5u) {
            if (!u->warm_tried) { u->warm_tried = 1u; un_easy_esp_reset(); }
            u->retries++;
            un_easy_uart_set(9600UL);
            um_start(&u->serial, now_ms, 13u, 2u);
            u->last_sphase = u->serial.phase;
            return;
        }
        un_easy_fail(u, 1u);
        return;
    }
    u->last_sphase = u->serial.phase;
    for (uint8_t budget = 64u; budget--;) {
        int16_t b = un_easy_uart_read();
        if (b < 0) break;
        uint8_t n = um_byte(&u->serial, (uint8_t)b);
        if (n) un_easy_accept(u, n, now_ms);
        if (u->phase == UN_EASY_ERROR) return;
    }
    um_flow(&u->serial, (u->phase == UN_EASY_SETTLE) ? 0u : un_easy_uart_free());
    if (u->serial.pending) {
        if ((uint16_t)(now_ms - u->serial.since) >= 250u && um_retry(&u->serial))
            u->serial.since = now_ms;
        return;
    }
    if (u->serial.length || u->serial.phase != UM_READY) return;
    if (u->phase == UN_EASY_ENTER) {
        if (um_set_baud_warm(&u->serial, u->req, u->cfg.fast_baud,
                             u->cfg.max_batch, UN_SET_BAUD_FLAG_LINK_START)) {
            u->phase = UN_EASY_BAUD;
            u->sent_at = u->serial.since = now_ms;
        }
    } else if (u->phase == UN_EASY_MATCH && u->warm_tried != 3u) {
        if (un_easy_send_start(u, now_ms)) u->warm_tried = 3u;
    } else if (u->phase == UN_EASY_PLAY) {
        uint8_t cnt = u->local_mask ? (uint8_t)(u->produced - u->accepted) : 0u;
        uint8_t max_cnt = (uint8_t)(22u / (u->width ? u->width : 1u));
        if (max_cnt > 8u) max_cnt = 8u;
        if (cnt > max_cnt) cnt = max_cnt;
        if (u->dirty || (cnt && (uint16_t)(now_ms - u->upload_at) >= 34u)) {
            u->req[0] = UN_INPUT_SLIM_WRITE;
            u->req[1] = (uint8_t)u->consumed;
            u->req[2] = (uint8_t)u->accepted;
            for (uint8_t i = 0u; i < cnt; i++) {
                memcpy(u->req + 3u + (uint16_t)i * u->width,
                       u->local_ring[(u->accepted + i) & (UN_EASY_RING_SIZE - 1u)], u->width);
            }
            if (um_datagram(&u->serial, u->req, (uint8_t)(2u + (uint16_t)cnt * u->width))) {
                u->dirty = 0u;
                u->upload_at = now_ms;
                um_poll(&u->serial, now_ms, 32u);
            }
        }
    }
}

static inline uint8_t un_easy_send_pad(UnEasy *u, const void *pad) {
    if (u->phase != UN_EASY_PLAY || !u->local_mask) return 0u;
    if (u->produced - u->consumed >= UN_EASY_RING_SIZE) return 0u;
    memcpy(u->local_ring[u->produced & (UN_EASY_RING_SIZE - 1u)], pad, u->width);
    u->produced++;
    u->dirty = 1u;
    return 1u;
}

static inline uint8_t un_easy_take_pads(UnEasy *u, uint8_t *all_pads_out) {
    if (u->phase != UN_EASY_PLAY || u->consumed >= u->remote_until) return 0u;
    if (u->local_mask && u->consumed >= u->accepted) return 0u;
    uint8_t slot = (uint8_t)(u->consumed & (UN_EASY_RING_SIZE - 1u));
    const uint8_t *rem = u->remote_ring[slot];
    uint8_t roff = 0u;
    for (uint8_t s = 0u; s < 4u; s++) {
        if (!(u->all_mask & (1u << s))) continue;
        if (u->local_mask & (1u << s)) {
            memcpy(all_pads_out + (uint16_t)s * u->width, u->local_ring[slot], u->width);
        } else {
            memcpy(all_pads_out + (uint16_t)s * u->width, rem + roff, u->width);
            roff = (uint8_t)(roff + u->width);
        }
    }
    u->consumed++;
    u->dirty = 1u;
    return 1u;
}

static inline uint8_t un_easy_send_check(UnEasy *u, uint32_t frame, uint32_t hash) {
    if (u->phase != UN_EASY_PLAY || !u->local_mask || u->serial.pending || u->serial.length) return 0u;
    u->req[0] = UN_CHECK_WRITE;
    u->req[1] = (uint8_t)frame;       u->req[2] = (uint8_t)(frame >> 8);
    u->req[3] = (uint8_t)(frame >> 16); u->req[4] = (uint8_t)(frame >> 24);
    u->req[5] = (uint8_t)hash;        u->req[6] = (uint8_t)(hash >> 8);
    u->req[7] = (uint8_t)(hash >> 16);  u->req[8] = (uint8_t)(hash >> 24);
    return um_datagram(&u->serial, u->req, 8u);
}

static inline uint8_t un_easy_send_voice(UnEasy *u, uint8_t tx_flags, const uint8_t *adpcm, uint8_t len) {
    if (u->phase != UN_EASY_PLAY || !u->local_mask || u->serial.pending || u->serial.length || len > 23u) return 0u;
    u->req[0] = UN_VOICE_WRITE;
    u->req[1] = tx_flags;
    if (len) memcpy(u->req + 2u, adpcm, len);
    return um_datagram(&u->serial, u->req, (uint8_t)(1u + len));
}

static inline uint8_t un_easy_link_quality(const UnEasy *u) { return u->link_quality; }
static inline uint8_t un_easy_is_direct(const UnEasy *u)    { return u->is_direct; }

#endif
