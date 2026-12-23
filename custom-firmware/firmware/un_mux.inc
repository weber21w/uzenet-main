/* Opt-in UMX1 multiplexed reliable UDP tunnel (AT+UNMUX).
 * Existing UzeNet auto-connect and TLS/SSL stay completely unchanged unless
 * the ATmega644 explicitly sends AT+UNMUX=1,<sid_hex>,<key_hex64>,<ip>,<port>.
 * Allocates umx_ctx_t (1,384 B) lazily on entry and frees it on AT+UNMUX=0. */
#ifdef CONFIG_UN_MUX
#include "un_mux_core.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static umx_ctx_t         *umx_ctx;
static int                umx_fd = -1;
static struct sockaddr_in umx_peer;
static uint16_t           umx_peer_port;
static int                umx_last_tx_err;
static uint8_t            umx_dbg_rx_pkts;
static uint8_t            umx_dbg_last_rc = 0x80u;

/* Optional lazy Stream-1 RX byte ring (opt-in via COPROC_UMX_OP_S1_CFG). */
#define UN_MUX_S1_RING_CAP      8192u
#define UN_MUX_S1_RING_FALLBACK 4096u
static uint8_t  *umx_s1_ring;
static uint8_t  *umx_s1_lz4_tmp;
static uint16_t  umx_s1_cap;
static uint16_t  umx_s1_head;
static uint16_t  umx_s1_tail;
static uint16_t  umx_s1_count;
static uint8_t   umx_s1_flags;

/* Lazy 4-slot event queue used only when standalone AT+COPROC fences AT writes. */
#define UN_MUX_EVQ_CAP 4u
typedef struct {
    uint8_t  type;
    uint8_t  stream_id;
    uint8_t  ext;
    uint8_t  pad;
    uint16_t len;
    uint8_t  data[UMX_MAX_PAYLOAD];
} un_mux_ev_t;

typedef struct {
    uint8_t     head;
    uint8_t     count;
    un_mux_ev_t slots[UN_MUX_EVQ_CAP];
} un_mux_evq_t;

static un_mux_evq_t *umx_evq;

static bool un_mux_coproc_fenced(void) {
#ifdef CONFIG_UN_COPROC
    return ucp_active || un_session.active != 0;
#else
    return un_session.active != 0;
#endif
}

static void un_mux_emit_at(uint8_t type, uint8_t stream_id, uint8_t ext,
                           const uint8_t *payload, uint16_t len) {
    char hdr[48];
    if (type == UMX_DATA && len > 0) {
        int n = snprintf(hdr, sizeof(hdr), "\r\n+UNMUXD:%u,%u:",
                         (unsigned)stream_id, (unsigned)len);
        if (n > 0) esp_at_port_write_data((uint8_t *)hdr, (size_t)n);
        esp_at_port_write_data((uint8_t *)payload, len);
        esp_at_port_write_data((uint8_t *)"\r\n", 2);
    } else if (type == UMX_HELLO_OK || type == UMX_OPEN_OK ||
               type == UMX_CLOSE || type == UMX_RST) {
        int n = snprintf(hdr, sizeof(hdr), "\r\n+UNMUXE:%u,%u,%u\r\n",
                         (unsigned)type, (unsigned)stream_id, (unsigned)ext);
        if (n > 0) esp_at_port_write_data((uint8_t *)hdr, (size_t)n);
    }
}

static void un_mux_evq_flush_at(void) {
    if (!umx_evq || un_mux_coproc_fenced()) return;
    while (umx_evq->count > 0) {
        un_mux_ev_t *e = &umx_evq->slots[umx_evq->head];
        un_mux_emit_at(e->type, e->stream_id, e->ext, e->data, e->len);
        umx_evq->head = (uint8_t)((umx_evq->head + 1u) % UN_MUX_EVQ_CAP);
        umx_evq->count--;
    }
    free(umx_evq);
    umx_evq = NULL;
}

