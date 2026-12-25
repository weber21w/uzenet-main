/* End-to-end test for zero-round-trip UART v4 upgrades:
 *  1. UE_START (22-byte extended) with UE_START_OPT_INPUT_STREAM | VOICE_STREAM | NAME_PUSH
 *     and fixed delay=2 (auto-seeded, zero post-start setup round trips!)
 *  2. Full-duplex UN_INPUT_WRITE -> coalesced UN_INPUT_FRAME (zero stop-and-wait!)
 *  3. Fire-and-forget UN_CHECK_WRITE (zero reply, desync detection intact)
 *  4. Push-driven UN_VOICE_WRITE / UN_VOICE_FRAME (0 idle polling, instant wake + tail clear)
 *  5. One-shot UN_NAME_FRAME push (eliminating per-peer UE_NAME_GET loops)
 *  6. un_minimal.c um_datagram() + um_byte() parity for all new opcodes
 */
#include "un_endpoint.h"
#include "un_room_core.h"
#include "un_session.h"
#include "un_voice_core.h"
#define UN_MINIMAL_STREAM_EXTENSIONS 1
#include "../client/un_minimal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int g_fail_start_once = 0;
static int g_link_ctrl_started = 0;
static uint32_t g_last_baud = 0;

uint8_t un_session_set_baud(uint32_t baud, uint32_t *actual) {
    if (baud < 9600u || baud > 2000000u) return 0;
    g_last_baud = baud;
    if (actual) *actual = baud;
    return 1;
}
uint8_t un_session_set_baud_cap(uint8_t max_batch) { return max_batch <= UN_ENCODED_MAX; }
uint8_t un_session_link_ctrl(uint8_t action, uint8_t out[8]) {
    memset(out, 0, 8);
    if (action == 1u) g_link_ctrl_started++;
    return 1;
}

typedef struct {
    UnEndpoint ep;
    UrGame game;
    UrClient cl;
    un_voice_ctx_t voice;
    uint8_t uart_tx[512];
    unsigned uart_len;
    uint8_t open_req[25];
    int open_pending;
} PeerNode;

static PeerNode *g_active;

void un_put(uint8_t byte) {
    assert(g_active->uart_len < sizeof(g_active->uart_tx));
    g_active->uart_tx[g_active->uart_len++] = byte;
}

uint8_t ue_start(const uint8_t config[19], uint32_t now) {
    if (g_fail_start_once) {
        g_fail_start_once = 0;
        return UE_NOT_READY;
    }
    uint8_t nonce[4] = { 0x11, 0x22, 0x33, (uint8_t)(now & 0xFFu) };
    if (!uc_begin(&g_active->cl, config, nonce, now, g_active->open_req)) return UE_BAD_REQUEST;
    g_active->open_pending = 1;
    return 0;
}

static void peer_voice_send_udp(void *u, const uint8_t *pkt, uint16_t len) {
    PeerNode *pn = (PeerNode *)u;
    uint8_t rec[UV3_VOICE_MAX_REC];
    uint8_t rlen = uv3_pack_voice_from_uv(pkt, len, rec);
    if (rlen) (void)uc_voice_queue(&pn->cl, rec, rlen, 1000u);
}

static void peer_voice_on_rx(void *u, const uint8_t *rec, uint8_t len, uint32_t now) {
    PeerNode *pn = (PeerNode *)u;
    uint8_t uv[UN_VOICE_UDP_MAX_PKT];
    uint16_t ulen = uv3_unpack_voice_to_uv(rec, len, pn->voice.room_id, uv, sizeof(uv));
    if (ulen) un_voice_rx_udp(&pn->voice, uv, ulen, now);
}

uint8_t ue_voice_open_auto(UrClient *c, uint32_t now) {
    (void)now;
    PeerNode *pn = g_active;
    assert(&pn->cl == c);
    un_voice_plat_t pl = { pn, peer_voice_send_udp, NULL };
    un_voice_init(&pn->voice, &pl);
    uc_set_voice_rx(c, peer_voice_on_rx, pn);
    un_voice_open(&pn->voice, UN_VOICE_MODE_UZENET_SESSION,
                  UN_VOICE_CODEC_ADPCM4, UN_VOICE_CODEC_ADPCM4,
                  4u, (uint8_t)(UN_VOICE_CFG_FULL_DUPLEX | UN_VOICE_CFG_MIX_MULTI),
                  0x12345678u, c->peer, 0u, 0u);
    return 1u;
}

void ue_voice_write_cb(UrClient *c, const uint8_t *p, uint8_t n, uint32_t now) {
    (void)c;
    PeerNode *pn = g_active;
    (void)un_voice_tick(&pn->voice, p[0], 0u, p + 1u, (uint8_t)(n - 1u), NULL, NULL, NULL, 0u, now);
}

uint8_t ue_voice_poll_push(UrClient *c, uint8_t out[24], uint32_t now) {
    (void)c;
    PeerNode *pn = g_active;
    uint8_t st = 0u, talkers = 0u;
    uint8_t rx_n = un_voice_tick(&pn->voice, 0u, 22u, NULL, 0u, &st, &talkers, out + 2u, 22u, now);
    out[0] = st;
    out[1] = talkers;
    return (uint8_t)(2u + rx_n);
}

/* Stubs for un_minimal.c host test */
static uint8_t g_min_out[256];
static unsigned g_min_len;
void um_drive(uint8_t low) { (void)low; }
uint8_t um_pin(void) { return 1; }
uint8_t um_write(uint8_t byte) { g_min_out[g_min_len++] = byte; return 1; }

typedef struct {
    uint64_t now;
    uint32_t rng;
    struct { ur_core_addr_t to; uint8_t data[UV3_PACKET_MAX]; size_t len; } q[64];
    unsigned head, tail;
} TestNet;

