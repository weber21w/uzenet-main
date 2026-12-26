/*
 * prion_net.c - UMX1 lockstep 2P matchmaking & input sync over COPROC_CMD_UMX_IO.
 */
#include "prion_net.h"
#include "coproc_link.h"
#include "uzeprion_config.h"

/* UzeNet Emunet protocol opcodes (matches uzenet-emunet/emunet_server.py) */
#define EN_C_HELLO       0x01u
#define EN_C_LIST_ROOMS  0x20u
#define EN_C_CREATE_ROOM 0x21u
#define EN_C_JOIN_ROOM   0x22u
#define EN_C_LEAVE_ROOM  0x23u
#define EN_C_ROM_STATUS  0x24u
#define EN_C_INPUT       0x30u

#define EN_S_HELLO_OK    0x81u
#define EN_S_ROOM_LIST   0xA0u
#define EN_S_ROOM_JOINED 0xA1u
#define EN_S_PEER_LEFT   0xA3u
#define EN_S_MATCH_START 0xA6u
#define EN_S_STEP_INPUTS 0xB0u

#define UMX_FLAG_UNREL   0x01u

PrionNetState g_net;
static uint8_t g_rx[96];

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint8_t net_send(const void *data, uint16_t len) {
    coproc_rsp_umx_io_t rsp;
    return coproc_link_umx_io(COPROC_UMX_OP_SEND, 0u, UMX_FLAG_UNREL,
                              data, len, &rsp, 0, 0, 0);
}

static uint8_t net_poll(coproc_rsp_umx_io_t *rsp, uint16_t *len) {
    if (!coproc_link_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, 0, 0u,
                            rsp, g_rx, sizeof(g_rx), len)) return 0u;
    return (rsp->status == 0u) ? 1u : 0u;
}

void prion_net_leave(void) {
    if (g_net.connected && g_net.state != NET_OFF) {
        uint8_t b = EN_C_LEAVE_ROOM;
        (void)net_send(&b, 1u);
    }
    g_net.state = NET_OFF;
    g_net.room_id = 0u;
    g_net.step = 0u;
}

uint8_t prion_net_connect(void) {
    if (g_net.connected) return 1u;
    if (!g_coproc_info.has_umx) return 0u;

    coproc_umx_start_t st;
    st.session_id = EMUNET_SID;
    st.port       = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1;
    st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
    for (uint8_t i = 0; i < 32u; i++) st.key[i] = (uint8_t)((0x45u + (uint16_t)i * 7u) & 0xFFu);

    coproc_rsp_umx_io_t rsp;
    if (!coproc_link_umx_io(COPROC_UMX_OP_START, 0u, 0u, &st, sizeof(st), &rsp, 0, 0, 0)) return 0u;

    uint8_t conn = rsp.connected;
    for (uint8_t t = 0; t < 120u && !conn; t++) {
        uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.connected) conn = 1u;
    }
    if (!conn) return 0u;

    if (!coproc_link_umx_io(COPROC_UMX_OP_OPEN, 0u, UMX_SVC_EMUNET, 0, 0u, &rsp, 0, 0, 0)) return 0u;
    uint8_t opened = 0u;
    for (uint8_t t = 0; t < 100u && !opened; t++) {
        uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.ev_type == 0x82u) opened = 1u;
    }
    if (!opened) return 0u;

    /* HELLO "prion" */
    uint8_t hello[7] = { EN_C_HELLO, 5u, 'p', 'r', 'i', 'o', 'n' };
    (void)net_send(hello, sizeof(hello));
    for (uint8_t t = 0; t < 80u; t++) {
        uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.ev_type == 0x03u && dl >= 3u && g_rx[0] == EN_S_HELLO_OK) {
            g_net.connected = 1u;
            return 1u;
        }
    }
    return 0u;
}

