#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "un_client.h"
#include "un_room_core.h"
#include "uv3_packet.h"

/* Real end-to-end loopback test: unchanged UrClient[4] <-> UrRoomCore.
 * Uses the exact same UR_OPEN -> UNCT ticket -> UV3 authenticated UDP path
 * as online play against uzenet.us. */

typedef struct {
    ur_core_addr_t to;
    uint8_t        data[UV3_PACKET_MAX];
    size_t         len;
} pkt_t;

typedef struct {
    uint64_t now_us;
    uint32_t rng;
    pkt_t    q[64];
    unsigned q_head, q_tail;
    UrClient clients[4];
    ur_core_addr_t caddr[4];
    UrRoomCore room;
    unsigned frames_rx[4];
    unsigned ready_rx[4];
    unsigned oob_rx[4];
    unsigned end_rx[4];
} sim_t;

static uint64_t sim_now_us(void *user) {
    return ((sim_t *)user)->now_us;
}

static int sim_rand(void *user, uint8_t *out, size_t len) {
    sim_t *s = (sim_t *)user;
    for (size_t i = 0; i < len; i++) {
        uint32_t x = s->rng;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        s->rng = x ? x : 0xA5A55A5Au;
        out[i] = (uint8_t)(s->rng & 0xFFu);
    }
    return 1;
}

static void sim_send_udp(void *user, const ur_core_addr_t *to,
                         const uint8_t *pkt, size_t len) {
    sim_t *s = (sim_t *)user;
    assert(len <= UV3_PACKET_MAX);
    unsigned next = (s->q_tail + 1u) % 64u;
    assert(next != s->q_head);
    s->q[s->q_tail].to = *to;
    memcpy(s->q[s->q_tail].data, pkt, len);
    s->q[s->q_tail].len = len;
    s->q_tail = next;
}

static void sim_init(sim_t *s) {
    memset(s, 0, sizeof(*s));
    s->now_us = 1000000ULL;
    s->rng = 0x12345678u;
    for (unsigned i = 0; i < 4u; i++) {
        uc_reset(&s->clients[i]);
        s->caddr[i].ip[0] = (i == 0) ? 127u : 192u;
        s->caddr[i].ip[1] = (i == 0) ? 0u   : 168u;
        s->caddr[i].ip[2] = (i == 0) ? 0u   : 4u;
        s->caddr[i].ip[3] = (i == 0) ? 1u   : (uint8_t)(10u + i);
        s->caddr[i].port_le = (uint16_t)(50000u + i);
    }
}

static UrRoomCorePlatform sim_plat(sim_t *s) {
    UrRoomCorePlatform p = { s, sim_now_us, sim_rand, sim_send_udp };
    return p;
}

static void sim_drain_to_clients(sim_t *s) {
    uint32_t now_ms = (uint32_t)(s->now_us / 1000ULL);
    while (s->q_head != s->q_tail) {
        pkt_t *pk = &s->q[s->q_head];
        s->q_head = (s->q_head + 1u) % 64u;
        for (unsigned i = 0; i < 4u; i++) {
            if (pk->to.port_le == s->caddr[i].port_le &&
                memcmp(pk->to.ip, s->caddr[i].ip, 4) == 0) {
                /* Decode first: UR_END wipes the client's session key. */
                uint8_t op = uv3_read(pk->data, (int)pk->len, s->clients[i].key, s->clients[i].match,
                                      s->clients[i].history.width).type;
                int ok = uc_receive(&s->clients[i], pk->data, pk->len, now_ms);
                assert(ok == 1);
                if (op == UR_READY) s->ready_rx[i]++;
                if (op == UR_FRAME) s->frames_rx[i]++;
                if (op == UR_OOB_FROM || op == UR_OOB_ACK_FROM) s->oob_rx[i]++;
                if (op == UR_END) s->end_rx[i]++;
                break;
            }
        }
    }
}

static void sim_send_from_client(sim_t *s, unsigned i, uint8_t type,
                                 uint32_t frame, uint8_t mask,
                                 const uint8_t *pads, uint8_t width_override) {
    UrClient *c = &s->clients[i];
    UrRoomCorePlatform pl = sim_plat(s);
    uint8_t pkt[UV3_PACKET_MAX];
    uint8_t w = width_override ? width_override : c->history.width;
    uint8_t flags = UR_IS_OOB(type) ? UV3_FLAG_OOB : 0u;
    uint32_t *seq = UR_IS_OOB(type) ? &c->oob.seq : &c->seq;
    int n = uv3_seal_fields(pkt, c->key, flags, c->match, c->peer, type,
                            ++(*seq), frame, mask, w, pads, NULL, 0);
    assert(n > 0);
    assert(ur_core_receive(&s->room, &pl, pkt, (size_t)n, &s->caddr[i]) == 1);
}

