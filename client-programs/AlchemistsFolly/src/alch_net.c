/*
 * alch_net.c - 2..8 Player UzeNet UMX1 Co-op & PvP Crucible matchmaking + lockstep sync.
 */
#include "alch_net.h"
#include "coproc_client.h"
#include "alch_config.h"
#include <avr/pgmspace.h>
#include <string.h>

#define EN_C_HELLO        0x01u
#define EN_C_LIST_ROOMS   0x20u
#define EN_C_CREATE_ROOM  0x21u
#define EN_C_JOIN_ROOM    0x22u
#define EN_C_LEAVE_ROOM   0x23u
#define EN_C_ROM_STATUS   0x24u
#define EN_C_PARTY_CHAT   0x2Au
#define EN_C_START_MATCH  0x2Cu
#define EN_C_VOICE_FRAME  0x2Du
#define EN_C_INPUT        0x30u

#define EN_S_HELLO_OK     0x81u
#define EN_S_ROOM_LIST    0xA0u
#define EN_S_ROOM_JOINED  0xA1u
#define EN_S_PEER_JOINED  0xA2u
#define EN_S_PEER_LEFT    0xA3u
#define EN_S_MATCH_START  0xA6u
#define EN_S_PARTY_CHAT   0xABu
#define EN_S_VOICE_FRAME  0xADu
#define EN_S_STEP_INPUTS  0xB0u
#define EN_S_STEP_INPUTSN 0xB1u

#define UMX_FLAG_UNREL    0x01u

AlchNetState g_net;
static uint8_t g_rx[64];

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint8_t net_send(const void *data, uint16_t len) {
    coproc_rsp_umx_io_t rsp;
    return cp_umx_io(COPROC_UMX_OP_SEND, 0u, UMX_FLAG_UNREL, data, len, &rsp, 0, 0, 0);
}

static uint8_t net_poll(coproc_rsp_umx_io_t *rsp, uint16_t *len) {
    if (!cp_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, 0, 0u, rsp, g_rx, sizeof(g_rx), len)) return 0u;
    return (rsp->status == 0u) ? 1u : 0u;
}

void alch_net_chat_push_local(uint8_t seat, const char *text) {
    memcpy(g_net.chat_log[0], g_net.chat_log[1], sizeof(g_net.chat_log[0]));
    g_net.chat_seat[0] = g_net.chat_seat[1];
    g_net.chat_seat[1] = seat & 7u;
    char *dst = g_net.chat_log[1];
    dst[0] = 'P';
    dst[1] = (char)('1' + (seat & 7u));
    dst[2] = ':';
    uint8_t j = 3u;
    while (*text && j < 23u) dst[j++] = *text++;
    dst[j] = '\0';
    g_net.chat_ttl = 180u; /* ~6 seconds @ 30 FPS */
}

void alch_net_send_chat(uint8_t preset_id, const char *text) {
    uint8_t tlen = 0u;
    while (text[tlen] && tlen < 20u) tlen++;
    if (tlen == 0u) return;
    if (g_net.connected && g_net.state != NET_OFF) {
        g_rx[0] = EN_C_PARTY_CHAT;
        g_rx[1] = preset_id;
        g_rx[2] = tlen;
        memcpy(g_rx + 3u, text, tlen);
        (void)net_send(g_rx, (uint16_t)(3u + tlen));
    } else {
        alch_net_chat_push_local(0u, text);
    }
    cp_sfx_ui_click();
}

void alch_net_cycle_voice_mode(void) {
    g_net.voice_mode = (uint8_t)((g_net.voice_mode + 1u) % 3u);
    g_net.voice_tx_reset = 1u;
    if (!g_net.voice_mic_ok && g_net.voice_mode != VOICE_MODE_MUTE) {
        g_net.voice_mic_ok = cp_mic_probe();
    }
    cp_sfx_ui_click();
}