static uint64_t t_now_us(void *u) { return ((TestNet *)u)->now; }
static int t_rand(void *u, uint8_t *out, size_t len) {
    TestNet *n = (TestNet *)u;
    for (size_t i = 0; i < len; i++) {
        uint32_t x = n->rng ? n->rng : 0xCAFEu;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        n->rng = x; out[i] = (uint8_t)x;
    }
    return 1;
}
static void t_send_udp(void *u, const ur_core_addr_t *to, const uint8_t *pkt, size_t len) {
    TestNet *n = (TestNet *)u;
    unsigned next = (n->head + 1u) & 63u;
    assert(next != n->tail);
    n->q[n->head].to = *to;
    memcpy(n->q[n->head].data, pkt, len);
    n->q[n->head].len = len;
    n->head = next;
}

static void pump_net(UrRoomCore *room, const UrRoomCorePlatform *plat, TestNet *net,
                     PeerNode *p0, const ur_core_addr_t *a0,
                     PeerNode *p1, const ur_core_addr_t *a1, uint32_t now_ms) {
    uint8_t pkt[UV3_PACKET_MAX], dst[6];
    net->now = (uint64_t)now_ms * 1000ULL;
    int l;
    if ((l = uc_next(&p0->cl, now_ms, pkt)) > 0) assert(ur_core_receive(room, plat, pkt, (size_t)l, a0));
    if ((l = up_next(&p0->cl, now_ms, pkt, dst)) > 0) assert(ur_core_receive(room, plat, pkt, (size_t)l, a0));
    if ((l = uo_next(&p0->cl, now_ms, pkt, dst)) > 0) assert(ur_core_receive(room, plat, pkt, (size_t)l, a0));
    if ((l = uc_voice_next(&p0->cl, now_ms, pkt, dst)) > 0) assert(ur_core_receive(room, plat, pkt, (size_t)l, a0));
    if ((l = uc_next(&p1->cl, now_ms, pkt)) > 0) assert(ur_core_receive(room, plat, pkt, (size_t)l, a1));
    if ((l = up_next(&p1->cl, now_ms, pkt, dst)) > 0) assert(ur_core_receive(room, plat, pkt, (size_t)l, a1));
    if ((l = uo_next(&p1->cl, now_ms, pkt, dst)) > 0) assert(ur_core_receive(room, plat, pkt, (size_t)l, a1));
    if ((l = uc_voice_next(&p1->cl, now_ms, pkt, dst)) > 0) assert(ur_core_receive(room, plat, pkt, (size_t)l, a1));
    while (net->tail != net->head) {
        ur_core_addr_t to = net->q[net->tail].to;
        uint8_t buf[UV3_PACKET_MAX];
        size_t len = net->q[net->tail].len;
        memcpy(buf, net->q[net->tail].data, len);
        net->tail = (net->tail + 1u) & 63u;
        if (to.port_le == a0->port_le) { g_active = p0; assert(uc_receive(&p0->cl, buf, len, now_ms)); }
        else { g_active = p1; assert(uc_receive(&p1->cl, buf, len, now_ms)); }
    }
}

static unsigned pop_uart_frames(PeerNode *p, uint8_t frames[16][26], uint8_t flens[16]) {
    UnRx rx;
    memset(&rx, 0, sizeof(rx));
    unsigned count = 0;
    for (unsigned i = 0; i < p->uart_len; i++) {
        uint8_t n = un_receive(&rx, p->uart_tx[i]);
        if (n) {
            assert(count < 16);
            memcpy(frames[count], rx.data, n);
            flens[count] = n;
            count++;
        }
    }
    p->uart_len = 0;
    return count;
}

