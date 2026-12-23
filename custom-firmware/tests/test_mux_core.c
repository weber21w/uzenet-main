#include "un_mux_core.h"
#include <assert.h>
#include <openssl/hmac.h>
#include <stdio.h>
#include <string.h>

/* Platform ur_mac() backed by OpenSSL for host tests */
int ur_mac(const uint8_t key[32], uint8_t domain, const uint8_t *body,
           size_t n, uint8_t tag[16]) {
    uint8_t msg[1 + UMX_MAX_PACKET];
    uint8_t full[32];
    unsigned int fl = 0;
    if (n > UMX_MAX_PACKET) return 0;
    msg[0] = domain;
    if (n) memcpy(msg + 1, body, n);
    if (!HMAC(EVP_sha256(), key, 32, msg, n + 1, full, &fl) || fl != 32) return 0;
    memcpy(tag, full, 16);
    return 1;
}

typedef struct {
    umx_ctx_t *peer;
    int        drop_next;
    uint32_t   now_ms;
    uint32_t   rx_data_count;
    uint32_t   rx_unrel_count;
    uint8_t    last_data[UMX_MAX_PAYLOAD];
    uint16_t   last_data_len;
    uint8_t    last_stream;
    uint8_t    saved_wire[UMX_MAX_PACKET];
    uint16_t   saved_len;
    uint32_t   retrans_count;
} endpoint_t;

static void net_send(void *u, const uint8_t *wire, uint16_t len) {
    endpoint_t *ep = (endpoint_t *)u;
    memcpy(ep->saved_wire, wire, len);
    ep->saved_len = len;
    if (ep->drop_next) { ep->drop_next = 0; return; }
    (void)umx_rx(ep->peer, wire, len, ep->now_ms);
}

static void on_evt(void *u, const umx_pkt_t *pkt) {
    endpoint_t *ep = (endpoint_t *)u;
    if (pkt->type == UMX_DATA) {
        ep->last_stream = pkt->stream_id;
        ep->last_data_len = pkt->payload_len;
        if (pkt->payload_len) memcpy(ep->last_data, pkt->payload, pkt->payload_len);
        if (pkt->flags & UMX_FLAG_UNRELIABLE) ep->rx_unrel_count++;
        else ep->rx_data_count++;
    }
}