void alch_net_service_voice(uint8_t ptt_held) {
    if (g_net.chat_ttl > 0u) g_net.chat_ttl--;
    if (g_net.voice_talk_ttl > 0u) {
        g_net.voice_talk_ttl--;
        if (g_net.voice_talk_ttl == 0u) g_net.voice_talkers = 0u;
    }
    g_net.voice_tx_active = 0u;
    if (g_net.voice_mode == VOICE_MODE_MUTE) return;
    uint8_t want_tx = (g_net.voice_mode == VOICE_MODE_OPEN || ptt_held) ? 1u : 0u;
    if (!want_tx) { g_net.voice_tx_reset = 1u; return; }
    if (!g_net.voice_mic_ok) {
        g_net.voice_mic_ok = cp_mic_probe();
        if (!g_net.voice_mic_ok) return;
    }
    uint8_t mf = 0u;
    uint8_t n = cp_mic_read(g_rx + 2u, 48u, &mf);
    if (n > 0u) {
        uint8_t fl = (uint8_t)((mf & 0x03u) | 0x04u);
        if (g_net.voice_tx_reset) { fl |= 0x01u; g_net.voice_tx_reset = 0u; }
        g_net.voice_tx_active = 1u;
        g_net.voice_talkers |= (uint8_t)(1u << (g_net.seat & 7u));
        g_net.voice_talk_ttl = 15u;
        if (g_net.connected && g_net.state != NET_OFF) {
            g_rx[0] = EN_C_VOICE_FRAME;
            g_rx[1] = fl;
            (void)net_send(g_rx, (uint16_t)(2u + n));
        }
    }
}

static uint8_t net_handle_chat_voice(uint16_t dl) {
    if (g_rx[0] == EN_S_PARTY_CHAT && dl >= 4u) {
        uint8_t seat = g_rx[1];
        uint8_t tlen = g_rx[3];
        if (tlen > 20u) tlen = 20u;
        if (dl >= (uint16_t)(4u + tlen)) {
            char buf[21];
            memcpy(buf, g_rx + 4u, tlen);
            buf[tlen] = '\0';
            alch_net_chat_push_local(seat, buf);
            cp_sfx_loot();
        }
        return 1u;
    }
    if (g_rx[0] == EN_S_VOICE_FRAME && dl >= 4u) {
        uint8_t seat = g_rx[1] & 7u;
        uint8_t fl = g_rx[2];
        uint8_t vlen = (uint8_t)(dl - 3u);
        g_net.voice_talkers |= (uint8_t)(1u << seat);
        g_net.voice_talk_ttl = 18u;
        if (g_net.voice_mode != VOICE_MODE_MUTE) {
            cp_voice_push_rx(g_rx + 3u, vlen, fl);
        }
        return 1u;
    }
    return 0u;
}

void alch_net_leave(void) {
    if (g_net.connected && g_net.state != NET_OFF) {
        uint8_t b = EN_C_LEAVE_ROOM;
        (void)net_send(&b, 1u);
    }
    g_net.state = NET_OFF;
    g_net.room_id = 0u;
    g_net.room_players = 0u;
    g_net.step = 0u;
}

uint8_t alch_net_connect(void) {
    if (g_net.connected) return 1u;
    if (!g_cp_has_umx) return 0u;

    coproc_umx_start_t st;
    st.session_id = EMUNET_SID;
    st.port       = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1;
    st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
    for (uint8_t i = 0; i < 32u; i++) st.key[i] = (uint8_t)((0x45u + (uint16_t)i * 7u) & 0xFFu);

    coproc_rsp_umx_io_t rsp;
    if (!cp_umx_io(COPROC_UMX_OP_START, 0u, 0u, &st, sizeof(st), &rsp, 0, 0, 0)) return 0u;

    uint8_t conn = rsp.connected;
    for (uint8_t t = 0; t < 120u && !conn; t++) {
        uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.connected) conn = 1u;
    }
    if (!conn) return 0u;

    if (!cp_umx_io(COPROC_UMX_OP_OPEN, 0u, UMX_SVC_EMUNET, 0, 0u, &rsp, 0, 0, 0)) return 0u;
    uint8_t opened = 0u;
    for (uint8_t t = 0; t < 100u && !opened; t++) {
        uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.ev_type == 0x82u) opened = 1u;
    }
    if (!opened) return 0u;

    uint8_t hello[8] = { EN_C_HELLO, 6u, 'a', 'l', 'c', 'h', 'e', 'm' };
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