static void sim_join(sim_t *s, unsigned i, const uint8_t cfg[UR_CONFIG]) {
    UrRoomCorePlatform pl = sim_plat(s);
    uint8_t nonce[4] = { (uint8_t)(0xA0u + i), 1, 2, 3 };
    uint8_t req[UR_REQUEST], tkt[UR_TICKET];
    uint32_t now_ms = (uint32_t)(s->now_us / 1000ULL);
    assert(uc_begin(&s->clients[i], cfg, nonce, now_ms, req) == 1);
    const uint8_t host_ip[4] = { 127, 0, 0, 1 };
    const uint8_t ap_ip[4]   = { 192, 168, 4, 1 };
    assert(ur_core_open(&s->room, &pl, req, i == 0 ? host_ip : ap_ip, 43810u, tkt) == 0);
    assert(uc_ticket(&s->clients[i], tkt, now_ms) == 1);
    assert(s->clients[i].state == UC_BINDING);
    /* Complete HELLO -> CHALLENGE -> CONFIRM -> BOUND handshake */
    sim_send_from_client(s, i, UR_HELLO, 0, 0, NULL, 0);
    sim_drain_to_clients(s);
    assert(s->clients[i].challenged);
    sim_send_from_client(s, i, UR_CONFIRM, 0, 0, s->clients[i].challenge, 0);
    sim_drain_to_clients(s);
}