int main(void) {
    uint8_t key[32];
    for (uint8_t i = 0; i < 32; i++) key[i] = (uint8_t)(0x40u + i);

    umx_ctx_t cli, srv;
    endpoint_t cep, sep;
    memset(&cep, 0, sizeof(cep));
    memset(&sep, 0, sizeof(sep));
    cep.peer = &srv;
    sep.peer = &cli;

    umx_init(&cli, 0xCAFEBABEu, key, 0, net_send, on_evt, &cep);
    umx_init(&srv, 0xCAFEBABEu, key, 1, net_send, on_evt, &sep);

    /* 1. HELLO / HELLO_OK handshake */
    assert(umx_send_hello(&cli, 100) == 0);
    assert(cli.connected == 1 && srv.connected == 1);

    /* 2. Open two concurrent streams: TCP relay (1) and audio (2) */
    assert(umx_open_stream(&cli, 1, UMX_SVC_TCP, "example.com:443", 15, 110) == 0);
    assert(umx_open_stream(&cli, 2, UMX_SVC_AUDIO, NULL, 0, 120) == 0);
    assert(cli.streams[1].state == UMX_ST_OPEN && srv.streams[1].state == UMX_ST_OPEN);
    assert(cli.streams[2].state == UMX_ST_OPEN && srv.streams[2].state == UMX_ST_OPEN);

    /* 3. Reliable DATA on stream 1 + unreliable AUDIO on stream 2 */
    assert(umx_send_data(&cli, 1, "GET /", 5, UMX_FLAG_ACK_REQ, 130) == 0);
    assert(sep.rx_data_count == 1 && sep.last_stream == 1 &&
           sep.last_data_len == 5 && memcmp(sep.last_data, "GET /", 5) == 0);
    assert(umx_send_data(&srv, 2, "PCM!", 4, UMX_FLAG_UNRELIABLE, 135) == 0);
    assert(cep.rx_unrel_count == 1 && cep.last_stream == 2 &&
           memcmp(cep.last_data, "PCM!", 4) == 0);

    /* 4. Drop packet + retransmit on umx_tick() */
    cep.drop_next = 1;
    assert(umx_send_data(&cli, 1, "RETRY", 5, UMX_FLAG_ACK_REQ, 200) == 0);
    assert(sep.rx_data_count == 1); /* dropped */
    assert(umx_tick(&cli, 300) == 0); /* not yet expired */
    cep.now_ms = 450;
    assert(umx_tick(&cli, 450) == 1); /* retransmitted and delivered */
    assert(sep.rx_data_count == 2 && memcmp(sep.last_data, "RETRY", 5) == 0);

    /* 5. Replay, tamper, and wrong-domain/reflection rejection */
    uint8_t saved[UMX_MAX_PACKET];
    uint16_t slen = cep.saved_len;
    memcpy(saved, cep.saved_wire, slen);
    assert(umx_rx(&srv, saved, slen, 500) == UMX_RX_DUP);      /* replay */
    assert(umx_rx(&cli, saved, slen, 500) == UMX_RX_ERR_MAC);  /* reflection (wrong domain) */
    saved[UMX_HDR_SIZE] ^= 0xFFu;
    assert(umx_rx(&srv, saved, slen, 500) == UMX_RX_ERR_MAC);  /* tamper */

    /* 6. Flow-control credit exhaustion & replenishment */
    cli.streams[1].tx_credits = 1;
    assert(umx_send_data(&cli, 1, "A", 1, 0, 600) == 0);
    assert(umx_send_data(&cli, 1, "B", 1, 0, 601) == -2); /* blocked until ACK grants credit */
    assert(umx_send_ack(&srv, 1, 2) == 0);
    assert(cli.streams[1].tx_credits == 2);
    assert(umx_send_data(&cli, 1, "B", 1, UMX_FLAG_ACK_REQ, 602) == 0);

    /* 7. Close & reset streams */
    assert(umx_close_stream(&cli, 1, 700) == 0);
    assert(srv.streams[1].state == UMX_ST_CLOSED);
    assert(umx_reset_stream(&srv, 2, UMX_ERR_TIMEOUT) == 0);
    assert(cli.streams[2].state == UMX_ST_CLOSED);

    /* 8. Gap preservation (later packet must NOT retire earlier dropped reliable packet)
     *    + duplicate retransmit ACK recovery + max-retry slot release */
    {
        umx_ctx_t c2, s2;
        endpoint_t ce2, se2;
        memset(&ce2, 0, sizeof(ce2));
        memset(&se2, 0, sizeof(se2));
        ce2.peer = &s2;
        se2.peer = &c2;
        umx_init(&c2, 0x11223344u, key, 0, net_send, on_evt, &ce2);
        umx_init(&s2, 0x11223344u, key, 1, net_send, on_evt, &se2);
        assert(umx_send_hello(&c2, 100) == 0);
        assert(umx_open_stream(&c2, 1, UMX_SVC_RPC, NULL, 0, 110) == 0);

        /* Drop pkt P1, deliver pkt P2: P1 must stay queued until retransmitted! */
        ce2.drop_next = 1;
        assert(umx_send_data(&c2, 1, "P1", 2, UMX_FLAG_ACK_REQ, 200) == 0);
        assert(umx_send_data(&c2, 1, "P2", 2, UMX_FLAG_ACK_REQ, 210) == 0);
        assert(se2.rx_data_count == 1); /* only P2 arrived so far */
        /* P1 must still be in c2.txq (not prematurely retired by P2's ACK) */
        int still_queued = 0;
        for (unsigned i = 0; i < UMX_TX_SLOTS; i++) if (c2.txq[i].in_use) still_queued++;
        assert(still_queued >= 1);
        assert(umx_tick(&c2, 450) >= 1); /* retransmits P1 -> arrives -> both retired */
        assert(se2.rx_data_count == 2);

        /* Drop ACK for P3: retransmit of P3 hits UMX_RX_DUP and triggers ACK recovery */
        se2.drop_next = 1;
        assert(umx_send_data(&c2, 1, "P3", 2, UMX_FLAG_ACK_REQ, 600) == 0);
        assert(se2.rx_data_count == 3);
        int q_before = 0;
        for (unsigned i = 0; i < UMX_TX_SLOTS; i++) if (c2.txq[i].in_use) q_before++;
        assert(q_before >= 1);
        assert(umx_tick(&c2, 900) >= 1);
        int q_after = 0;
        for (unsigned i = 0; i < UMX_TX_SLOTS; i++) if (c2.txq[i].in_use) q_after++;
        assert(q_after == 0);

        /* Exhausting retries frees the slot instead of wedging umx_tick forever */
        uint32_t t = 1000;
        ce2.drop_next = 1;
        assert(umx_send_data(&c2, 1, "DEAD", 4, UMX_FLAG_ACK_REQ, t) == 0);
        int expired = 0;
        for (unsigned r = 0; r <= UMX_MAX_RETRIES + 1u; r++) {
            t += UMX_RETRY_MS + 10;
            ce2.drop_next = 1;
            if (umx_tick(&c2, t) < 0) { expired = 1; break; }
        }
        assert(expired == 1);
        assert(umx_tick(&c2, t + UMX_RETRY_MS + 10) == 0); /* slot freed, not stuck */
    }

    printf("test_mux_core: all 8 suites passed (sizeof(umx_ctx_t)=%zu B)\n", sizeof(umx_ctx_t));
    return 0;
}