uint8_t alch_net_matchmake(uint8_t want_mode, uint8_t max_players) {
    if (!alch_net_connect()) return 0u;
    if (max_players < 2u) max_players = 2u;
    if (max_players > MAX_PLAYERS) max_players = MAX_PLAYERS;

    g_net.mode = want_mode;
    g_net.step = 0u;
    g_net.room_players = 1u;
    g_net.num_players = 2u;
    memset(g_net.last_in, 0, sizeof(g_net.last_in));

    uint8_t req = EN_C_LIST_ROOMS;
    (void)net_send(&req, 1u);
    uint8_t join_id = 0u;
    uint8_t join_cnt = 1u;
    for (uint8_t t = 0; t < 50u; t++) {
        coproc_rsp_umx_io_t rsp; uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.ev_type == 0x03u && dl >= 2u && g_rx[0] == EN_S_ROOM_LIST) {
            uint8_t cnt = g_rx[1];
            uint16_t pos = 2u;
            for (uint8_t i = 0; i < cnt && pos + 22u <= dl; i++, pos += 22u) {
                uint8_t rid = g_rx[pos];
                uint8_t pls = g_rx[pos + 1u];
                uint32_t rmode = rd_le32(g_rx + pos + 2u);
                if (pls >= 1u && pls < MAX_PLAYERS && rmode == (uint32_t)want_mode) {
                    join_id = rid;
                    join_cnt = (uint8_t)(pls + 1u);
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
        g_net.room_players = join_cnt;
    } else {
        /* 22-byte CREATE_ROOM with optional max_players = 8 */
        uint8_t cr[22];
        cr[0] = EN_C_CREATE_ROOM;
        cr[1] = want_mode; cr[2] = 0; cr[3] = 0; cr[4] = 0;
        cr[5] = 1u; cr[6] = 0; cr[7] = 0; cr[8] = 0;
        const char *nm = (want_mode == MODE_PVP_MP) ? PSTR("ALCHEM DUEL ") : PSTR("ALCHEM COOP ");
        for (uint8_t i = 0; i < 12u; i++) cr[9u + i] = pgm_read_byte(nm + i);
        cr[21] = max_players;
        (void)net_send(cr, sizeof(cr));
        g_net.state = NET_HOSTING;
        g_net.room_players = 1u;
    }

    for (uint8_t t = 0; t < 60u; t++) {
        coproc_rsp_umx_io_t rsp; uint16_t dl = 0;
        if (net_poll(&rsp, &dl) && rsp.ev_type == 0x03u && dl >= 4u) {
            if (g_rx[0] == EN_S_ROOM_JOINED && g_rx[1] == 0u) {
                g_net.room_id = g_rx[2];
                g_net.seat    = g_rx[3];
                if (g_net.seat + 1u > g_net.room_players) g_net.room_players = (uint8_t)(g_net.seat + 1u);
                uint8_t rdy[2] = { EN_C_ROM_STATUS, 1u };
                (void)net_send(rdy, 2u);
                g_net.voice_mic_ok = cp_mic_probe();
                g_net.voice_tx_reset = 1u;
                return 1u;
            }
        }
    }
    g_net.state = NET_OFF;
    return 0u;
}

uint8_t alch_net_host_start(void) {
    if (g_net.state != NET_HOSTING || g_net.seat != 0u || g_net.room_players < 2u) return 0u;
    uint8_t cmd = EN_C_START_MATCH;
    return net_send(&cmd, 1u);
}

uint8_t alch_net_poll_lobby(void) {
    coproc_rsp_umx_io_t rsp; uint16_t dl = 0;
    for (uint8_t i = 0; i < 6u; i++) {
        if (!net_poll(&rsp, &dl) || !rsp.ev_type) break;
        if (rsp.ev_type == 0x03u && dl >= 2u) {
            if (net_handle_chat_voice(dl)) continue;
            if (g_rx[0] == EN_S_PEER_JOINED) {
                if (dl >= 3u) g_net.room_players = g_rx[2];
                else if (g_net.room_players < MAX_PLAYERS) g_net.room_players++;
            } else if (g_rx[0] == EN_S_PEER_LEFT) {
                if (g_net.room_players > 1u) g_net.room_players--;
            } else if (g_rx[0] == EN_S_MATCH_START && dl >= 6u) {
                g_net.seat = g_rx[1];
                g_net.seed = rd_le32(g_rx + 2u);
                g_net.num_players = (dl >= 7u && g_rx[6] >= 2u && g_rx[6] <= MAX_PLAYERS) ? g_rx[6] : 2u;
                g_net.step = 0u;
                g_net.state = NET_PLAYING;
                return 1u;
            }
        }
    }
    return 0u;
}

uint8_t alch_net_exchange_input(uint16_t local_in, uint16_t out_ins[MAX_PLAYERS]) {
    uint8_t pkt[5];
    pkt[0] = EN_C_INPUT;
    pkt[1] = (uint8_t)(g_net.step & 0xFFu);
    pkt[2] = (uint8_t)(g_net.step >> 8);
    pkt[3] = (uint8_t)(local_in & 0xFFu);
    pkt[4] = (uint8_t)(local_in >> 8);
    (void)net_send(pkt, sizeof(pkt));

    for (uint8_t tries = 0; tries < 12u; tries++) {
        coproc_rsp_umx_io_t rsp; uint16_t dl = 0;
        if (!net_poll(&rsp, &dl) || !rsp.ev_type) continue;
        if (rsp.ev_type == 0x03u && dl >= 4u && net_handle_chat_voice(dl)) {
            continue;
        } else if (rsp.ev_type == 0x03u && dl >= 7u && g_rx[0] == EN_S_STEP_INPUTS) {
            uint16_t st = rd_le16(g_rx + 1u);
            if (st >= g_net.step) {
                g_net.last_in[0] = rd_le16(g_rx + 3u);
                g_net.last_in[1] = rd_le16(g_rx + 5u);
                g_net.step = (uint16_t)(st + 1u);
                memcpy(out_ins, g_net.last_in, sizeof(g_net.last_in));
                return 1u;
            }
        } else if (rsp.ev_type == 0x03u && dl >= 6u && g_rx[0] == EN_S_STEP_INPUTSN) {
            uint16_t st = rd_le16(g_rx + 1u);
            uint8_t cnt = g_rx[3];
            if (cnt > MAX_PLAYERS) cnt = MAX_PLAYERS;
            if (st >= g_net.step && dl >= (uint16_t)(4u + cnt * 2u)) {
                for (uint8_t i = 0; i < cnt; i++) {
                    g_net.last_in[i] = rd_le16(g_rx + 4u + i * 2u);
                }
                g_net.step = (uint16_t)(st + 1u);
                memcpy(out_ins, g_net.last_in, sizeof(g_net.last_in));
                return 1u;
            }
        } else if (rsp.ev_type == 0x03u && dl >= 1u && g_rx[0] == EN_S_PEER_LEFT) {
            /* In 2P drop to offline; in 3..8P keep playing seamlessly! */
            if (g_net.num_players <= 2u) {
                g_net.state = NET_OFF;
                break;
            }
        }
    }
    memcpy(out_ins, g_net.last_in, sizeof(g_net.last_in));
    return 0u;
}
