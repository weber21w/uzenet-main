#include <string.h>
#include "gw_net.h"
#include "gw_coproc.h"
#include "network/vendor/un_minimal.h"

/* Bridge callbacks required by network/vendor/un_minimal.c */
uint8_t um_write(uint8_t byte) { return gw_coproc_net_tx(byte); }
uint8_t PoolNet_Free(void) { return gw_coproc_net_rx_free(); }

static UnMinimal g_link;
static uint8_t g_body[25];

static struct {
    uint8_t  phase;
    uint8_t  seat;
    uint8_t  error;
    uint8_t  op;
    uint8_t  rx_ready;
    uint16_t now;
    uint16_t poll_at;
    uint16_t activity;
    GwNetPacket peer_pkt;
    char status[22];
} gn;

static uint8_t req(uint8_t cmd, uint8_t sz) {
    g_body[2] = cmd;
    if (!um_request(&g_link, g_body, sz)) return 0u;
    gn.op = cmd;
    g_link.since = gn.now;
    return 1u;
}

static uint8_t send_start(void) {
    memset(g_body, 0, sizeof(g_body));
    memcpy(g_body + 3, "GRUBWARS", 8);
    uint32_t compat = 0x67574152UL; /* 'gWAR' v1 */
    memcpy(g_body + 11, &compat, 4);
    g_body[19] = 1u;
    g_body[20] = 2u;
    g_body[21] = 0x44u;
    return req(UM_START, 21u);
}

static void set_status(const char *s) {
    uint8_t i = 0u;
    while (s[i] && i < 20u) { gn.status[i] = s[i]; i++; }
    gn.status[i] = 0;
}

void gw_net_init(void) {
    memset(&gn, 0, sizeof(gn));
    gn.seat = 255u;
    set_status("OFFLINE");
    um_abort(&g_link);
}

void gw_net_start_match(uint16_t now_ms, uint8_t biome, uint16_t seed16) {
    (void)biome;
    (void)seed16;
    memset(&gn, 0, sizeof(gn));
    gn.seat = 255u;
    gn.now = gn.poll_at = gn.activity = now_ms;
    if (!g_gw_coproc.pa7_mux) {
        gn.phase = GW_NET_FAILED;
        gn.error = 1u;
        set_status("NO PA7 UZENET LINK");
        return;
    }
    um_start(&g_link, now_ms, 13u, 2u);
    g_link.phase = UM_READY;
    gn.phase = GW_NET_START;
    set_status("JOINING ROOM...");
}

void gw_net_close(uint16_t now_ms) {
    (void)now_ms;
    um_abort(&g_link);
    gn.phase = GW_NET_OFF;
    gn.seat = 255u;
    gn.rx_ready = 0u;
    set_status("OFFLINE");
}

uint8_t gw_net_phase(void) { return gn.phase; }
uint8_t gw_net_seat(void)  { return gn.seat; }
uint8_t gw_net_error(void) { return gn.error; }
const char *gw_net_status_str(void) { return gn.status; }

static void handle_reply(uint8_t n) {
    const uint8_t *p = g_link.rx.data;
    if (n < 3u || p[0] != UM_REPLY) return;
    uint8_t status = (uint8_t)(p[2] & ~UM_OOB);
    if (status == UM_ERROR) {
        gn.error = (n >= 4u) ? p[3] : 1u;
        if ((gn.op == UM_START || gn.op == UM_POLL) && gn.error == 3u) {
            gn.phase = GW_NET_START;
            gn.poll_at = gn.now;
            return;
        }
        gn.phase = GW_NET_FAILED;
        set_status("UZENET ERROR");
        return;
    }
    if (status == 0u) {
        if (gn.op == UM_START || gn.op == UM_POLL) {
            gn.phase = GW_NET_MATCH;
            set_status("WAITING FOR FOE...");
        }
        gn.poll_at = gn.now;
        return;
    }
    gn.activity = gn.now;
    if (gn.op == UM_START || gn.op == UM_POLL) {
        if (n >= 10u && (p[3] == 1u || p[3] == 2u)) {
            gn.seat = (uint8_t)(p[3] - 1u);
            gn.phase = GW_NET_READY;
            set_status(gn.seat == 0u ? "MATCHED! SEAT 1" : "MATCHED! SEAT 2");
        }
    } else if (gn.op == UM_EXCHANGE) {
        if (n >= 11u) {
            memcpy(&gn.peer_pkt, p + 3, sizeof(GwNetPacket));
            gn.rx_ready = 1u;
            gn.phase = GW_NET_READY;
        }
    }
}

void gw_net_pump(uint16_t now_ms) {
    gn.now = now_ms;
    if (gn.phase == GW_NET_OFF || gn.phase == GW_NET_FAILED) return;

    um_poll(&g_link, now_ms, 16u);
    gw_coproc_net_pump_vblank();

    for (uint8_t i = 0u; i < 64u; i++) {
        int16_t c = gw_coproc_net_rx();
        if (c < 0) break;
        uint8_t n = um_byte(&g_link, (uint8_t)c);
        if (n) {
            g_link.pending = 0u;
            handle_reply(n);
        }
    }

    if (g_link.pending) {
        if ((uint16_t)(now_ms - g_link.since) > 4000u) {
            g_link.pending = 0u;
            if (gn.phase == GW_NET_EXCHANGING) {
                gn.phase = GW_NET_FAILED;
                gn.error = 9u;
                set_status("NET TIMEOUT");
            }
        }
        return;
    }

    if (gn.phase == GW_NET_START) {
        if ((uint16_t)(now_ms - gn.poll_at) >= 200u) {
            (void)send_start();
            gn.poll_at = now_ms;
        }
    } else if (gn.phase == GW_NET_MATCH) {
        if ((uint16_t)(now_ms - gn.poll_at) >= 180u) {
            (void)req(UM_POLL, 3u);
            gn.poll_at = now_ms;
        }
    }
}

uint8_t gw_net_exchange_begin(const GwNetPacket *tx) {
    if (gn.phase != GW_NET_READY || g_link.pending) return 0u;
    memcpy(g_body + 3, tx, sizeof(GwNetPacket));
    if (!req(UM_EXCHANGE, (uint8_t)(3u + sizeof(GwNetPacket)))) return 0u;
    gn.rx_ready = 0u;
    gn.phase = GW_NET_EXCHANGING;
    return 1u;
}

uint8_t gw_net_exchange_take(GwNetPacket *rx_peer_out) {
    if (!gn.rx_ready) return 0u;
    gn.rx_ready = 0u;
    if (rx_peer_out) *rx_peer_out = gn.peer_pkt;
    return 1u;
}