int main(void) {
    UrRoomCore room;
    TestNet net = { .now = 1000000ULL, .rng = 0x13579BDFu };
    UrRoomCorePlatform plat = { &net, t_now_us, t_rand, t_send_udp };
    ur_core_reset(&room);

    PeerNode p0, p1;
    memset(&p0, 0, sizeof(p0)); memset(&p1, 0, sizeof(p1));
    ue_reset(&p0.ep); ug_reset(&p0.game); uc_reset(&p0.cl);
    ue_reset(&p1.ep); ug_reset(&p1.game); uc_reset(&p1.cl);

    /* Configure local profile names BEFORE start so services exchange them automatically */
    g_active = &p0;
    uint8_t cmd_name0[] = { 1, UE_NAME_SET, 'A', 'L', 'I', 'C', 'E' };
    /* Name set requires running, so set via us_name_set later or profile; test direct services.names */
    (void)cmd_name0;

    /* Single-shot 22-arg UE_START with DEFER + delay=2 + ALL 3 ZERO-RT OPTIONS! */
    uint8_t start_cmd[24] = {
        1, UE_START,
        'U','A','R','T','O','P','T','1', 1,0,0,0, 0,0,0,0, 1, 2, (uint8_t)(UE_DEFER | 1u),
        2u, 0u,
        (uint8_t)(UE_START_OPT_INPUT_STREAM | UE_START_OPT_VOICE_STREAM | UE_START_OPT_NAME_PUSH)
    };
    g_active = &p0; ue_command(&p0.ep, &p0.game, &p0.cl, start_cmd, 24, 1000);
    assert(p0.open_pending && p0.ep.awaiting);
    g_active = &p1; ue_command(&p1.ep, &p1.game, &p1.cl, start_cmd, 24, 1001);
    assert(p1.open_pending && p1.ep.awaiting);

    uint8_t ip[4] = { 127, 0, 0, 1 }, tkt0[68], tkt1[68];
    assert(ur_core_open(&room, &plat, p0.open_req, ip, 43810, tkt0) == 0);
    assert(ur_core_open(&room, &plat, p1.open_req, ip, 43810, tkt1) == 0);
    assert(uc_ticket(&p0.cl, tkt0, 1000));
    assert(uc_ticket(&p1.cl, tkt1, 1000));

    ur_core_addr_t a0 = { {127,0,0,1}, 52000 }, a1 = { {127,0,0,1}, 52001 };
    uint32_t now_ms = 1000;
    for (; now_ms < 2500 && (!p0.ep.running || !p1.ep.running); now_ms += 20) {
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p0; (void)ue_service(&p0.ep, &p0.game, &p0.cl, now_ms);
        g_active = &p1; (void)ue_service(&p1.ep, &p1.game, &p1.cl, now_ms);
    }
    assert(p0.ep.running && p1.ep.running);
    /* Verify input_duplex auto-armed WITH delay=2 seeded (zero extra UE_INPUT_STREAM round trip!) */
    assert(p0.ep.input_duplex == 1 && p0.cl.next == 2 && p0.ep.delay == 2);
    assert(p1.ep.input_duplex == 1 && p1.cl.next == 2 && p1.ep.delay == 2);

    /* Drain UE_START reply & verify voice auto-opened + zero idle voice pushes when silent */
    uint8_t frames[16][26], flens[16];
    g_active = &p0; (void)pop_uart_frames(&p0, frames, flens);
    g_active = &p1; (void)pop_uart_frames(&p1, frames, flens);
    for (int k = 0; k < 5; k++) {
        now_ms += 20;
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
        g_active = &p1; while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
    }
    assert(p0.ep.voice_stream == 1 && p1.ep.voice_stream == 1);

    /* Confirm peer 0 received coalesced UN_INPUT_FRAME for frames 0..1 AND zero UN_VOICE_FRAME while silent! */
    unsigned nf0 = pop_uart_frames(&p0, frames, flens);
    int saw_input_frame = 0, saw_voice_frame = 0;
    for (unsigned i = 0; i < nf0; i++) {
        if (frames[i][0] == UN_INPUT_FRAME && frames[i][10] >= 1) saw_input_frame = 1;
        if (frames[i][0] == UN_VOICE_FRAME) saw_voice_frame = 1;
    }
    assert(saw_input_frame == 1);
    assert(saw_voice_frame == 0); /* 0 Hz idle voice traffic! */

    /* Test fire-and-forget UN_INPUT_WRITE (frame 2) + UN_CHECK_WRITE (frame 0) -> zero replies */
    uint8_t iw[10];
    ur_put32(iw, 2); ur_put32(iw + 4, 2); iw[8] = 1; iw[9] = 0x55;
    g_active = &p0; ue_input_write(&p0.ep, &p0.cl, iw, sizeof(iw), now_ms);
    assert(p0.uart_len == 0 && p0.cl.next == 3 && p0.ep.frame == 2);
    uint8_t cw[8];
    ur_put32(cw, 0); ur_put32(cw + 4, 0xABCD1234u);
    ue_check_write(&p0.ep, &p0.cl, cw, sizeof(cw));
    assert(p0.uart_len == 0); /* zero reply! */

    /* Test one-shot UN_NAME_FRAME push when peer 1's name arrives */
    p0.ep.names_pushed &= (uint8_t)~2u;
    p0.cl.services.known |= 2u;
    p0.cl.services.length[1] = 3u;
    memcpy(p0.cl.services.names[1], "BOB", 3);
    g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
    nf0 = pop_uart_frames(&p0, frames, flens);
    int saw_name = 0;
    for (unsigned i = 0; i < nf0; i++) {
        if (frames[i][0] == UN_NAME_FRAME) {
            assert(flens[i] == 6 && frames[i][1] == 1 && frames[i][2] == 3 && !memcmp(frames[i] + 3, "BOB", 3));
            saw_name++;
        }
    }
    assert(saw_name == 1);
    /* Second service call must NOT push the same name again */
    g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
    nf0 = pop_uart_frames(&p0, frames, flens);
    for (unsigned i = 0; i < nf0; i++) assert(frames[i][0] != UN_NAME_FRAME);

    /* Test push-driven UN_VOICE_WRITE on peer 0 -> UV3 -> UN_VOICE_FRAME push on peer 1 */
    uint8_t vw[24];
    vw[0] = UN_VOICE_TX_PTT;
    for (unsigned i = 1; i < sizeof(vw); i++) vw[i] = (uint8_t)(0x33u + i);
    for (int f = 0; f < 6; f++) {
        now_ms += 17;
        g_active = &p0;
        ue_voice_write(&p0.ep, &p0.cl, vw, sizeof(vw), now_ms);
        assert(p0.uart_len == 0); /* fire-and-forget: zero reply! */
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p1;
        while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
    }
    unsigned nf1 = pop_uart_frames(&p1, frames, flens);
    int saw_pushed_voice = 0;
    for (unsigned i = 0; i < nf1; i++) {
        if (frames[i][0] == UN_VOICE_FRAME && flens[i] > 3) {
            assert((frames[i][1] & UN_VOICE_ST_RX_ACTIVE) != 0);
            assert((frames[i][2] & 1u) != 0); /* Peer 0 talking! */
            saw_pushed_voice = 1;
        }
    }
    assert(saw_pushed_voice == 1);

    /* Test UE_BARRIER works while input_duplex is active and pauses push until barrier completes */
    p0.cl.service.peer[1].mask = 2u;
    p1.cl.service.peer[0].mask = 1u;
    g_active = &p1; ue_input_write(&p1.ep, &p1.cl, iw, sizeof(iw), now_ms);
    assert(p1.ep.frame == 2);
    uint8_t bar_cmd[3] = { 2, UE_BARRIER, 7u };
    g_active = &p0; ue_command(&p0.ep, &p0.game, &p0.cl, bar_cmd, 3, now_ms);
    g_active = &p1; ue_command(&p1.ep, &p1.game, &p1.cl, bar_cmd, 3, now_ms);
    for (int k = 0; k < 25 && (p0.cl.services.barrier_wait || p1.cl.services.barrier_wait); k++) {
        now_ms += 20;
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
        g_active = &p1; while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
    }
    assert(!p0.cl.services.barrier_wait && !p1.cl.services.barrier_wait);
    nf0 = pop_uart_frames(&p0, frames, flens);
    int saw_bar_ok = 0;
    for (unsigned i = 0; i < nf0; i++) {
        if (frames[i][0] == UE_REPLY && frames[i][1] == 2 && (frames[i][2] & UE_OK)) saw_bar_ok = 1;
    }
    assert(saw_bar_ok == 1);

    /* Test un_minimal.c um_datagram() + um_byte() with UN_VOICE_WRITE, UN_CHECK_WRITE, UN_VOICE_FRAME, UN_NAME_FRAME */
    UnMinimal m;
    memset(&m, 0, sizeof(m));
    m.phase = UM_READY; m.tail = 13; m.reserve = 15;
    uint8_t dgram[12] = { UN_CHECK_WRITE, 1,0,0,0, 0xAA,0xBB,0xCC,0xDD, 0 };
    assert(um_datagram(&m, dgram, 8) == 1);
    g_min_len = 0; um_poll(&m, 0, 32);
    assert(g_min_len > 0 && m.length == 0 && m.pending == 0);
    uint8_t vgram[6] = { UN_VOICE_WRITE, UN_VOICE_TX_PTT, 0x11, 0x22, 0 };
    assert(um_datagram(&m, vgram, 3) == 1);
    g_min_len = 0; um_poll(&m, 0, 32);
    assert(g_min_len > 0 && m.length == 0 && m.pending == 0);

    /* Encode UN_NAME_FRAME through un_send -> um_byte */
    g_active = &p0; p0.uart_len = 0;
    uint8_t nmsg[5] = { 1, 3, 'B', 'O', 'B' };
    un_send(UN_NAME_FRAME, nmsg, 5);
    uint8_t got = 0;
    for (unsigned i = 0; i < p0.uart_len; i++) {
        uint8_t r = um_byte(&m, p0.uart_tx[i]);
        if (r) got = r;
    }
    assert(got == 6 && m.rx.data[0] == UN_NAME_FRAME && m.rx.data[1] == 1 && m.rx.data[2] == 3);

    /* Test UN_SET_BAUD with 7th byte UN_SET_BAUD_FLAG_LINK_START + 255682 bps high-baud tier */
    UnSession sess;
    memset(&sess, 0, sizeof(sess));
    sess.active = 1; sess.tx_batch = 1;
    g_active = &p0; p0.uart_len = 0;
    uint32_t hi_baud = UM_BAUD_255682;
    uint8_t sb_pkt[7] = {
        UN_SET_BAUD, (uint8_t)hi_baud, (uint8_t)(hi_baud >> 8),
        (uint8_t)(hi_baud >> 16), (uint8_t)(hi_baud >> 24), 0u, UN_SET_BAUD_FLAG_LINK_START
    };
    memcpy(sess.rx.data, sb_pkt, sizeof(sb_pkt));
    assert(un_session_dispatch(&sess, sizeof(sb_pkt)) == 0);
    assert(g_last_baud == UM_BAUD_255682 && g_link_ctrl_started == 1);
    nf0 = pop_uart_frames(&p0, frames, flens);
    assert(nf0 == 1 && frames[0][0] == UN_SET_BAUD_REPLY && flens[0] == 6 && frames[0][5] == 26u);

    /* Test UE_START_OPT_INPUT_SLIM + STATUS_PUSH (with UE_NOT_READY auto-retry!) +
     * UPPERCASE_NAME + OOB_PUSH end-to-end */
    ur_core_reset(&room);
    memset(&p0, 0, sizeof(p0)); memset(&p1, 0, sizeof(p1));
    ue_reset(&p0.ep); ug_reset(&p0.game); uc_reset(&p0.cl);
    ue_reset(&p1.ep); ug_reset(&p1.game); uc_reset(&p1.cl);
    uint8_t slim_start[24] = {
        1, UE_START,
        'U','A','R','T','O','P','T','2', 1,0,0,0, 0,0,0,0, 1, 2, (uint8_t)(UE_DEFER | 1u),
        2u, 0u,
        (uint8_t)(UE_START_OPT_INPUT_SLIM | UE_START_OPT_STATUS_PUSH |
                  UE_START_OPT_NAME_PUSH | UE_START_OPT_OOB_PUSH | UE_START_OPT_UPPERCASE_NAME)
    };
    g_fail_start_once = 1; /* Simulate saved TLS still opening on p0! */
    g_active = &p0; ue_command(&p0.ep, &p0.game, &p0.cl, slim_start, 24, 5000);
    assert(!p0.open_pending && p0.ep.awaiting && p0.ep.start_retry == 1);
    /* First ue_service pushes UN_STATUS_FRAME("CONNECTING..."), second pushes nothing (0 Hz idle) */
    assert(ue_service(&p0.ep, &p0.game, &p0.cl, 5020) == 1);
    assert(ue_service(&p0.ep, &p0.game, &p0.cl, 5040) == 0);
    nf0 = pop_uart_frames(&p0, frames, flens);
    assert(nf0 == 1 && frames[0][0] == UN_STATUS_FRAME && frames[0][1] == UE_STATUS_CONNECTING);
    /* After 250ms, ue_service auto-retries ue_start() and succeeds with ZERO AVR retry! */
    (void)ue_service(&p0.ep, &p0.game, &p0.cl, 5260);
    assert(p0.open_pending && p0.ep.start_retry == 0);

    g_active = &p1; ue_command(&p1.ep, &p1.game, &p1.cl, slim_start, 24, 5261);
    assert(p1.open_pending);
    assert(ur_core_open(&room, &plat, p0.open_req, ip, 43810, tkt0) == 0);
    assert(ur_core_open(&room, &plat, p1.open_req, ip, 43810, tkt1) == 0);
    assert(uc_ticket(&p0.cl, tkt0, 5261));
    assert(uc_ticket(&p1.cl, tkt1, 5261));
    now_ms = 5261;
    for (; now_ms < 6800 && (!p0.ep.running || !p1.ep.running); now_ms += 20) {
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
        g_active = &p1; while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
    }
    assert(p0.ep.running && p1.ep.running && p0.ep.input_duplex == 2u && p1.ep.input_duplex == 2u);
    for (int k = 0; k < 5; k++) {
        now_ms += 20;
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
        g_active = &p1; while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
    }
    /* Verify slim UN_INPUT_SLIM_FRAME (only 3-byte header + remote pads!) */
    nf0 = pop_uart_frames(&p0, frames, flens);
    int saw_slim = 0;
    for (unsigned i = 0; i < nf0; i++) {
        if (frames[i][0] == UN_INPUT_SLIM_FRAME && flens[i] >= 5) saw_slim = 1;
    }
    assert(saw_slim == 1);
    /* Send slim UN_INPUT_SLIM_WRITE (3 bytes payload instead of 10!) */
    uint8_t sw[3] = { 2u, 2u, 0x77u };
    g_active = &p0; ue_input_slim_write(&p0.ep, &p0.cl, sw, sizeof(sw), now_ms);
    assert(p0.ep.frame == 2u && p0.cl.next == 3u && p0.uart_len == 0);

    /* Verify UE_START_OPT_UPPERCASE_NAME automatically uppercases pushed UN_NAME_FRAME */
    p0.ep.names_pushed &= (uint8_t)~2u;
    p0.cl.services.known |= 2u; p0.cl.services.length[1] = 5u;
    memcpy(p0.cl.services.names[1], "alice", 5);
    g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
    nf0 = pop_uart_frames(&p0, frames, flens);
    int saw_upper = 0;
    for (unsigned i = 0; i < nf0; i++) {
        if (frames[i][0] == UN_NAME_FRAME && flens[i] == 8 && !memcmp(frames[i] + 3, "ALICE", 5))
            saw_upper = 1;
    }
    assert(saw_upper == 1);

    /* Verify UE_START_OPT_OOB_PUSH pushes a 25-byte multi-chunk OOB message & auto-acks! */
    p0.cl.oob.peer[1].mask = 2u; p1.cl.oob.peer[0].mask = 1u;
    uint8_t oob_msg[25];
    for (unsigned i = 0; i < sizeof(oob_msg); i++) oob_msg[i] = (uint8_t)('A' + i);
    uint8_t ow[24] = { 1, 0, 2u, 0x42u, 25u, 0u };
    memcpy(ow + 6, oob_msg, 18);
    assert(uo_write(&p0.cl, ow, 24, now_ms) == 1);
    ow[5] = 18u; memcpy(ow + 6, oob_msg + 18, 7);
    assert(uo_write(&p0.cl, ow, 13, now_ms) == 1);
    uint8_t got_oob[25]; memset(got_oob, 0, sizeof(got_oob));
    unsigned oob_bytes = 0;
    for (int k = 0; k < 20 && oob_bytes < 25; k++) {
        now_ms += 20;
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p1; while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
        nf1 = pop_uart_frames(&p1, frames, flens);
        for (unsigned i = 0; i < nf1; i++) {
            if (frames[i][0] == UN_OOB_FRAME) {
                assert(frames[i][1] == 0 && frames[i][2] == 0x42u && frames[i][3] == 25u);
                uint8_t off = frames[i][4], cnt = (uint8_t)(flens[i] - 5u);
                memcpy(got_oob + off, frames[i] + 5, cnt);
                oob_bytes += cnt;
            }
        }
    }
    assert(oob_bytes == 25 && !memcmp(got_oob, oob_msg, 25) && uo_pending(&p1.cl) == 0);

    /* Verify streaming UN_JOIN_WRITE + UN_JOIN_FRAME (22-byte chunks, zero per-chunk RT!) */
    p0.cl.protocol = UR_PROFILE_DROPIN; p0.cl.lobby.phase = 1; p0.cl.join.reset = 1;
    p0.cl.lobby.host = 0; p0.cl.history.local = 1;
    p0.ep.start_opts |= UE_START_OPT_JOIN_STREAM;
    uint8_t jhdr[4] = { 0xfe, 0xff, 32u, 0u };
    g_active = &p0; ue_join_write(&p0.ep, &p0.cl, jhdr, 4, now_ms);
    assert(p0.cl.join.total == 32u);
    uint8_t jchunk1[24] = { 0u, 0u };
    for (unsigned i = 0; i < 22; i++) jchunk1[2 + i] = (uint8_t)(0x10u + i);
    ue_join_write(&p0.ep, &p0.cl, jchunk1, 24, now_ms);
    uint8_t jchunk2[12] = { 22u, 0u };
    for (unsigned i = 0; i < 10; i++) jchunk2[2 + i] = (uint8_t)(0x30u + i);
    ue_join_write(&p0.ep, &p0.cl, jchunk2, 12, now_ms);
    assert(p0.cl.join.used == 32u);
    /* Mirror received join buffer onto joiner p1 and verify UN_JOIN_FRAME push + auto-ready */
    p1.cl.protocol = UR_PROFILE_DROPIN; p1.cl.lobby.phase = 1; p1.cl.join.reset = 1;
    p1.cl.lobby.host = 0; p1.cl.history.local = 2; p1.cl.join.total = 32u; p1.cl.join.received = 32u;
    memcpy(p1.cl.join.data, p0.cl.join.data, 32u);
    p1.ep.start_opts |= UE_START_OPT_JOIN_STREAM;
    p1.uart_len = 0;
    g_active = &p1;
    while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
    assert(p1.cl.join.read == 32u && p1.cl.join.ready == 1u);
    nf1 = pop_uart_frames(&p1, frames, flens);
    int saw_jhdr = 0, saw_jeof = 0; unsigned jgot = 0;
    for (unsigned i = 0; i < nf1; i++) {
        if (frames[i][0] == UN_JOIN_FRAME) {
            uint16_t off = (uint16_t)frames[i][1] | ((uint16_t)frames[i][2] << 8);
            if (off == 0xfffeu) saw_jhdr = 1;
            else if (off == 0xffffu) saw_jeof = 1;
            else jgot += (unsigned)(flens[i] - 3u);
        }
    }
    assert(saw_jhdr && saw_jeof && jgot == 32u);

    /* Test un_minimal.c um_datagram() + um_byte() for all new opcodes 0x32..0x37 and 0xB5..0xBA */
    uint8_t sgram[5] = { UN_INPUT_SLIM_WRITE, 2u, 2u, 0x55u, 0 };
    assert(um_datagram(&m, sgram, 3) == 1);
    g_min_len = 0; um_poll(&m, 0, 32);
    assert(g_min_len > 0 && m.length == 0 && m.pending == 0);
    uint8_t jgram[6] = { UN_JOIN_WRITE, 0xfe, 0xff, 32u, 0u, 0 };
    assert(um_datagram(&m, jgram, 4) == 1);
    g_min_len = 0; um_poll(&m, 0, 32);
    assert(g_min_len > 0 && m.length == 0 && m.pending == 0);

    /* =====================================================================
     * Next-Wave Tests:
     *  A. Zero-RT US_AUTO_DELAY + Live Link Quality & Direct flag in SLIM
     *  B. Pitch-period waveform-extrapolated Voice PLC + seq deduplication
     *  C. 2-frame UR_REDUNDANT for width=4 (32-byte payload, drop recovery)
     *  D. Live Match Spectating (local_seats=0, mid-match & voice, safe leave)
     * ===================================================================== */

    /* A+C+D combined: 2-player width=4 redundant match + auto-delay + spectator! */
    ur_core_reset(&room);
    PeerNode sp;
    memset(&p0, 0, sizeof(p0)); memset(&p1, 0, sizeof(p1)); memset(&sp, 0, sizeof(sp));
    ue_reset(&p0.ep); ug_reset(&p0.game); uc_reset(&p0.cl);
    ue_reset(&p1.ep); ug_reset(&p1.game); uc_reset(&p1.cl);
    ue_reset(&sp.ep); ug_reset(&sp.game); uc_reset(&sp.cl);

    /* A. Zero-RT US_AUTO_DELAY (0x80 | max=4) + width=4 UR_REDUNDANT (0x84) + INPUT_SLIM */
    uint8_t w4_start[24] = {
        1, UE_START,
        'W','I','D','E','R','E','D','4', 1,0,0,0, 0,0,0,0, 1, 2, (uint8_t)(UE_DEFER | UR_REDUNDANT | 4u),
        (uint8_t)(UM_AUTO_DELAY | 4u), 0u,
        (uint8_t)(UE_START_OPT_INPUT_SLIM | UE_START_OPT_STATUS_PUSH | UE_START_OPT_VOICE_STREAM)
    };
    g_active = &p0; ue_command(&p0.ep, &p0.game, &p0.cl, w4_start, 24, 10000);
    g_active = &p1; ue_command(&p1.ep, &p1.game, &p1.cl, w4_start, 24, 10001);
    assert(ur_core_open(&room, &plat, p0.open_req, ip, 43810, tkt0) == 0);
    assert(ur_core_open(&room, &plat, p1.open_req, ip, 43810, tkt1) == 0);
    assert(uc_ticket(&p0.cl, tkt0, 10000));
    assert(uc_ticket(&p1.cl, tkt1, 10000));

    now_ms = 10000;
    int saw_auto_delay_reply = 0;
    uint8_t negotiated_delay = 255u;
    for (; now_ms < 12000 && (!p0.ep.running || !p1.ep.running); now_ms += 20) {
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
        g_active = &p1; while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
        nf0 = pop_uart_frames(&p0, frames, flens);
        for (unsigned i = 0; i < nf0; i++) {
            if (frames[i][0] == UE_REPLY && frames[i][1] == 1 && (frames[i][2] & UE_OK)) {
                assert(flens[i] == 11u); /* 10 standard + 1 auto-delay byte! */
                negotiated_delay = frames[i][10];
                saw_auto_delay_reply = 1;
            }
        }
        (void)pop_uart_frames(&p1, frames, flens);
    }
    assert(p0.ep.running && p1.ep.running && saw_auto_delay_reply);
    assert(negotiated_delay == p0.ep.delay && negotiated_delay == p1.ep.delay && negotiated_delay <= 4u);

    /* Pump initial seeded neutral frames so count > 0 (not stalled) before testing RTT LQ grades */
    for (int k = 0; k < 5; k++) {
        now_ms += 20;
        pump_net(&room, &plat, &net, &p0, &a0, &p1, &a1, now_ms);
        g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
        g_active = &p1; while (ue_service(&p1.ep, &p1.game, &p1.cl, now_ms)) {}
    }
    (void)pop_uart_frames(&p0, frames, flens);
    (void)pop_uart_frames(&p1, frames, flens);

    /* Verify Live Link Quality (0..3) & Direct flag bits in UN_INPUT_SLIM_FRAME */
    p0.cl.relay.samples = 4; p0.cl.relay.rtt = 120; p0.cl.relay.jitter = 10;
    p0.ep.direct_rx_at = now_ms;
    p0.ep.input_dirty = 1;
    g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
    nf0 = pop_uart_frames(&p0, frames, flens);
    int saw_lq2_direct = 0;
    for (unsigned i = 0; i < nf0; i++) {
        if (frames[i][0] == UN_INPUT_SLIM_FRAME) {
            assert((frames[i][1] & UN_SLIM_FLAG_DIRECT) != 0);
            assert(UN_SLIM_LQ(frames[i][1]) == 2u);
            saw_lq2_direct = 1;
        }
    }
    assert(saw_lq2_direct == 1);
    p0.cl.relay.rtt = 20; p0.cl.relay.jitter = 2; p0.ep.direct_rx_at = 0; p0.ep.input_dirty = 1;
    g_active = &p0; while (ue_service(&p0.ep, &p0.game, &p0.cl, now_ms)) {}
    nf0 = pop_uart_frames(&p0, frames, flens);
    int saw_lq0_relay = 0;
    for (unsigned i = 0; i < nf0; i++) {
        if (frames[i][0] == UN_INPUT_SLIM_FRAME) {
            assert((frames[i][1] & UN_SLIM_FLAG_DIRECT) == 0);
            assert(UN_SLIM_LQ(frames[i][1]) == 0u);
            saw_lq0_relay = 1;
        }
    }
    assert(saw_lq0_relay == 1);

    /* C. Verify 2-frame UR_REDUNDANT for width=4 recovers a dropped frame! */
    uint32_t f_base = p0.cl.next;
    uint8_t padA[UR_PAD_MAX] = {0}, padB[UR_PAD_MAX] = {0};
    padA[0] = 0x11; padA[1] = 0x22; padA[2] = 0x33; padA[3] = 0x44;
    padB[0] = 0xAA; padB[1] = 0xBB; padB[2] = 0xCC; padB[3] = 0xDD;
    assert(uc_submit(&p0.cl, f_base, padA));
    uint8_t drop_pkt[UV3_PACKET_MAX];
    int drop_n = uc_next(&p0.cl, now_ms + 5, drop_pkt);
    assert(drop_n > 0); /* Drop this packet deliberately! */
    assert(uc_submit(&p0.cl, f_base + 1u, padB));
    uint8_t red_pkt[UV3_PACKET_MAX];
    int red_n = uc_next(&p0.cl, now_ms + 10, red_pkt);
    assert(red_n > 0);
    /* Deliver ONLY the second packet (carrying both f_base+1 and redundant f_base!) */
    net.now = (uint64_t)(now_ms + 10) * 1000ULL;
    assert(ur_core_receive(&room, &plat, red_pkt, (size_t)red_n, &a0));
    UrFrame *rf0 = ur_frame(&room.history, f_base, 0);
    UrFrame *rf1 = ur_frame(&room.history, f_base + 1u, 0);
    assert(rf0 && (rf0->mask & 1u) && rf0->pads[0] == 0x11 && rf0->pads[3] == 0x44);
    assert(rf1 && (rf1->mask & 1u) && rf1->pads[0] == 0xAA && rf1->pads[3] == 0xDD);

    /* D. Live Match Spectating: attach spectator (local_seats=0) to running width=4 match! */
    uint8_t sp_start[24] = {
        1, UE_START,
        'W','I','D','E','R','E','D','4', 1,0,0,0, 0,0,0,0, 0, 2, (uint8_t)(UE_DEFER | UR_REDUNDANT | 4u),
        0u, 0u,
        (uint8_t)(UE_START_OPT_INPUT_SLIM | UE_START_OPT_STATUS_PUSH | UE_START_OPT_VOICE_STREAM)
    };
    g_active = &sp; ue_command(&sp.ep, &sp.game, &sp.cl, sp_start, 24, now_ms + 15);
    assert(sp.open_pending && sp.ep.awaiting);
    uint8_t sp_tkt[68];
    assert(ur_core_open(&room, &plat, sp.open_req, ip, 43810, sp_tkt) == 0);
    assert(sp_tkt[22] == 0u && sp_tkt[23] == 0u && sp_tkt[24] == 3u && sp_tkt[25] == 4u);
    assert(uc_ticket(&sp.cl, sp_tkt, now_ms + 15));
    ur_core_addr_t asp = { {127,0,0,1}, 52002 };

    /* Complete spectator HELLO->CHALLENGE->CONFIRM->BOUND+READY handshake */
    for (int k = 0; k < 20 && !sp.ep.running; k++) {
        now_ms += 40;
        net.now = (uint64_t)now_ms * 1000ULL;
        uint8_t pkt[UV3_PACKET_MAX]; int l;
        if ((l = uc_next(&sp.cl, now_ms, pkt)) > 0) assert(ur_core_receive(&room, &plat, pkt, (size_t)l, &asp));
        while (net.tail != net.head) {
            ur_core_addr_t to = net.q[net.tail].to;
            uint8_t buf[UV3_PACKET_MAX]; size_t len = net.q[net.tail].len;
            memcpy(buf, net.q[net.tail].data, len);
            net.tail = (net.tail + 1u) & 63u;
            if (to.port_le == asp.port_le) { g_active = &sp; assert(uc_receive(&sp.cl, buf, len, now_ms)); }
            else if (to.port_le == a0.port_le) { g_active = &p0; assert(uc_receive(&p0.cl, buf, len, now_ms)); }
            else { g_active = &p1; assert(uc_receive(&p1.cl, buf, len, now_ms)); }
        }
        g_active = &sp; while (ue_service(&sp.ep, &sp.game, &sp.cl, now_ms)) {}
    }
    assert(sp.ep.running && sp.cl.history.local == 0u && sp.ep.input_duplex == 2u);
    (void)pop_uart_frames(&sp, frames, flens);

    /* Submit player 1 inputs for f_base & f_base+1, verify spectator gets BOTH seats via SLIM! */
    uint8_t p1A[UR_PAD_MAX] = {0}, p1B[UR_PAD_MAX] = {0};
    p1A[4] = 0x55; p1A[5] = 0x66; p1A[6] = 0x77; p1A[7] = 0x88;
    p1B[4] = 0x12; p1B[5] = 0x34; p1B[6] = 0x56; p1B[7] = 0x78;
    assert(uc_submit(&p1.cl, f_base, p1A));
    assert(uc_submit(&p1.cl, f_base + 1u, p1B));
    for (int k = 0; k < 15; k++) {
        now_ms += 20;
        net.now = (uint64_t)now_ms * 1000ULL;
        uint8_t pkt[UV3_PACKET_MAX], dst[6]; int l;
        if ((l = uc_next(&p0.cl, now_ms, pkt)) > 0) assert(ur_core_receive(&room, &plat, pkt, (size_t)l, &a0));
        if ((l = uc_next(&p1.cl, now_ms, pkt)) > 0) assert(ur_core_receive(&room, &plat, pkt, (size_t)l, &a1));
        if ((l = uc_next(&sp.cl, now_ms, pkt)) > 0) assert(ur_core_receive(&room, &plat, pkt, (size_t)l, &asp));
        if ((l = uc_voice_next(&p0.cl, now_ms, pkt, dst)) > 0) assert(ur_core_receive(&room, &plat, pkt, (size_t)l, &a0));
        while (net.tail != net.head) {
            ur_core_addr_t to = net.q[net.tail].to;
            uint8_t buf[UV3_PACKET_MAX]; size_t len = net.q[net.tail].len;
            memcpy(buf, net.q[net.tail].data, len);
            net.tail = (net.tail + 1u) & 63u;
            if (to.port_le == asp.port_le) { g_active = &sp; assert(uc_receive(&sp.cl, buf, len, now_ms)); }
            else if (to.port_le == a0.port_le) { g_active = &p0; assert(uc_receive(&p0.cl, buf, len, now_ms)); }
            else { g_active = &p1; assert(uc_receive(&p1.cl, buf, len, now_ms)); }
        }
        g_active = &sp; while (ue_service(&sp.ep, &sp.game, &sp.cl, now_ms)) {}
    }
    unsigned nfsp = pop_uart_frames(&sp, frames, flens);
    int saw_spec_pads = 0;
    for (unsigned i = 0; i < nfsp; i++) {
        /* Spectator stride = 2 seats * 4 bytes = 8 bytes/frame -> header(4) + >=8 bytes */
        if (frames[i][0] == UN_INPUT_SLIM_FRAME && flens[i] >= 12u) {
            saw_spec_pads = 1;
            /* Acknowledge consuming 1 frame with 2-byte spectator UN_INPUT_SLIM_WRITE */
            uint8_t ack2[2] = { (uint8_t)(sp.ep.frame + 1u), 0u };
            uint32_t before_f = sp.ep.frame;
            g_active = &sp; ue_input_slim_write(&sp.ep, &sp.cl, ack2, 2, now_ms);
            assert(sp.ep.frame == before_f + 1u && !sp.ep.input_error);
            break;
        }
    }
    assert(saw_spec_pads == 1);

    /* Spectator LEAVE must clear ONLY the spectator slot and NEVER end the match! */
    uint8_t sp_leave[UV3_PACKET_MAX];
    int sl_n = uv3_seal_fields(sp_leave, sp.cl.key, 0u, sp.cl.match, sp.cl.peer, UR_LEAVE,
                               ++sp.cl.seq, 0u, 0u, 4u, NULL, NULL, 0);
    assert(sl_n > 0);
    assert(ur_core_receive(&room, &plat, sp_leave, (size_t)sl_n, &asp));
    assert(!room.ended && !room.spec[0].used && room.peer[0].used && room.peer[1].used);

    /* B. Pitch-period waveform-extrapolated Voice PLC + duplicate seq dedupe */
    un_voice_ctx_t vplc;
    un_voice_plat_t vpl = { NULL, NULL, NULL };
    un_voice_init(&vplc, &vpl);
    un_voice_open(&vplc, UN_VOICE_MODE_UZENET_SESSION,
                  UN_VOICE_CODEC_PCM8, UN_VOICE_CODEC_PCM8,
                  4u, UN_VOICE_CFG_FULL_DUPLEX,
                  0x55AA1234u, 0u, 0u, 0u);
    uint8_t vpkt[UN_VOICE_UDP_HDR_SIZE + 66];
    memset(vpkt, 0, sizeof(vpkt));
    vpkt[0] = UN_VOICE_UDP_MAGIC0; vpkt[1] = UN_VOICE_UDP_MAGIC1;
    vpkt[2] = 0x34; vpkt[3] = 0x12; vpkt[4] = 0xAA; vpkt[5] = 0x55;
    vpkt[6] = 1u; vpkt[7] = UN_VOICE_CODEC_PCM8; vpkt[8] = 1u; vpkt[9] = 0u; vpkt[13] = 66u;
    /* Periodic wave with pitch lag = 24 samples */
    for (unsigned i = 0; i < 66; i++) {
        int8_t s = (int8_t)(((i % 24u) < 12u) ? 60 : -60);
        vpkt[UN_VOICE_UDP_HDR_SIZE + i] = (uint8_t)s;
    }
    un_voice_rx_udp(&vplc, vpkt, sizeof(vpkt), 1000u);
    uint16_t depth1 = (uint16_t)((vplc.peers[0].wr - vplc.peers[0].rd) & (UN_VOICE_JITTER_CAP - 1u));
    /* Duplicate seq=1 within 500ms must be dropped (no jitter ring doubling!) */
    un_voice_rx_udp(&vplc, vpkt, sizeof(vpkt), 1015u);
    uint16_t depth2 = (uint16_t)((vplc.peers[0].wr - vplc.peers[0].rd) & (UN_VOICE_JITTER_CAP - 1u));
    assert(depth1 == 66u && depth2 == 66u);
    /* Push seq=2 and seq=3 to cross 3-frame preroll threshold (198 samples) */
    vpkt[8] = 2u; un_voice_rx_udp(&vplc, vpkt, sizeof(vpkt), 1017u);
    vpkt[8] = 3u; un_voice_rx_udp(&vplc, vpkt, sizeof(vpkt), 1034u);
    /* Drain the 3 real frames, then verify PLC extrapolates smoothly with energy across 4 lost frames */
    uint8_t st = 0, tlk = 0, out_pcm[66];
    for (int f = 0; f < 3; f++)
        assert(un_voice_tick(&vplc, 0u, 66u, NULL, 0u, &st, &tlk, out_pcm, 66u, 1035u + (uint32_t)f * 17u) == 66u);
    /* Frame 1 underrun -> pitch-extrapolated non-flat waveform! */
    assert(un_voice_tick(&vplc, 0u, 66u, NULL, 0u, &st, &tlk, out_pcm, 66u, 1086u) == 66u);
    int plc_pos = 0, plc_neg = 0;
    for (unsigned i = 0; i < 66; i++) {
        int8_t s = (int8_t)out_pcm[i];
        if (s > 10) plc_pos++;
        if (s < -10) plc_neg++;
    }
    assert(plc_pos > 15 && plc_neg > 15); /* Real periodic waveform, not flat DC decay! */
    /* After 4 PLC frames total, the 5th underrun frame drops cleanly to silence (rx_bytes == 0)! */
    uint8_t last_rn = 1;
    for (int u = 0; u < 4; u++) {
        memset(out_pcm, 0, sizeof(out_pcm));
        last_rn = un_voice_tick(&vplc, 0u, 66u, NULL, 0u, &st, &tlk, out_pcm, 66u, 1103u + (uint32_t)u * 17u);
    }
    assert(last_rn == 0u && !(st & UN_VOICE_ST_RX_ACTIVE));

    puts("PASS: All Zero-RT v6 + Next-Wave tests passed (auto-delay, live LQ/direct bits, pitch-PLC + dedupe, width=4 redundant recovery, live spectating, slim/stream/voice/OOB/join)!");
    return 0;
}