int main(void) {
    static sim_t s;
    printf("sizeof(UrRoomCore) = %zu bytes\n", sizeof(UrRoomCore));

    /* 1. 2-player lockstep/rollback (UR_PROFILE): input, fetch, release, OOB, leave */
    {
        sim_init(&s);
        uint8_t cfg[UR_CONFIG] = "TESTGAME01234567";
        cfg[16] = 1; cfg[17] = 2; cfg[18] = 2; /* 1 local, 2 total, 2B input */
        sim_join(&s, 0, cfg);
        sim_join(&s, 1, cfg);
        assert(s.room.started == 1);
        assert(s.ready_rx[0] >= 1 && s.ready_rx[1] >= 1);

        /* Both submit frame 0 input (each seat occupies its stride slot: 0..1, 2..3) */
        uint8_t p0[8] = { 0x11, 0x22, 0, 0 };
        uint8_t p1[8] = { 0, 0, 0x33, 0x44 };
        sim_send_from_client(&s, 0, UR_INPUT, 0, 1u, p0, 0);
        sim_send_from_client(&s, 1, UR_INPUT, 0, 2u, p1, 0);
        sim_drain_to_clients(&s);
        UrFrame *f0 = ur_frame(&s.clients[0].history, 0, 0);
        assert(f0 && f0->mask == 0x03 && f0->pads[0] == 0x11 && f0->pads[2] == 0x33);

        /* This room never agreed to redundancy: a multi-sample batch is dropped whole,
         * while the same newest sample on its own is still accepted. */
        uint8_t batch[32] = { 0x21, 0x22, 0, 0, 0, 0, 0, 0, 0x31, 0x32 };
        unsigned before[2] = { s.frames_rx[0], s.frames_rx[1] };
        sim_send_from_client(&s, 0, UR_INPUT, 2u, 1u, batch, 2u | 0x40u);
        sim_drain_to_clients(&s);
        assert(!ur_frame(&s.room.history, 1u, 0) && !ur_frame(&s.room.history, 2u, 0));
        assert(s.frames_rx[0] == before[0] && s.frames_rx[1] == before[1]);
        sim_send_from_client(&s, 0, UR_INPUT, 2u, 1u, batch, 0);
        sim_drain_to_clients(&s);
        assert(!ur_frame(&s.room.history, 1u, 0) && ur_frame(&s.room.history, 2u, 0)->pads[0] == 0x21);

        /* UR_FETCH frame 0 */
        sim_send_from_client(&s, 0, UR_FETCH, 0, 0, NULL, 0);
        sim_drain_to_clients(&s);
        assert(s.frames_rx[0] >= 2);

        /* UR_RELEASE frame 1 from both -> history floor advances */
        sim_send_from_client(&s, 0, UR_RELEASE, 1, 0, NULL, 0);
        sim_send_from_client(&s, 1, UR_RELEASE, 1, 0, NULL, 0);
        sim_drain_to_clients(&s);
        assert(s.room.history.floor == 1u);

        /* UR_OOB chat/metadata relay (0 -> 1); valid uo_receive header + 32-byte payload */
        uint8_t oob[32];
        memset(oob, 0, sizeof(oob));
        oob[0] = 1u; oob[1] = 2u; oob[2] = 0u; oob[3] = 2u;
        oob[4] = 2u; oob[5] = 0u; oob[8] = 'H'; oob[9] = 'I';
        sim_send_from_client(&s, 0, UR_OOB, 1, 2u /* target seat 1 */, oob, (uint8_t)(0xC0u | 2u));
        sim_drain_to_clients(&s);
        assert(s.oob_rx[1] == 1);

        /* Spoofed source IP rejected */
        uint8_t spoof[UV3_PACKET_MAX];
        ur_core_addr_t bad_src = { {10, 0, 0, 99}, 59999u };
        UrRoomCorePlatform pl = sim_plat(&s);
        int spoof_n = uv3_seal_fields(spoof, s.clients[0].key, 0, s.clients[0].match, 0,
                                      UR_LEAVE, s.clients[0].seq + 10, 0, 0, 2, NULL, NULL, 0);
        assert(spoof_n > 0);
        assert(ur_core_receive(&s.room, &pl, spoof, (size_t)spoof_n, &bad_src) == 1);
        assert(s.room.ended == 0);

        /* Valid UR_LEAVE ends room for both */
        sim_send_from_client(&s, 0, UR_LEAVE, 0, 0, NULL, 0);
        sim_drain_to_clients(&s);
        assert(s.room.ended == 1 && s.end_rx[0] == 1 && s.end_rx[1] == 1);
    }

    /* 2. 4-player READYSTART lobby -> all ready -> phase 2 lockstep */
    {
        sim_init(&s);
        uint8_t cfg[UR_CONFIG] = "FOURPLAY01234567";
        cfg[16] = 1; cfg[17] = 4; cfg[18] = UR_READYSTART | 2u;
        for (unsigned i = 0; i < 4u; i++) sim_join(&s, i, cfg);
        assert(s.room.active == 0x0Fu && s.room.phase == 0u);
        uint8_t rdy[8] = { 2u, (uint8_t)(s.room.epoch & 0xFFu), (uint8_t)(s.room.epoch >> 8), 0 };
        for (unsigned i = 0; i < 4u; i++) {
            sim_send_from_client(&s, i, UR_LOBBY_REQUEST, 1u, 0, rdy, 0);
            sim_drain_to_clients(&s);
        }
        assert(s.room.phase == 2u);
        uint8_t in[8] = { 0x55, 0xAA };
        sim_send_from_client(&s, 0, UR_INPUT, 0, 1u, in, 0);
        sim_drain_to_clients(&s);
        for (unsigned i = 0; i < 4u; i++) assert(s.frames_rx[i] >= 1u);
    }

    /* 3. LIVE mode: dynamic join, host start, input fanout, dynamic leave */
    {
        sim_init(&s);
        uint8_t cfg[UR_CONFIG] = "LIVEGAME01234567";
        cfg[16] = 1; cfg[17] = 4; cfg[18] = UR_LOBBY | 2u;
        sim_join(&s, 0, cfg);
        sim_join(&s, 1, cfg);
        uint8_t start[8] = { 1u, (uint8_t)(s.room.epoch & 0xFFu), (uint8_t)(s.room.epoch >> 8), 0 };
        sim_send_from_client(&s, 0, UR_LOBBY_REQUEST, 1u, 0, start, 0);
        sim_drain_to_clients(&s);
        assert(s.room.phase == 1u);
        uint8_t lmsg[8] = { (uint8_t)(s.room.epoch & 0xFFu), (uint8_t)(s.room.epoch >> 8), 5u, 0 };
        sim_send_from_client(&s, 0, UR_INPUT, 1u, 1u, lmsg, 0);
        sim_drain_to_clients(&s);
        assert(s.frames_rx[1] >= 1u);
        sim_send_from_client(&s, 1, UR_LEAVE, 0, 0, NULL, 0);
        sim_drain_to_clients(&s);
        assert(s.room.active == 1u && !s.room.ended);
    }

    /* 4. REDUNDANT profile + config mismatch + seat exhaustion + expiration */
    {
        sim_init(&s);
        uint8_t cfg[UR_CONFIG] = "REDUNDNT01234567";
        cfg[16] = 1; cfg[17] = 2; cfg[18] = UR_REDUNDANT | 2u;
        sim_join(&s, 0, cfg);
        /* Config mismatch rejected */
        uint8_t bad_cfg[UR_CONFIG]; memcpy(bad_cfg, cfg, UR_CONFIG);
        bad_cfg[0] = 'X';
        uint8_t req[UR_REQUEST], tkt[UR_TICKET], nonce[4] = { 9, 9, 9, 9 };
        UrRoomCorePlatform pl = sim_plat(&s);
        assert(uc_begin(&s.clients[2], bad_cfg, nonce, 1000, req) == 1);
        const uint8_t ap_ip[4] = { 192, 168, 4, 1 };
        assert(ur_core_open(&s.room, &pl, req, ap_ip, 43810u, tkt) != 0 && tkt[5] == 4u);

        /* A one-sample console cannot enter a redundant room */
        memcpy(bad_cfg, cfg, UR_CONFIG);
        bad_cfg[18] = 2u;
        uc_reset(&s.clients[2]);
        tkt[5] = 0;
        assert(uc_begin(&s.clients[2], bad_cfg, nonce, 1000, req) == 1);
        assert(ur_core_open(&s.room, &pl, req, ap_ip, 43810u, tkt) != 0 && tkt[5] == 4u);

        sim_join(&s, 1, cfg);
        /* Room full rejected */
        assert(uc_begin(&s.clients[3], cfg, nonce, 1000, req) == 1);
        assert(ur_core_open(&s.room, &pl, req, ap_ip, 43810u, tkt) != 0 && tkt[5] == 4u);

        uint8_t p0[8] = { 0xAB, 0xCD };
        sim_send_from_client(&s, 0, UR_INPUT, 0, 1u, p0, 0);
        sim_drain_to_clients(&s);
        assert(s.frames_rx[1] >= 1u);

        /* Advance clock past idle timeout -> room ends & cleans up */
        s.now_us += 20000000ULL;
        ur_core_tick(&s.room, &pl);
        assert(s.room.ended == 1u);
        s.now_us += 3000000ULL;
        ur_core_tick(&s.room, &pl);
        assert(s.room.used == 0u);
    }

    /* 5. Deterministic SoftAP SSID/PSK derivation & compact scan formatting */
    {
        uint8_t c1[UR_CONFIG] = "TESTGAME01234567"; c1[16] = 1; c1[17] = 4; c1[18] = 2;
        uint8_t c2[UR_CONFIG] = "OTHERGM201234567"; c2[16] = 1; c2[17] = 4; c2[18] = 2;
        char ssid1a[16], ssid1b[16], ssid1s3[16], ssid2[16];
        char psk1[17], psk1s3[17], psk2[17], line[24];
        ur_core_derive_ssid(c1, 0, ssid1a);
        ur_core_derive_ssid(c1, 0, ssid1b);
        ur_core_derive_ssid(c1, 3, ssid1s3);
        ur_core_derive_ssid(c2, 0, ssid2);
        assert(strcmp(ssid1a, ssid1b) == 0);
        assert(strncmp(ssid1a, "UZN-", 4) == 0 && strlen(ssid1a) == 14 && ssid1a[13] == '0');
        assert(ssid1s3[13] == '3' && strcmp(ssid1a, ssid1s3) != 0);
        assert(strcmp(ssid1a, ssid2) != 0);
        ur_core_derive_psk(c1, 0, psk1);
        ur_core_derive_psk(c1, 3, psk1s3);
        ur_core_derive_psk(c2, 0, psk2);
        assert(strlen(psk1) == 16 && strcmp(psk1, psk1s3) != 0 && strcmp(psk1, psk2) != 0);
        size_t ln = ur_core_format_scan_line(3, -54, line);
        assert(ln == strlen("+UNROOM:3,-54\r\n") && strcmp(line, "+UNROOM:3,-54\r\n") == 0);
    }

    printf("test_room_core: all 5 suites passed\n");
    return 0;
}