static void un_mux_evq_push(const umx_pkt_t *pkt) {
    if (!umx_evq) {
        umx_evq = (un_mux_evq_t *)calloc(1, sizeof(*umx_evq));
        if (!umx_evq) return;
    }
    if (umx_evq->count >= UN_MUX_EVQ_CAP) return;
    uint8_t idx = (uint8_t)((umx_evq->head + umx_evq->count) % UN_MUX_EVQ_CAP);
    un_mux_ev_t *e = &umx_evq->slots[idx];
    e->type = pkt->type;
    e->stream_id = pkt->stream_id;
    e->ext = pkt->ext;
    uint16_t n = pkt->payload_len;
    if (n > UMX_MAX_PAYLOAD) n = UMX_MAX_PAYLOAD;
    e->len = n;
    if (n && pkt->payload) memcpy(e->data, pkt->payload, n);
    umx_evq->count++;
}

static int umx_hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool umx_parse_hex(const char *s, uint8_t *out, size_t nbytes) {
    for (size_t i = 0; i < nbytes; i++) {
        int hi = umx_hex_nibble(s[i * 2u]);
        int lo = umx_hex_nibble(s[i * 2u + 1u]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return s[nbytes * 2u] == '\0';
}

static uint32_t umx_now_ms(void) {
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

static void umx_fw_send(void *user, const uint8_t *wire, uint16_t len) {
    (void)user;
    if (umx_fd < 0) return;
    int rc = sendto(umx_fd, wire, len, 0,
                    (struct sockaddr *)&umx_peer, sizeof(umx_peer));
    if (rc < 0) umx_last_tx_err = errno;
}

static void un_mux_s1_free(void) {
    if (umx_s1_ring) { free(umx_s1_ring); umx_s1_ring = NULL; }
    if (umx_s1_lz4_tmp) { free(umx_s1_lz4_tmp); umx_s1_lz4_tmp = NULL; }
    umx_s1_cap = umx_s1_head = umx_s1_tail = umx_s1_count = 0u;
    umx_s1_flags = 0u;
}

static void un_mux_s1_push_raw(const uint8_t *data, uint16_t len) {
    if (!umx_s1_ring || !data || len == 0u) return;
    uint16_t space = (uint16_t)(umx_s1_cap - umx_s1_count);
    if (len > space) len = space;
    if (len == 0u) return;
    uint16_t first = (uint16_t)(umx_s1_cap - umx_s1_head);
    if (first > len) first = len;
    memcpy(umx_s1_ring + umx_s1_head, data, first);
    if (len > first) memcpy(umx_s1_ring, data + first, (uint16_t)(len - first));
    umx_s1_head = (uint16_t)((uint32_t)(umx_s1_head + len) % umx_s1_cap);
    umx_s1_count = (uint16_t)(umx_s1_count + len);
}

static void un_mux_s1_push(const uint8_t *data, uint16_t len) {
#ifdef CONFIG_UN_COPROC
    if ((umx_s1_flags & COPROC_UMX_S1_LZ4) && len >= 2u && umx_s1_lz4_tmp) {
        uint16_t raw_len = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
        if (raw_len > 0u && raw_len <= 1024u && raw_len <= (uint16_t)(umx_s1_cap - umx_s1_count)) {
            int n = coproc_lz4_decompress_block(data + 2u, (uint32_t)(len - 2u), umx_s1_lz4_tmp, raw_len);
            if (n > 0) un_mux_s1_push_raw(umx_s1_lz4_tmp, (uint16_t)n);
        }
        return;
    }
#endif
    un_mux_s1_push_raw(data, len);
}

static void umx_fw_event(void *user, const umx_pkt_t *pkt) {
    (void)user;
    if (!pkt) return;
    if (pkt->type != UMX_DATA && pkt->type != UMX_HELLO_OK &&
        pkt->type != UMX_OPEN_OK && pkt->type != UMX_CLOSE && pkt->type != UMX_RST)
        return;
    if (un_mux_coproc_fenced()) {
#ifdef CONFIG_UN_COPROC
        if (pkt->type == UMX_DATA && pkt->stream_id == 1u &&
            (umx_s1_flags & COPROC_UMX_S1_RING) && umx_s1_ring) {
            un_mux_s1_push(pkt->payload, pkt->payload_len);
            return;
        }
#endif
        un_mux_evq_push(pkt);
        return;
    }
    un_mux_emit_at(pkt->type, pkt->stream_id, pkt->ext, pkt->payload, pkt->payload_len);
}

static void un_mux_stop(void) {
    if (umx_fd >= 0) { close(umx_fd); umx_fd = -1; }
#if defined(CONFIG_UN_RELAY) && !defined(UN_NET_HOST_TEST)
    if (un_session_no_link) (void)un_power_end();
#endif
    un_mux_s1_free();
    if (umx_evq) { free(umx_evq); umx_evq = NULL; }
    if (umx_ctx) {
        memset(umx_ctx->key, 0, sizeof(umx_ctx->key));
        free(umx_ctx);
        umx_ctx = NULL;
    }
    umx_peer_port = 0;
    umx_last_tx_err = 0;
    umx_dbg_rx_pkts = 0;
    umx_dbg_last_rc = 0x80u;
}

static int un_mux_start_raw(uint32_t sid, const uint8_t key[32],
                            const struct sockaddr_in *sa, uint16_t port) {
    un_mux_stop();
#if defined(CONFIG_UN_RELAY) && !defined(UN_NET_HOST_TEST)
    if (un_session_no_link) (void)un_power_begin();
#endif
    umx_ctx = (umx_ctx_t *)calloc(1, sizeof(*umx_ctx));
    if (!umx_ctx) return -1;
    if (un_mux_coproc_fenced()) {
        /* Pre-allocate evq up front so OOM fails OP_START loudly instead of silently dropping RX */
        umx_evq = (un_mux_evq_t *)calloc(1, sizeof(*umx_evq));
        if (!umx_evq) { un_mux_stop(); return -1; }
    }
    umx_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (umx_fd < 0) { un_mux_stop(); return -1; }
    int fl = fcntl(umx_fd, F_GETFL, 0);
    if (fl >= 0) (void)fcntl(umx_fd, F_SETFL, fl | O_NONBLOCK);
    struct sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port = 0;
    (void)bind(umx_fd, (struct sockaddr *)&local, sizeof(local));
    umx_peer = *sa;
    umx_peer_port = port;
    umx_last_tx_err = 0;
    umx_init(umx_ctx, sid, key, 0u, umx_fw_send, umx_fw_event, NULL);
    return umx_send_hello(umx_ctx, umx_now_ms());
}

static void un_mux_tick(void) {
    if (!umx_ctx || umx_fd < 0) return;
    if (!un_mux_coproc_fenced()) un_mux_evq_flush_at();
    uint32_t now = umx_now_ms();
    for (int i = 0; i < 8; i++) {
        struct sockaddr_in from;
        socklen_t flen = sizeof(from);
        int n = recvfrom(umx_fd, umx_ctx->rx_wire, sizeof(umx_ctx->rx_wire), 0,
                         (struct sockaddr *)&from, &flen);
        if (n <= 0) break;
        umx_dbg_rx_pkts++;
        umx_dbg_last_rc = (uint8_t)umx_rx(umx_ctx, umx_ctx->rx_wire, (uint16_t)n, now);
    }
    (void)umx_tick(umx_ctx, now);
}

#ifdef CONFIG_UN_COPROC
static int un_mux_bridge_io(const coproc_cmd_umx_io_t *cmd,
                            const uint8_t *data, uint16_t data_len,
                            coproc_rsp_umx_io_t *out, uint8_t *out_data,
                            uint16_t out_cap, uint16_t *out_len) {
    *out_len = 0;
    if (cmd->op == COPROC_UMX_OP_STOP) {
        un_mux_stop();
        return 0;
    }
    if (cmd->op == COPROC_UMX_OP_START) {
        if (!data || data_len != sizeof(coproc_umx_start_t)) return -1;
        coproc_umx_start_t cfg;
        memcpy(&cfg, data, sizeof(cfg));
        const uint8_t *raw = (const uint8_t *)&cfg;
        uint32_t sid = (uint32_t)raw[0] | ((uint32_t)raw[1] << 8)
                     | ((uint32_t)raw[2] << 16) | ((uint32_t)raw[3] << 24);
        uint16_t port = (uint16_t)((uint16_t)raw[4] | ((uint16_t)raw[5] << 8));
        if (port == 0u) {
            memset(cfg.key, 0, sizeof(cfg.key));
            return -1;
        }
        struct sockaddr_in sa;
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons(port);
        memcpy(&sa.sin_addr, cfg.ip, 4);
        int rc = un_mux_start_raw(sid, cfg.key, &sa, port);
        memset(cfg.key, 0, sizeof(cfg.key));
        if (umx_ctx) {
            out->connected = umx_ctx->connected ? 1u : 0u;
            out->pending = umx_evq ? umx_evq->count : 0u;
        }
        return rc;
    }
    if (!umx_ctx || umx_fd < 0) return -1;
    uint32_t now = umx_now_ms();
    int rc = 0;
    switch (cmd->op) {
        case COPROC_UMX_OP_POLL:
            un_mux_tick();
            if (umx_evq && umx_evq->count > 0) {
                un_mux_ev_t *e = &umx_evq->slots[umx_evq->head];
                out->ev_type = e->type;
                out->stream_id = e->stream_id;
                out->ext = e->ext;
                uint16_t n = e->len;
                if (n > out_cap) n = out_cap;
                if (n && out_data) memcpy(out_data, e->data, n);
                *out_len = n;
                umx_evq->head = (uint8_t)((umx_evq->head + 1u) % UN_MUX_EVQ_CAP);
                umx_evq->count--;
            } else {
                out->stream_id = umx_dbg_rx_pkts;
                out->ext = umx_dbg_last_rc;
            }
            break;
        case COPROC_UMX_OP_DRAIN: {
            un_mux_tick();
            uint16_t n = umx_s1_count;
            if (n > out_cap) n = out_cap;
            if (n > 0u && umx_s1_ring && out_data) {
                uint16_t first = (uint16_t)(umx_s1_cap - umx_s1_tail);
                if (first > n) first = n;
                memcpy(out_data, umx_s1_ring + umx_s1_tail, first);
                if (n > first) memcpy(out_data + first, umx_s1_ring, (uint16_t)(n - first));
                umx_s1_tail = (uint16_t)((uint32_t)(umx_s1_tail + n) % umx_s1_cap);
                umx_s1_count = (uint16_t)(umx_s1_count - n);
                out->ev_type = UMX_DATA;
                out->stream_id = cmd->stream_id;
                *out_len = n;
            }
            out->connected = umx_ctx->connected ? 1u : 0u;
            uint16_t rem_q = (uint16_t)(umx_s1_count >> 6);
            if (umx_s1_count > 0u && rem_q == 0u) rem_q = 1u;
            out->pending = rem_q > 255u ? 255u : (uint8_t)rem_q;
            return 0;
        }
        case COPROC_UMX_OP_S1_CFG: {
            uint8_t fl = cmd->arg0;
            if (fl & COPROC_UMX_S1_RING) {
                if (!umx_s1_ring) {
                    uint16_t cap = UN_MUX_S1_RING_CAP;
                    umx_s1_ring = (uint8_t *)malloc(cap);
                    if (!umx_s1_ring) {
                        cap = UN_MUX_S1_RING_FALLBACK;
                        umx_s1_ring = (uint8_t *)malloc(cap);
                    }
                    if (!umx_s1_ring) return -1;
                    umx_s1_cap = cap;
                    umx_s1_head = umx_s1_tail = umx_s1_count = 0u;
                }
                if (fl & COPROC_UMX_S1_LZ4) {
                    if (!umx_s1_lz4_tmp) {
                        umx_s1_lz4_tmp = (uint8_t *)malloc(1024u);
                        if (!umx_s1_lz4_tmp) fl &= (uint8_t)~COPROC_UMX_S1_LZ4;
                    }
                } else if (umx_s1_lz4_tmp) {
                    free(umx_s1_lz4_tmp);
                    umx_s1_lz4_tmp = NULL;
                }
                umx_s1_flags = fl;
                out->ext = (uint8_t)(umx_s1_cap >> 8);
            } else {
                un_mux_s1_free();
            }
            break;
        }
        case COPROC_UMX_OP_OPEN:
            rc = umx_open_stream(umx_ctx, cmd->stream_id, cmd->arg0, data, data_len, now);
            break;
        case COPROC_UMX_OP_CLOSE:
            if (cmd->stream_id == 1u) un_mux_s1_free();
            rc = umx_close_stream(umx_ctx, cmd->stream_id, now);
            break;
        case COPROC_UMX_OP_RESET:
            if (cmd->stream_id == 1u) umx_s1_head = umx_s1_tail = umx_s1_count = 0u;
            rc = umx_reset_stream(umx_ctx, cmd->stream_id, cmd->arg0);
            break;
        case COPROC_UMX_OP_SEND:
            rc = umx_send_data(umx_ctx, cmd->stream_id, data, data_len, cmd->arg0, now);
            break;
        default:
            return -1;
    }
    out->connected = umx_ctx->connected ? 1u : 0u;
    out->pending = umx_evq ? umx_evq->count : 0u;
    return rc;
}
#endif

static unsigned un_mux_open_count(void) {
    if (!umx_ctx) return 0;
    unsigned c = 0;
    for (unsigned i = 0; i < UMX_MAX_STREAMS; i++) {
        if (umx_ctx->streams[i].state == UMX_ST_OPEN) c++;
    }
    return c;
}

static uint8_t un_query_unmux(uint8_t *cmd_name) {
    (void)cmd_name;
    char buf[48];
    int n = snprintf(buf, sizeof(buf), "+UNMUX:%u,%u,%u,%u\r\n",
                     umx_ctx ? 1u : 0u,
                     umx_ctx ? (unsigned)umx_ctx->connected : 0u,
                     (unsigned)umx_peer_port,
                     un_mux_open_count());
    if (n > 0) esp_at_port_write_data((uint8_t *)buf, (size_t)n);
    return ESP_AT_RESULT_CODE_OK;
}

static uint8_t un_setup_unmux(uint8_t para_num) {
    int32_t op = 0;
    if (!un_ready || para_num < 1) return ESP_AT_RESULT_CODE_ERROR;
    if (esp_at_get_para_as_digit(0, &op) != ESP_AT_PARA_PARSE_RESULT_OK)
        return ESP_AT_RESULT_CODE_ERROR;
    if (op == 0) {
        un_mux_stop();
        return ESP_AT_RESULT_CODE_OK;
    }
    if (op == 1 && para_num == 5) {
        uint8_t *sid_s = NULL, *key_s = NULL, *ip_s = NULL;
        int32_t port = 0;
        if (esp_at_get_para_as_str(1, &sid_s) != ESP_AT_PARA_PARSE_RESULT_OK ||
            esp_at_get_para_as_str(2, &key_s) != ESP_AT_PARA_PARSE_RESULT_OK ||
            esp_at_get_para_as_str(3, &ip_s) != ESP_AT_PARA_PARSE_RESULT_OK ||
            esp_at_get_para_as_digit(4, &port) != ESP_AT_PARA_PARSE_RESULT_OK)
            return ESP_AT_RESULT_CODE_ERROR;
        uint8_t sid_b[4], key[32];
        if (!umx_parse_hex((const char *)sid_s, sid_b, 4) ||
            !umx_parse_hex((const char *)key_s, key, 32) ||
            port <= 0 || port > 65535)
            return ESP_AT_RESULT_CODE_ERROR;
        struct sockaddr_in sa;
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons((uint16_t)port);
        if (inet_pton(AF_INET, (const char *)ip_s, &sa.sin_addr) != 1)
            return ESP_AT_RESULT_CODE_ERROR;
        uint32_t sid = ((uint32_t)sid_b[0] << 24) | ((uint32_t)sid_b[1] << 16) |
                       ((uint32_t)sid_b[2] << 8)  |  (uint32_t)sid_b[3];
        if (un_mux_start_raw(sid, key, &sa, (uint16_t)port) != 0)
            return ESP_AT_RESULT_CODE_ERROR;
        return ESP_AT_RESULT_CODE_OK;
    }
    if (op == 2 && (para_num == 3 || para_num == 4) && umx_ctx) {
        int32_t sid = 0, svc = 0;
        uint8_t *tgt = NULL;
        if (esp_at_get_para_as_digit(1, &sid) != ESP_AT_PARA_PARSE_RESULT_OK ||
            esp_at_get_para_as_digit(2, &svc) != ESP_AT_PARA_PARSE_RESULT_OK)
            return ESP_AT_RESULT_CODE_ERROR;
        if (para_num == 4 && esp_at_get_para_as_str(3, &tgt) != ESP_AT_PARA_PARSE_RESULT_OK)
            return ESP_AT_RESULT_CODE_ERROR;
        uint16_t tlen = tgt ? (uint16_t)strlen((const char *)tgt) : 0u;
        return (umx_open_stream(umx_ctx, (uint8_t)sid, (uint8_t)svc, tgt, tlen, umx_now_ms()) == 0)
               ? ESP_AT_RESULT_CODE_OK : ESP_AT_RESULT_CODE_ERROR;
    }
    if (op == 3 && (para_num == 2 || para_num == 3) && umx_ctx) {
        int32_t sid = 0, err = 0;
        if (esp_at_get_para_as_digit(1, &sid) != ESP_AT_PARA_PARSE_RESULT_OK)
            return ESP_AT_RESULT_CODE_ERROR;
        if (para_num == 3 && esp_at_get_para_as_digit(2, &err) != ESP_AT_PARA_PARSE_RESULT_OK)
            return ESP_AT_RESULT_CODE_ERROR;
        int rc = (para_num == 3)
               ? umx_reset_stream(umx_ctx, (uint8_t)sid, (uint8_t)err)
               : umx_close_stream(umx_ctx, (uint8_t)sid, umx_now_ms());
        return rc == 0 ? ESP_AT_RESULT_CODE_OK : ESP_AT_RESULT_CODE_ERROR;
    }
    if (op == 4 && (para_num == 3 || para_num == 4) && umx_ctx) {
        int32_t sid = 0, flags = 0;
        uint8_t *data_s = NULL;
        if (esp_at_get_para_as_digit(1, &sid) != ESP_AT_PARA_PARSE_RESULT_OK ||
            esp_at_get_para_as_str(2, &data_s) != ESP_AT_PARA_PARSE_RESULT_OK)
            return ESP_AT_RESULT_CODE_ERROR;
        if (para_num == 4 && esp_at_get_para_as_digit(3, &flags) != ESP_AT_PARA_PARSE_RESULT_OK)
            return ESP_AT_RESULT_CODE_ERROR;
        return (umx_send_data(umx_ctx, (uint8_t)sid, data_s,
                              (uint16_t)strlen((const char *)data_s),
                              (uint8_t)flags, umx_now_ms()) == 0)
               ? ESP_AT_RESULT_CODE_OK : ESP_AT_RESULT_CODE_ERROR;
    }
    return ESP_AT_RESULT_CODE_ERROR;
}
#endif