uint8_t prion_net_matchmake(uint8_t want_mode) {
    if (!prion_net_connect()) return 0u;
    g_net.mode = want_mode;
    g_net.step = 0u;
    g_net.last_p1 = 0u;
    g_net.last_p2 = 0u;

    /* 1. Check for an open 1-player room with matching mode (stored in rom_size = mode) */
    uint8_t req = EN_C_LIST_ROOMS;
    (void)net_send(&req, 1u);
    uint8_t join_id = 0u;
    for (uint8_t t = 0; t < 50u; t++) {
        coproc_rsp_umx_io_t rsp; uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.ev_type == 0x03u && dl >= 2u && g_rx[0] == EN_S_ROOM_LIST) {
            uint8_t cnt = g_rx[1];
            uint16_t pos = 2u;
            for (uint8_t i = 0; i < cnt && pos + 22u <= dl; i++, pos += 22u) {
                uint8_t rid = g_rx[pos];
                uint8_t pls = g_rx[pos + 1u];
                uint32_t rmode = rd_le32(g_rx + pos + 2u);
                if (pls == 1u && rmode == (uint32_t)want_mode) {
                    join_id = rid;
                    break;
                }
            }
            break;
        }
    }

    if (join_id != 0u) {
        uint8_t j[2] = { EN_C_JOIN_ROOM, join_id };
        (void)net_send(j, 2u);
        g_net.state = NET_JOINING;
    } else {
        /* Create new room: [0x21][mode:u32le][crc=1:u32le][name:12B] */
        uint8_t cr[21];
        cr[0] = EN_C_CREATE_ROOM;
        cr[1] = want_mode; cr[2] = 0; cr[3] = 0; cr[4] = 0;
        cr[5] = 1u; cr[6] = 0; cr[7] = 0; cr[8] = 0;
        const char *nm = (want_mode == 2u) ? "PRION VS    " : "PRION COOP  ";
        for (uint8_t i = 0; i < 12u; i++) cr[9u + i] = (uint8_t)nm[i];
        (void)net_send(cr, sizeof(cr));
        g_net.state = NET_HOSTING;
    }

    /* Wait for ROOM_JOINED, then immediately declare ROM_READY (1) */
    for (uint8_t t = 0; t < 60u; t++) {
        coproc_rsp_umx_io_t rsp; uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.ev_type == 0x03u && dl >= 4u) {
            if (g_rx[0] == EN_S_ROOM_JOINED && g_rx[1] == 0u) {
                g_net.room_id = g_rx[2];
                g_net.seat    = g_rx[3];
                uint8_t rdy[2] = { EN_C_ROM_STATUS, 1u };
                (void)net_send(rdy, 2u);
                return 1u;
            }
        }
    }
    g_net.state = NET_OFF;
    return 0u;
}

uint8_t prion_net_poll_lobby(void) {
    coproc_rsp_umx_io_t rsp; uint16_t dl = 0;
    for (uint8_t i = 0; i < 4u; i++) {
        if (!net_poll(&rsp, &dl) || !rsp.ev_type) break;
        if (rsp.ev_type == 0x03u && dl >= 6u && g_rx[0] == EN_S_MATCH_START) {
            g_net.seat  = g_rx[1];
            g_net.seed  = rd_le32(g_rx + 2u);
            g_net.step  = 0u;
            g_net.state = NET_PLAYING;
            return 1u;
        }
    }
    return 0u;
}

uint8_t prion_net_exchange_input(uint16_t local_in, uint16_t *out_p1, uint16_t *out_p2) {
    uint8_t pkt[5];
    pkt[0] = EN_C_INPUT;
    pkt[1] = (uint8_t)(g_net.step & 0xFFu);
    pkt[2] = (uint8_t)(g_net.step >> 8);
    pkt[3] = (uint8_t)(local_in & 0xFFu);
    pkt[4] = (uint8_t)(local_in >> 8);
    (void)net_send(pkt, sizeof(pkt));

    for (uint8_t tries = 0; tries < 10u; tries++) {
        coproc_rsp_umx_io_t rsp; uint16_t dl = 0;
        if (!net_poll(&rsp, &dl) || !rsp.ev_type) continue;
        if (rsp.ev_type == 0x03u && dl >= 7u && g_rx[0] == EN_S_STEP_INPUTS) {
            uint16_t st = rd_le16(g_rx + 1u);
            if (st >= g_net.step) {
                g_net.last_p1 = rd_le16(g_rx + 3u);
                g_net.last_p2 = rd_le16(g_rx + 5u);
                g_net.step = (uint16_t)(st + 1u);
                *out_p1 = g_net.last_p1;
                *out_p2 = g_net.last_p2;
                return 1u;
            }
        } else if (rsp.ev_type == 0x03u && dl >= 1u && g_rx[0] == EN_S_PEER_LEFT) {
            g_net.state = NET_OFF;
            break;
        }
    }
    *out_p1 = g_net.last_p1;
    *out_p2 = g_net.last_p2;
    return 0u;
}
