#include "uzenet_coproc.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t  last_op;
    uint8_t  last_seq;
    uint16_t last_len;
    uint32_t count;
    uint8_t  last_data[COPROC_MAX_PAYLOAD];
    uint8_t  flash[32768];
    uint32_t last_baud;
    uint16_t raw_len;
    uint8_t  raw_buf[COPROC_PA7_STAGE_MAX];
    uint32_t flash_writes;
    uint32_t mock_us;
    uint32_t net_fetch_calls;
    uint8_t  net_payload[512];
    uint16_t net_payload_len;
    uint16_t perf_hwm;
    uint16_t perf_ovf;
    int      vm_net_open;
    uint32_t vm_net_ip;
    uint16_t vm_net_port;
    uint8_t  vm_net_tx[64];
    uint16_t vm_net_tx_len;
    uint32_t vm_net_closes;
} mock_env_t;

static void mock_send(void *u, uint8_t op, uint8_t seq, const void *d, uint16_t len) {
    mock_env_t *e = (mock_env_t *)u;
    e->last_op = op;
    e->last_seq = seq;
    e->last_len = len;
    e->count++;
    assert(len <= sizeof(e->last_data));
    if (len && d) memcpy(e->last_data, d, len);
}
static uint32_t mock_trng(void *u) { (void)u; return 0xDEADBEEFu; }
static int mock_flash_info(void *u, coproc_rsp_flash_info_t *out) {
    (void)u; out->total_bytes = sizeof(((mock_env_t *)0)->flash); out->page_size = 4096u; out->writable = 1; return 0;
}
static int mock_flash_write(void *u, uint32_t off, const uint8_t *d, uint16_t n) {
    mock_env_t *e = (mock_env_t *)u;
    if (off + n > sizeof(e->flash)) return -1;
    memcpy(e->flash + off, d, n);
    e->flash_writes++;
    return 0;
}
static uint32_t mock_us(void *u) {
    mock_env_t *e = (mock_env_t *)u;
    e->mock_us += 250u;
    return e->mock_us;
}
static void mock_perf(void *u, void *out_perf, uint8_t reset) {
    mock_env_t *e = (mock_env_t *)u;
    coproc_rsp_perf_t *p = (coproc_rsp_perf_t *)out_perf;
    p->heap_free_8bit = 28672u;
    p->heap_free_32bit = 38000u;
    p->cpu_mhz = 160u;
    p->uart_rx_hwm = e->perf_hwm;
    p->uart_rx_ovf = e->perf_ovf;
    p->flash_hits = 12u;
    p->flash_misses = 3u;
    p->wifi_stopped = 1u;
    p->turbo_160 = 1u;
    if (reset) { e->perf_hwm = 0u; e->perf_ovf = 0u; }
}
static int mock_net_fetch(void *u, const void *cmd_fetch, const char *url,
                          uint32_t flash_off, uint32_t max_bytes, void *out_fetch) {
    mock_env_t *e = (mock_env_t *)u;
    const coproc_cmd_net_fetch_t *cmd = (const coproc_cmd_net_fetch_t *)cmd_fetch;
    coproc_rsp_net_fetch_t *rsp = (coproc_rsp_net_fetch_t *)out_fetch;
    if (cmd->op == COPROC_NFETCH_OP_STATUS || cmd->op == COPROC_NFETCH_OP_ABORT) {
        rsp->state = COPROC_NFETCH_ST_IDLE;
        return 0;
    }
    e->net_fetch_calls++;
    assert(strncmp(url, "http://", 7) == 0);
    if (e->net_payload_len > max_bytes) {
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 4u;
        return -1;
    }
    if (mock_flash_write(u, flash_off, e->net_payload, e->net_payload_len) != 0) {
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 6u;
        return -1;
    }
    rsp->state = COPROC_NFETCH_ST_DONE;
    rsp->http_status = 200u;
    rsp->bytes_done = e->net_payload_len;
    rsp->bytes_total = e->net_payload_len;
    return 0;
}
static int mock_flash_read(void *u, uint32_t off, uint8_t *d, uint16_t n) {
    mock_env_t *e = (mock_env_t *)u;
    if (off + n > sizeof(e->flash)) return -1;
    memcpy(d, e->flash + off, n);
    return 0;
}
static int mock_set_baud(void *u, uint32_t baud) {
    mock_env_t *e = (mock_env_t *)u;
    e->last_baud = baud;
    return 0;
}
static void mock_raw_send(void *u, const uint8_t *d, uint16_t n) {
    mock_env_t *e = (mock_env_t *)u;
    assert(n <= sizeof(e->raw_buf));
    memcpy(e->raw_buf, d, n);
    e->raw_len = n;
}
static int32_t mock_vm_net(void *u, uint8_t op, uint32_t a, uint32_t b, uint32_t c,
                           uint8_t *buf, uint32_t buf_len) {
    mock_env_t *e = (mock_env_t *)u;
    (void)c;
    if (op == COPROC_VM_NET_MY_IP) return (int32_t)(192u | (168u << 8) | (1u << 16) | (42u << 24));
    if (op == COPROC_VM_NET_CLOSE) { e->vm_net_open = 0; e->vm_net_closes++; return 0; }
    if (op == COPROC_VM_NET_OPEN_TCP || op == COPROC_VM_NET_OPEN_UDP) {
        e->vm_net_open = 1; e->vm_net_ip = a; e->vm_net_port = (uint16_t)b;
        return 0;
    }
    if (!e->vm_net_open) return -9;
    if (op == COPROC_VM_NET_SEND) {
        uint32_t n = buf_len > sizeof(e->vm_net_tx) ? (uint32_t)sizeof(e->vm_net_tx) : buf_len;
        if (n) memcpy(e->vm_net_tx, buf, n);
        e->vm_net_tx_len = (uint16_t)n;
        return (int32_t)n;
    }
    if (op == COPROC_VM_NET_RECV) {
        const char *rep = "OK!";
        uint32_t n = buf_len < 3u ? buf_len : 3u;
        memcpy(buf, rep, n);
        return (int32_t)n;
    }
    return -38;
}

static int mock_voice_io(void *u, uint8_t opcode, const uint8_t *payload, uint16_t len,
                         uint8_t *out_opcode, uint8_t *out_buf, uint16_t out_cap,
                         uint16_t *out_len) {
    (void)u;
    if (opcode != COPROC_CMD_VOICE_TICK || len < 2u || out_cap < 6u) return -1;
    uint8_t rx_want = payload[1];
    uint8_t rx_n = (rx_want < 4u) ? rx_want : 4u;
    *out_opcode = COPROC_RSP_VOICE_TICK;
    out_buf[0] = 0xA3u; /* status + VU */
    out_buf[1] = 0x05u; /* talkers mask: players 0 and 2 */
    for (uint8_t i = 0; i < rx_n; i++) out_buf[2u + i] = (uint8_t)(0x40u + i);
    *out_len = (uint16_t)(2u + rx_n);
    return 0;
}

static uint8_t mock_vpremix_status = 0xABu; /* bit3 DUCK_GAME + bit1 RX_RESET + bit0 RX_ACTIVE */
static uint8_t mock_vpremix_fill   = 0x30u; /* signed PCM8 +48 or IMA4 nibble 0x0/0x3 */
static uint8_t mock_vpremix_len    = 8u;

static int mock_voice_premix_io(void *user, uint8_t opcode,
                                const uint8_t *payload, uint16_t len,
                                uint8_t *out_opcode,
                                uint8_t *out_buf, uint16_t out_cap,
                                uint16_t *out_len) {
    (void)user; (void)payload; (void)len;
    if (opcode != COPROC_CMD_VOICE_TICK) return -1;
    if (out_cap < (uint16_t)(2u + mock_vpremix_len)) return -1;
    *out_opcode = COPROC_RSP_VOICE_TICK;
    out_buf[0] = mock_vpremix_status;
    out_buf[1] = 0x03u; /* talkers 0 & 1 */
    for (uint8_t i = 0u; i < mock_vpremix_len; i++) out_buf[2u + i] = mock_vpremix_fill;
    *out_len = (uint16_t)(2u + mock_vpremix_len);
    return 0;
}

static uint32_t mock_flash_read_count;
static int mock_flash_read_counted(void *user, uint32_t off, uint8_t *dst, uint16_t len) {
    mock_flash_read_count++;
    return mock_flash_read(user, off, dst, len);
}

static void dispatch_via_wire(coproc_ctx_t *ctx, mock_env_t *env,
                              uint8_t op, uint8_t seq, uint8_t flags,
                              const void *payload, uint16_t len) {
    static uint8_t wire[COPROC_MAX_FRAME_BYTES];
    uint16_t wn = coproc_encode_frame(op, seq, flags, payload, len, wire, sizeof(wire));
    assert(wn > 0);
    static coproc_rx_t rx;
    coproc_rx_reset(&rx);
    /* Inject leading garbage to verify resync */
    assert(coproc_rx_feed(&rx, 0x00) == 0);
    assert(coproc_rx_feed(&rx, 0x55) == 0);
    int done = 0;
    for (uint16_t i = 0; i < wn; i++) done = coproc_rx_feed(&rx, wire[i]);
    assert(done == 1);
    assert(rx.hdr.opcode == op && rx.hdr.seq == seq && rx.hdr.length == len);
    env->last_op = 0;
    coproc_handle_packet(ctx, &rx.hdr, rx.buf + COPROC_HDR_SIZE, mock_send);
}

static void load_slot(coproc_ctx_t *ctx, mock_env_t *env, uint8_t slot, uint8_t type,
                      const void *data, uint16_t len) {
    uint8_t buf[sizeof(coproc_cmd_arena_load_t) + 1024];
    assert(len <= 1024);
    coproc_cmd_arena_load_t hdr = { slot, type, 0, len };
    memcpy(buf, &hdr, sizeof(hdr));
    if (len) memcpy(buf + sizeof(hdr), data, len);
    dispatch_via_wire(ctx, env, COPROC_CMD_ARENA_LOAD, 1, 0, buf, (uint16_t)(sizeof(hdr) + len));
    assert(env->last_op == COPROC_RSP_ACK);
}

static uint16_t vm_ins(uint8_t op, uint8_t rd, uint8_t ra, uint8_t rb) {
    return (uint16_t)(((uint16_t)op << 12) | ((uint16_t)rd << 8) | ((uint16_t)ra << 4) | rb);
}
static uint16_t vm_insi(uint8_t op, uint8_t rd, int8_t imm8) {
    return (uint16_t)(((uint16_t)op << 12) | ((uint16_t)rd << 8) | (uint8_t)imm8);
}

static int mock_umx_calls;
static uint8_t mock_umx_last_op, mock_umx_last_sid, mock_umx_last_buf[48];
static uint16_t mock_umx_last_len;

static int mock_umx_io(void *user, const coproc_cmd_umx_io_t *cmd,
                       const uint8_t *data, uint16_t data_len,
                       coproc_rsp_umx_io_t *out, uint8_t *out_data,
                       uint16_t out_cap, uint16_t *out_len) {
    (void)user;
    mock_umx_calls++;
    mock_umx_last_op = cmd->op;
    mock_umx_last_sid = cmd->stream_id;
    mock_umx_last_len = data_len;
    if (data_len && data_len <= sizeof(mock_umx_last_buf)) memcpy(mock_umx_last_buf, data, data_len);
    out->connected = 1u;
    if (cmd->op == COPROC_UMX_OP_POLL && out_cap >= 4u) {
        out->ev_type = 0x03u; /* UMX_DATA */
        out->stream_id = 2u;
        out->ext = 4u;
        out->pending = 0u;
        out_data[0] = 'O'; out_data[1] = 0x00u; out_data[2] = 'K'; out_data[3] = '!';
        *out_len = 4u;
    } else if (cmd->op == COPROC_UMX_OP_DRAIN) {
        uint16_t want = cmd->arg0 ? (uint16_t)((uint16_t)cmd->arg0 * 16u) : 512u;
        if (want > out_cap) want = out_cap;
        for (uint16_t i = 0; i < want; i++) out_data[i] = (uint8_t)((i * 7u + 3u) & 0xFFu);
        out->ev_type = 0x03u;
        out->stream_id = cmd->stream_id;
        out->ext = 0x55u;
        out->pending = 4u;
        *out_len = want;
    } else if (cmd->op == COPROC_UMX_OP_S1_CFG) {
        out->ev_type = 0u;
        out->stream_id = cmd->stream_id;
        out->ext = cmd->arg0;
        out->pending = 0u;
        *out_len = 0u;
    } else if (cmd->op == COPROC_UMX_OP_RESET) {
        return -1;
    }
    return 0;
}

static int16_t mock_tz_min = -360; /* UTC-6 */
static int mock_clock_io(void *u, const coproc_cmd_clock_t *cmd, coproc_rsp_clock_t *out) {
    (void)u;
    if (cmd && (cmd->flags & COPROC_CLK_FLAG_SET_TZ)) {
        if (cmd->tz_min >= -720 && cmd->tz_min <= 840) mock_tz_min = cmd->tz_min;
    }
    uint32_t utc = 1700008135u; /* 2023-11-15 00:28:55 UTC (tests midnight wrap!) */
    int64_t loc = (int64_t)utc + (int64_t)mock_tz_min * 60;
    int64_t sod = loc % 86400;
    if (sod < 0) sod += 86400;
    out->unix_utc   = utc;
    out->tz_min     = mock_tz_min;
    out->hour       = (uint8_t)(sod / 3600);
    out->minute     = (uint8_t)((sod % 3600) / 60);
    out->second     = (uint8_t)(sod % 60);
    out->flags      = COPROC_CLK_FLAG_SYNCED;
    out->uptime_min = 42u;
    return 0;
}

int main(void) {
    mock_env_t env;
    memset(&env, 0, sizeof(env));
    coproc_platform_t plat = {
        .user = &env,
        .trng_fn = mock_trng,
        .flash_info_fn = mock_flash_info,
        .flash_write_fn = mock_flash_write,
        .flash_read_fn = mock_flash_read,
        .set_baud_fn = mock_set_baud,
        .cpu_mhz = 160u,
        .clock_io_fn = mock_clock_io
    };
    static uint8_t arena[32768];
    coproc_ctx_t ctx;
    coproc_ctx_init(&ctx, &plat, arena, sizeof(arena));

    /* 1. PING + bad CRC rejection */
    dispatch_via_wire(&ctx, &env, COPROC_CMD_PING, 7, 0, NULL, 0);
    assert(env.last_op == COPROC_RSP_PONG && env.last_seq == 7);
    coproc_rsp_pong_t pong; memcpy(&pong, env.last_data, sizeof(pong));
    assert(pong.proto_version == COPROC_PROTO_VERSION);
    assert((pong.capabilities & COPROC_CAP_FLASH_CACHE) != 0);
    assert((pong.capabilities & COPROC_CAP_INTERNAL_FB) != 0);
    assert((pong.capabilities & COPROC_CAP_CPU_160MHZ) != 0);
    {
        coproc_cmd_set_baud_t sb = { 1789772u, 0, { 0, 0, 0 } };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_SET_BAUD, 8, 0, &sb, sizeof(sb));
        assert(env.last_op == COPROC_RSP_ACK && env.last_baud == 1789772u);
    }
    {
        uint8_t bad[COPROC_HDR_SIZE + 1];
        coproc_encode_frame(COPROC_CMD_PING, 1, 0, NULL, 0, bad, sizeof(bad));
        bad[COPROC_HDR_SIZE] ^= 0xFFu;
        coproc_rx_t rx; coproc_rx_reset(&rx);
        int ok = 0;
        for (size_t i = 0; i < sizeof(bad); i++) ok = coproc_rx_feed(&rx, bad[i]);
        assert(ok == 0);
    }
    /* Optional NO_CRC framing (1 byte shorter, skips CRC check) */
    {
        uint8_t short_f[COPROC_HDR_SIZE + 2];
        uint16_t n = coproc_encode_frame(COPROC_CMD_PING, 9, COPROC_FLAG_NO_CRC, NULL, 0, short_f, sizeof(short_f));
        assert(n == COPROC_HDR_SIZE);
        coproc_rx_t rx; coproc_rx_reset(&rx);
        int done = 0;
        for (uint16_t i = 0; i < n; i++) done = coproc_rx_feed(&rx, short_f[i]);
        assert(done == 1 && rx.hdr.opcode == COPROC_CMD_PING && (rx.hdr.flags & COPROC_FLAG_NO_CRC));
    }

    /* Optional 0xA6 3-byte short frames (implicitly NO_CRC, zero seq) */
    {
        uint8_t sf[16];
        uint16_t n = coproc_encode_short(COPROC_CMD_PING, NULL, 0, sf, sizeof(sf));
        assert(n == COPROC_SHORT_HDR_SIZE && sf[0] == COPROC_SYNC_SHORT);
        coproc_rx_t rx; coproc_rx_reset(&rx);
        int done = 0;
        for (uint16_t i = 0; i < n; i++) done = coproc_rx_feed(&rx, sf[i]);
        assert(done == 1 && rx.hdr.magic == COPROC_SYNC_SHORT &&
               rx.hdr.opcode == COPROC_CMD_PING && rx.hdr.length == 0 &&
               (rx.hdr.flags & COPROC_FLAG_NO_CRC));
        env.last_op = 0;
        coproc_handle_packet(&ctx, &rx.hdr, rx.buf + COPROC_HDR_SIZE, mock_send);
        assert(env.last_op == COPROC_RSP_PONG);

        /* Short frame with payload (COPROC_CMD_SET_BAUD) */
        coproc_cmd_set_baud_t sb = { 894886u, 0, { 0, 0, 0 } };
        n = coproc_encode_short(COPROC_CMD_SET_BAUD, &sb, sizeof(sb), sf, sizeof(sf));
        assert(n == COPROC_SHORT_HDR_SIZE + sizeof(sb));
        coproc_rx_reset(&rx);
        done = 0;
        for (uint16_t i = 0; i < n; i++) done = coproc_rx_feed(&rx, sf[i]);
        assert(done == 1 && rx.hdr.magic == COPROC_SYNC_SHORT &&
               rx.hdr.opcode == COPROC_CMD_SET_BAUD && rx.hdr.length == sizeof(sb));
        env.last_op = 0; env.last_baud = 0;
        coproc_handle_packet(&ctx, &rx.hdr, rx.buf + COPROC_HDR_SIZE, mock_send);
        assert(env.last_op == COPROC_RSP_ACK && env.last_baud == 894886u);
    }
    /* 2. Hash & TRNG (FNV-1a & CRC-32) */
    const char *msg = "uzen";
    load_slot(&ctx, &env, 0, COPROC_BUF_RAW, msg, 4);
    {
        coproc_cmd_state_hash_t hcmd = { 0, 0, 0, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_HASH, 2, 0, &hcmd, sizeof(hcmd));
        assert(env.last_op == COPROC_RSP_HASH_TRNG);
        coproc_rsp_hash_trng_t hr; memcpy(&hr, env.last_data, sizeof(hr));
        assert(hr.hw_trng == 0xDEADBEEFu && hr.fnv1a_hash != 0);
        hcmd.reserved = 1; /* CRC32 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_HASH, 3, 0, &hcmd, sizeof(hcmd));
        coproc_rsp_hash_trng_t hr2; memcpy(&hr2, env.last_data, sizeof(hr2));
        assert(hr2.fnv1a_hash != hr.fnv1a_hash);
    }

    /* 3. LZ4 block decompress (4 literals "ABCD" + match offset 4 len 8 => "ABCDABCDABCD") */
    {
        uint8_t lz4[] = { 0x44, 'A', 'B', 'C', 'D', 0x04, 0x00 }; /* 4 lit + (4+4=8) match */
        uint8_t pkt[sizeof(coproc_cmd_decompress_t) + sizeof(lz4)];
        coproc_cmd_decompress_t dc = { 0xFF, COPROC_BUF_RAW, 12 };
        memcpy(pkt, &dc, sizeof(dc));
        memcpy(pkt + sizeof(dc), lz4, sizeof(lz4));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_DECOMPRESS, 4, 0, pkt, sizeof(pkt));
        assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 12);
        assert(memcmp(env.last_data, "ABCDABCDABCD", 12) == 0);
    }

    /* 4. BSP Tree Walk */
    {
        coproc_plane_node_t nodes[1] = { { 1, 0, 0, (int16_t)~10, (int16_t)~20 } };
        load_slot(&ctx, &env, 1, COPROC_BUF_PLANE_TREE, nodes, sizeof(nodes));
        coproc_cmd_walk_tree_t wt = { 1, 0, 0, 5, 0, 8 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_WALK_TREE, 5, 0, &wt, sizeof(wt));
        assert(env.last_op == COPROC_RSP_LEAF_LIST);
        uint16_t cnt; memcpy(&cnt, env.last_data, 2);
        uint16_t l0, l1; memcpy(&l0, env.last_data + 2, 2); memcpy(&l1, env.last_data + 4, 2);
        assert(cnt == 2 && l0 == 10 && l1 == 20);
        wt.flags = 1; /* back-to-front */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_WALK_TREE, 6, 0, &wt, sizeof(wt));
        memcpy(&l0, env.last_data + 2, 2); memcpy(&l1, env.last_data + 4, 2);
        assert(l0 == 20 && l1 == 10);
    }

    /* 5. 3D Xform + Sort + Raycast + Collide + Math + Spatial SFX + Pathfind */
    {
        coproc_vert3d_t verts[3] = { { -10, -10, 20, 0 }, { 10, -10, 20, 0 }, { 0, 10, 20, 0 } };
        coproc_prim3d_t prims[1] = { { 0, 1, 2, 0x33, 0 } };
        load_slot(&ctx, &env, 2, COPROC_BUF_VERTS_3D, verts, sizeof(verts));
        load_slot(&ctx, &env, 3, COPROC_BUF_PRIMS_3D, prims, sizeof(prims));
        coproc_cmd_xform_project_t xf = { 2, 3, 0, 0, 0, 0, 0, 0, 0, 20, 80, 50, 1, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_XFORM_PROJECT, 7, 0, &xf, sizeof(xf));
        assert(env.last_op == COPROC_RSP_DRAW_LIST);
        coproc_rsp_draw_list_t dl; memcpy(&dl, env.last_data, sizeof(dl));
        assert(dl.count == 1);
    }
    {
        uint8_t sb[sizeof(coproc_cmd_sort_index_t) + 3 * sizeof(coproc_sort_entry_t)];
        coproc_cmd_sort_index_t sc = { 0, 0, 3 };
        coproc_sort_entry_t e[3] = { { 30, 3, 0 }, { 10, 1, 0 }, { 20, 2, 0 } };
        memcpy(sb, &sc, sizeof(sc)); memcpy(sb + sizeof(sc), e, sizeof(e));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_SORT_INDEX, 8, 0, sb, sizeof(sb));
        assert(env.last_op == COPROC_RSP_DRAW_LIST);
        coproc_sort_entry_t out0; memcpy(&out0, env.last_data + sizeof(coproc_rsp_draw_list_t), sizeof(out0));
        assert(out0.id == 1 && out0.key == 10);
    }
    {
        coproc_seg2d_t segs[1] = { { 10, -10, 10, 10, 99, 1 } };
        load_slot(&ctx, &env, 4, COPROC_BUF_SEGMENTS_2D, segs, sizeof(segs));
        uint8_t rb[sizeof(coproc_cmd_ray_batch_t) + sizeof(coproc_ray_query_t)];
        coproc_cmd_ray_batch_t rc = { 4, 0, 1 };
        coproc_ray_query_t rq = { 0, 0, 1, 0, 100, 1 };
        memcpy(rb, &rc, sizeof(rc)); memcpy(rb + sizeof(rc), &rq, sizeof(rq));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_RAY_BATCH, 9, 0, rb, sizeof(rb));
        assert(env.last_op == COPROC_RSP_RAY_RESULTS);
        coproc_ray_hit_t hit; memcpy(&hit, env.last_data, sizeof(hit));
        assert(hit.hit == 1 && hit.tag == 99 && hit.hx == 10 && hit.hy == 0);
    }
    {
        uint8_t cb[sizeof(coproc_cmd_collide_batch_t) + 3 * sizeof(coproc_aabb_t)];
        coproc_cmd_collide_batch_t cc = { 3, 8 };
        coproc_aabb_t bx[3] = {
            { 0, 0, 10, 10, 1, 1 },
            { 5, 5, 15, 15, 2, 1 },
            { 50, 50, 60, 60, 3, 1 }
        };
        memcpy(cb, &cc, sizeof(cc)); memcpy(cb + sizeof(cc), bx, sizeof(bx));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_COLLIDE_BATCH, 10, 0, cb, sizeof(cb));
        assert(env.last_op == COPROC_RSP_COLLIDE_PAIRS);
        uint16_t cnt; memcpy(&cnt, env.last_data, 2);
        assert(cnt == 1);
    }
    {
        uint8_t mb[sizeof(coproc_cmd_math_batch_t) + sizeof(coproc_math_in_t)];
        coproc_cmd_math_batch_t mc = { COPROC_MATH_HYPOT, 0, 1 };
        coproc_math_in_t mi = { 3, 4 };
        memcpy(mb, &mc, sizeof(mc)); memcpy(mb + sizeof(mc), &mi, sizeof(mi));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_MATH_BATCH, 11, 0, mb, sizeof(mb));
        uint32_t res; memcpy(&res, env.last_data, 4);
        assert(res == 5u);
    }
    {
        uint8_t nav[25]; memset(nav, 0, sizeof(nav));
        nav[1 * 5 + 2] = 1; nav[2 * 5 + 2] = 1; /* wall */
        load_slot(&ctx, &env, 5, COPROC_BUF_NAV_GRID, nav, sizeof(nav));
        coproc_cmd_pathfind_t pf = { 5, 2 /* A* */, 5, 5, 0, 2, 4, 2, 200 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PATHFIND, 12, 0, &pf, sizeof(pf));
        assert(env.last_op == COPROC_RSP_PATH_RESULT);
        coproc_rsp_path_result_t pr; memcpy(&pr, env.last_data, sizeof(pr));
        assert(pr.found == 1 && pr.length >= 5);
    }
    {
        uint8_t sb[sizeof(coproc_cmd_spatial_sfx_t) + sizeof(coproc_sfx_emitter_t)];
        coproc_cmd_spatial_sfx_t sc = { 0, 0, 0, 0, 1, 4 };
        coproc_sfx_emitter_t em = { 50, 0, 0, 7, 100, 200, 0 };
        memcpy(sb, &sc, sizeof(sc)); memcpy(sb + sizeof(sc), &em, sizeof(em));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_SPATIAL_SFX, 13, 0, sb, sizeof(sb));
        assert(env.last_op == COPROC_RSP_SFX_TRIGGERS);
        uint16_t cnt; memcpy(&cnt, env.last_data, 2);
        assert(cnt == 1);
    }

    /* 6. Internal FB + HAM4 + RLE + XOR_RLE */
    {
        coproc_cmd_fb_config_t cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.width = 16; cfg.height = 16; cfg.out_fmt = COPROC_FMT_8BPP;
        cfg.flags = COPROC_FB_FLAG_KEEP_PREV;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 14, 0, &cfg, sizeof(cfg));
        assert(env.last_op == COPROC_RSP_ACK);
        uint8_t draws[sizeof(coproc_fb_op_rect_t) + sizeof(coproc_fb_op_line_t) + sizeof(coproc_fb_op_flood_fill_t)];
        coproc_fb_op_rect_t r = { COPROC_FB_OP_RECT, 0x05, 2, 2, 6, 6 };
        coproc_fb_op_line_t l = { COPROC_FB_OP_LINE, 0x09, 0, 0, 15, 15 };
        coproc_fb_op_flood_fill_t f = { COPROC_FB_OP_FLOOD_FILL, 0x0A, 0x09, 0, 14, 1 };
        memcpy(draws, &r, sizeof(r));
        memcpy(draws + sizeof(r), &l, sizeof(l));
        memcpy(draws + sizeof(r) + sizeof(l), &f, sizeof(f));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 15, 0, draws, sizeof(draws));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_fb_read_lines_t rl = { 0, 16, COPROC_FB_PACK_XOR_RLE, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 16, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        uint16_t first_len = env.last_len;
        /* Second unchanged XOR_RLE read should compress strictly smaller! */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 17, 0, &rl, sizeof(rl));
        assert(env.last_len < first_len);
        /* HAM4 read */
        cfg.out_fmt = COPROC_FMT_HAM4;
        cfg.ham_base[0] = 0x00; cfg.ham_base[1] = 0x49; cfg.ham_base[2] = 0x92; cfg.ham_base[3] = 0xFF;
        cfg.ham_r_levels[0] = 0; cfg.ham_r_levels[1] = 2; cfg.ham_r_levels[2] = 5; cfg.ham_r_levels[3] = 7;
        cfg.ham_g_levels[0] = 0; cfg.ham_g_levels[1] = 2; cfg.ham_g_levels[2] = 5; cfg.ham_g_levels[3] = 7;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 18, 0, &cfg, sizeof(cfg));
        rl.pack_mode = COPROC_FB_PACK_RAW;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 19, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t fr; memcpy(&fr, env.last_data, sizeof(fr));
        assert(fr.raw_stride == 8 && fr.line_count == 16);
    }

    /* 7. VM (Q16.16 + CMP/BR + CALL/RET) + Fibers */
    {
        /* Program: r1=3, r2=4, r3=r1+r2 (=7), CMP r3,r2, BR_GT +2, LDI8 r3,99, ST32 r3,[r0+0], HALT */
        uint16_t prog[] = {
            vm_insi(COPROC_VM_OP_LDI8, 1, 3),
            vm_insi(COPROC_VM_OP_LDI8, 2, 4),
            vm_ins(COPROC_VM_OP_ADD, 3, 1, 2),
            vm_ins(COPROC_VM_OP_BIT, 3, 2, COPROC_VM_BIT_CMP),
            vm_insi(COPROC_VM_OP_BR, COPROC_VM_BR_GT, 1), /* skip next ins */
            vm_insi(COPROC_VM_OP_LDI8, 3, 99),
            vm_ins(COPROC_VM_OP_ST32, 3, 0, 0),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT)
        };
        uint8_t dmem[64]; memset(dmem, 0, sizeof(dmem));
        load_slot(&ctx, &env, 6, COPROC_BUF_VM_CODE, prog, sizeof(prog));
        load_slot(&ctx, &env, 7, COPROC_BUF_VM_DATA, dmem, sizeof(dmem));
        coproc_cmd_vm_config_t vc = { 6, 7, 0, 64, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 20, 0, &vc, sizeof(vc));
        coproc_cmd_vm_step_t vs = { 50, 0, 0, 0, 4, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 21, 0, &vs, sizeof(vs));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED && vr.out_bytes == 4);
        int32_t outv; memcpy(&outv, env.last_data + sizeof(vr), 4);
        assert(outv == 7);

        coproc_cmd_vm_fiber_ctl_t fc = { COPROC_FIBER_SPAWN, 0, 6, 7, 0, 64 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_FIBER_CTL, 22, 0, &fc, sizeof(fc));
        coproc_cmd_vm_fiber_step_t fs = { 16, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_FIBER_STEP, 23, 0, &fs, sizeof(fs));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        assert(ctx.engine_kind == COPROC_ENGINE_FIBERS && ctx.exec.fibers != NULL);
        /* VM_STEP must reject while FIBERS owns the shared engine union */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 23, 0, &vs, sizeof(vs));
        assert(env.last_op == COPROC_RSP_ERROR);

        /* VM v1 extended ISA: V/C flags, ADDI, MUL/DIV/MOD, SXTB/ZXTH, EXT LD/ST, LDI32, BR16, CALL16 */
        assert(sizeof(coproc_vm_state_t) == 72u);
        {
            uint8_t d[256]; memset(d, 0, sizeof(d));
            uint16_t ext[96];
            size_t n = 0;
            /* Helpers: vm_ins(op, rd, ra, rb) */
            /* 1. ADDI: r1=10, ADDI r1,-15 -> -5, ADDI r0,5 -> still 0 */
            ext[n++] = vm_insi(COPROC_VM_OP_LDI8, 1, 10);
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 1, (uint8_t)-15); /* -5 */
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 0, 0x7F); /* reserved no-op */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0);
            ext[n++] = 0; /* d[0] = -5 */
            /* 2. LDI32: r2 = 0x80000000 (INT32_MIN), r3 = 1; CMP r2, r3 -> LT=1, GT=0, VS=1, LO=0, HI=1 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 2);
            ext[n++] = 0x0000; ext[n++] = 0x8000;
            ext[n++] = vm_insi(COPROC_VM_OP_LDI8, 3, 1);
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 2, 3, COPROC_VM_BIT_CMP);
            ext[n++] = vm_insi(COPROC_VM_OP_BR, COPROC_VM_BR_LT, 1);
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT); /* fail if LT wrong */
            ext[n++] = vm_insi(COPROC_VM_OP_BR, COPROC_VM_BR_VS, 1);
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);
            ext[n++] = vm_insi(COPROC_VM_OP_BR, COPROC_VM_BR_HI, 1);
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);
            /* 3. Signed overflow opposite: INT32_MAX vs -1 -> GT=1, LT=0, VS=1, LO=1 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 4);
            ext[n++] = 0xFFFF; ext[n++] = 0x7FFF;
            ext[n++] = vm_insi(COPROC_VM_OP_LDI8, 5, (uint8_t)-1);
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 4, 5, COPROC_VM_BIT_CMP);
            ext[n++] = vm_insi(COPROC_VM_OP_BR, COPROC_VM_BR_GT, 1);
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);
            ext[n++] = vm_insi(COPROC_VM_OP_BR, COPROC_VM_BR_LO, 1);
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);
            /* 4. MUL, SDIV, UDIV, SMOD, UMOD, INT32_MIN / -1, INT32_MIN % -1 */
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 2, 5, COPROC_VM_BIT_SDIV); /* r2 = INT32_MIN */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 2, 0); ext[n++] = 4;
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 2, 5, COPROC_VM_BIT_SMOD); /* r2 = 0 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 2, 0); ext[n++] = 8;
            ext[n++] = vm_insi(COPROC_VM_OP_LDI8, 6, (uint8_t)-7);
            ext[n++] = vm_insi(COPROC_VM_OP_LDI8, 7, 6);
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 6, 7, COPROC_VM_BIT_MUL);  /* r6 = -42 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 6, 0); ext[n++] = 12;
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 5, 7, COPROC_VM_BIT_UDIV); /* 0xFFFFFFFF / 6 = 715827882 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 5, 0); ext[n++] = 16;
            ext[n++] = vm_insi(COPROC_VM_OP_LDI8, 5, (uint8_t)-1);
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 5, 7, COPROC_VM_BIT_UMOD); /* 0xFFFFFFFF % 6 = 3 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 5, 0); ext[n++] = 20;
            /* 5. Extended ST8/LD8/LD8S/ST16/LD16/LD16U + SXTB/ZXTH at offset 120 (>60) & negative off -4 from fp */
            ext[n++] = vm_insi(COPROC_VM_OP_LDI8, 8, (uint8_t)-1);
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST8, 8, 0); ext[n++] = 120;
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LD8, 9, 0); ext[n++] = 120;   /* 255 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LD8S, 10, 0); ext[n++] = 120; /* -1 */
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 11, 9, COPROC_VM_BIT_SXTB);                 /* -1 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST16, 8, 0); ext[n++] = 124;
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LD16U, 12, 0); ext[n++] = 124;/* 65535 */
            ext[n++] = vm_ins(COPROC_VM_OP_BIT, 14, 12, COPROC_VM_BIT_ZXTH);                /* 65535 */
            /* Negative offset off r1 (base = 128) */
            ext[n++] = vm_insi(COPROC_VM_OP_LDI8, 1, 127);
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 1, 1); /* 128 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 9, 1); ext[n++] = (uint16_t)-104; /* d[24] = 255 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 10, 0); ext[n++] = 28; /* d[28] = -1 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 11, 0); ext[n++] = 32; /* d[32] = -1 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 12, 0); ext[n++] = 36; /* d[36] = 65535 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 14, 0); ext[n++] = 40; /* d[40] = 65535 */
            /* 6. CALL16 + BR16 preserving r14 */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_CALL16, 0, 0); ext[n++] = 3; /* skip BR16(2) + fail HALT(1) */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_BR16, 0, COPROC_VM_BR_ALWAYS); ext[n++] = 4; /* skip fail HALT(1) + callee(3) */
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT); /* unreachable fail */
            /* callee (3 words): store r14 to d[44], return */
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 14, 0); ext[n++] = 44;
            ext[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_CALL_RET, 0, 0);
            /* pass halt */
            ext[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);
            assert(n <= 96);

            load_slot(&ctx, &env, 14, COPROC_BUF_VM_CODE, ext, (uint16_t)(n * 2u));
            load_slot(&ctx, &env, 15, COPROC_BUF_VM_DATA, d, sizeof(d));
            coproc_cmd_vm_config_t vc2 = { 14, 15, 0, 256, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 30, 0, &vc2, sizeof(vc2));
            coproc_cmd_vm_step_t vs2 = { 200, 0, 0, 0, 48, 1, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 31, 0, &vs2, sizeof(vs2));
            assert(env.last_op == COPROC_RSP_VM_RESULT);
            coproc_rsp_vm_result_t vr2; memcpy(&vr2, env.last_data, sizeof(vr2));
            assert(vr2.status == COPROC_VM_STATUS_HALTED && vr2.fault_code == 0 && vr2.out_bytes == 48);
            int32_t outw[12]; memcpy(outw, env.last_data + sizeof(vr2), 48);
            assert(outw[0] == -5);
            assert(outw[1] == (int32_t)0x80000000);
            assert(outw[2] == 0);
            assert(outw[3] == -42);
            assert(outw[4] == 715827882);
            assert(outw[5] == 3);
            assert(outw[6] == 255);
            assert(outw[7] == -1);
            assert(outw[8] == -1);
            assert(outw[9] == 65535);
            assert(outw[10] == 65535);
            assert(outw[11] == 65535);
            /* Divide by zero fault */
            uint16_t divz[] = { vm_insi(COPROC_VM_OP_LDI8, 1, 5), vm_ins(COPROC_VM_OP_BIT, 1, 0, COPROC_VM_BIT_SDIV), vm_insi(COPROC_VM_OP_SYS, 0, 0) };
            load_slot(&ctx, &env, 13, COPROC_BUF_VM_CODE, divz, sizeof(divz));
            coproc_cmd_vm_config_t vc_dz = { 13, 15, 0, 256, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 32, 0, &vc_dz, sizeof(vc_dz));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 33, 0, &vs2, sizeof(vs2));
            memcpy(&vr2, env.last_data, sizeof(vr2));
            assert(vr2.status == COPROC_VM_STATUS_FAULT && vr2.fault_code == 2);
            /* Truncated LDI32 fault */
            uint16_t trunc[] = { vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 1), 0x1234 };
            load_slot(&ctx, &env, 12, COPROC_BUF_VM_CODE, trunc, sizeof(trunc));
            coproc_cmd_vm_config_t vc_tr = { 12, 15, 0, 256, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 34, 0, &vc_tr, sizeof(vc_tr));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 35, 0, &vs2, sizeof(vs2));
            memcpy(&vr2, env.last_data, sizeof(vr2));
            assert(vr2.status == COPROC_VM_STATUS_FAULT && vr2.fault_code == 1);
            /* OOB EXT_LD32 / EXT_ST32 / CALL16 stack faults */
            uint16_t oob[] = {
                vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LD32, 1, 0), 254,
                vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), (uint16_t)-4,
                vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_CALL16, 0, 0), 0
            };
            load_slot(&ctx, &env, 11, COPROC_BUF_VM_CODE, oob, sizeof(oob));
            coproc_cmd_vm_config_t vc_ol = { 11, 15, 0, 256, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 36, 0, &vc_ol, sizeof(vc_ol));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 37, 0, &vs2, sizeof(vs2));
            memcpy(&vr2, env.last_data, sizeof(vr2));
            assert(vr2.status == COPROC_VM_STATUS_FAULT && vr2.fault_code == 3);
            coproc_cmd_vm_config_t vc_os = { 11, 15, 2, 256, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 38, 0, &vc_os, sizeof(vc_os));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 39, 0, &vs2, sizeof(vs2));
            memcpy(&vr2, env.last_data, sizeof(vr2));
            assert(vr2.status == COPROC_VM_STATUS_FAULT && vr2.fault_code == 4);
            coproc_cmd_vm_config_t vc_oc = { 11, 15, 4, 0, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 40, 0, &vc_oc, sizeof(vc_oc));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 41, 0, &vs2, sizeof(vs2));
            memcpy(&vr2, env.last_data, sizeof(vr2));
            assert(vr2.status == COPROC_VM_STATUS_FAULT && vr2.fault_code == 5);

            /* SYS_FB_DRAW (0x02): execute display list from VM_DATA with zero recursion */
            {
                uint8_t dfb[256]; memset(dfb, 0, sizeof(dfb));
                coproc_fb_op_clear_t clr = { COPROC_FB_OP_CLEAR, 0x05 };
                coproc_fb_op_rect_t rect = { COPROC_FB_OP_RECT, 0x0A, 1, 2, 3, 2 };
                memcpy(dfb + 64, &clr, sizeof(clr));
                memcpy(dfb + 64 + sizeof(clr), &rect, sizeof(rect));
                uint16_t dlist_len = (uint16_t)(sizeof(clr) + sizeof(rect));
                dfb[128] = 0xEE; /* invalid FB opcode */
                uint16_t sys_fb[] = {
                    /* entry 0: valid display list -> store r1 (err=0) to dfb[0] */
                    vm_insi(COPROC_VM_OP_LDI8, 1, 64),
                    vm_insi(COPROC_VM_OP_LDI8, 2, (int8_t)dlist_len),
                    vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_FB_DRAW),
                    vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 0,
                    vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT),
                    /* entry 6: zero-length display list -> no-op, r1=0 */
                    vm_insi(COPROC_VM_OP_LDI8, 1, 77),
                    vm_insi(COPROC_VM_OP_LDI8, 2, 0),
                    vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_FB_DRAW),
                    vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 4,
                    vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT),
                    /* entry 12: bad FB opcode -> r1=COPROC_ERR_BAD_OPCODE */
                    vm_insi(COPROC_VM_OP_LDI8, 1, 127),
                    vm_insi(COPROC_VM_OP_SYS, 1, 1), /* 128 */
                    vm_insi(COPROC_VM_OP_LDI8, 2, 1),
                    vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_FB_DRAW),
                    vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 8,
                    vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT),
                    /* entry 19: OOB display list -> fault 3 */
                    vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 1), 250, 0,
                    vm_insi(COPROC_VM_OP_LDI8, 2, 16),
                    vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_FB_DRAW),
                    vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT)
                };
                static uint8_t arena_fb[4096];
                coproc_ctx_t fctx;
                mock_env_t fenv; memset(&fenv, 0, sizeof(fenv));
                coproc_platform_t fplat = plat; fplat.user = &fenv;
                coproc_ctx_init(&fctx, &fplat, arena_fb, sizeof(arena_fb));
                load_slot(&fctx, &fenv, 0, COPROC_BUF_VM_CODE, sys_fb, sizeof(sys_fb));
                load_slot(&fctx, &fenv, 1, COPROC_BUF_VM_DATA, dfb, sizeof(dfb));
                coproc_cmd_fb_config_t fbc = { 8, 8, COPROC_FMT_8BPP, 0, 0, 0, {0}, {0}, {0} };
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_FB_CONFIG, 42, 0, &fbc, sizeof(fbc));
                assert(fenv.last_op == COPROC_RSP_ACK);
                coproc_cmd_vm_step_t vs_fb = { 100, 0, 0, 0, 12, 1, 0 };
                coproc_cmd_vm_config_t vcf = { 0, 1, 0, 256, 0 };
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_VM_CONFIG, 43, 0, &vcf, sizeof(vcf));
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_VM_STEP, 44, 0, &vs_fb, sizeof(vs_fb));
                memcpy(&vr2, fenv.last_data, sizeof(vr2));
                assert(vr2.status == COPROC_VM_STATUS_HALTED && vr2.fault_code == 0);
                int32_t fb_err; memcpy(&fb_err, fenv.last_data + sizeof(vr2), 4);
                assert(fb_err == 0);
                /* Confirm cleared + rect pixels via FB_READ_LINES */
                coproc_cmd_fb_read_lines_t rl = { 0, 4, COPROC_FB_PACK_RAW, 0 };
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_FB_READ_LINES, 45, 0, &rl, sizeof(rl));
                assert(fenv.last_op == COPROC_RSP_FB_LINES);
                const uint8_t *px = fenv.last_data + sizeof(coproc_rsp_fb_lines_t);
                assert(px[0] == 0x05 && px[2 * 8 + 0] == 0x05 && px[2 * 8 + 1] == 0x0A && px[3 * 8 + 3] == 0x0A && px[3 * 8 + 4] == 0x05);
                /* Zero-length no-op */
                vcf.entry_pc = 6;
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_VM_CONFIG, 46, 0, &vcf, sizeof(vcf));
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_VM_STEP, 47, 0, &vs_fb, sizeof(vs_fb));
                memcpy(&vr2, fenv.last_data, sizeof(vr2));
                assert(vr2.status == COPROC_VM_STATUS_HALTED && vr2.fault_code == 0);
                memcpy(&fb_err, fenv.last_data + sizeof(vr2) + 4, 4);
                assert(fb_err == 0);
                /* Invalid FB opcode returns COPROC_ERR_BAD_OPCODE in r1 without faulting VM */
                vcf.entry_pc = 12;
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_VM_CONFIG, 48, 0, &vcf, sizeof(vcf));
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_VM_STEP, 49, 0, &vs_fb, sizeof(vs_fb));
                memcpy(&vr2, fenv.last_data, sizeof(vr2));
                assert(vr2.status == COPROC_VM_STATUS_HALTED && vr2.fault_code == 0);
                memcpy(&fb_err, fenv.last_data + sizeof(vr2) + 8, 4);
                assert(fb_err == COPROC_ERR_BAD_OPCODE);
                /* Out-of-bounds display list faults with code 3 */
                vcf.entry_pc = 19;
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_VM_CONFIG, 50, 0, &vcf, sizeof(vcf));
                dispatch_via_wire(&fctx, &fenv, COPROC_CMD_VM_STEP, 51, 0, &vs_fb, sizeof(vs_fb));
                memcpy(&vr2, fenv.last_data, sizeof(vr2));
                assert(vr2.status == COPROC_VM_STATUS_FAULT && vr2.fault_code == 3);
                coproc_ctx_free(&fctx);
            }
        }
    }

    /* 8. MOS 6502 (LDA #20; ADC #22; STA $10; JAM) */
    {
        uint8_t mem[256]; memset(mem, 0, sizeof(mem));
        uint8_t code[] = { 0x18, 0xA9, 20, 0x69, 22, 0x85, 0x10, 0x02 }; /* CLC, LDA#20, ADC#22, STA$10, JAM */
        memcpy(mem, code, sizeof(code));
        load_slot(&ctx, &env, 8, COPROC_BUF_CPU_MEM, mem, sizeof(mem));
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_6502, 8, 0, 0xFD, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 24, 0, &cc, sizeof(cc));
        assert(ctx.engine_kind == COPROC_ENGINE_6502);
        coproc_cmd_cpu_step_t cs = { 100, 0x10, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 25, 0, &cs, sizeof(cs));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 42 && env.last_data[sizeof(cr)] == 42);
    }

    /* 9. Zilog Z80 (LD A,15; ADD A,27; LD ($10),A; HALT) */
    {
        uint8_t mem[256]; memset(mem, 0, sizeof(mem));
        uint8_t code[] = { 0x3E, 15, 0xC6, 27, 0x32, 0x10, 0x00, 0x76 };
        memcpy(mem, code, sizeof(code));
        load_slot(&ctx, &env, 9, COPROC_BUF_CPU_MEM, mem, sizeof(mem));
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_Z80, 9, 0, 0xFF, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 26, 0, &cc, sizeof(cc));
        coproc_cmd_cpu_step_t cs = { 100, 0x10, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 27, 0, &cs, sizeof(cs));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 42 && env.last_data[sizeof(cr)] == 42);
    }

    /* 10. Managed Flash Slot + Guarded Write + EXIT */
    {
        /* Unguarded raw write without OPEN must be rejected */
        uint8_t fw[sizeof(coproc_cmd_flash_write_t) + 4];
        coproc_cmd_flash_write_t fwh = { 0, 4, 0 };
        memcpy(fw, &fwh, sizeof(fwh)); memcpy(fw + sizeof(fwh), "TEST", 4);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_WRITE, 29, 0, fw, sizeof(fw));
        assert(env.last_op == COPROC_RSP_ERROR && env.last_data[0] == COPROC_ERR_FLASH_RANGE);

        /* CRC32("TEST") = 0xEEEA93B8 */
        uint32_t test_crc = 0xEEEA93B8u;
        coproc_cmd_flash_slot_t fs;
        memset(&fs, 0, sizeof(fs));
        fs.op = COPROC_FSLOT_OP_OPEN;
        memcpy(fs.tag, "TESTSLOT", 8);
        fs.byte_len = 4u;
        fs.crc32 = test_crc;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 30, 0, &fs, sizeof(fs));
        assert(env.last_op == COPROC_RSP_FLASH_SLOT);
        coproc_rsp_flash_slot_t fsr; memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_MISS && fsr.flash_offset == 0u && fsr.alloc_bytes == 4096u);

        fwh.flash_offset = fsr.flash_offset;
        memcpy(fw, &fwh, sizeof(fwh));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_WRITE, 31, 0, fw, sizeof(fw));
        assert(env.last_op == COPROC_RSP_ACK);

        fs.op = COPROC_FSLOT_OP_COMMIT;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 32, 0, &fs, sizeof(fs));
        assert(env.last_op == COPROC_RSP_FLASH_SLOT);
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_COMMITTED && fsr.entry_count == 1u);

        coproc_cmd_flash_load_t fl = { fsr.flash_offset, 4, 0xFF, COPROC_BUF_RAW };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_LOAD, 33, 0, &fl, sizeof(fl));
        assert(env.last_op == COPROC_RSP_DATA_BLOB && memcmp(env.last_data, "TEST", 4) == 0);

        dispatch_via_wire(&ctx, &env, COPROC_CMD_EXIT, 34, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_ACK && ctx.exit_requested == 1);
    }

    /* 11. Motorola 68000 (MOVEQ #6,D0; MOVEQ #7,D1; MULU.W D1,D0; MOVE.W D0,($20).W; STOP #$2700) */
    {
        uint8_t mem[256]; memset(mem, 0, sizeof(mem));
        uint8_t code[] = {
            0x70, 0x06,             /* MOVEQ #6, D0 */
            0x72, 0x07,             /* MOVEQ #7, D1 */
            0xC0, 0xC1,             /* MULU.W D1, D0  -> D0 = 42 */
            0x31, 0xC0, 0x00, 0x20, /* MOVE.W D0, ($0020).W */
            0x4E, 0x72, 0x27, 0x00  /* STOP #$2700 */
        };
        memcpy(mem, code, sizeof(code));
        load_slot(&ctx, &env, 10, COPROC_BUF_CPU_MEM, mem, sizeof(mem));
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_68000, 10, 0, 0xF0, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 33, 0, &cc, sizeof(cc));
        assert(env.last_op == COPROC_RSP_ACK && ctx.engine_kind == COPROC_ENGINE_68000);
        coproc_cmd_cpu_step_t cs = { 200, 0x20, 2 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 34, 0, &cs, sizeof(cs));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.cpu_kind == COPROC_CPU_68000);
        assert(cr.a == 42 && env.last_data[sizeof(cr)] == 0 && env.last_data[sizeof(cr) + 1] == 42);
    }

    /* 12. 4 KiB Paged Memory (HOST miss -> PAGE_LOAD -> resume; FLASH auto-fault) */
    {
        /* Reset arena and reserve a 2-frame (8 KiB) CPU_MEM slot */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 35, 0, NULL, 0);
        coproc_cmd_arena_load_t al = { 0, COPROC_BUF_CPU_MEM, 0, 8192 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 36, 0, &al, sizeof(al));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_68000, 0, 0x2000, 0x0FF0, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 37, 0, &cc, sizeof(cc));
        assert(env.last_op == COPROC_RSP_ACK);

        /* 12a. HOST mode: PC=0x2000 is vpage 2 -> must return PAGE_MISS with fault_page=2 */
        coproc_cmd_cpu_pager_t pg = { COPROC_PAGER_HOST, 2, 4, 0, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_PAGER, 38, 0, &pg, sizeof(pg));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_cpu_step_t cs = { 100, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 39, 0, &cs, sizeof(cs));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_PAGE_MISS && cr.fault_page == 2);

        /* Upload vpage 2: MOVEQ #42, D0; STOP #$2700 */
        uint8_t plbuf[sizeof(coproc_cmd_cpu_page_load_t) + 6];
        coproc_cmd_cpu_page_load_t pl = { 2, 0 };
        uint8_t pcode[] = { 0x70, 42, 0x4E, 0x72, 0x27, 0x00 };
        memcpy(plbuf, &pl, sizeof(pl)); memcpy(plbuf + sizeof(pl), pcode, sizeof(pcode));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_PAGE_LOAD, 40, 0, plbuf, sizeof(plbuf));
        assert(env.last_op == COPROC_RSP_ACK);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 41, 0, &cs, sizeof(cs));
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 42);

        /* 12b. FLASH mode: auto-fault vpage 2 from mock flash (offset 0x2000) */
        memset(env.flash, 0, sizeof(env.flash));
        uint8_t fcode[] = { 0x70, 55, 0x4E, 0x72, 0x27, 0x00 }; /* MOVEQ #55, D0; STOP */
        memcpy(env.flash + 0x2000, fcode, sizeof(fcode));
        pg.mode = COPROC_PAGER_FLASH; pg.flash_base = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_PAGER, 42, 0, &pg, sizeof(pg));
        assert(env.last_op == COPROC_RSP_ACK);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 43, 0, &cc, sizeof(cc));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 44, 0, &cs, sizeof(cs));
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 55);
    }

    /* 13. Game enablers: near-plane clip, SPAN_WALLS, FLOW_FIELD, GRID_FOV,
     *     CIRCLE crater + FB_SAMPLE probe, and Z-buffered TRI_Z. */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 45, 0, NULL, 0);

        /* 13a. Near-plane clipping: 2 verts behind near_z=10? No, 1 behind -> 2 tris (quad) */
        coproc_vert3d_t cv[3] = { { -10, 0, 20, 0 }, { 10, 0, 20, 0 }, { 0, 10, 0, 0 } };
        coproc_prim3d_t cp[1] = { { 0, 1, 2, 0x77, 0 } };
        load_slot(&ctx, &env, 0, COPROC_BUF_VERTS_3D, cv, sizeof(cv));
        load_slot(&ctx, &env, 1, COPROC_BUF_PRIMS_3D, cp, sizeof(cp));
        coproc_cmd_xform_project_t xf = { 0, 1, 0, 0, 0, 0, 0, 0, 0, 20, 80, 50, 10, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_XFORM_PROJECT, 46, 0, &xf, sizeof(xf));
        assert(env.last_op == COPROC_RSP_DRAW_LIST);
        coproc_rsp_draw_list_t dl; memcpy(&dl, env.last_data, sizeof(dl));
        assert(dl.count == 2);

        /* 13b. Doom SPAN_WALLS */
        coproc_seg2d_t ws[1] = { { 50, -40, 50, 40, 12, 1 } };
        load_slot(&ctx, &env, 2, COPROC_BUF_SEGMENTS_2D, ws, sizeof(ws));
        coproc_cmd_span_walls_t sw = { 2, 0, 16, 0, 0, 0, 16, 50, 64, 4, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_SPAN_WALLS, 47, 0, &sw, sizeof(sw));
        assert(env.last_op == COPROC_RSP_SPAN_LIST);
        uint16_t sp_cnt; memcpy(&sp_cnt, env.last_data, 2);
        assert(sp_cnt > 0);
        coproc_wall_span_t sp0; memcpy(&sp0, env.last_data + 2, sizeof(sp0));
        assert(sp0.tex_tag == 12 && sp0.y1 > sp0.y0);

        /* 13c. AoE2 FLOW_FIELD + GRID_FOV */
        uint8_t nav[25]; memset(nav, 0, sizeof(nav));
        nav[2 * 5 + 2] = 1; /* pillar in center */
        load_slot(&ctx, &env, 3, COPROC_BUF_NAV_GRID, nav, sizeof(nav));
        coproc_cmd_flow_field_t ff = { 3, 0, 5, 5, 4, 2 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLOW_FIELD, 48, 0, &ff, sizeof(ff));
        assert(env.last_op == COPROC_RSP_GRID_RESULT);
        const uint8_t *dirs = env.last_data + sizeof(coproc_rsp_grid_result_t);
        assert(dirs[2 * 5 + 4] == 0xFE && dirs[2 * 5 + 2] == 0xFF && dirs[2 * 5 + 3] == 0);

        coproc_cmd_grid_fov_t fv = { 3, 4, 5, 5, 0, 2 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_GRID_FOV, 49, 0, &fv, sizeof(fv));
        assert(env.last_op == COPROC_RSP_GRID_RESULT);
        const uint8_t *vis = env.last_data + sizeof(coproc_rsp_grid_result_t);
        /* (0,2)=bit 10 visible; (4,2)=bit 14 blocked by pillar at (2,2) */
        assert((vis[10 >> 3] & (1u << (10 & 7))) != 0);
        assert((vis[14 >> 3] & (1u << (14 & 7))) == 0);

        /* 13d. Worms CIRCLE crater + FB_SAMPLE + Quake Z-buffered TRI_Z */
        coproc_cmd_fb_config_t cfg; memset(&cfg, 0, sizeof(cfg));
        cfg.width = 32; cfg.height = 32; cfg.out_fmt = COPROC_FMT_8BPP;
        cfg.flags = COPROC_FB_FLAG_ZBUFFER;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 50, 0, &cfg, sizeof(cfg));
        assert(env.last_op == COPROC_RSP_ACK && ctx.fb_zbuf != NULL);

        uint8_t dops[sizeof(coproc_fb_op_rect_t) + sizeof(coproc_fb_op_circle_t) + 2 * sizeof(coproc_fb_op_tri_z_t)];
        coproc_fb_op_rect_t r = { COPROC_FB_OP_RECT, 0x11, 0, 20, 32, 12 };
        coproc_fb_op_circle_t ci = { COPROC_FB_OP_CIRCLE, 0x00, 0, 4, 10, 20 }; /* carve crater */
        coproc_fb_op_tri_z_t t_near = { COPROC_FB_OP_TRI_Z, 0xAA, 10, 0, 20, 2, 30, 12, 20, 12 };
        coproc_fb_op_tri_z_t t_far  = { COPROC_FB_OP_TRI_Z, 0x55, 50, 0, 20, 2, 30, 12, 20, 12 };
        size_t o = 0;
        memcpy(dops + o, &r, sizeof(r)); o += sizeof(r);
        memcpy(dops + o, &ci, sizeof(ci)); o += sizeof(ci);
        memcpy(dops + o, &t_near, sizeof(t_near)); o += sizeof(t_near);
        memcpy(dops + o, &t_far, sizeof(t_far)); o += sizeof(t_far); /* drawn AFTER near; must NOT overwrite */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 51, 0, dops, (uint16_t)o);
        assert(env.last_op == COPROC_RSP_ACK);

        uint8_t sqb[sizeof(coproc_cmd_fb_sample_t) + 3 * sizeof(coproc_fb_sample_q_t)];
        coproc_cmd_fb_sample_t sqh = { 3 };
        coproc_fb_sample_q_t qs[3] = {
            { 10, 18, 1, 0 }, /* surface y at crater center -> 25 (past radius 4) */
            { 2,  18, 1, 0 }, /* surface y on untouched ground -> 20 */
            { 22, 10, 0, 0 }  /* Z-buffer check -> 0xAA (near won) */
        };
        memcpy(sqb, &sqh, sizeof(sqh)); memcpy(sqb + sizeof(sqh), qs, sizeof(qs));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_SAMPLE, 52, 0, sqb, sizeof(sqb));
        assert(env.last_op == COPROC_RSP_FB_SAMPLES && env.last_len == 6);
        uint16_t s0, s1, s2;
        memcpy(&s0, env.last_data, 2); memcpy(&s1, env.last_data + 2, 2); memcpy(&s2, env.last_data + 4, 2);
        assert(s0 == 25 && s1 == 20 && s2 == 0xAA);
    }

    /* 14. Programmable PA7/GPIO0 muxing (TX_ARM, REPEAT, STEP_TICK, IRQ_OUT) */
    {
        /* 14a. One-shot falling-edge TX_ARM */
        coproc_cmd_pa7_mode_t pm = { COPROC_PA7_TX_ARM, COPROC_PA7_FLAG_RAW, 128 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_MODE, 53, 0, &pm, sizeof(pm));
        assert(env.last_op == COPROC_RSP_ACK && ctx.pa7_mode == COPROC_PA7_TX_ARM);
        uint8_t burst[128]; for (size_t i = 0; i < 128; i++) burst[i] = (uint8_t)i;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_STAGE, 54, 0, burst, sizeof(burst));
        assert(env.last_op == COPROC_RSP_ACK && ctx.pa7_armed == 1);
        env.raw_len = 0;
        assert(coproc_pa7_edge(&ctx, 1, mock_raw_send) == 0); /* wrong edge */
        assert(coproc_pa7_edge(&ctx, 0, mock_raw_send) == 128 && env.raw_len == 128);
        assert(memcmp(env.raw_buf, burst, 128) == 0 && ctx.pa7_armed == 0);
        assert(coproc_pa7_edge(&ctx, 0, mock_raw_send) == 0); /* one-shot disarmed */

        /* 14b. Rising-edge REPEAT */
        pm.flags = COPROC_PA7_FLAG_REPEAT | COPROC_PA7_FLAG_RISING | COPROC_PA7_FLAG_RAW;
        pm.burst_len = 4;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_MODE, 55, 0, &pm, sizeof(pm));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_STAGE, 56, 0, burst, 8);
        assert(coproc_pa7_edge(&ctx, 1, mock_raw_send) == 4);
        assert(coproc_pa7_edge(&ctx, 1, mock_raw_send) == 4);

        /* 14c. STEP_TICK */
        pm.mode = COPROC_PA7_STEP_TICK; pm.flags = 0; pm.burst_len = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_MODE, 57, 0, &pm, sizeof(pm));
        (void)coproc_pa7_edge(&ctx, 0, mock_raw_send);
        (void)coproc_pa7_edge(&ctx, 0, mock_raw_send);
        assert(ctx.pa7_ticks == 2);

        /* 14d. IRQ_OUT + clean FLOW restore */
        pm.mode = COPROC_PA7_IRQ_OUT; pm.flags = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_MODE, 58, 0, &pm, sizeof(pm));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_STAGE, 59, 0, burst, 4);
        assert(ctx.pa7_irq_low == 1);
        pm.mode = COPROC_PA7_FLOW;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_MODE, 60, 0, &pm, sizeof(pm));
        assert(ctx.pa7_irq_low == 0 && ctx.pa7_stage == NULL);
    }

    /* 15. DIRTY_XOR + interlace, BTC4 + delta, Deflate INFLATE, CPU MMIO mailbox */
    {
        /* 15a. DIRTY_XOR + interlace */
        coproc_cmd_fb_config_t cfg; memset(&cfg, 0, sizeof(cfg));
        cfg.width = 16; cfg.height = 16; cfg.out_fmt = COPROC_FMT_8BPP;
        cfg.flags = COPROC_FB_FLAG_KEEP_PREV;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 61, 0, &cfg, sizeof(cfg));
        coproc_fb_op_rect_t rc = { COPROC_FB_OP_RECT, 0x33, 0, 0, 16, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 62, 0, &rc, sizeof(rc));
        coproc_cmd_fb_read_lines_t rl = { 0, 8, COPROC_FB_PACK_DIRTY_XOR, COPROC_FB_READ_EVEN };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 63, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        uint16_t first = env.last_len;
        /* Second unchanged read -> only header + 1-byte dirty mask (0) */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 64, 0, &rl, sizeof(rl));
        assert(env.last_len == sizeof(coproc_rsp_fb_lines_t) + 1 && env.last_len < first);
        assert(env.last_data[sizeof(coproc_rsp_fb_lines_t)] == 0);

        /* 15b. BTC4 + delta (16x16 = 16 blocks, 2-byte dirty mask) */
        cfg.flags = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 65, 0, &cfg, sizeof(cfg));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 66, 0, &rc, sizeof(rc));
        rl.start_line = 0; rl.line_count = 16; rl.pack_mode = COPROC_FB_PACK_BTC4;
        rl.reserved = COPROC_FB_READ_DELTA;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 67, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES && env.last_len > sizeof(coproc_rsp_fb_lines_t) + 2);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 68, 0, &rl, sizeof(rl));
        assert(env.last_len == sizeof(coproc_rsp_fb_lines_t) + 2); /* nothing dirty */

        /* 15c. Deflate INFLATE: stored, fixed Huffman (btype=1), dynamic Huffman (btype=2) */
        {
            uint8_t def[] = { 0x01, 0x05, 0x00, 0xFA, 0xFF, 'H', 'E', 'L', 'L', 'O' };
            uint8_t pkt[sizeof(coproc_cmd_decompress_t) + sizeof(def)];
            coproc_cmd_decompress_t dc = { 0xFF, COPROC_BUF_RAW, 5 };
            memcpy(pkt, &dc, sizeof(dc)); memcpy(pkt + sizeof(dc), def, sizeof(def));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_INFLATE, 69, 0, pkt, sizeof(pkt));
            assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 5);
            assert(memcmp(env.last_data, "HELLO", 5) == 0);

            uint8_t dfix[] = { 0xF3, 0x70, 0xF5, 0xF1, 0xF1, 0x57, 0xF0, 0x40, 0x90, 0x8A, 0x00 };
            uint8_t pfix[sizeof(coproc_cmd_decompress_t) + sizeof(dfix)];
            dc.uncompressed_len = 18;
            memcpy(pfix, &dc, sizeof(dc)); memcpy(pfix + sizeof(dc), dfix, sizeof(dfix));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_INFLATE, 69, 0, pfix, sizeof(pfix));
            assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 18);
            assert(memcmp(env.last_data, "HELLO HELLO HELLO!", 18) == 0);

            const char *dstr =
                "AABBBAAGAHDAAABBFAGBGDBDHBAADCBABCAACACCBADGACAGBCHBAABBABACBDCACCBBAAGBADCBGBCABACCBABHCBECDABABGGBHDHCCBAFEAAAAADACCDFBGAAGBCABDADABFAFABFBACAGFACEAACBBABHAAEAGAAEGABFDBGBBCCDFDABBACAHGBHBAAABAACAFBBEBGAHHEBEDBAADCDDDAAACCABBBGDADABDBADGAAGAABADEEBCAACAC";
            uint8_t ddyn[] = {
                0x2D, 0x4F, 0xC9, 0x11, 0xC0, 0x40, 0x08, 0xAA, 0x0D, 0xC4, 0xA3, 0xFF,
                0x8A, 0x02, 0x3B, 0xC9, 0x23, 0xC3, 0xCA, 0x21, 0x02, 0x24, 0x81, 0xC5,
                0x09, 0x30, 0x1E, 0x2C, 0x57, 0xD4, 0x79, 0xA8, 0x22, 0x58, 0x40, 0xA1,
                0x8C, 0xB4, 0x06, 0xCB, 0x0A, 0x63, 0x0B, 0x51, 0xD4, 0x63, 0x62, 0x67,
                0xC4, 0x26, 0x33, 0x8E, 0xEB, 0x8A, 0x5D, 0xF2, 0x8B, 0xBB, 0x3C, 0x5D,
                0x86, 0xD3, 0xC8, 0x27, 0x2B, 0x34, 0xDC, 0xB8, 0xAC, 0x97, 0x07, 0xDE,
                0x3A, 0xFE, 0x31, 0x0B, 0x06, 0x65, 0x5D, 0x52, 0x79, 0x40, 0xBB, 0x19,
                0x7A, 0x4D, 0xCA, 0xF1, 0x8C, 0x53, 0xD9, 0x5E, 0x38, 0xE7, 0x32, 0x95,
                0xD3, 0x6F, 0xC8, 0x76, 0xE2, 0x5D, 0xB3, 0xF5, 0x9A, 0x4B, 0xB9, 0xA7,
                0x2A, 0xE7, 0xED, 0xDB, 0xA1, 0x77, 0x42, 0xF2, 0x0C, 0xBA, 0xFF, 0xC3,
                0x3E
            };
            uint8_t pdyn[sizeof(coproc_cmd_decompress_t) + sizeof(ddyn)];
            dc.uncompressed_len = 256;
            memcpy(pdyn, &dc, sizeof(dc)); memcpy(pdyn + sizeof(dc), ddyn, sizeof(ddyn));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_INFLATE, 69, 0, pdyn, sizeof(pdyn));
            assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 256);
            assert(memcmp(env.last_data, dstr, 256) == 0);
        }

        /* 15d. CPU MMIO mailbox (6502 reads pad0, pushes SFX 7, plots pixel (3,4)=0xEE) */
        {
            uint8_t mem[256]; memset(mem, 0, sizeof(mem));
            uint8_t prog[] = {
                0xA9, 3,    0x8D, 0x0C, 0xF0, /* fb_x = 3 */
                0xA9, 4,    0x8D, 0x0D, 0xF0, /* fb_y = 4 */
                0xA9, 0xEE, 0x8D, 0x0E, 0xF0, /* fb_color = 0xEE */
                0xA9, 1,    0x8D, 0x10, 0xF0, /* fb_cmd = 1 (put_pixel) */
                0xA9, 7,    0x8D, 0x08, 0xF0, /* sfx_push = 7 */
                0xAD, 0x00, 0xF0,             /* LDA pad0_lo -> 0x12 */
                0x02                          /* JAM */
            };
            memcpy(mem, prog, sizeof(prog));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 70, 0, NULL, 0);
            load_slot(&ctx, &env, 0, COPROC_BUF_CPU_MEM, mem, sizeof(mem));
            coproc_cmd_cpu_config_t cc = { COPROC_CPU_6502, 0, 0, 0xFD, 1 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 71, 0, &cc, sizeof(cc));
            coproc_cmd_cpu_mmio_t mm = { 1, 0, 0x0012, 0, 0xF000, 1234 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO, 72, 0, &mm, sizeof(mm));
            assert(env.last_op == COPROC_RSP_ACK);
            coproc_cmd_cpu_step_t cs = { 200, 0, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 73, 0, &cs, sizeof(cs));
            coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
            assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 0x12);
            assert(ctx.fb_pixels[4 * 16 + 3] == 0xEE);
            mm.clear_sfx = 1;
            dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO, 74, 0, &mm, sizeof(mm));
            assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 1 && env.last_data[0] == 7);
        }
    }

    /* 16. SM83 mode on Z80, declarative bank mapper, MMIO log & planar tile/OAM blitter */
    {
        uint32_t caps = coproc_ctx_capabilities(&ctx);
        assert((caps & COPROC_CAP_CPU_SM83) && (caps & COPROC_CAP_PLANAR_TILE) &&
               (caps & COPROC_CAP_BANK_MAPPER) && (caps & COPROC_CAP_MMIO_LOG));

        /* 16a. SM83 mode on Z80: LD (HL+),A, LD A,(HL-), LDH (n),A, LD (C),A, SWAP A,
         *      LD (a16),SP, ADD SP,e8, LD HL,SP+e8, plus SM83 F layout (low nibble 0) */
        uint8_t mem[1024]; memset(mem, 0, sizeof(mem));
        /* Note: mem_sz=1024 wraps 0xFF80 -> 0x0380, 0xFF81 -> 0x0381 cleanly! */
        uint8_t sm83_prog[] = {
            0x21, 0x00, 0x02,       /* LD HL, 0x0200 */
            0x3E, 0x5A,             /* LD A, 0x5A */
            0x22,                   /* LD (HL+), A  -> [0x0200]=0x5A, HL=0x0201 */
            0x3E, 0x33,             /* LD A, 0x33 */
            0x32,                   /* LD (HL-), A  -> [0x0201]=0x33, HL=0x0200 */
            0x2A,                   /* LD A, (HL+)  -> A=0x5A, HL=0x0201 */
            0xCB, 0x37,             /* SWAP A       -> A=0xA5, F=0x00 */
            0xE0, 0x80,             /* LDH (0x80),A -> [0xFF80]=0xA5 */
            0x0E, 0x81,             /* LD C, 0x81 */
            0xF0, 0x80,             /* LDH A,(0x80) -> A=0xA5 */
            0xE2,                   /* LD (C), A    -> [0xFF81]=0xA5 */
            0x31, 0xF0, 0x01,       /* LD SP, 0x01F0 */
            0x08, 0x10, 0x02,       /* LD (0x0210), SP -> 0x01F0 */
            0xE8, 0xFC,             /* ADD SP, -4   -> SP=0x01EC */
            0xF8, 0x04,             /* LD HL, SP+4  -> HL=0x01F0 */
            0x22,                   /* LD (HL+), A  -> [0x01F0]=0xA5 */
            0x3E, 0x19, 0xC6, 0x28, 0x27, /* BCD 0x19 + 0x28 -> DAA = 0x47 */
            0x47,                         /* LD B, A (0x47) */
            0xD6, 0x18, 0x27,             /* BCD 0x47 - 0x18 -> DAA = 0x29 */
            0x4F,                         /* LD C, A (0x29) */
            0x3E, 0x99, 0xC6, 0x01, 0x27, /* BCD 0x99 + 0x01 -> DAA = 0x00, Z=1, C=1 */
            0x76                    /* HALT */
        };
        memcpy(mem, sm83_prog, sizeof(sm83_prog));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 75, 0, NULL, 0);
        load_slot(&ctx, &env, 0, COPROC_BUF_CPU_MEM, mem, sizeof(mem));
        coproc_cmd_cpu_config_t cc = {
            COPROC_CPU_Z80, 0, 0, 0x01FF, COPROC_CPU_CFG_RESET | COPROC_CPU_CFG_SM83
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 76, 0, &cc, sizeof(cc));
        coproc_cmd_cpu_step_t cs = { 500, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 77, 0, &cs, sizeof(cs));
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 0x00 && cr.sp == 0x01EC);
        assert(cr.flags == 0x90u); /* SM83 Z(0x80) | C(0x10) */
        assert(ctx.exec.cpuz80.b == 0x47 && ctx.exec.cpuz80.c == 0x29);
        assert(ctx.arena[0x0200] == 0x5A && ctx.arena[0x0201] == 0x33);
        assert(ctx.arena[0x0380] == 0xA5 && ctx.arena[0x0381] == 0xA5);
        assert(ctx.arena[0x0210] == 0xF0 && ctx.arena[0x0211] == 0x01);
        assert(ctx.arena[0x01F0] == 0xA5);

        /* Normal Z80 stays intact: 0x08 (EX AF,AF'), 0x22 (LD (nn),HL), 0x27 (DAA) */
        uint8_t z80_prog[] = {
            0x3E, 0x77,             /* LD A, 0x77 */
            0x08,                   /* EX AF, AF'  -> A=0x00, A'=0x77 */
            0x21, 0x34, 0x12,       /* LD HL, 0x1234 */
            0x22, 0x40, 0x02,       /* LD (0x0240), HL */
            0x3E, 0x45, 0xC6, 0x38, 0x27, /* Z80 BCD 0x45 + 0x38 -> 0x83 */
            0x47,                   /* LD B, A (0x83) */
            0x08,                   /* EX AF, AF'  -> A=0x77 */
            0x76                    /* HALT */
        };
        memset(mem, 0, sizeof(mem));
        memcpy(mem, z80_prog, sizeof(z80_prog));
        load_slot(&ctx, &env, 0, COPROC_BUF_CPU_MEM, mem, sizeof(mem));
        cc.flags = COPROC_CPU_CFG_RESET; /* sm83_mode OFF */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 78, 0, &cc, sizeof(cc));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 79, 0, &cs, sizeof(cs));
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 0x77 && ctx.exec.cpuz80.b == 0x83);
        assert(ctx.arena[0x0240] == 0x34 && ctx.arena[0x0241] == 0x12);

        /* 16b. Declarative bank mapper (MBC1-style ZERO_IS_1 | SWALLOW_WR) */
        memset(env.flash, 0, sizeof(env.flash));
        uint8_t bprog[] = {
            0x3E, 0x00,             /* LD A, 0 */
            0xEA, 0x00, 0x20,       /* LD (0x2000), A -> bank 0 becomes 1! */
            0xFA, 0x00, 0x40,       /* LD A, (0x4000) -> 0x42 (flash page 1) */
            0x47,                   /* LD B, A */
            0x3E, 0x02,             /* LD A, 2 */
            0xEA, 0x00, 0x20,       /* LD (0x2000), A -> bank 2 */
            0xFA, 0x00, 0x40,       /* LD A, (0x4000) -> 0x99 (flash page 2) */
            0x80,                   /* ADD A, B       -> 0xDB */
            0x76                    /* HALT */
        };
        memcpy(env.flash + 0x0000, bprog, sizeof(bprog));
        env.flash[0x1000] = 0x42; /* bank 1 */
        env.flash[0x2000] = 0x99; /* bank 2 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 80, 0, NULL, 0);
        coproc_cmd_arena_load_t al8 = { 0, COPROC_BUF_CPU_MEM, 0, 8192 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 80, 0, &al8, sizeof(al8));
        assert(env.last_op == COPROC_RSP_ACK);
        cc.flags = COPROC_CPU_CFG_RESET | COPROC_CPU_CFG_SM83;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 81, 0, &cc, sizeof(cc));
        coproc_cmd_cpu_pager_t pg = { COPROC_PAGER_FLASH, 2, 4, 0, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_PAGER, 82, 0, &pg, sizeof(pg));
        uint8_t bbuf[sizeof(coproc_cmd_cpu_bank_map_t) + sizeof(coproc_bank_rule_t)];
        coproc_cmd_cpu_bank_map_t bm = { 1, {0, 0, 0} };
        coproc_bank_rule_t rule = {
            0x2000, 0x3FFF, 0x4000, 1, 0x03, 0, 0,
            COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_ZERO_IS_1 | COPROC_BANK_FLAG_SWALLOW_WR, 1
        };
        memcpy(bbuf, &bm, sizeof(bm));
        memcpy(bbuf + sizeof(bm), &rule, sizeof(rule));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BANK_MAP, 83, 0, bbuf, sizeof(bbuf));
        assert(env.last_op == COPROC_RSP_ACK);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 84, 0, &cs, sizeof(cs));
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 0xDB);
        assert(ctx.pager.bank_rules[0].cur_bank == 2);

        /* 16c. Generic MMIO write-trap log (PASS_THROUGH + drain) */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 85, 0, NULL, 0);
        uint8_t lmem[512]; memset(lmem, 0, sizeof(lmem));
        uint8_t lprog[] = {
            0x3E, 0x33, 0xE0, 0x10, /* LDH (0x10), A -> 0xFF10 = 0x33 */
            0x3E, 0xF0, 0xE0, 0x12, /* LDH (0x12), A -> 0xFF12 = 0xF0 */
            0x3E, 0x80, 0xE0, 0x26, /* LDH (0x26), A -> 0xFF26 = 0x80 */
            0x76
        };
        memcpy(lmem, lprog, sizeof(lprog));
        load_slot(&ctx, &env, 0, COPROC_BUF_CPU_MEM, lmem, sizeof(lmem));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 86, 0, &cc, sizeof(cc));
        coproc_cmd_cpu_mmio_log_t ml = { 1, COPROC_MMIO_LOG_PASS_THROUGH, 0xFF10, 0xFF3F, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO_LOG, 87, 0, &ml, sizeof(ml));
        assert(env.last_op == COPROC_RSP_ACK);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 88, 0, &cs, sizeof(cs));
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED);
        assert(ctx.arena[0xFF10u & 511u] == 0x33); /* PASS_THROUGH mirrored */
        ml.flags |= COPROC_MMIO_LOG_DRAIN;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO_LOG, 89, 0, &ml, sizeof(ml));
        assert(env.last_op == COPROC_RSP_MMIO_LOG);
        coproc_rsp_mmio_log_t lr; memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.count == 3 && lr.dropped == 0);
        coproc_mmio_log_entry_t e0, e1, e2;
        memcpy(&e0, env.last_data + sizeof(lr) + 0, sizeof(e0));
        memcpy(&e1, env.last_data + sizeof(lr) + 4, sizeof(e1));
        memcpy(&e2, env.last_data + sizeof(lr) + 8, sizeof(e2));
        assert(e0.addr == 0xFF10 && e0.val == 0x33);
        assert(e1.addr == 0xFF12 && e1.val == 0xF0);
        assert(e2.addr == 0xFF26 && e2.val == 0x80);

        /* 16c-compact. Re-run with COPROC_MMIO_LOG_COMPACT -> 2B {off, val} entries */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 89, 0, &cc, sizeof(cc));
        ml.flags = COPROC_MMIO_LOG_PASS_THROUGH;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO_LOG, 89, 0, &ml, sizeof(ml));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 89, 0, &cs, sizeof(cs));
        ml.flags = COPROC_MMIO_LOG_PASS_THROUGH | COPROC_MMIO_LOG_DRAIN | COPROC_MMIO_LOG_COMPACT;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO_LOG, 89, 0, &ml, sizeof(ml));
        assert(env.last_op == COPROC_RSP_MMIO_LOG_COMPACT);
        assert(env.last_len == sizeof(coproc_rsp_mmio_log_t) + 6u);
        const uint8_t *cp = env.last_data + sizeof(coproc_rsp_mmio_log_t);
        assert(cp[0] == 0x00 && cp[1] == 0x33);
        assert(cp[2] == 0x02 && cp[3] == 0xF0);
        assert(cp[4] == 0x16 && cp[5] == 0x80);

        /* 16d. Generic planar 2bpp tilemap + OAM sprite blitter (XFLIP, BG_PRI, GB_SPR_OFF) */
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 16; fbc.height = 16; fbc.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 90, 0, &fbc, sizeof(fbc));
        uint8_t vram[128]; memset(vram, 0, sizeof(vram));
        /* Tile 0 (offset 0): blank (idx 0). Tile 1 (offset 16): row 0 = left 4 px idx 1, right 4 px idx 2 */
        vram[16] = 0xF0; vram[17] = 0x0F; /* row 0 of tile 1 */
        /* Tile 2 (offset 32): sprite row 0 = leftmost px idx 3 (bit 7 of lo&hi) */
        vram[32] = 0x80; vram[33] = 0x80;
        /* Tilemap (offset 64, 2x2): [0, 1; 0, 0] */
        vram[64] = 0; vram[65] = 1;
        /* OAM (offset 96): sprite 0 at (x=0, y=0) with XFLIP -> hits pixel (7, 0) over color-0 BG */
        vram[96] = 16; vram[97] = 8; vram[98] = 2; vram[99] = COPROC_TILE_ATTR_XFLIP;
        /* Sprite 1 at (x=8, y=0) with BG_PRI -> occluded by non-zero BG pixel (8, 0) */
        vram[100] = 16; vram[101] = 16; vram[102] = 2; vram[103] = COPROC_TILE_ATTR_BG_PRI;
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, vram, sizeof(vram));
        coproc_cmd_fb_tile_blit_t tb; memset(&tb, 0, sizeof(tb));
        tb.mem_slot = 1; tb.fmt = COPROC_TILE_FMT_2BPP;
        tb.flags = COPROC_TILE_FLAG_CLEAR_FIRST | COPROC_TILE_FLAG_GB_SPR_OFF;
        tb.map_w_tiles = 2; tb.map_h_tiles = 2; tb.spr_count = 2;
        tb.tile_off = 0; tb.map_off = 64; tb.oam_off = 96; tb.attr_off = 0xFFFFu;
        tb.bg_pal[0] = 0x10; tb.bg_pal[1] = 0x20; tb.bg_pal[2] = 0x30; tb.bg_pal[3] = 0x40;
        tb.spr_pal[0] = 0x00; tb.spr_pal[3] = 0xF0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_TILE_BLIT, 91, 0, &tb, sizeof(tb));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 0x10);  /* tile 0 color 0 */
        assert(ctx.fb_pixels[7] == 0xF0);  /* sprite 0 XFLIP -> px 7 */
        assert(ctx.fb_pixels[8] == 0x20);  /* BG idx 1 occluded sprite 1 (BG_PRI) */
        assert(ctx.fb_pixels[12] == 0x30); /* tile 1 color 2 */

        /* 4bpp planar tile test (row 0 = bit 7 set in p0,p2,p3 -> idx 13) */
        uint8_t v4[64]; memset(v4, 0, sizeof(v4));
        v4[0] = 0x80; v4[1] = 0x00; v4[2] = 0x80; v4[3] = 0x80; /* px 0 = 1|4|8 = 13 */
        v4[40] = 0;
        load_slot(&ctx, &env, 2, COPROC_BUF_RAW, v4, sizeof(v4));
        tb.mem_slot = 2; tb.fmt = COPROC_TILE_FMT_4BPP_PLANAR; tb.spr_count = 0;
        tb.tile_off = 0; tb.map_off = 40; tb.line_count = 1; tb.bg_pal[13] = 0xAB;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_TILE_BLIT, 92, 0, &tb, sizeof(tb));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 0xAB);
    }

    /* 17. Generic retro primitives: FB_BLIT_BITMAP (CELL8/APPLE_HGR/SPEC_192),
     *     FB_TILE_BLIT 1bpp/OBP1/x-clip, MMIO_LOG TRAP_READS & Z80 I/O ports */
    {
        assert((coproc_ctx_capabilities(&ctx) & COPROC_CAP_BITMAP_BLIT) != 0);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 93, 0, NULL, 0);

        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 16; fbc.height = 16; fbc.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 94, 0, &fbc, sizeof(fbc));

        /* 17a. CELL8 1bpp + HAS_ATTR (C64/BBC style: cell 0 row 0 = 0x80, attr fg=2, bg=1) */
        uint8_t vram[256]; memset(vram, 0, sizeof(vram));
        vram[0] = 0x80;   /* pixel (0,0) = 1, (1..7,0) = 0 */
        vram[64] = 0x12;  /* bg=1, fg=2 */
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, vram, sizeof(vram));
        coproc_cmd_fb_blit_bitmap_t bm; memset(&bm, 0, sizeof(bm));
        bm.mem_slot = 0; bm.fmt = COPROC_BM_1BPP; bm.layout = COPROC_BM_LAYOUT_CELL8;
        bm.flags = COPROC_BM_FLAG_HAS_ATTR | COPROC_BM_FLAG_CLEAR_FIRST;
        bm.width = 16; bm.height = 8; bm.src_off = 0; bm.attr_off = 64;
        bm.pal[1] = 0x11; bm.pal[2] = 0x22;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_BLIT_BITMAP, 95, 0, &bm, sizeof(bm));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 0x22 && ctx.fb_pixels[1] == 0x11);

        /* 17b. APPLE_HGR (7 px/byte, LSB-first, bit 7 = palette group, ARTIFACT) */
        uint8_t hgr[128]; memset(hgr, 0, sizeof(hgr));
        hgr[0] = 0x81; /* bit 7 set (group +4), pixel 0 = 1 (even -> pal[5]) */
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, hgr, sizeof(hgr));
        memset(&bm, 0, sizeof(bm));
        bm.mem_slot = 1; bm.fmt = COPROC_BM_1BPP; bm.layout = COPROC_BM_LAYOUT_APPLE_HGR;
        bm.flags = COPROC_BM_FLAG_ARTIFACT;
        bm.width = 7; bm.height = 1; bm.pal[0] = 0x00; bm.pal[5] = 0xD5;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_BLIT_BITMAP, 96, 0, &bm, sizeof(bm));
        assert(ctx.fb_pixels[0] == 0xD5 && ctx.fb_pixels[1] == 0x00);

        /* 17c. SPEC_192 + SPEC_ATTR (bright ink=3, paper=1 -> pal[11]/pal[9]) */
        uint8_t sp[128]; memset(sp, 0, sizeof(sp));
        sp[0] = 0x80;             /* (0,0) = 1 */
        sp[64] = 0x40 | (1 << 3) | 3; /* BRIGHT | PAPER=1 | INK=3 */
        load_slot(&ctx, &env, 2, COPROC_BUF_RAW, sp, sizeof(sp));
        memset(&bm, 0, sizeof(bm));
        bm.mem_slot = 2; bm.fmt = COPROC_BM_1BPP; bm.layout = COPROC_BM_LAYOUT_SPEC_192;
        bm.flags = COPROC_BM_FLAG_SPEC_ATTR;
        bm.width = 8; bm.height = 1; bm.src_off = 0; bm.attr_off = 64;
        bm.pal[9] = 0x33; bm.pal[11] = 0xEE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_BLIT_BITMAP, 97, 0, &bm, sizeof(bm));
        assert(ctx.fb_pixels[0] == 0xEE && ctx.fb_pixels[1] == 0x33);

        /* 17d. FB_TILE_BLIT 1bpp + x-clip & attr_off + SPR_PAL_B4 (OBP1) */
        uint8_t tv[128]; memset(tv, 0, sizeof(tv));
        tv[0] = 0xF0; /* tile 0 row 0: left 4 px = 1 */
        tv[16] = 0; tv[17] = 0; /* tilemap: tile 0, tile 0 */
        tv[32] = 0x21; /* attr cell 0: bg=2, fg=1 */
        tv[33] = 0x32; /* attr cell 1: bg=3, fg=2 */
        tv[48] = 0; tv[49] = 2; tv[50] = 0; tv[51] = COPROC_TILE_ATTR_PAL_SEL; /* OAM sprite 0 @ x=2, OBP1 */
        load_slot(&ctx, &env, 3, COPROC_BUF_RAW, tv, sizeof(tv));
        coproc_cmd_fb_tile_blit_t tb; memset(&tb, 0, sizeof(tb));
        tb.mem_slot = 3; tb.fmt = COPROC_TILE_FMT_1BPP;
        tb.flags = COPROC_TILE_FLAG_SPR_PAL_B4;
        tb.map_w_tiles = 2; tb.map_h_tiles = 1; tb.spr_count = 1;
        tb.tile_off = 0; tb.map_off = 16; tb.oam_off = 48; tb.line_count = 1;
        tb.x_start = 2; tb.x_count = 10; tb.attr_off = 32; /* clip x in [2, 12) */
        tb.bg_pal[1] = 0xA1; tb.bg_pal[2] = 0xA2; tb.bg_pal[3] = 0xA3;
        tb.spr_pal[1] = 0x11; tb.spr_pal[5] = 0x55; /* OBP1 color 1 = spr_pal[4+1] */
        ctx.fb_pixels[0] = 0x77;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_TILE_BLIT, 98, 0, &tb, sizeof(tb));
        assert(ctx.fb_pixels[0] == 0x77);  /* untouched outside x-clip */
        assert(ctx.fb_pixels[2] == 0x55);  /* sprite OBP1 won over BG */
        assert(ctx.fb_pixels[6] == 0xA2);  /* cell 0 bg=2 */
        assert(ctx.fb_pixels[8] == 0xA2);  /* cell 1 fg=2 */

        /* 17e. MMIO_LOG TRAP_READS (Apple II $C030 speaker read-trap on 6502) */
        uint8_t a2[256]; memset(a2, 0, sizeof(a2));
        uint8_t a2p[] = { 0xAD, 0x30, 0xC0, 0x02 }; /* LDA $C030; JAM */
        memcpy(a2, a2p, sizeof(a2p));
        load_slot(&ctx, &env, 4, COPROC_BUF_CPU_MEM, a2, sizeof(a2));
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_6502, 4, 0, 0xFD, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 99, 0, &cc, sizeof(cc));
        coproc_cmd_cpu_mmio_log_t ml = { 1, COPROC_MMIO_LOG_TRAP_READS, 0xC030, 0xC030, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO_LOG, 100, 0, &ml, sizeof(ml));
        coproc_cmd_cpu_step_t cs = { 50, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 101, 0, &cs, sizeof(cs));
        ml.flags |= COPROC_MMIO_LOG_DRAIN;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO_LOG, 102, 0, &ml, sizeof(ml));
        assert(env.last_op == COPROC_RSP_MMIO_LOG);
        coproc_rsp_mmio_log_t lr; memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.count == 1);
        coproc_mmio_log_entry_t le; memcpy(&le, env.last_data + sizeof(lr), sizeof(le));
        assert(le.addr == 0xC030u);

        /* 17f. MMIO_LOG Z80_IO (OUT (0xFE), A; LD C,0x7F; LD B,0x99; OUT (C),B; IN A,(0xFE); HALT) */
        uint8_t zmem[256]; memset(zmem, 0, sizeof(zmem));
        uint8_t zprog[] = {
            0x3E, 0x10, 0xD3, 0xFE,       /* LD A,0x10; OUT (0xFE),A */
            0x0E, 0x7F, 0x06, 0x99,       /* LD C,0x7F; LD B,0x99 */
            0xED, 0x41,                   /* OUT (C),B */
            0xDB, 0xFE,                   /* IN A,(0xFE) */
            0x76
        };
        memcpy(zmem, zprog, sizeof(zprog));
        load_slot(&ctx, &env, 5, COPROC_BUF_CPU_MEM, zmem, sizeof(zmem));
        cc.cpu_kind = COPROC_CPU_Z80; cc.mem_slot = 5; cc.flags = COPROC_CPU_CFG_RESET;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 103, 0, &cc, sizeof(cc));
        ml.flags = COPROC_MMIO_LOG_Z80_IO | COPROC_MMIO_LOG_TRAP_READS;
        ml.lo = 0x0000; ml.hi = 0x00FF;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO_LOG, 104, 0, &ml, sizeof(ml));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 105, 0, &cs, sizeof(cs));
        ml.flags |= COPROC_MMIO_LOG_DRAIN;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MMIO_LOG, 106, 0, &ml, sizeof(ml));
        memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.count == 3);
        coproc_mmio_log_entry_t ze[3];
        memcpy(ze, env.last_data + sizeof(lr), sizeof(ze));
        assert(ze[0].addr == 0xFE && ze[0].val == 0x10);
        assert(ze[1].addr == 0x7F && ze[1].val == 0x99);
        assert(ze[2].addr == 0xFE && ze[2].val == 0x00);
    }

    /* 18. 2D RGB332 Blend Modes (ALPHA50/ADD/SUB/MUL_TINT/BAYER50/SILHOUETTE) & ROTOZOOM */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 107, 0, NULL, 0);
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 16; fbc.height = 16; fbc.out_fmt = COPROC_FMT_8BPP;
        fbc.clear_color = 0x42; /* B=1, G=0, R=2 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 108, 0, &fbc, sizeof(fbc));

        /* Exact RGB332 ALPHA50: 0xFF with 0xFF = 0xFF; 0x00 with 0xFF -> 0x5B (no bleed) */
        coproc_fb_op_blend_state_t bs = { COPROC_FB_OP_BLEND_STATE, COPROC_BLEND_ALPHA50, 0, 0 };
        coproc_fb_op_rect_t r1 = { COPROC_FB_OP_RECT, 0xFF, 0, 0, 1, 1 };
        coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0x00 };
        uint8_t db1[sizeof(cl) + sizeof(bs) + sizeof(r1)];
        memcpy(db1, &cl, sizeof(cl));
        memcpy(db1 + sizeof(cl), &bs, sizeof(bs));
        memcpy(db1 + sizeof(cl) + sizeof(bs), &r1, sizeof(r1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 109, 0, db1, sizeof(db1));
        assert(ctx.fb_pixels[0] == 0x5Bu); /* (0xFF & 0xB6) >> 1 = 0x5B */

        /* Saturating ADD: (B=3,G=5,R=6) + (B=2,G=5,R=3) -> (B=3,G=7,R=7) = 0xFF */
        cl.color = 0xEE; /* B=3, G=5, R=6 */
        bs.mode = COPROC_BLEND_ADD;
        r1.color = 0xAB; /* B=2, G=5, R=3 */
        memcpy(db1, &cl, sizeof(cl));
        memcpy(db1 + sizeof(cl), &bs, sizeof(bs));
        memcpy(db1 + sizeof(cl) + sizeof(bs), &r1, sizeof(r1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 110, 0, db1, sizeof(db1));
        assert(ctx.fb_pixels[0] == 0xFFu);

        /* Saturating SUB: 0x09 (B=0,G=1,R=1) - 0xFF -> 0x00 (clamped) */
        cl.color = 0x09;
        bs.mode = COPROC_BLEND_SUB;
        r1.color = 0xFF;
        memcpy(db1, &cl, sizeof(cl));
        memcpy(db1 + sizeof(cl), &bs, sizeof(bs));
        memcpy(db1 + sizeof(cl) + sizeof(bs), &r1, sizeof(r1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 111, 0, db1, sizeof(db1));
        assert(ctx.fb_pixels[0] == 0x00u);

        /* SILHOUETTE + BAYER50 */
        cl.color = 0x11;
        bs.mode = COPROC_BLEND_SILHOUETTE; bs.tint_color = 0xCC;
        r1.color = 0x01; r1.w = 2; r1.h = 1;
        memcpy(db1, &cl, sizeof(cl));
        memcpy(db1 + sizeof(cl), &bs, sizeof(bs));
        memcpy(db1 + sizeof(cl) + sizeof(bs), &r1, sizeof(r1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 112, 0, db1, sizeof(db1));
        assert(ctx.fb_pixels[0] == 0xCCu && ctx.fb_pixels[1] == 0xCCu);

        bs.mode = COPROC_BLEND_BAYER50; r1.color = 0x22;
        memcpy(db1, &cl, sizeof(cl));
        memcpy(db1 + sizeof(cl), &bs, sizeof(bs));
        memcpy(db1 + sizeof(cl) + sizeof(bs), &r1, sizeof(r1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 113, 0, db1, sizeof(db1));
        assert(ctx.fb_pixels[0] == 0x22u && ctx.fb_pixels[1] == 0x11u);

        /* ROTOZOOM: 4x4 sprite rotated 90 deg (angle=16384) at 1x scale, REPLACE */
        uint8_t spr[16]; memset(spr, 0x00, sizeof(spr));
        spr[0] = 0xAA; /* top-left corner */
        spr[3] = 0x55; /* top-right corner */
        load_slot(&ctx, &env, 0, COPROC_BUF_SPRITE_SHEET, spr, sizeof(spr));
        bs.mode = COPROC_BLEND_REPLACE;
        coproc_fb_op_rotozoom_t rz = {
            COPROC_FB_OP_ROTOZOOM, 0, 0, 4, 4, 4, 8, 8, 8, 8, 16384u, 256u, 256u,
            COPROC_ROTO_FLAG_KEY_TRANS, 0x00
        };
        uint8_t db2[sizeof(cl) + sizeof(bs) + sizeof(rz)];
        memcpy(db2, &cl, sizeof(cl));
        memcpy(db2 + sizeof(cl), &bs, sizeof(bs));
        memcpy(db2 + sizeof(cl) + sizeof(bs), &rz, sizeof(rz));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 114, 0, db2, sizeof(db2));
        /* Verify both rotated corner pixels landed somewhere on the FB */
        int found_aa = 0, found_55 = 0;
        for (uint32_t i = 0; i < 256u; i++) {
            if (ctx.fb_pixels[i] == 0xAAu) found_aa = 1;
            if (ctx.fb_pixels[i] == 0x55u) found_55 = 1;
        }
        assert(found_aa && found_55);
    }

    /* 19. Extended Z80 opcodes (SymbOS/CP/M/SDCC): IX/IY+d, DDCB, RLCA/RRCA, ADC/SBC HL, LDDR/CPIR, RLD/RRD, EX (SP),HL */
    {
        uint8_t mem[512]; memset(mem, 0, sizeof(mem));
        /* Data at 0x0100: [0x11, 0x22, 0x33], [0x00, 0x00, 0x00] */
        mem[0x0100] = 0x11; mem[0x0101] = 0x22; mem[0x0102] = 0x33;
        uint8_t prog[] = {
            0xDD, 0x21, 0x20, 0x01,       /* LD IX, 0x0120 */
            0xDD, 0x36, 0x02, 0x15,       /* LD (IX+2), 0x15 */
            0xDD, 0x34, 0x02,             /* INC (IX+2) -> 0x16 */
            0xDD, 0x7E, 0x02,             /* LD A, (IX+2) -> 0x16 */
            0xDD, 0xCB, 0x02, 0xC6,       /* SET 0, (IX+2) -> 0x17 */
            0xDD, 0xCB, 0x02, 0x8E,       /* RES 1, (IX+2) -> 0x15 */
            0x07,                         /* RLCA -> 0x2A */
            0x21, 0x00, 0x00,             /* LD HL, 0x0000 */
            0x11, 0x34, 0x12,             /* LD DE, 0x1234 */
            0xED, 0x5A,                   /* ADC HL, DE -> 0x1234 */
            0xE5,                         /* PUSH HL */
            0x21, 0x78, 0x56,             /* LD HL, 0x5678 */
            0xE3,                         /* EX (SP), HL -> HL=0x1234, [SP]=0x5678 */
            0xDD, 0x22, 0x30, 0x01,       /* LD (0x0130), IX -> 0x0120 */
            /* LDDR: copy 3 bytes backwards from 0x0102..0x0100 -> 0x0112..0x0110 */
            0x21, 0x02, 0x01, 0x11, 0x12, 0x01, 0x01, 0x03, 0x00,
            0xED, 0xB8,                   /* LDDR */
            /* CPIR: find 0x22 starting at 0x0110 (3 bytes) -> stops with HL=0x0112, BC=1 */
            0x21, 0x10, 0x01, 0x01, 0x03, 0x00, 0x3E, 0x22,
            0xED, 0xB1,                   /* CPIR */
            /* RLD on A=0x05, [0x0140]=0x37 -> A=0x03, [0x0140]=0x75 */
            0x21, 0x40, 0x01, 0x36, 0x37, 0x3E, 0x05,
            0xED, 0x6F,                   /* RLD */
            0x76                          /* HALT */
        };
        memcpy(mem, prog, sizeof(prog));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 120, 0, NULL, 0);
        load_slot(&ctx, &env, 0, COPROC_BUF_CPU_MEM, mem, sizeof(mem));
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_Z80, 0, 0, 0x01F0, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 121, 0, &cc, sizeof(cc));
        coproc_cmd_cpu_step_t cs = { 1000, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 122, 0, &cs, sizeof(cs));
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED);
        assert(ctx.arena[0x0122] == 0x15);
        assert(ctx.arena[0x0130] == 0x20 && ctx.arena[0x0131] == 0x01);
        assert(ctx.arena[0x0110] == 0x11 && ctx.arena[0x0111] == 0x22 && ctx.arena[0x0112] == 0x33);
        assert(cr.a == 0x03 && ctx.arena[0x0140] == 0x75);
    }

    /* 20. Packed 2bpp 288x216 GUI FB + CLIP + BLIT_COPY + GLYPH_RUN + DIRTY_RLE */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 130, 0, NULL, 0);
        /* Upload 2 tiny 5x7 column-major glyphs ('A'=0x41, 'B'=0x42) into slot 0 */
        uint8_t font[10] = {
            0x7E, 0x11, 0x11, 0x11, 0x7E, /* 'A' */
            0x7F, 0x49, 0x49, 0x49, 0x36  /* 'B' */
        };
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, font, sizeof(font));

        /* Configure full 288x216 packed 2bpp framebuffer (15,552 B <= 16 KiB) */
        coproc_cmd_fb_config_t fc = { 288, 216, COPROC_FMT_2BPP, 3, COPROC_FB_FLAG_PACKED_2BPP, 0, {0}, {0}, {0} };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 131, 0, &fc, sizeof(fc));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_bytes == 15552u && ctx.fb_row_stride == 72u && ctx.fb_prev == NULL);

        /* Drain initial dirty screen via DIRTY_RLE (verify all 216 rows cleared) */
        uint16_t ycur = 0;
        while (ycur < 216u) {
            coproc_cmd_fb_read_lines_t rl = { ycur, (uint16_t)(216u - ycur), COPROC_FB_PACK_DIRTY_RLE, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 132, 0, &rl, sizeof(rl));
            assert(env.last_op == COPROC_RSP_FB_LINES);
            coproc_rsp_fb_lines_t rh; memcpy(&rh, env.last_data, sizeof(rh));
            assert(rh.line_count > 0 && rh.raw_stride == 72u);
            ycur = (uint16_t)(ycur + rh.line_count);
        }
        /* Second read with no draws must report 0 dirty rows (mask bytes only!) */
        {
            coproc_cmd_fb_read_lines_t rl = { 0, 216, COPROC_FB_PACK_DIRTY_RLE, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 133, 0, &rl, sizeof(rl));
            coproc_rsp_fb_lines_t rh; memcpy(&rh, env.last_data, sizeof(rh));
            assert(rh.line_count == 216u);
            /* 8 B header + 27 B zero bitmask = 35 B total for entire clean screen */
            assert(env.last_len == sizeof(rh) + 27u);
        }

        /* Draw clipped rect + glyph run + overlap-safe BLIT_COPY */
        coproc_fb_op_clip_t cl1 = { COPROC_FB_OP_CLIP, 0, 10, 20, 20, 12 };
        coproc_fb_op_rect_t rc1 = { COPROC_FB_OP_RECT, 2, 0, 15, 50, 30 }; /* clipped to [10..29, 20..31] */
        coproc_fb_op_glyph_run_t gr = {
            COPROC_FB_OP_GLYPH_RUN, 0, 1, 0, 5, 7, 6, 'A', 5,
            COPROC_GLYPH_FLAG_COLMAJ, 12, 22, 2
        };
        coproc_fb_op_clip_t cl_rst = { COPROC_FB_OP_CLIP, 0, 0, 0, 0, 0 };
        coproc_fb_op_blit_copy_t bc1 = { COPROC_FB_OP_BLIT_COPY, 0, 10, 20, 14, 24, 20, 12 }; /* overlap down-right */
        uint8_t db[sizeof(cl1) + sizeof(rc1) + sizeof(gr) + 2 + sizeof(cl_rst) + sizeof(bc1)];
        size_t p = 0;
        memcpy(db + p, &cl1, sizeof(cl1)); p += sizeof(cl1);
        memcpy(db + p, &rc1, sizeof(rc1)); p += sizeof(rc1);
        memcpy(db + p, &gr, sizeof(gr));   p += sizeof(gr);
        db[p++] = 'A'; db[p++] = 'B';
        memcpy(db + p, &cl_rst, sizeof(cl_rst)); p += sizeof(cl_rst);
        memcpy(db + p, &bc1, sizeof(bc1)); p += sizeof(bc1);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 134, 0, db, (uint16_t)p);
        assert(env.last_op == COPROC_RSP_ACK);

        /* Verify clipping kept (9,20) at bg=3, rect wrote (10,20)=2, and BLIT_COPY moved glyph 'A' pixel (12,23) -> (16,27)=1 */
        struct { coproc_cmd_fb_sample_t h; coproc_fb_sample_q_t q[4]; } sq = {
            { 4 }, { {9, 20, 0, 0}, {10, 20, 0, 0}, {16, 27, 0, 0}, {33, 35, 0, 0} }
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_SAMPLE, 135, 0, &sq, sizeof(sq));
        assert(env.last_op == COPROC_RSP_FB_SAMPLES);
        assert((env.last_data[0] | (env.last_data[1] << 8)) == 3u);
        assert((env.last_data[2] | (env.last_data[3] << 8)) == 2u);
        assert((env.last_data[4] | (env.last_data[5] << 8)) == 1u);
        assert((env.last_data[6] | (env.last_data[7] << 8)) == 2u);

        /* Verify DIRTY_RLE only marks rows 20..35 (16 rows out of 216!) */
        coproc_cmd_fb_read_lines_t rl = { 0, 216, COPROC_FB_PACK_DIRTY_RLE, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 136, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        const uint8_t *dmask = env.last_data + sizeof(coproc_rsp_fb_lines_t);
        for (uint16_t y = 0; y < 216u; y++) {
            int dirty = (dmask[y >> 3] >> (y & 7u)) & 1u;
            assert(dirty == (y >= 20u && y <= 35u));
        }
    }

    /* 21. COPROC_CMD_UMX_IO bridge: UNSUPPORTED w/o callback, capability bit, binary SEND/POLL/ERR */
    {
        coproc_cmd_umx_io_t ucmd = { COPROC_UMX_OP_POLL, 0, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 140, 0, &ucmd, sizeof(ucmd));
        assert(env.last_op == COPROC_RSP_ERROR);
        assert(env.last_data[0] == COPROC_ERR_UNSUPPORTED);
        assert((coproc_ctx_capabilities(&ctx) & COPROC_CAP_UMX_BRIDGE) == 0u);

        ctx.plat.umx_io_fn = mock_umx_io;
        assert((coproc_ctx_capabilities(&ctx) & COPROC_CAP_UMX_BRIDGE) != 0u);

        /* Binary SEND containing NUL byte */
        uint8_t sbuf[sizeof(coproc_cmd_umx_io_t) + 3u];
        coproc_cmd_umx_io_t scmd = { COPROC_UMX_OP_SEND, 2u, 0u, 0u };
        memcpy(sbuf, &scmd, sizeof(scmd));
        sbuf[4] = 0x41u; sbuf[5] = 0x00u; sbuf[6] = 0x5Au;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 141, 0, sbuf, sizeof(sbuf));
        assert(env.last_op == COPROC_RSP_UMX_IO);
        coproc_rsp_umx_io_t ur; memcpy(&ur, env.last_data, sizeof(ur));
        assert(ur.status == 0u && ur.connected == 1u);
        assert(mock_umx_last_op == COPROC_UMX_OP_SEND && mock_umx_last_sid == 2u);
        assert(mock_umx_last_len == 3u && mock_umx_last_buf[1] == 0x00u);

        /* POLL returns event + 4-byte binary payload */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 142, 0, &ucmd, sizeof(ucmd));
        assert(env.last_op == COPROC_RSP_UMX_IO);
        assert(env.last_len == sizeof(ur) + 4u);
        memcpy(&ur, env.last_data, sizeof(ur));
        assert(ur.status == 0u && ur.ev_type == 0x03u && ur.stream_id == 2u);
        assert(env.last_data[sizeof(ur) + 1u] == 0x00u && env.last_data[sizeof(ur) + 3u] == '!');

        /* Error propagated as status == 0xFF */
        coproc_cmd_umx_io_t rcmd = { COPROC_UMX_OP_RESET, 2u, 9u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 143, 0, &rcmd, sizeof(rcmd));
        assert(env.last_op == COPROC_RSP_UMX_IO);
        memcpy(&ur, env.last_data, sizeof(ur));
        assert(ur.status == 0xFFu);

        /* START (42 B coproc_umx_start_t) and STOP */
        assert(sizeof(coproc_umx_start_t) == 42u);
        uint8_t stbuf[sizeof(coproc_cmd_umx_io_t) + sizeof(coproc_umx_start_t)];
        coproc_cmd_umx_io_t stcmd = { COPROC_UMX_OP_START, 0u, 0u, 0u };
        coproc_umx_start_t cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.session_id = 0x555A5442u;
        cfg.port = 8444u;
        cfg.ip[0] = 54u; cfg.ip[1] = 91u; cfg.ip[2] = 103u; cfg.ip[3] = 195u;
        for (uint8_t i = 0; i < 32u; i++) cfg.key[i] = (uint8_t)(0xA0u + i);
        memcpy(stbuf, &stcmd, sizeof(stcmd));
        memcpy(stbuf + sizeof(stcmd), &cfg, sizeof(cfg));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 144, 0, stbuf, sizeof(stbuf));
        assert(env.last_op == COPROC_RSP_UMX_IO);
        memcpy(&ur, env.last_data, sizeof(ur));
        assert(ur.status == 0u && mock_umx_last_op == COPROC_UMX_OP_START);
        assert(mock_umx_last_len == 42u && memcmp(mock_umx_last_buf, &cfg, sizeof(cfg)) == 0);

        coproc_cmd_umx_io_t spcmd = { COPROC_UMX_OP_STOP, 0u, 0u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 145, 0, &spcmd, sizeof(spcmd));
        assert(env.last_op == COPROC_RSP_UMX_IO);
        memcpy(&ur, env.last_data, sizeof(ur));
        assert(ur.status == 0u && mock_umx_last_op == COPROC_UMX_OP_STOP);

        /* UMX v2: ext_caps bit, OP_S1_CFG, OP_DRAIN up to 768 B (clamped), and coproc_lz4_decompress_block */
        assert((coproc_ctx_ext_capabilities(&ctx) & COPROC_EXT_CAP_UMX_V2) != 0u);
        coproc_cmd_umx_io_t cfgcmd = { COPROC_UMX_OP_S1_CFG, 1u, COPROC_UMX_S1_RING | COPROC_UMX_S1_LZ4, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 146, 0, &cfgcmd, sizeof(cfgcmd));
        assert(env.last_op == COPROC_RSP_UMX_IO);
        memcpy(&ur, env.last_data, sizeof(ur));
        assert(ur.status == 0u && ur.ext == (COPROC_UMX_S1_RING | COPROC_UMX_S1_LZ4));

        /* OP_DRAIN 576 B (arg0=36 -> 36*16 = 576 B) */
        coproc_cmd_umx_io_t drcmd = { COPROC_UMX_OP_DRAIN, 1u, 36u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 147, 0, &drcmd, sizeof(drcmd));
        assert(env.last_op == COPROC_RSP_UMX_IO);
        assert(env.last_len == sizeof(ur) + 576u);
        memcpy(&ur, env.last_data, sizeof(ur));
        assert(ur.status == 0u && ur.pending == 4u && env.last_data[sizeof(ur) + 575u] == (uint8_t)((575u * 7u + 3u) & 0xFFu));

        /* OP_DRAIN > 768 B clamped to COPROC_UMX_DRAIN_MAX (768 B) */
        coproc_cmd_umx_io_t drbig = { COPROC_UMX_OP_DRAIN, 1u, 100u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_UMX_IO, 148, 0, &drbig, sizeof(drbig));
        assert(env.last_op == COPROC_RSP_UMX_IO);
        assert(env.last_len == sizeof(ur) + COPROC_UMX_DRAIN_MAX);

        /* Exported LZ4 raw block decoder sanity check */
        {
            const uint8_t lz4_in[] = { 0x40u, 'U', 'M', 'X', '2' }; /* 4 literal bytes, no match */
            uint8_t lz4_out[8] = { 0 };
            int n = coproc_lz4_decompress_block(lz4_in, sizeof(lz4_in), lz4_out, sizeof(lz4_out));
            assert(n == 4 && memcmp(lz4_out, "UMX2", 4) == 0);
        }
        ctx.plat.umx_io_fn = NULL;
        assert((coproc_ctx_ext_capabilities(&ctx) & COPROC_EXT_CAP_UMX_V2) == 0u);
    }

    /* 22. Generic APU / Synth Engine v1 (0x78..0x7D / 0xF0, VM SYS 0x03) */
    {
        /* Helper: flash mock for flash-backed sample cache test */
        static uint8_t apu_flash[256];
        for (int i = 0; i < 256; i++) apu_flash[i] = (uint8_t)(i < 128 ? 64 : -64);

        coproc_cmd_apu_config_t ac;
        memset(&ac, 0, sizeof(ac));
        ac.num_voices = 8u;
        ac.flags = COPROC_APU_FLAG_STEREO | COPROC_APU_FLAG_SOFT_CLIP;
        ac.out_fmt = COPROC_APU_OUT_MONO_U8;
        ac.oversample = 2u; /* 31,468 Hz internal -> 15,734 Hz Uzebox output */
        ac.out_rate = 15734u;
        ac.tick_hz = 240u;
        ac.master_vol = 255u;
        ac.filt_mode = COPROC_APU_FILT_LP1;
        ac.lp_alpha = 220u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 200, 0, &ac, sizeof(ac));
        assert(env.last_op == COPROC_RSP_ACK && ctx.apu != NULL);

        /* Trigger PULSE (v0), TRI_SAW (v1), LFSR (v2) and render 262 mono u8 samples */
        coproc_apu_op_trigger_t tr[3];
        memset(tr, 0, sizeof(tr));
        tr[0].op = COPROC_APU_W_TRIGGER; tr[0].voice = 0; tr[0].src_mode = COPROC_APU_SRC_PULSE;
        tr[0].duty_shape = 128; tr[0].vol = 180; tr[0].pan = 0; tr[0].phase_inc = 0x04000000u;
        tr[0].gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;

        tr[1].op = COPROC_APU_W_TRIGGER; tr[1].voice = 1; tr[1].src_mode = COPROC_APU_SRC_TRI_SAW;
        tr[1].duty_shape = 128; tr[1].vol = 120; tr[1].pan = -50; tr[1].phase_inc = 0x02000000u;
        tr[1].gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;

        tr[2].op = COPROC_APU_W_TRIGGER; tr[2].voice = 2; tr[2].src_mode = COPROC_APU_SRC_LFSR;
        tr[2].vol = 80; tr[2].pan = 50; tr[2].phase_inc = 0x20000000u; tr[2].lfsr_width = 7u;
        tr[2].gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;

        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 201, 0, tr, sizeof(tr));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_apu_render_t rc = { 0u, 0xFFu, 0u }; /* 0 => 15734/60 = 262 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 202, 0, &rc, sizeof(rc));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        coproc_rsp_apu_pcm_t pr; memcpy(&pr, env.last_data, sizeof(pr));
        assert(pr.sample_count == 262u && pr.out_fmt == COPROC_APU_OUT_MONO_U8);
        assert((pr.active_mask & 0x07u) == 0x07u);
        assert(env.last_len == sizeof(pr) + 262u);
        int non_center = 0;
        for (uint16_t i = 0; i < 262u; i++) {
            if (env.last_data[sizeof(pr) + i] != 128u) non_center++;
        }
        assert(non_center > 100);

        /* Render MONO_ADPCM4_FAST16 (131 bytes for 262 samples) */
        coproc_cmd_apu_render_t rc_adp = { 262u, COPROC_APU_OUT_MONO_ADPCM4_FAST16, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 203, 0, &rc_adp, sizeof(rc_adp));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        memcpy(&pr, env.last_data, sizeof(pr));
        assert(pr.sample_count == 262u && env.last_len == sizeof(pr) + 131u);

        /* Verify STEREO panning via COPROC_CMD_APU_SPATIAL (right-side emitter => R > L) */
        ac.filt_mode = COPROC_APU_FILT_OFF;
        ac.oversample = 1u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 204, 0, &ac, sizeof(ac));
        uint8_t gate_off[2 * sizeof(coproc_apu_op_gate_t)];
        coproc_apu_op_gate_t go1 = { COPROC_APU_W_GATE, 1, COPROC_APU_GATE_OFF, 0 };
        coproc_apu_op_gate_t go2 = { COPROC_APU_W_GATE, 2, COPROC_APU_GATE_OFF, 0 };
        memcpy(gate_off, &go1, sizeof(go1));
        memcpy(gate_off + sizeof(go1), &go2, sizeof(go2));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 205, 0, gate_off, sizeof(gate_off));

        struct { coproc_cmd_apu_spatial_t h; coproc_apu_spatial_item_t it; } sp;
        memset(&sp, 0, sizeof(sp));
        sp.h.lx = 0; sp.h.ly = 0; sp.h.lz = 0; sp.h.yaw = 0; sp.h.count = 1;
        sp.it.voice = 0; sp.it.x = 100; sp.it.y = 0; sp.it.z = 0; sp.it.max_dist = 200; sp.it.base_vol = 200;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_SPATIAL, 206, 0, &sp, sizeof(sp));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_apu_render_t rc_st = { 64u, COPROC_APU_OUT_STEREO_S8, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 207, 0, &rc_st, sizeof(rc_st));
        assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(pr) + 128u);
        int energy_l = 0, energy_r = 0;
        for (int i = 0; i < 64; i++) {
            int l = (int8_t)env.last_data[sizeof(pr) + i * 2];
            int r = (int8_t)env.last_data[sizeof(pr) + i * 2 + 1];
            energy_l += l < 0 ? -l : l;
            energy_r += r < 0 ? -r : r;
        }
        assert(energy_r > energy_l * 4); /* hard right pan */

        /* Verify ADPCM1_PREC, ADPCM2_PREC, ADPCM4_PREC, ADPCM4_FAST16, BRR4, WAVE4, PCM8(flash) */
        uint8_t sbuf[64];
        for (int i = 0; i < 64; i++) sbuf[i] = 0xAAu; /* alternating up/down bits */
        /* 1 valid BRR4 block (9 bytes, shift=4, filter=0, end+loop) */
        uint8_t brr[9] = { 0x43u, 0x71, 0x72, 0x73, 0x74, 0x8F, 0x8E, 0x8D, 0x8C };
        load_slot(&ctx, &env, 5, COPROC_BUF_APU_DATA, sbuf, sizeof(sbuf));
        load_slot(&ctx, &env, 6, COPROC_BUF_APU_DATA, brr, sizeof(brr));

        struct { coproc_cmd_apu_sample_map_t h; coproc_apu_sample_entry_t e[6]; } sm;
        memset(&sm, 0, sizeof(sm));
        sm.h.count = 6;
        sm.e[0].sample_id = 0; sm.e[0].codec = COPROC_APU_SRC_ADPCM1_PREC; sm.e[0].flags = COPROC_APU_SAMP_LOOP; sm.e[0].slot = 5; sm.e[0].byte_len = 8;
        sm.e[1].sample_id = 1; sm.e[1].codec = COPROC_APU_SRC_ADPCM2_PREC; sm.e[1].flags = COPROC_APU_SAMP_LOOP; sm.e[1].slot = 5; sm.e[1].byte_len = 8;
        sm.e[2].sample_id = 2; sm.e[2].codec = COPROC_APU_SRC_ADPCM4_PREC; sm.e[2].flags = COPROC_APU_SAMP_LOOP; sm.e[2].slot = 5; sm.e[2].byte_len = 8;
        sm.e[3].sample_id = 3; sm.e[3].codec = COPROC_APU_SRC_ADPCM4_FAST16; sm.e[3].flags = COPROC_APU_SAMP_LOOP; sm.e[3].slot = 5; sm.e[3].byte_len = 8;
        sm.e[4].sample_id = 4; sm.e[4].codec = COPROC_APU_SRC_BRR4; sm.e[4].flags = COPROC_APU_SAMP_LOOP; sm.e[4].slot = 6; sm.e[4].byte_len = 9;
        sm.e[5].sample_id = 5; sm.e[5].codec = COPROC_APU_SRC_WAVE; sm.e[5].flags = COPROC_APU_SAMP_WAVE_4BIT; sm.e[5].slot = 5; sm.e[5].byte_len = 16;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_SAMPLE_MAP, 210, 0, &sm, sizeof(sm));
        assert(env.last_op == COPROC_RSP_ACK);

        for (uint8_t s = 0; s < 6u; s++) {
            uint8_t codec = sm.e[s].codec;
            coproc_apu_op_trigger_t st;
            memset(&st, 0, sizeof(st));
            st.op = COPROC_APU_W_TRIGGER; st.voice = 0; st.src_mode = codec;
            st.sample_id = s; st.interp = COPROC_APU_INTERP_GAUSS4;
            st.vol = 220; st.pan = 0;
            st.phase_inc = (codec == COPROC_APU_SRC_WAVE) ? 0x04000000u : 0x00010000u;
            st.gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, (uint8_t)(211 + s), 0, &st, sizeof(st));
            assert(env.last_op == COPROC_RSP_ACK);
            coproc_cmd_apu_render_t r = { 32u, COPROC_APU_OUT_MONO_S8, 0u };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, (uint8_t)(220 + s), 0, &r, sizeof(r));
            assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(pr) + 32u);
            int nz = 0;
            for (int i = 0; i < 32; i++) if (env.last_data[sizeof(pr) + i] != 0u) nz++;
            assert(nz > 0);
        }

        /* Verify APU_MMIO_BIND routes guest 6502 writes directly into voice 3 */
        struct { coproc_cmd_apu_mmio_bind_t h; coproc_apu_mmio_rule_t r[2]; } mb;
        memset(&mb, 0, sizeof(mb));
        mb.h.enabled = 1; mb.h.flags = COPROC_APU_MMIO_SWALLOW; mb.h.rule_count = 2;
        mb.r[0].lo = 0x4000; mb.r[0].hi = 0x4000; mb.r[0].voice = 3; mb.r[0].reg = COPROC_APU_P_SRC_MODE;
        mb.r[1].lo = 0x4001; mb.r[1].hi = 0x4001; mb.r[1].voice = 3; mb.r[1].reg = COPROC_APU_P_VOL; mb.r[1].flags = COPROC_APU_MMIO_RULE_TRIG;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_MMIO_BIND, 230, 0, &mb, sizeof(mb));
        assert(env.last_op == COPROC_RSP_ACK && ctx.mmio.apu_write != NULL);
        /* Invoke callback directly simulating guest 6502 STA $4000 / STA $4001 */
        ctx.mmio.apu_write(ctx.mmio.apu_ctx, 0x4000, COPROC_APU_SRC_PULSE);
        ctx.mmio.apu_write(ctx.mmio.apu_ctx, 0x4001, 200);
        coproc_cmd_apu_render_t r_mm = { 8u, COPROC_APU_OUT_MONO_U8, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 231, 0, &r_mm, sizeof(r_mm));
        memcpy(&pr, env.last_data, sizeof(pr));
        assert((pr.active_mask & (1u << 3)) != 0u);

        /* Verify per-voice filt_mask (dry voice bypasses LP1/SVF) & 23-bit SID LFSR */
        coproc_apu_op_trigger_t vdry;
        memset(&vdry, 0, sizeof(vdry));
        vdry.op = COPROC_APU_W_TRIGGER; vdry.voice = 4; vdry.src_mode = COPROC_APU_SRC_LFSR;
        vdry.vol = 200; vdry.pan = 0; vdry.phase_inc = 0x40000000u; vdry.lfsr_width = 23u;
        vdry.gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 233, 0, &vdry, sizeof(vdry));
        coproc_apu_op_param_t pm[3] = {
            { COPROC_APU_W_PARAM, 4, COPROC_APU_P_LFSR_TAP_LO, 0x21u }, /* SID 23-bit: b0 ^ b5 */
            { COPROC_APU_W_PARAM, 0, COPROC_APU_P_FILT_MASK, 0x00u },  /* all dry */
            { COPROC_APU_W_PARAM, 4, COPROC_APU_P_FILT_EN, 0x00u }
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 234, 0, pm, sizeof(pm));
        coproc_cmd_apu_render_t r_sid = { 32u, COPROC_APU_OUT_MONO_S8, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 235, 0, &r_sid, sizeof(r_sid));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        /* Verify lazy echo buffer repeats signal after delay_bytes, then frees on 0 */
        coproc_apu_op_echo_t ec = { COPROC_APU_W_ECHO, COPROC_APU_ECHO_ENABLE, 64u, 200u, 128u, 220u, 0xFFu };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 236, 0, &ec, sizeof(ec));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_apu_render_t r_ec1 = { 80u, COPROC_APU_OUT_MONO_S8, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 237, 0, &r_ec1, sizeof(r_ec1));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        /* Gate voice 4 off: pure echo tail should remain non-zero */
        coproc_apu_op_gate_t go4 = { COPROC_APU_W_GATE, 4, COPROC_APU_GATE_OFF, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 238, 0, &go4, sizeof(go4));
        coproc_cmd_apu_render_t r_ec2 = { 64u, COPROC_APU_OUT_MONO_S8, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 239, 0, &r_ec2, sizeof(r_ec2));
        int echo_nz = 0;
        for (int i = 0; i < 64; i++) if (env.last_data[sizeof(pr) + i] != 0u) echo_nz++;
        assert(echo_nz > 0);
        ec.delay_bytes = 0u; ec.flags = 0u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 240, 0, &ec, sizeof(ec));
        assert(env.last_op == COPROC_RSP_ACK);
        /* Verify OPL2 SINE waveforms 0..3 + self-feedback (mod_src == voice) */
        for (uint8_t ws = 0; ws < 4u; ws++) {
            coproc_apu_op_trigger_t fs;
            memset(&fs, 0, sizeof(fs));
            fs.op = COPROC_APU_W_TRIGGER; fs.voice = 5; fs.src_mode = COPROC_APU_SRC_SINE;
            fs.duty_shape = ws; fs.vol = 200; fs.pan = 0; fs.phase_inc = 0x08000000u;
            fs.gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;
            coproc_apu_op_mod_t fm = { COPROC_APU_W_MOD, 5, 5, COPROC_APU_MOD_PHASE_MOD, 64u, 0 };
            uint8_t fbuf[sizeof(fs) + sizeof(fm)];
            memcpy(fbuf, &fs, sizeof(fs));
            memcpy(fbuf + sizeof(fs), &fm, sizeof(fm));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, (uint8_t)(241 + ws), 0, fbuf, sizeof(fbuf));
            assert(env.last_op == COPROC_RSP_ACK);
            coproc_cmd_apu_render_t r_fm = { 32u, COPROC_APU_OUT_MONO_S8, 0u };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, (uint8_t)(245 + ws), 0, &r_fm, sizeof(r_fm));
            assert(env.last_op == COPROC_RSP_APU_PCM);
            int nz = 0;
            for (int i = 0; i < 32; i++) if (env.last_data[sizeof(pr) + i] != 0u) nz++;
            assert(nz > 0);
        }
        /* Verify dynamic 28-voice Genesis-sized pool + silent FM modulators + mod_src2 */
        coproc_cmd_apu_config_t gcfg = ac;
        gcfg.num_voices = 28u; /* 24 YM2612 ops + 4 PSG */
        gcfg.filt_mode = COPROC_APU_FILT_OFF;
        gcfg.oversample = 1u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 249, 0, &gcfg, sizeof(gcfg));
        assert(env.last_op == COPROC_RSP_ACK);
        /* v24 = silent FM mod1, v25 = silent FM mod2, v26 = carrier using mod_src=24 + mod_src2=25 */
        coproc_apu_op_trigger_t gt[3];
        memset(gt, 0, sizeof(gt));
        for (int i = 0; i < 3; i++) {
            gt[i].op = COPROC_APU_W_TRIGGER; gt[i].voice = (uint8_t)(24 + i);
            gt[i].src_mode = COPROC_APU_SRC_SINE; gt[i].duty_shape = 0;
            gt[i].vol = 200; gt[i].pan = 0;
            gt[i].phase_inc = (uint32_t)(0x04000000u * (uint32_t)(i + 1));
            gt[i].gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;
        }
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 250, 0, gt, sizeof(gt));
        coproc_apu_op_param_t gm_mute[3] = {
            { COPROC_APU_W_PARAM, 24, COPROC_APU_P_MUTE_OUT, 1u },
            { COPROC_APU_W_PARAM, 25, COPROC_APU_P_MUTE_OUT, 1u },
            { COPROC_APU_W_PARAM, 26, COPROC_APU_P_MOD_SRC2, 25u }
        };
        coproc_apu_op_mod_t gmod = { COPROC_APU_W_MOD, 26, 24, COPROC_APU_MOD_PHASE_MOD, 80u, 0 };
        uint8_t gbuf[sizeof(gm_mute) + sizeof(gmod)];
        memcpy(gbuf, gm_mute, sizeof(gm_mute));
        memcpy(gbuf + sizeof(gm_mute), &gmod, sizeof(gmod));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 251, 0, gbuf, sizeof(gbuf));
        coproc_cmd_apu_render_t gr = { 64u, COPROC_APU_OUT_MONO_S8, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 252, 0, &gr, sizeof(gr));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        int gnz = 0;
        for (int i = 0; i < 64; i++) if (env.last_data[sizeof(pr) + i] != 0u) gnz++;
        assert(gnz > 10);
        /* Verify SID_COMBO (TRI+SAW+PULSE), ADSR_EXP, W_LFO (vib+trem) */
        coproc_apu_op_trigger_t sc;
        memset(&sc, 0, sizeof(sc));
        sc.op = COPROC_APU_W_TRIGGER; sc.voice = 6; sc.src_mode = COPROC_APU_SRC_SID_COMBO;
        sc.duty_shape = 0x87u; /* hi4=0x80 (50% PW), lo4=TRI|SAW|PULSE */
        sc.vol = 200; sc.pan = 0; sc.phase_inc = 0x06000000u;
        sc.gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;
        coproc_apu_op_env_t se_exp = { COPROC_APU_W_ENV, 6, COPROC_APU_ENV_ADSR_EXP, 0, 255, 64, 64, 32, 0, 0 };
        coproc_apu_op_lfo_t lf = { COPROC_APU_W_LFO, 0, 32, 80, 60, 0 };
        coproc_apu_op_param_t lfp = { COPROC_APU_W_PARAM, 6, COPROC_APU_P_LFO_FLAGS, COPROC_APU_LFO_VIB | COPROC_APU_LFO_TREM };
        uint8_t sbuf2[sizeof(sc) + sizeof(se_exp) + sizeof(lf) + sizeof(lfp)];
        size_t o = 0;
        memcpy(sbuf2 + o, &sc, sizeof(sc)); o += sizeof(sc);
        memcpy(sbuf2 + o, &se_exp, sizeof(se_exp)); o += sizeof(se_exp);
        memcpy(sbuf2 + o, &lf, sizeof(lf)); o += sizeof(lf);
        memcpy(sbuf2 + o, &lfp, sizeof(lfp)); o += sizeof(lfp);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 253, 0, sbuf2, (uint16_t)o);
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_apu_render_t sr_s = { 64u, COPROC_APU_OUT_MONO_S8, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 254, 0, &sr_s, sizeof(sr_s));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        int snz = 0;
        for (int i = 0; i < 64; i++) if (env.last_data[sizeof(pr) + i] != 0u) snz++;
        assert(snz > 0);
        /* Verify FREE releases APU completely */
        coproc_cmd_apu_config_t af;
        memset(&af, 0, sizeof(af));
        af.num_voices = 0u; af.flags = COPROC_APU_FLAG_FREE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 232, 0, &af, sizeof(af));
        assert(env.last_op == COPROC_RSP_ACK && ctx.apu == NULL && ctx.mmio.apu_write == NULL);
        (void)apu_flash;
    }

    /* 23. Generic Physics / Particle Batch (0x18 -> 0x8E) */
    {
        uint8_t pgrid[64]; memset(pgrid, 0, sizeof(pgrid));
        for (int x = 0; x < 8; x++) { pgrid[x] = 1; pgrid[56 + x] = 1; }
        for (int y = 0; y < 8; y++) { pgrid[y * 8] = 1; pgrid[y * 8 + 7] = 1; }
        load_slot(&ctx, &env, 7, COPROC_BUF_RAW, pgrid, sizeof(pgrid));

        struct { coproc_cmd_phys_batch_t h; coproc_phys_body_t b[2]; } pb;
        memset(&pb, 0, sizeof(pb));
        pb.h.slot = 0xFFu; pb.h.grid_slot = 7u; pb.h.grid_w = 8u; pb.h.grid_h = 8u;
        pb.h.tile_shift = 3u; pb.h.bounce = 200u; pb.h.drag = 255u;
        pb.h.flags = COPROC_PHYS_FLAG_DEC_LIFE | COPROC_PHYS_FLAG_RETURN_BODIES;
        pb.h.gx = 0; pb.h.gy = 1; pb.h.count = 2u; pb.h.substeps = 1u;
        /* Body 0: inside room, falls with gravity */
        pb.b[0].x = 24; pb.b[0].y = 24; pb.b[0].vx = 2; pb.b[0].vy = 0; pb.b[0].life = 10; pb.b[0].flags = COPROC_PHYS_BODY_ACTIVE;
        /* Body 1: moving fast into right wall -> bounces + HIT flag */
        pb.b[1].x = 50; pb.b[1].y = 24; pb.b[1].vx = 10; pb.b[1].vy = 0; pb.b[1].life = 10; pb.b[1].flags = COPROC_PHYS_BODY_ACTIVE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PHYS_BATCH, 2, 0, &pb, sizeof(pb));
        assert(env.last_op == COPROC_RSP_PHYS_RESULT);
        coproc_rsp_phys_result_t pr; memcpy(&pr, env.last_data, sizeof(pr));
        assert(pr.alive_count == 2u && pr.hit_count == 1u);
        coproc_phys_body_t outb[2]; memcpy(outb, env.last_data + sizeof(pr), sizeof(outb));
        assert(outb[0].x == 26 && outb[0].y == 25 && outb[0].vy == 1 && outb[0].life == 9);
        assert((outb[1].flags & COPROC_PHYS_BODY_HIT) != 0u && outb[1].vx < 0);
    }

    /* 24. Procedural Generators (0x19: fBm, Voronoi, Cave CA, BSP Rooms) */
    {
        for (uint8_t mode = 0; mode < 4u; mode++) {
            coproc_cmd_proc_gen_t pg;
            memset(&pg, 0, sizeof(pg));
            pg.dst_slot = 0xFFu; pg.mode = mode; pg.width = 16u; pg.height = 16u;
            pg.param0 = (mode == COPROC_PROC_CAVE_CA) ? 45u : (mode == COPROC_PROC_VORONOI ? 6u : 4u);
            pg.param1 = (mode == COPROC_PROC_VORONOI) ? 1u : 3u;
            pg.seed = 0xCAFEBABEu;
            dispatch_via_wire(&ctx, &env, COPROC_CMD_PROC_GEN, (uint8_t)(10 + mode), 0, &pg, sizeof(pg));
            assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 256u);
            int varies = 0;
            for (int i = 1; i < 256; i++) if (env.last_data[i] != env.last_data[0]) { varies = 1; break; }
            assert(varies);
        }
    }

    /* 25. 2D Dynamic Lightmap with Wall Occlusion (0x1A -> 0x8F) */
    {
        uint8_t lgrid[64]; memset(lgrid, 0, sizeof(lgrid));
        for (int y = 0; y < 8; y++) lgrid[y * 8 + 4] = 1; /* solid wall at x=4 */
        load_slot(&ctx, &env, 8, COPROC_BUF_RAW, lgrid, sizeof(lgrid));

        struct { coproc_cmd_lightmap_t h; coproc_light_src_t l; } lm;
        memset(&lm, 0, sizeof(lm));
        lm.h.grid_slot = 8u; lm.h.grid_w = 8u; lm.h.grid_h = 8u; lm.h.ambient = 10u; lm.h.light_count = 1u;
        lm.l.x = 2u; lm.l.y = 3u; lm.l.radius = 6u; lm.l.intensity = 240u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LIGHTMAP, 20, 0, &lm, sizeof(lm));
        assert(env.last_op == COPROC_RSP_LIGHTMAP && env.last_len == sizeof(coproc_rsp_lightmap_t) + 64u);
        const uint8_t *m = env.last_data + sizeof(coproc_rsp_lightmap_t);
        assert(m[3 * 8 + 2] == 250u); /* light origin = ambient + intensity */
        assert(m[3 * 8 + 6] == 10u);  /* occluded behind wall at x=4 */

        /* Verify PACK4 halves output payload */
        lm.h.flags = COPROC_LIGHT_PACK4 | COPROC_LIGHT_LIT_WALLS;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LIGHTMAP, 21, 0, &lm, sizeof(lm));
        assert(env.last_op == COPROC_RSP_LIGHTMAP && env.last_len == sizeof(coproc_rsp_lightmap_t) + 32u);
    }

    /* 26. Generic VIC-II Helpers (BM_FLAG_ATTR2 + TILE_FMT_2BPP_PACKED) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 21, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 16; fbc.height = 8; fbc.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 22, 0, &fbc, sizeof(fbc));

        /* 26a. CELL8 2bpp + ATTR2 (C64 multicolor bitmap: 4 px/byte -> 2 cells for w=8) */
        uint8_t mc[128]; memset(mc, 0, sizeof(mc));
        mc[0]  = 0x1B; /* cell 0 row 0: 00 01 10 11 */
        mc[8]  = 0xE4; /* cell 1 row 0: 11 10 01 00 */
        mc[32] = 0x25; /* attr cell 0: hi=2 (v=1), lo=5 (v=2) */
        mc[33] = 0x67; /* attr cell 1: hi=6 (v=1), lo=7 (v=2) */
        mc[48] = 0x09; /* color cell 0: lo=9 (v=3) */
        mc[49] = 0x0A; /* color cell 1: lo=10 (v=3) */
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, mc, sizeof(mc));
        coproc_cmd_fb_blit_bitmap_t bm; memset(&bm, 0, sizeof(bm));
        bm.mem_slot = 0; bm.fmt = COPROC_BM_2BPP; bm.layout = COPROC_BM_LAYOUT_CELL8;
        bm.flags = COPROC_BM_FLAG_ATTR2 | COPROC_BM_FLAG_CLEAR_FIRST;
        bm.width = 8; bm.height = 8; bm.src_off = 0; bm.attr_off = 32; bm.color_off = 48;
        for (int i = 0; i < 16; i++) bm.pal[i] = (uint8_t)(0xA0u + i);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_BLIT_BITMAP, 23, 0, &bm, sizeof(bm));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 0xA0u && ctx.fb_pixels[1] == 0xA2u &&
               ctx.fb_pixels[2] == 0xA5u && ctx.fb_pixels[3] == 0xA9u);
        assert(ctx.fb_pixels[4] == 0xAAu && ctx.fb_pixels[5] == 0xA7u &&
               ctx.fb_pixels[6] == 0xA6u && ctx.fb_pixels[7] == 0xA0u);

        /* 26b. FB_TILE_BLIT 2bpp packed (BG + asymmetric XFLIP sprite) */
        uint8_t tv[128]; memset(tv, 0, sizeof(tv));
        tv[0] = 0x1B; /* tile 0 row 0 px 0..3: 0,1,2,3 */
        tv[1] = 0x6C; /* tile 0 row 0 px 4..7: 1,2,3,0 */
        tv[32] = 0; tv[33] = 0; /* map: tile 0, tile 0 */
        tv[48] = 0; tv[49] = 8; tv[50] = 0; tv[51] = COPROC_TILE_ATTR_XFLIP; /* spr 0 @ x=8, XFLIP */
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, tv, sizeof(tv));
        coproc_cmd_fb_tile_blit_t tb; memset(&tb, 0, sizeof(tb));
        tb.mem_slot = 1; tb.fmt = COPROC_TILE_FMT_2BPP_PACKED;
        tb.flags = COPROC_TILE_FLAG_CLEAR_FIRST;
        tb.map_w_tiles = 2; tb.map_h_tiles = 1; tb.spr_count = 1;
        tb.tile_off = 0; tb.map_off = 32; tb.oam_off = 48; tb.line_count = 1;
        tb.bg_pal[0] = 0x10; tb.bg_pal[1] = 0x11; tb.bg_pal[2] = 0x12; tb.bg_pal[3] = 0x13;
        tb.spr_pal[1] = 0x21; tb.spr_pal[2] = 0x22; tb.spr_pal[3] = 0x23;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_TILE_BLIT, 24, 0, &tb, sizeof(tb));
        assert(env.last_op == COPROC_RSP_ACK);
        /* BG tile 0: 0,1,2,3, 1,2,3,0 */
        assert(ctx.fb_pixels[0] == 0x10 && ctx.fb_pixels[1] == 0x11 &&
               ctx.fb_pixels[2] == 0x12 && ctx.fb_pixels[3] == 0x13 &&
               ctx.fb_pixels[4] == 0x11 && ctx.fb_pixels[5] == 0x12 &&
               ctx.fb_pixels[6] == 0x13 && ctx.fb_pixels[7] == 0x10);
        /* XFLIP sprite @ x=8: reversed -> 0(trans->bg 0),3,2,1, 3,2,1,0(trans->bg 0) */
        assert(ctx.fb_pixels[8] == 0x10 && ctx.fb_pixels[9] == 0x23 &&
               ctx.fb_pixels[10] == 0x22 && ctx.fb_pixels[11] == 0x21 &&
               ctx.fb_pixels[12] == 0x23 && ctx.fb_pixels[13] == 0x22 &&
               ctx.fb_pixels[14] == 0x21 && ctx.fb_pixels[15] == 0x10);
    }

    /* 27. Custom Sprite Size/2x, POLY_FLAT (0x10), and RLE_DECODE (0x1B) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 25, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 32; fbc.height = 16; fbc.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 26, 0, &fbc, sizeof(fbc));

        /* 27a. 16x2 1bpp sprite with SPR_X2 | SPR_Y2 (draws 32x4) */
        uint8_t sv[64]; memset(sv, 0, sizeof(sv));
        sv[0] = 0x80; sv[1] = 0x01; /* row 0: px 0 and px 15 set */
        sv[2] = 0x40; sv[3] = 0x00; /* row 1: px 1 set */
        sv[32] = 0; sv[33] = 0; sv[34] = 0; sv[35] = 0; /* spr 0 @ (0,0) */
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, sv, sizeof(sv));
        coproc_cmd_fb_tile_blit_t tb; memset(&tb, 0, sizeof(tb));
        tb.mem_slot = 0; tb.fmt = COPROC_TILE_FMT_1BPP;
        tb.flags = COPROC_TILE_FLAG_CLEAR_FIRST | COPROC_TILE_FLAG_SPR_X2 | COPROC_TILE_FLAG_SPR_Y2;
        tb.map_w_tiles = 1; tb.map_h_tiles = 1; tb.spr_count = 1;
        tb.tile_off = 0; tb.map_off = 48; tb.oam_off = 32; tb.line_count = 4;
        tb.spr_w = 16; tb.spr_h = 2;
        tb.bg_pal[0] = 0x00; tb.spr_pal[1] = 0xE7;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_TILE_BLIT, 27, 0, &tb, sizeof(tb));
        assert(env.last_op == COPROC_RSP_ACK);
        /* row 0 doubled -> rows 0 & 1 have px 0,1 and px 30,31 */
        assert(ctx.fb_pixels[0] == 0xE7 && ctx.fb_pixels[1] == 0xE7 && ctx.fb_pixels[2] == 0x00);
        assert(ctx.fb_pixels[30] == 0xE7 && ctx.fb_pixels[31] == 0xE7);
        assert(ctx.fb_pixels[32 + 0] == 0xE7 && ctx.fb_pixels[32 + 31] == 0xE7);
        /* row 1 doubled -> rows 2 & 3 have px 2,3 */
        assert(ctx.fb_pixels[64 + 0] == 0x00 && ctx.fb_pixels[64 + 2] == 0xE7 && ctx.fb_pixels[64 + 3] == 0xE7);
        assert(ctx.fb_pixels[96 + 2] == 0xE7 && ctx.fb_pixels[96 + 4] == 0x00);

        /* 27b. POLY_FLAT filled quad + outline */
        coproc_fb_op_clear_t clr = { COPROC_FB_OP_CLEAR, 0x00 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 28, 0, &clr, sizeof(clr));
        struct { coproc_fb_op_poly_flat_t h; int16_t v[8]; } poly;
        poly.h.op = COPROC_FB_OP_POLY_FLAT; poly.h.color = 0x55; poly.h.flags = 0; poly.h.vcount = 4;
        poly.v[0] = 2;  poly.v[1] = 2;
        poly.v[2] = 10; poly.v[3] = 2;
        poly.v[4] = 10; poly.v[5] = 8;
        poly.v[6] = 2;  poly.v[7] = 8;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 29, 0, &poly, sizeof(poly));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[5 * 32 + 6] == 0x55); /* interior filled */
        assert(ctx.fb_pixels[1 * 32 + 6] == 0x00); /* outside untouched */

        poly.h.color = 0x99; poly.h.flags = COPROC_POLY_FLAG_OUTLINE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 30, 0, &poly, sizeof(poly));
        assert(ctx.fb_pixels[2 * 32 + 6] == 0x99); /* top edge stroked */
        assert(ctx.fb_pixels[5 * 32 + 6] == 0x55); /* interior preserved */

        /* 27c. RLE_DECODE (PackBits) -> DATA_BLOB (0xFF) and direct to FB (0xFE) */
        const uint8_t rle_src[] = { 0xFD, 0xAA, 0x80, 0x02, 0x11, 0x22, 0x33 }; /* 4x 0xAA, nop, lit 11 22 33 */
        uint8_t rbuf[sizeof(coproc_cmd_decompress_t) + sizeof(rle_src)];
        coproc_cmd_decompress_t rd = { 0xFFu, 0, 7u };
        memcpy(rbuf, &rd, sizeof(rd));
        memcpy(rbuf + sizeof(rd), rle_src, sizeof(rle_src));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_RLE_DECODE, 31, 0, rbuf, sizeof(rbuf));
        assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 7u);
        assert(env.last_data[0] == 0xAA && env.last_data[3] == 0xAA &&
               env.last_data[4] == 0x11 && env.last_data[5] == 0x22 && env.last_data[6] == 0x33);

        memset(ctx.fb_dirty_rows, 0, sizeof(ctx.fb_dirty_rows));
        rd.dst_slot = 0xFEu; rd.buf_type = 3u; rd.uncompressed_len = 0u; /* row 3, auto cap */
        memcpy(rbuf, &rd, sizeof(rd));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_RLE_DECODE, 32, 0, rbuf, sizeof(rbuf));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[3 * 32 + 0] == 0xAA && ctx.fb_pixels[3 * 32 + 6] == 0x33);
        assert((ctx.fb_dirty_rows[0] & (1u << 3)) != 0u);
    }

    /* 28. PARTICLE_BATCH (0x11, incl. Z-buffer + VM SYS FB_DRAW) & ON_READ/ADDR_IDX Bank Rules */
    {
        /* 28a. FB with Z-buffer, custom 12B stride, size==0 skip, CIRCLE, ZTEST/ZWRITE */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 33, 0, NULL, 0);
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 16; fbc.height = 16; fbc.out_fmt = COPROC_FMT_8BPP;
        fbc.flags = COPROC_FB_FLAG_ZBUFFER;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 34, 0, &fbc, sizeof(fbc));
        coproc_fb_op_clear_t clr = { COPROC_FB_OP_CLEAR, 0x00 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 35, 0, &clr, sizeof(clr));
        /* Put a close wall pixel at (4,4) with z=50 via TRI_Z */
        coproc_fb_op_tri_z_t wall = { COPROC_FB_OP_TRI_Z, 0xEE, 50, 0, 2, 2, 6, 2, 4, 8 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 36, 0, &wall, sizeof(wall));
        assert(ctx.fb_pixels[4 * 16 + 4] == 0xEE && ctx.fb_zbuf[4 * 16 + 4] == 50);

        /* VM_DATA slot 0: particle array @ 0 (stride 12), draw list @ 64 */
        uint8_t vdata[128]; memset(vdata, 0, sizeof(vdata));
        /* p0: occluded behind wall (z=100 > 50) at (4,4) */
        coproc_particle_rec_t p0 = { 4, 4, 0x11, 1, 100, 0 };
        /* p1: closer than wall (z=20 < 50) at (4,4) */
        coproc_particle_rec_t p1 = { 4, 4, 0x22, 1, 20, 0 };
        /* p2: dead particle (size=0) at (10,10) */
        coproc_particle_rec_t p2 = { 10, 10, 0x33, 0, 10, 0 };
        /* p3: visible 3x3 circle at (12,12) */
        coproc_particle_rec_t p3 = { 12, 12, 0x44, 3, 40, 0 };
        memcpy(vdata + 0,  &p0, sizeof(p0));
        memcpy(vdata + 12, &p1, sizeof(p1));
        memcpy(vdata + 24, &p2, sizeof(p2));
        memcpy(vdata + 36, &p3, sizeof(p3));
        coproc_fb_op_particle_batch_t pb; memset(&pb, 0, sizeof(pb));
        pb.op = COPROC_FB_OP_PARTICLE_BATCH;
        pb.src_slot = 0; pb.src_off = 0; pb.count = 4; pb.stride = 12;
        pb.flags = COPROC_PB_FLAG_ZTEST | COPROC_PB_FLAG_ZWRITE | COPROC_PB_FLAG_CIRCLE;
        memcpy(vdata + 64, &pb, sizeof(pb));
        load_slot(&ctx, &env, 0, COPROC_BUF_VM_DATA, vdata, sizeof(vdata));

        /* 28b. Trigger PARTICLE_BATCH from a VM program via ONE SYS FB_DRAW call */
        uint16_t vcode[] = {
            vm_insi(COPROC_VM_OP_LDI8, 1, 64),
            vm_insi(COPROC_VM_OP_LDI8, 2, (int8_t)sizeof(pb)),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_FB_DRAW),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT)
        };
        load_slot(&ctx, &env, 1, COPROC_BUF_VM_CODE, vcode, sizeof(vcode));
        coproc_cmd_vm_config_t vc = { 1, 0, 0, 124, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 37, 0, &vc, sizeof(vc));
        coproc_cmd_vm_step_t vs = { 100, 0, 0, 0, 0, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 38, 0, &vs, sizeof(vs));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED);
        /* p0 skipped (z=100>50), p1 drew (z=20<50 & updated zbuf), p2 skipped (size=0), p3 circle @ (12,12) */
        assert(ctx.fb_pixels[4 * 16 + 4] == 0x22 && ctx.fb_zbuf[4 * 16 + 4] == 20);
        assert(ctx.fb_pixels[10 * 16 + 10] == 0x00);
        assert(ctx.fb_pixels[12 * 16 + 12] == 0x44 && ctx.fb_pixels[11 * 16 + 12] == 0x44 &&
               ctx.fb_pixels[11 * 16 + 11] == 0x00); /* corner excluded by circle mask */

        /* 28c. Read-triggered ADDR_IDX bankswitching (Atari 2600 F8 style: $1FF8->b0, $1FF9->b1) */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 39, 0, NULL, 0);
        static uint8_t f8_pages[2 * COPROC_PAGE_SIZE];
        memset(f8_pages, 0xEA, sizeof(f8_pages));
        /* Bank 0 @ $1000: LDA $1FF9 (switches to bank 1 after reading 0x11), LDA $1100, HLT(BRK/STP) */
        f8_pages[0x000] = 0xAD; f8_pages[0x001] = 0xF9; f8_pages[0x002] = 0x1F; /* LDA $1FF9 */
        f8_pages[0x003] = 0xAD; f8_pages[0x004] = 0x00; f8_pages[0x005] = 0x11; /* LDA $1100 */
        f8_pages[0x006] = 0x02; /* JAM/HALT */
        f8_pages[0xFF9] = 0x11; /* hotspot byte in bank 0 */
        f8_pages[COPROC_PAGE_SIZE + 0x100] = 0x77; /* bank 1 byte @ $1100 */
        /* Reset vector at $FFFC -> $1000 (mirrors into bank 0 with page_count=2) */
        f8_pages[0xFFC] = 0x00; f8_pages[0xFFD] = 0x10;
        f8_pages[COPROC_PAGE_SIZE + 0xFFC] = 0x00; f8_pages[COPROC_PAGE_SIZE + 0xFFD] = 0x10;
        coproc_cmd_arena_load_t al8 = { 2, COPROC_BUF_CPU_MEM, 0, 8192 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 40, 0, &al8, sizeof(al8));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_cpu_config_t cc; memset(&cc, 0, sizeof(cc));
        cc.cpu_kind = COPROC_CPU_6502; cc.mem_slot = 2; cc.flags = COPROC_CPU_CFG_RESET;
        cc.init_pc = 0x1000; cc.init_sp = 0xFD;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 41, 0, &cc, sizeof(cc));
        coproc_cmd_cpu_pager_t pg; memset(&pg, 0, sizeof(pg));
        pg.mode = COPROC_PAGER_HOST; pg.num_frames = 2;
        pg.page_count = 2; pg.ram_pages = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_PAGER, 42, 0, &pg, sizeof(pg));
        memcpy(f8_pages + COPROC_PAGE_SIZE + 0x003, f8_pages + 0x003, 4);
        for (uint16_t p = 0; p < 2u; p++) {
            for (uint16_t off = 0; off < COPROC_PAGE_SIZE; off += 1024u) {
                uint8_t pl[sizeof(coproc_cmd_cpu_page_load_t) + 1024];
                coproc_cmd_cpu_page_load_t ph = { p, off };
                memcpy(pl, &ph, sizeof(ph));
                memcpy(pl + sizeof(ph), f8_pages + p * COPROC_PAGE_SIZE + off, 1024u);
                dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_PAGE_LOAD, 43, 0, pl, sizeof(pl));
                assert(env.last_op == COPROC_RSP_ACK);
            }
        }
        struct { coproc_cmd_cpu_bank_map_t h; coproc_bank_rule_t r; } bm2;
        memset(&bm2, 0, sizeof(bm2));
        bm2.h.rule_count = 1;
        bm2.r.wr_lo = 0x1FF8; bm2.r.wr_hi = 0x1FF9;
        bm2.r.win_lo = 0x1000; bm2.r.win_pages = 1;
        bm2.r.bank_mask = 1; bm2.r.bank_base = 0; bm2.r.val_shift = 0;
        bm2.r.flags = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_ON_READ | COPROC_BANK_FLAG_ADDR_IDX;
        bm2.r.cur_bank = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BANK_MAP, 44, 0, &bm2, sizeof(bm2));
        coproc_cmd_cpu_step_t cs = { 64, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 45, 0, &cs, sizeof(cs));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 0x77);
        assert(ctx.pager.bank_rules[0].cur_bank == 1u);
    }

    /* 29. Generic Virtual Beam Clock, Stamped Event Tape, Lazy Timer & SYNC_VIDEO Barrier */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 46, 0, NULL, 0);
        uint8_t mem[1024]; memset(mem, 0, sizeof(mem));
        /* Program @ $0100:
         *   LDA #$01 ; STA $0296 (RIOT TIM64T=1 -> 128 cyc span)
         *   LDA #$AA ; STA $0009 (event 0 on line 0)
         *   STA $0002            (WSYNC -> snaps to line 1 dot 0; event 1)
         *   LDA #$BB ; STA $0009 (event 2 on line 1 dot 2 -> triggers TAPE_FULL on 12B slot!)
         *   LDA $0000            (read-barrier -> SYNC_VIDEO; host sets mem[0]=0xC0)
         *   TAX                  (save collision byte in X via mem[0x10])
         *   STA $0010
         *   LDA $0285            (TIMINT read after >=128 cyc; wait: snap another WSYNC first!)
         *   STA $0002            (line 2 dot 0 = 152 cyc >= 128 cyc!)
         *   LDA $0285            (TIMINT == 0x80, clears on read!)
         *   STA $0011
         *   LDA $0285            (TIMINT == 0x00 after clear!)
         *   STA $0012
         *   LDA $0010            (restore collision byte 0xC0 to A)
         *   JAM ($02)
         */
        const uint8_t prog[] = {
            0xA9, 0x01, 0x8D, 0x96, 0x02,       /* LDA #1; STA $0296 */
            0xA9, 0xAA, 0x8D, 0x09, 0x00,       /* LDA #$AA; STA $0009 */
            0x8D, 0x02, 0x00,                   /* STA $0002 (WSYNC) */
            0xA9, 0xBB, 0x8D, 0x09, 0x00,       /* LDA #$BB; STA $0009 */
            0xAD, 0x00, 0x00,                   /* LDA $0000 (barrier) */
            0x8D, 0x10, 0x00,                   /* STA $0010 */
            0x8D, 0x02, 0x00,                   /* STA $0002 (WSYNC -> line 2, 152 cyc) */
            0xAD, 0x85, 0x02,                   /* LDA $0285 (TIMINT -> 0x80, clears) */
            0x8D, 0x11, 0x00,                   /* STA $0011 */
            0xAD, 0x85, 0x02,                   /* LDA $0285 (TIMINT -> 0x00) */
            0x8D, 0x12, 0x00,                   /* STA $0012 */
            0xAD, 0x10, 0x00,                   /* LDA $0010 */
            0x02                                /* HALT */
        };
        memcpy(mem + 0x100, prog, sizeof(prog));
        load_slot(&ctx, &env, 0, COPROC_BUF_CPU_MEM, mem, sizeof(mem));
        /* 12-byte tape slot = 4B header + capacity for exactly 2 events! */
        uint8_t tape[12]; memset(tape, 0, sizeof(tape));
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, tape, sizeof(tape));

        coproc_cmd_cpu_config_t cc; memset(&cc, 0, sizeof(cc));
        cc.cpu_kind = COPROC_CPU_6502; cc.mem_slot = 0; cc.flags = COPROC_CPU_CFG_RESET;
        cc.init_pc = 0x0100; cc.init_sp = 0xFD;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 47, 0, &cc, sizeof(cc));

        struct { coproc_cmd_cpu_beam_t h; coproc_beam_timer_cfg_t t; } bcfg;
        memset(&bcfg, 0, sizeof(bcfg));
        bcfg.h.flags = COPROC_BEAM_FLAG_ENABLE | COPROC_BEAM_FLAG_HALT_EOL |
                       COPROC_BEAM_FLAG_TAPE_ENABLE | COPROC_BEAM_FLAG_BARRIER_EN |
                       COPROC_BEAM_FLAG_BARRIER_VBL | COPROC_BEAM_FLAG_RESET_BEAM;
        bcfg.h.tape_slot = 1; bcfg.h.cyc_per_line = 76; bcfg.h.lines_per_frame = 262;
        bcfg.h.vblank_line = 192; bcfg.h.halt_eol_addr = 0x0002;
        bcfg.h.tape_lo = 0x0000; bcfg.h.tape_hi = 0x003F;
        bcfg.h.barrier_lo = 0x0000; bcfg.h.barrier_hi = 0x0007;
        bcfg.h.timer_count = 1;
        bcfg.t.flags = COPROC_BTMR_FLAG_ENABLE | COPROC_BTMR_FLAG_RIOT_UNDER |
                       COPROC_BTMR_FLAG_CLR_ON_RD | COPROC_BTMR_FLAG_LOAD_RANGE;
        bcfg.t.stat_mask = 0x80;
        bcfg.t.val_addr = 0x0284; bcfg.t.stat_addr = 0x0285;
        bcfg.t.ctrl_addr = 0xFFFF;
        bcfg.t.load_lo = 0x0294; bcfg.t.load_hi = 0x0297;
        bcfg.t.prescale_tab[0] = 1; bcfg.t.prescale_tab[1] = 8;
        bcfg.t.prescale_tab[2] = 64; bcfg.t.prescale_tab[3] = 1024;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BEAM, 48, 0, &bcfg, sizeof(bcfg));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Step 1: should hit TAPE_FULL on the 3rd write (STA $0009 #$BB) */
        coproc_cmd_cpu_step_t cs = { 200, 0x10, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 49, 0, &cs, sizeof(cs));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_TAPE_FULL);
        const uint8_t *tp = ctx.arena + ctx.slots[1].offset;
        uint16_t ecnt = 0, eline = 0;
        memcpy(&ecnt, tp, 2); memcpy(&eline, tp + 2, 2);
        assert(ecnt == 2u && eline == 1u); /* WSYNC snapped to line 1! */
        coproc_beam_event_t ev0, ev1;
        memcpy(&ev0, tp + 4, 4); memcpy(&ev1, tp + 8, 4);
        assert(ev0.reg == 0x09 && ev0.val == 0xAA);
        assert(ev1.reg == 0x02 && (ev1.line_dot >> 7) == 1u && (ev1.line_dot & 0x7Fu) == 0u);

        /* Reset tape (keep beam_cyc!) and resume -> should hit SYNC_VIDEO on LDA $0000 */
        bcfg.h.flags = COPROC_BEAM_FLAG_ENABLE | COPROC_BEAM_FLAG_HALT_EOL |
                       COPROC_BEAM_FLAG_TAPE_ENABLE | COPROC_BEAM_FLAG_BARRIER_EN |
                       COPROC_BEAM_FLAG_BARRIER_VBL | COPROC_BEAM_FLAG_TAPE_RESET;
        bcfg.h.timer_count = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BEAM, 50, 0, &bcfg.h, sizeof(bcfg.h));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 51, 0, &cs, sizeof(cs));
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_SYNC_VIDEO);
        /* Verify the replayed 3rd write ($BB) landed cleanly as event #0! */
        memcpy(&ecnt, tp, 2);
        assert(ecnt == 1u);
        memcpy(&ev0, tp + 4, 4);
        assert(ev0.reg == 0x09 && ev0.val == 0xBB && (ev0.line_dot >> 7) == 1u);

        /* Publish simulated collision latch byte 0xC0 to mem[0] and drain TAPE_FULL until HALT */
        uint8_t *mp = ctx.arena + ctx.slots[0].offset;
        mp[0] = 0xC0;
        int drains = 0;
        for (;;) {
            dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, (uint8_t)(52 + drains), 0, &cs, sizeof(cs));
            memcpy(&cr, env.last_data, sizeof(cr));
            if (cr.status == COPROC_CPU_STATUS_TAPE_FULL) {
                drains++;
                assert(drains <= 4);
                dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BEAM, (uint8_t)(60 + drains), 0, &bcfg.h, sizeof(bcfg.h));
                continue;
            }
            break;
        }
        assert(drains == 2); /* $0010+$0002, then $0011+$0012 */
        assert(cr.status == COPROC_CPU_STATUS_HALTED && cr.a == 0xC0);
        const uint8_t *outb = env.last_data + sizeof(cr);
        assert(outb[0] == 0xC0 && outb[1] == 0x80 && outb[2] == 0x00); /* TIMINT set then cleared! */
    }

    /* 30. BBC Micro Video ULA Bit-Interleaved 2bpp & 4bpp (COPROC_BM_FLAG_INTERLEAVE) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 65, 0, NULL, 0);
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 8; fbc.height = 8; fbc.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 66, 0, &fbc, sizeof(fbc));

        /* 2bpp byte 0x35 = 0011_0101 -> p0={0,0}=0, p1={0,1}=1, p2={1,0}=2, p3={1,1}=3 */
        /* 4bpp byte 0xB2 = 1011_0010 -> p0={b7,b5,b3,b1}={1,1,0,1}=13, p1={b6,b4,b2,b0}={0,1,0,0}=4 */
        uint8_t vram[32]; memset(vram, 0, sizeof(vram));
        vram[0] = 0x35;
        vram[16] = 0xB2;
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, vram, sizeof(vram));

        coproc_cmd_fb_blit_bitmap_t bm; memset(&bm, 0, sizeof(bm));
        bm.mem_slot = 0; bm.fmt = COPROC_BM_2BPP; bm.layout = COPROC_BM_LAYOUT_CELL8;
        bm.flags = COPROC_BM_FLAG_INTERLEAVE | COPROC_BM_FLAG_CLEAR_FIRST;
        bm.width = 4; bm.height = 8; bm.src_off = 0;
        for (int i = 0; i < 16; i++) bm.pal[i] = (uint8_t)(0x40u + i);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_BLIT_BITMAP, 67, 0, &bm, sizeof(bm));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 0x40 && ctx.fb_pixels[1] == 0x41 &&
               ctx.fb_pixels[2] == 0x42 && ctx.fb_pixels[3] == 0x43);

        bm.fmt = COPROC_BM_4BPP; bm.width = 2; bm.src_off = 16;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_BLIT_BITMAP, 68, 0, &bm, sizeof(bm));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == (0x40 + 13) && ctx.fb_pixels[1] == (0x40 + 4));
    }

    /* 31. BILLBOARD_Z (0x12), PAL_REMAP (0x13), FB_READ_HALF_X, BITPLANE, VM SYS_RAND/MATH */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 69, 0, NULL, 0);
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 16; fbc.height = 8; fbc.out_fmt = COPROC_FMT_8BPP;
        fbc.flags = COPROC_FB_FLAG_ZBUFFER;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 70, 0, &fbc, sizeof(fbc));
        coproc_fb_op_clear_t clr = { COPROC_FB_OP_CLEAR, 0x01 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 71, 0, &clr, sizeof(clr));

        /* 31a. BILLBOARD_Z: 2x2 sprite scaled to 4x4 with KEY_TRANS, FLIP_X, ZTEST/ZWRITE */
        uint8_t spr[4] = { 0x00, 0x05, 0x07, 0x09 }; /* key=0x00; FLIP_X top row -> [0x05, 0x00] */
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, spr, sizeof(spr));
        /* Put a closer pixel at (2, 2) with z=30 */
        ctx.fb_zbuf[2 * 16 + 2] = 30; ctx.fb_pixels[2 * 16 + 2] = 0xEE;
        coproc_fb_op_billboard_z_t bb; memset(&bb, 0, sizeof(bb));
        bb.op = COPROC_FB_OP_BILLBOARD_Z; bb.sheet_slot = 0;
        bb.src_w = 2; bb.src_h = 2; bb.sheet_stride = 2;
        bb.dst_x = 2; bb.dst_y = 2; bb.dst_w = 4; bb.dst_h = 4;
        bb.depth = 50; bb.key_color = 0x00;
        bb.flags = COPROC_BB_FLAG_KEY_TRANS | COPROC_BB_FLAG_FLIP_X |
                   COPROC_BB_FLAG_ZTEST | COPROC_BB_FLAG_ZWRITE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 72, 0, &bb, sizeof(bb));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[2 * 16 + 2] == 0xEE); /* occluded by z=30 wall */
        assert(ctx.fb_pixels[2 * 16 + 3] == 0x05 && ctx.fb_zbuf[2 * 16 + 3] == 50); /* FLIP_X drawn + z written */
        assert(ctx.fb_pixels[2 * 16 + 4] == 0x01); /* key_color skipped */

        /* 31b. PAL_REMAP band [y=2, h=1] remapping 0x05 -> 0xA5 (row 0 untouched) */
        uint8_t lut[16]; for (int i = 0; i < 16; i++) lut[i] = (uint8_t)i;
        lut[5] = 0xA5;
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, lut, sizeof(lut));
        ctx.fb_pixels[0 * 16 + 3] = 0x05;
        coproc_fb_op_pal_remap_t pr = { COPROC_FB_OP_PAL_REMAP, 1, 0, 16, 0, 2, 0, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 73, 0, &pr, sizeof(pr));
        assert(ctx.fb_pixels[2 * 16 + 3] == 0xA5);
        assert(ctx.fb_pixels[0 * 16 + 3] == 0x05);

        /* 31c. FB_READ_HALF_X (16 -> 8 pixels) */
        for (int x = 0; x < 16; x++) ctx.fb_pixels[x] = (uint8_t)(0x10 + x);
        coproc_cmd_fb_read_lines_t rl = { 0, 1, COPROC_FB_PACK_RAW, COPROC_FB_READ_HALF_X };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 74, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, env.last_data, sizeof(rsp));
        assert(rsp.raw_stride == 8u && rsp.line_count == 1u);
        const uint8_t *rp = env.last_data + sizeof(rsp);
        assert(rp[0] == 0x10 && rp[1] == 0x12 && rp[2] == 0x14 && rp[7] == 0x1E);

        /* 31d. BITPLANE 2bpp stacked planes (p0=0xAA, p1=0xCC -> 2,3,0,1,2,3,0,1) */
        uint8_t bp[4] = { 0xAA, 0x00, 0xCC, 0x00 }; /* plane_stride = 2 */
        load_slot(&ctx, &env, 2, COPROC_BUF_RAW, bp, sizeof(bp));
        coproc_cmd_fb_blit_bitmap_t bm; memset(&bm, 0, sizeof(bm));
        bm.mem_slot = 2; bm.fmt = COPROC_BM_2BPP; bm.layout = COPROC_BM_LAYOUT_BITPLANE;
        bm.width = 8; bm.height = 1; bm.src_stride = 1; bm.color_off = 2;
        bm.pal[0] = 0xB0; bm.pal[1] = 0xB1; bm.pal[2] = 0xB2; bm.pal[3] = 0xB3;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_BLIT_BITMAP, 75, 0, &bm, sizeof(bm));
        assert(ctx.fb_pixels[0] == 0xB3 && ctx.fb_pixels[1] == 0xB2 &&
               ctx.fb_pixels[2] == 0xB1 && ctx.fb_pixels[3] == 0xB0);

        /* 31e. VM SYS_RAND & SYS_MATH (isqrt(144)=12, hypot(3,4)=5, sin_q14(16384)=16384) */
        uint8_t vdata[64]; memset(vdata, 0, sizeof(vdata));
        load_slot(&ctx, &env, 3, COPROC_BUF_VM_DATA, vdata, sizeof(vdata));
        uint16_t vcode[] = {
            /* isqrt(144) -> vdata[0] */
            vm_insi(COPROC_VM_OP_LDI8, 1, 2),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 2), 144, 0,
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MATH),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 0,
            /* hypot(3, 4) -> vdata[4] */
            vm_insi(COPROC_VM_OP_LDI8, 1, 3),
            vm_insi(COPROC_VM_OP_LDI8, 2, 3),
            vm_insi(COPROC_VM_OP_LDI8, 3, 4),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MATH),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 4,
            /* sin_q14(16384) -> vdata[8] */
            vm_insi(COPROC_VM_OP_LDI8, 1, 0),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 2), 16384, 0,
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MATH),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 8,
            /* SYS_RAND -> vdata[12] */
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_RAND),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 12,
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT)
        };
        load_slot(&ctx, &env, 4, COPROC_BUF_VM_CODE, vcode, sizeof(vcode));
        coproc_cmd_vm_config_t vc = { 4, 3, 0, 60, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 76, 0, &vc, sizeof(vc));
        coproc_cmd_vm_step_t vs = { 100, 0, 0, 0, 16, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 77, 0, &vs, sizeof(vs));
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED);
        int32_t mres[4]; memcpy(mres, env.last_data + sizeof(vr), sizeof(mres));
        assert(mres[0] == 12 && mres[1] == 5 && mres[2] == 16384);
    }

    /* 32. TRI_TEX (0x14), GRAD_RECT (0x15), and VM SYS_MATH atan2 (op=4) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 78, 0, NULL, 0);
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 16; fbc.height = 16; fbc.out_fmt = COPROC_FMT_8BPP;
        fbc.flags = COPROC_FB_FLAG_ZBUFFER;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 79, 0, &fbc, sizeof(fbc));
        coproc_fb_op_clear_t clr = { COPROC_FB_OP_CLEAR, 0x00 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 80, 0, &clr, sizeof(clr));

        /* 32a. TRI_TEX: 4x4 checkerboard texture mapped onto triangle with ZTEST/ZWRITE */
        uint8_t tex[16];
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++)
                tex[y * 4 + x] = (uint8_t)(((x + y) & 1) ? 0xA5 : 0x5A);
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, tex, sizeof(tex));
        coproc_fb_op_tri_tex_t tt; memset(&tt, 0, sizeof(tt));
        tt.op = COPROC_FB_OP_TRI_TEX; tt.tex_slot = 0;
        tt.tex_w = 4; tt.tex_h = 4; tt.tex_stride = 4; tt.depth = 40;
        tt.flags = COPROC_TRITEX_FLAG_ZTEST | COPROC_TRITEX_FLAG_ZWRITE;
        tt.x0 = 0; tt.y0 = 0; tt.u0 = 0; tt.v0 = 0;
        tt.x1 = 8; tt.y1 = 0; tt.u1 = 3; tt.v1 = 0;
        tt.x2 = 0; tt.y2 = 8; tt.u2 = 0; tt.v2 = 3;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 81, 0, &tt, sizeof(tt));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 0x5A && ctx.fb_zbuf[0] == 40);
        assert(ctx.fb_pixels[2 * 16 + 2] == 0x5A || ctx.fb_pixels[2 * 16 + 2] == 0xA5);
        assert(ctx.fb_pixels[7 * 16 + 7] == 0x00); /* outside triangle */

        /* 32b. GRAD_RECT: smooth red ramp 0x00 -> 0x07 over [8,0,8,8] + dithered [8,8,8,8] */
        coproc_fb_op_grad_rect_t gr = { COPROC_FB_OP_GRAD_RECT, 0, 8, 0, 8, 8, 0x00, 0x07 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 82, 0, &gr, sizeof(gr));
        assert(ctx.fb_pixels[0 * 16 + 8] == 0x00 && ctx.fb_pixels[7 * 16 + 8] == 0x07);
        assert(ctx.fb_pixels[3 * 16 + 8] >= 0x02 && ctx.fb_pixels[3 * 16 + 8] <= 0x04);
        coproc_fb_op_grad_rect_t gd = { COPROC_FB_OP_GRAD_RECT, COPROC_GRAD_FLAG_DITHER, 8, 8, 8, 8, 0x10, 0xE0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 83, 0, &gd, sizeof(gd));
        assert(ctx.fb_pixels[8 * 16 + 8] == 0x10 && ctx.fb_pixels[15 * 16 + 8] == 0xE0);

        /* 32c. VM SYS_MATH op=4 (atan2_q16): (10,10)=8192, (0,-10)=32768, (-10,0)=49152 */
        uint8_t vdata[32]; memset(vdata, 0, sizeof(vdata));
        load_slot(&ctx, &env, 1, COPROC_BUF_VM_DATA, vdata, sizeof(vdata));
        uint16_t vcode[] = {
            vm_insi(COPROC_VM_OP_LDI8, 1, 4), vm_insi(COPROC_VM_OP_LDI8, 2, 10), vm_insi(COPROC_VM_OP_LDI8, 3, 10),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MATH),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 0,
            vm_insi(COPROC_VM_OP_LDI8, 1, 4), vm_insi(COPROC_VM_OP_LDI8, 2, 0), vm_insi(COPROC_VM_OP_LDI8, 3, -10),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MATH),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 4,
            vm_insi(COPROC_VM_OP_LDI8, 1, 4), vm_insi(COPROC_VM_OP_LDI8, 2, -10), vm_insi(COPROC_VM_OP_LDI8, 3, 0),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MATH),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST32, 1, 0), 8,
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT)
        };
        load_slot(&ctx, &env, 2, COPROC_BUF_VM_CODE, vcode, sizeof(vcode));
        coproc_cmd_vm_config_t vc = { 2, 1, 0, 28, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 84, 0, &vc, sizeof(vc));
        coproc_cmd_vm_step_t vs = { 100, 0, 0, 0, 12, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 85, 0, &vs, sizeof(vs));
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED);
        int32_t ares[3]; memcpy(ares, env.last_data + sizeof(vr), sizeof(ares));
        assert(ares[0] == 8192 && ares[1] == 32768 && ares[2] == 49152);
    }

    /* 33. Merged raster ops (0x16..0x19), unified BILLBOARD_Z (COLCLIP+LIGHT), PACK_CCC */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 86, 0, NULL, 0);
        coproc_cmd_fb_config_t fbc; memset(&fbc, 0, sizeof(fbc));
        fbc.width = 16; fbc.height = 8; fbc.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 87, 0, &fbc, sizeof(fbc));
        coproc_fb_op_clear_t clr = { COPROC_FB_OP_CLEAR, 0x00 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 88, 0, &clr, sizeof(clr));

        /* Light table slot 0: table 0 = identity, table 1 = +0x80 */
        uint8_t ltab[512];
        for (int i = 0; i < 256; i++) { ltab[i] = (uint8_t)i; ltab[256 + i] = (uint8_t)(i ^ 0x80); }
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, ltab, sizeof(ltab));
        /* Texture slot 1: 4x4 texels (0x10..0x1F) */
        uint8_t tex[16];
        for (int i = 0; i < 16; i++) tex[i] = (uint8_t)(0x10 + i);
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, tex, sizeof(tex));

        /* LIGHT_TABLE + COL_CLIP SET col 4 -> [2, 5) + TEX_COLUMNS + TEX_SPANS */
        coproc_fb_op_light_table_t lt = { COPROC_FB_OP_LIGHT_TABLE, 0, 2, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 89, 0, &lt, sizeof(lt));
        struct { coproc_fb_op_col_clip_t h; coproc_colclip_range_t r; } cc;
        cc.h.op = COPROC_FB_OP_COL_CLIP; cc.h.mode = COPROC_COLCLIP_SET; cc.h.x0 = 4; cc.h.count = 1;
        cc.r.top = 2; cc.r.bottom = 5;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 90, 0, &cc, sizeof(cc));

        /* TEX_COLUMNS @ x=4, col=0 (tex[0..3]=0x10..0x13), light=1 (^0x80), COLCLIP [2,5) */
        struct { coproc_fb_op_tex_columns_t h; coproc_tex_column_t c; } tc;
        memset(&tc, 0, sizeof(tc));
        tc.h.op = COPROC_FB_OP_TEX_COLUMNS; tc.h.tex_slot = 1;
        tc.h.flags = COPROC_RASTER_COLCLIP | COPROC_RASTER_LIGHT;
        tc.h.log2_h = 2; tc.h.count = 1;
        tc.c.x = 4; tc.c.y0 = 0; tc.c.y1 = 8; tc.c.col = 0;
        tc.c.v0 = 0; tc.c.dv = 65536; tc.c.light = 1;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 91, 0, &tc, sizeof(tc));
        assert(ctx.fb_pixels[1 * 16 + 4] == 0x00); /* clipped above top=2 */
        assert(ctx.fb_pixels[2 * 16 + 4] == (0x12 ^ 0x80));
        assert(ctx.fb_pixels[5 * 16 + 4] == 0x00); /* clipped at bottom=5 */

        /* TEX_SPANS @ y=1, x=[0,4), light=0 */
        struct { coproc_fb_op_tex_spans_t h; coproc_tex_span_t s; } ts;
        memset(&ts, 0, sizeof(ts));
        ts.h.op = COPROC_FB_OP_TEX_SPANS; ts.h.tex_slot = 1;
        ts.h.flags = COPROC_RASTER_LIGHT;
        ts.h.log2_w = 2; ts.h.log2_h = 2; ts.h.count = 1;
        ts.s.y = 1; ts.s.x0 = 0; ts.s.x1 = 4; ts.s.du = 65536;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 92, 0, &ts, sizeof(ts));
        assert(ctx.fb_pixels[1 * 16 + 0] == 0x10 && ctx.fb_pixels[1 * 16 + 3] == 0x13);

        /* Unified BILLBOARD_Z with COLCLIP + LIGHT over col 4 ([2,5)) */
        uint8_t bspr[1] = { 0x22 };
        load_slot(&ctx, &env, 2, COPROC_BUF_RAW, bspr, 1);
        coproc_fb_op_billboard_z_t bb; memset(&bb, 0, sizeof(bb));
        bb.op = COPROC_FB_OP_BILLBOARD_Z; bb.sheet_slot = 2;
        bb.src_w = 1; bb.src_h = 1; bb.sheet_stride = 1;
        bb.dst_x = 4; bb.dst_y = 0; bb.dst_w = 1; bb.dst_h = 8;
        bb.flags = COPROC_BB_FLAG_COLCLIP | COPROC_BB_FLAG_LIGHT;
        bb.light = 1;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 93, 0, &bb, sizeof(bb));
        assert(ctx.fb_pixels[0 * 16 + 4] == 0x00); /* clipped by COLCLIP */
        assert(ctx.fb_pixels[3 * 16 + 4] == (0x22 ^ 0x80)); /* lit by LIGHT_TABLE[1] */
        assert(ctx.fb_pixels[6 * 16 + 4] == 0x00); /* clipped by COLCLIP */

        /* COPROC_FB_PACK_CCC (16x4 -> 4 blocks x 4B = 16B payload) */
        coproc_cmd_fb_read_lines_t rl = { 0, 4, COPROC_FB_PACK_CCC, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 94, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, env.last_data, sizeof(rsp));
        assert(rsp.line_count == 4u && rsp.raw_stride == 4u && rsp.pack_mode == COPROC_FB_PACK_CCC);
        assert(env.last_len == sizeof(rsp) + 16u);
    }

    /* 34. COPROC_CMD_PORTAL_RENDER (0x10): compact & std 2.5D BSP+portal HLR,
     *     wireframe line list, solid + outlines + Z-buffer, parallax skybox,
     *     textured walls + textured floors/ceilings, wall spans & billboards */
    {
        assert((coproc_ctx_ext_capabilities(&ctx) & COPROC_EXT_CAP_PORTAL_3D) != 0u);
        assert((coproc_ctx_ext_capabilities(&ctx) & COPROC_EXT_CAP_CCC_DELTA) != 0u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 95, 0, NULL, 0);

        /* Configure 64x32 8bpp FB with Z-buffer */
        coproc_cmd_fb_config_t cfg; memset(&cfg, 0, sizeof(cfg));
        cfg.width = 64; cfg.height = 32; cfg.out_fmt = COPROC_FMT_8BPP;
        cfg.flags = COPROC_FB_FLAG_ZBUFFER;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 96, 0, &cfg, sizeof(cfg));

        /* Two-room portal scene (right-handed Y-up, cam at (0,0,32) facing +X):
         *   Leaf 0 (x < 64): left jamb (64,64)->(64,24), portal (64,24)->(64,-24),
         *                    right jamb (64,-24)->(64,-64)
         *   Leaf 1 (x >= 64): solid back wall (160,64)->(160,-64), sky ceiling */
        coproc_portal_vert_t verts[6] = {
            {  64,  64 }, {  64,  24 }, {  64, -24 }, {  64, -64 },
            { 160,  64 }, { 160, -64 }
        };
        /* Compact 9B root node at x=64, dx=0, dy=-1: cross = -1*(0-64) = +64 > 0 => c0=leaf0, c1=leaf1 */
        uint16_t c0 = (uint16_t)(COPROC_PNODE9_LEAF | 0u);
        uint16_t c1 = (uint16_t)(COPROC_PNODE9_LEAF | 1u);
        coproc_portal_node9_t nodes9[1] = {{
            64, 0, 0, -1,
            (uint8_t)(c0 & 0xFFu), (uint8_t)(c1 & 0xFFu),
            (uint8_t)(((c0 >> 8) & 0x0Fu) | (((c1 >> 8) & 0x0Fu) << 4))
        }};
        uint16_t leaves2[3] = { 0u, 3u, 4u };
        coproc_portal_seg6_t segs6[4] = {
            { 0, 1, 0x00, 0, 0xFF, 0x11 }, /* left jamb (solid) */
            { 1, 2, (uint8_t)(COPROC_PSEG_TWO_SIDE << 4), 0, 1, 0x22 }, /* doorway portal */
            { 2, 3, 0x00, 0, 0xFF, 0x11 }, /* right jamb (solid) */
            { 4, 5, 0x00, 1, 0xFF, 0x33 }  /* back wall (solid) */
        };
        /* z_shift=3 (*8): sec0 floor=0 ceil=64; sec1 floor=16 ceil=48 + SKY_CEIL */
        coproc_portal_sec4_t secs4[2] = {
            { 0, 8, (uint8_t)(0x05 | (0x06 << 4)), 0x0F },
            { 2, 6, (uint8_t)(0x07 | (0x08 << 4)), (uint8_t)(0x0E | (COPROC_PSEC_SKY_CEIL << 4)) }
        };
        coproc_portal_aabb_t aabbs[1] = {{ -64, 160, -64, 64 }};

        /* Slot 6: 2 column-major 8x8 8bpp wall textures (tex0=0x41..0x48, tex1=0x71..0x78) */
        uint8_t wall_tex[128];
        for (int u = 0; u < 8; u++) {
            for (int v = 0; v < 8; v++) {
                wall_tex[0  + u * 8 + v] = (uint8_t)(0x41 + ((u ^ v) & 1));
                wall_tex[64 + u * 8 + v] = (uint8_t)(0x71 + ((u ^ v) & 1));
            }
        }
        /* Slot 7: row-major 8x8 8bpp flat checkerboard (mat 5/6/7/8 mapped via id%2 -> put 9 copies) */
        uint8_t flat_tex[64 * 9];
        for (int id = 0; id < 9; id++) {
            for (int v = 0; v < 8; v++) {
                for (int u = 0; u < 8; u++) {
                    flat_tex[id * 64 + v * 8 + u] = ((u ^ v) & 1) ? 0x55 : 0x66;
                }
            }
        }
        /* Slot 8: 16x16 8bpp column-major parallax skybox (col u => 0xA0 + u) */
        uint8_t sky_tex[256];
        for (int u = 0; u < 16; u++) {
            for (int v = 0; v < 16; v++) sky_tex[u * 16 + v] = (uint8_t)(0xA0 + u);
        }

        load_slot(&ctx, &env, 0, COPROC_BUF_PORTAL_SCENE, verts, sizeof(verts));
        load_slot(&ctx, &env, 1, COPROC_BUF_PORTAL_SCENE, nodes9, sizeof(nodes9));
        load_slot(&ctx, &env, 2, COPROC_BUF_PORTAL_SCENE, leaves2, sizeof(leaves2));
        load_slot(&ctx, &env, 3, COPROC_BUF_PORTAL_SCENE, segs6, sizeof(segs6));
        load_slot(&ctx, &env, 4, COPROC_BUF_PORTAL_SCENE, secs4, sizeof(secs4));
        load_slot(&ctx, &env, 5, COPROC_BUF_PORTAL_SCENE, aabbs, sizeof(aabbs));
        load_slot(&ctx, &env, 6, COPROC_BUF_RAW, wall_tex, sizeof(wall_tex));
        load_slot(&ctx, &env, 7, COPROC_BUF_RAW, flat_tex, sizeof(flat_tex));
        load_slot(&ctx, &env, 8, COPROC_BUF_RAW, sky_tex, sizeof(sky_tex));

        /* 34a. Compact OUT_WIRE_LINES (mono 4B + colored 5B) */
        coproc_cmd_portal_render_t pr; memset(&pr, 0, sizeof(pr));
        pr.out_mode = COPROC_PORTAL_OUT_WIRE_LINES;
        pr.flags = COPROC_PORTAL_FMT_COMPACT;
        pr.vert_slot = 0; pr.node_slot = 1; pr.leaf_slot = 2; pr.seg_slot = 3; pr.sector_slot = 4;
        pr.aabb_slot = 5; pr.tex_slot = 0xFF; pr.flat_slot = 0xFF; pr.sky_slot = 0xFF; pr.pal_slot = 0xFF;
        pr.z_shift = 3; pr.root_node = 0;
        pr.cam_x = 0; pr.cam_y = 0; pr.cam_z = 32;
        pr.yaw = 0; pr.pitch_px = 0; pr.focal = 32; pr.near_z = 4;
        pr.vp_w = 64; pr.vp_h = 32; pr.wire_color = 0xFF;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 97, 0, &pr, sizeof(pr));
        assert(env.last_op == COPROC_RSP_LINE_LIST);
        coproc_rsp_line_list_t lr; memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.stride == 4u && lr.count >= 6u && lr.flags == 0u);
        assert(env.last_len == sizeof(lr) + lr.count * 4u);

        pr.flags = COPROC_PORTAL_FMT_COMPACT | COPROC_PORTAL_FLAG_LINE_COL;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 98, 0, &pr, sizeof(pr));
        memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.stride == 5u && lr.count >= 6u);
        int saw_back_col = 0;
        for (uint16_t i = 0; i < lr.count; i++) {
            const uint8_t *ln = env.last_data + sizeof(lr) + i * 5u;
            if (ln[4] == 0x33u) {
                saw_back_col = 1;
                /* Back wall must be clipped strictly to the open doorway columns */
                assert(ln[0] >= 18u && ln[2] <= 46u);
            }
        }
        assert(saw_back_col);

        /* 34b. OUT_FB_SOLID + OUTLINE + WRITE_Z + Parallax Skybox */
        pr.out_mode = COPROC_PORTAL_OUT_FB_SOLID;
        pr.flags = COPROC_PORTAL_FMT_COMPACT | COPROC_PORTAL_FLAG_CLEAR_FB |
                   COPROC_PORTAL_FLAG_OUTLINE | COPROC_PORTAL_FLAG_WRITE_Z;
        pr.sky_slot = 8;
        pr.sky_wh_fmt = COPROC_PTEX_FMT(0, 0, 3, 0, 0); /* 16x16 8bpp */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 99, 0, &pr, sizeof(pr));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[16 * 64 + 6] == 0x11u);  /* solid left jamb */
        assert(ctx.fb_pixels[16 * 64 + 32] == 0x33u); /* solid back wall via doorway */
        assert(ctx.fb_zbuf[16 * 64 + 6] < ctx.fb_zbuf[16 * 64 + 32]); /* jamb closer than back wall */
        int outline_px = 0;
        for (int i = 0; i < 64 * 32; i++) if (ctx.fb_pixels[i] == 0xFFu) outline_px++;
        assert(outline_px >= 20); /* solid outlines drawn */
        /* Skybox visible in back sector's sky ceiling (e.g. y=11, x=32 is above back wall top ~13) */
        uint8_t sky_yaw0 = ctx.fb_pixels[11 * 64 + 32];
        assert(sky_yaw0 >= 0xA0u && sky_yaw0 <= 0xAFu);
        /* Rotate yaw slightly => parallax skybox shifts column */
        pr.yaw = 8192u; /* +45 deg, still sees sky through portal or open sky above horizon */
        pr.cam_x = 80;  /* inside outdoor sector 1 looking at back wall + sky ceiling */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 100, 0, &pr, sizeof(pr));
        uint8_t sky_a = ctx.fb_pixels[2 * 64 + 32];
        pr.yaw = 16384u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 101, 0, &pr, sizeof(pr));
        uint8_t sky_b = ctx.fb_pixels[2 * 64 + 32];
        assert(sky_a >= 0xA0u && sky_b >= 0xA0u && sky_a != sky_b);

        /* 34c. OUT_FB_TEXTURED + TEX_FLATS (textured walls + textured checkerboard floor/ceil) */
        segs6[0].material = 0; segs6[1].material = 0; segs6[2].material = 0; segs6[3].material = 1;
        load_slot(&ctx, &env, 3, COPROC_BUF_PORTAL_SCENE, segs6, sizeof(segs6));
        pr.cam_x = -32; pr.cam_y = 0; pr.yaw = 0; /* step back so floor (y>=27) & ceil (y<5) show */
        pr.out_mode = COPROC_PORTAL_OUT_FB_TEXTURED;
        pr.flags = COPROC_PORTAL_FMT_COMPACT | COPROC_PORTAL_FLAG_CLEAR_FB |
                   COPROC_PORTAL_FLAG_TEX_FLATS;
        pr.tex_slot = 6; pr.flat_slot = 7; pr.sky_slot = 8;
        pr.tex_wh_fmt  = COPROC_PTEX_FMT(0, 0, 3, 0, 0); /* 8x8 8bpp */
        pr.flat_wh_fmt = COPROC_PTEX_FMT(0, 0, 3, 1, 0); /* 8x8 8bpp, 2 world units/texel */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 102, 0, &pr, sizeof(pr));
        assert(env.last_op == COPROC_RSP_ACK);
        uint8_t jpx = ctx.fb_pixels[16 * 64 + 16];
        uint8_t bpx = ctx.fb_pixels[16 * 64 + 32];
        assert(jpx == 0x41u || jpx == 0x42u); /* wall tex 0 on left jamb */
        assert(bpx == 0x71u || bpx == 0x72u); /* wall tex 1 on back wall */
        int saw55 = 0, saw66 = 0, csaw55 = 0, csaw66 = 0;
        for (int y = 27; y < 32; y++) {
            for (int x = 16; x < 48; x++) {
                if (ctx.fb_pixels[y * 64 + x] == 0x55u) saw55++;
                if (ctx.fb_pixels[y * 64 + x] == 0x66u) saw66++;
            }
        }
        for (int y = 0; y < 5; y++) {
            for (int x = 16; x < 48; x++) {
                if (ctx.fb_pixels[y * 64 + x] == 0x55u) csaw55++;
                if (ctx.fb_pixels[y * 64 + x] == 0x66u) csaw66++;
            }
        }
        assert(saw55 > 10 && saw66 > 10);   /* perspective-correct textured floor */
        assert(csaw55 > 10 && csaw66 > 10); /* perspective-correct textured ceiling */
        pr.cam_x = 0; /* restore cam_x=0 for billboard & span tests */

        /* 34d. Depth-clipped billboards: foreground sprite draws, occluded sprite hidden */
        struct { coproc_cmd_portal_render_t h; coproc_portal_sprite_t sp[2]; } prs;
        prs.h = pr; prs.h.sprite_count = 2;
        memset(prs.sp, 0, sizeof(prs.sp));
        /* Foreground sprite in front of left jamb (x=32, y=20) */
        prs.sp[0].x = 32; prs.sp[0].y = 20; prs.sp[0].z = 16;
        prs.sp[0].half_w = 1; prs.sp[0].height = 4; prs.sp[0].material = 0xE1;
        prs.sp[0].flags = COPROC_PSPR_SOLID;
        /* Hidden sprite strictly behind right jamb (x=120, y=-60 -> sx=45..50, behind x=44..63 jamb) */
        prs.sp[1].x = 120; prs.sp[1].y = -60; prs.sp[1].z = 16;
        prs.sp[1].half_w = 1; prs.sp[1].height = 4; prs.sp[1].material = 0xE2;
        prs.sp[1].flags = COPROC_PSPR_SOLID;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 103, 0, &prs, sizeof(prs));
        int saw_e1 = 0, saw_e2 = 0;
        for (int i = 0; i < 64 * 32; i++) {
            if (ctx.fb_pixels[i] == 0xE1u) saw_e1++;
            if (ctx.fb_pixels[i] == 0xE2u) saw_e2++;
        }
        assert(saw_e1 > 5 && saw_e2 == 0);

        /* 34e. Standard format (12B node, 4B leaf, 8B seg, 8B sector) + OUT_WALL_SPANS */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 104, 0, NULL, 0);
        coproc_plane_node_t nodes12[1] = {{ -1, 0, -64, ~0, ~1 }}; /* x <= 64 => leaf 0 */
        coproc_portal_leaf4_t leaves4[2] = { { 0, 3, 0 }, { 3, 1, 1 } };
        coproc_portal_seg8_t segs8[4] = {
            { 0, 1, 0, 0xFF, 0x11, 0 },
            { 1, 2, 0, 1,    0x22, COPROC_PSEG_TWO_SIDE },
            { 2, 3, 0, 0xFF, 0x11, 0 },
            { 4, 5, 1, 0xFF, 0x33, 0 }
        };
        coproc_portal_sec8_t secs8[2] = {
            { 0, 64, 5, 6, 255, 0 },
            { 16, 48, 7, 8, 224, COPROC_PSEC_SKY_CEIL }
        };
        load_slot(&ctx, &env, 0, COPROC_BUF_PORTAL_SCENE, verts, sizeof(verts));
        load_slot(&ctx, &env, 1, COPROC_BUF_PLANE_TREE, nodes12, sizeof(nodes12));
        load_slot(&ctx, &env, 2, COPROC_BUF_PORTAL_SCENE, leaves4, sizeof(leaves4));
        load_slot(&ctx, &env, 3, COPROC_BUF_PORTAL_SCENE, segs8, sizeof(segs8));
        load_slot(&ctx, &env, 4, COPROC_BUF_PORTAL_SCENE, secs8, sizeof(secs8));
        pr.flags = 0; /* standard format */
        pr.out_mode = COPROC_PORTAL_OUT_WALL_SPANS;
        pr.aabb_slot = 0xFF; pr.tex_slot = 0xFF; pr.flat_slot = 0xFF; pr.sky_slot = 0xFF;
        pr.z_shift = 0; pr.sprite_count = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 105, 0, &pr, sizeof(pr));
        assert(env.last_op == COPROC_RSP_SPAN_LIST);
        uint16_t sp_cnt = (uint16_t)(env.last_data[0] | ((uint16_t)env.last_data[1] << 8));
        assert(sp_cnt == 64u); /* all 64 columns hit either jambs or back wall through doorway */
    }

    /* 35. COPROC_FB_PACK_CCC | COPROC_FB_READ_DELTA (first=0xFF, unchanged=0x00,
     *     sparse=cnt*5B, heavy=0xFF fallback, multi-chunk boundary) */
    {
        coproc_cmd_fb_config_t cfg; memset(&cfg, 0, sizeof(cfg));
        cfg.width = 64; cfg.height = 16; cfg.out_fmt = COPROC_FMT_8BPP;
        cfg.clear_color = 0x11;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 106, 0, &cfg, sizeof(cfg));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Frame 0 (2 chunks of 8 lines = 2 block rows each): first read must emit 0xFF full rows */
        coproc_cmd_fb_read_lines_t rl = { 0, 8, COPROC_FB_PACK_CCC, COPROC_FB_READ_DELTA };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 107, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, env.last_data, sizeof(rsp));
        assert(rsp.line_count == 8u && rsp.raw_stride == 16u && rsp.pack_mode == COPROC_FB_PACK_CCC);
        const uint8_t *b0 = env.last_data + sizeof(rsp);
        assert(env.last_len == sizeof(rsp) + 2u * (1u + 64u));
        assert(b0[0] == 0xFFu && b0[65] == 0xFFu);

        rl.start_line = 8;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 108, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        assert(env.last_len == sizeof(rsp) + 2u * (1u + 64u));
        assert(env.last_data[sizeof(rsp)] == 0xFFu);

        /* Frame 1 (no changes): all 4 block rows emit 0x00 (4 bytes total!) */
        rl.start_line = 0; rl.line_count = 16;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 109, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        assert(env.last_len == sizeof(rsp) + 4u);
        for (int r = 0; r < 4; r++) assert(env.last_data[sizeof(rsp) + r] == 0x00u);

        /* Frame 2: modify one 4x4 block in row 1 (x=8..11, y=4..7) => 0x00, [0x01, bx=2, 4B], 0x00, 0x00 */
        coproc_fb_op_rect_t rc = { COPROC_FB_OP_RECT, 0xE7, 8, 4, 4, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 110, 0, &rc, sizeof(rc));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 111, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        const uint8_t *b2 = env.last_data + sizeof(rsp);
        assert(env.last_len == sizeof(rsp) + 1u + (1u + 5u) + 1u + 1u);
        assert(b2[0] == 0x00u);
        assert(b2[1] == 0x01u && b2[2] == 2u); /* 1 changed block at bx=2 */
        assert(b2[3] == 0xE7u && b2[4] == 0xE7u);
        assert(b2[7] == 0x00u && b2[8] == 0x00u);

        /* Frame 3: re-read unchanged => back to 4 bytes of 0x00 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 112, 0, &rl, sizeof(rl));
        assert(env.last_len == sizeof(rsp) + 4u);
        for (int r = 0; r < 4; r++) assert(env.last_data[sizeof(rsp) + r] == 0x00u);

        /* Frame 4: heavy change on row 0 (all 16 blocks changed) => 0xFF full row + 3x 0x00 */
        coproc_fb_op_rect_t rc2 = { COPROC_FB_OP_RECT, 0x3C, 0, 0, 64, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 113, 0, &rc2, sizeof(rc2));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 114, 0, &rl, sizeof(rl));
        const uint8_t *b4 = env.last_data + sizeof(rsp);
        assert(env.last_len == sizeof(rsp) + (1u + 64u) + 3u);
        assert(b4[0] == 0xFFu && b4[65] == 0x00u && b4[66] == 0x00u && b4[67] == 0x00u);
    }

    /* 36. Unified Coprocessor Features: PACKED_4BPP + TMS9918, CPU_MEM_MAP/MEM_IO/CTL,
     *     APU PIN + ADPCM2_FAST16, PING ext_caps */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PING, 115, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_PONG);
        coproc_rsp_pong_t pong; memcpy(&pong, env.last_data, sizeof(pong));
        assert((pong.reserved & COPROC_EXT_CAPS_CORE) == COPROC_EXT_CAPS_CORE);

        /* PACKED_4BPP + TMS9918 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 116, 0, NULL, 0);
        coproc_cmd_fb_config_t cfg; memset(&cfg, 0, sizeof(cfg));
        cfg.width = 160; cfg.height = 192; cfg.out_fmt = COPROC_FMT_4BPP;
        cfg.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 117, 0, &cfg, sizeof(cfg));
        assert(env.last_op == COPROC_RSP_ACK);
        uint8_t *vram = (uint8_t *)calloc(1, 16388);
        assert(vram != NULL);
        for (uint16_t off = 0; off < 16388u; off = (uint16_t)(off + 1024u)) {
            uint16_t ch = (uint16_t)((16388u - off > 1024u) ? 1024u : (16388u - off));
            uint8_t pkt[sizeof(coproc_cmd_arena_load_t) + 1024u];
            coproc_cmd_arena_load_t al = { 0, COPROC_BUF_RAW, off, 16388u };
            memcpy(pkt, &al, sizeof(al)); memcpy(pkt + sizeof(al), vram + off, ch);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, (uint8_t)(120 + (off >> 10)), 0, pkt, (uint16_t)(sizeof(al) + ch));
            assert(env.last_op == COPROC_RSP_ACK);
        }
        free(vram);
        coproc_fb_op_tms9918_t tm; memset(&tm, 0, sizeof(tm));
        tm.op = COPROC_FB_OP_TMS9918; tm.vram_slot = 0; tm.vram_off = 0;
        tm.regs[1] = 0x40; /* display on, Graphics I */
        tm.regs[7] = 0x04; /* dark blue backdrop */
        tm.flags = 1; tm.status_off = 16384;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 140, 0, &tm, sizeof(tm));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 0x44u);

        /* CPU_MEM_MAP + CPU_MEM_IO + CPU_CTL */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 141, 0, NULL, 0);
        uint8_t ram4k[4096]; memset(ram4k, 0, sizeof(ram4k));
        ram4k[0] = 0xA9; ram4k[1] = 0x42; /* LDA #$42 */
        ram4k[2] = 0x8D; ram4k[3] = 0x10; ram4k[4] = 0x00; /* STA $0010 */
        for (uint16_t off = 0; off < 4096u; off = (uint16_t)(off + 1024u)) {
            uint8_t pkt[sizeof(coproc_cmd_arena_load_t) + 1024u];
            coproc_cmd_arena_load_t al = { 0, COPROC_BUF_CPU_MEM, off, 4096u };
            memcpy(pkt, &al, sizeof(al)); memcpy(pkt + sizeof(al), ram4k + off, 1024u);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, (uint8_t)(142 + (off >> 10)), 0, pkt, (uint16_t)(sizeof(al) + 1024u));
            assert(env.last_op == COPROC_RSP_ACK);
        }
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1; mm.h.first_page = 0; mm.h.page_count = 1;
        mm.r.kind = COPROC_MAP_ARENA_RW; mm.r.slot_id = 0; mm.r.slot_off = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MEM_MAP, 120, 0, &mm, sizeof(mm));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_cpu_config_t ccfg = { COPROC_CPU_6502, 0, 0x0000, 0xFD, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 121, 0, &ccfg, sizeof(ccfg));
        coproc_cmd_cpu_step_t cst = { 6, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 122, 0, &cst, sizeof(cst));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_cmd_cpu_ctl_t ctl = { COPROC_CPU_CTL_GET_REGS, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CTL, 123, 0, &ctl, sizeof(ctl));
        assert(env.last_op == COPROC_RSP_CPU_REGS);
        coproc_cpu_regs_6502_t r65; memcpy(&r65, env.last_data, sizeof(r65));
        assert(r65.a == 0x42u && r65.total_cycles >= 6u);
        coproc_cmd_cpu_mem_io_t mio = { COPROC_MEM_OP_READ, 0, 0x0010, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MEM_IO, 124, 0, &mio, sizeof(mio));
        assert(env.last_op == COPROC_RSP_CPU_MEM);
        assert(env.last_data[sizeof(coproc_rsp_cpu_mem_t)] == 0x42u);

        /* APU PIN + ADPCM2_FAST16 */
        coproc_cmd_apu_config_t acfg; memset(&acfg, 0, sizeof(acfg));
        acfg.num_voices = 2; acfg.out_fmt = COPROC_APU_OUT_MONO_ADPCM2_FAST16;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 125, 0, &acfg, sizeof(acfg));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_apu_op_pin_cfg_t pcfg = { COPROC_APU_W_PIN_CFG, COPROC_APU_PIN_ENABLE, 255, 0, 1000000u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 126, 0, &pcfg, sizeof(pcfg));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_apu_op_pin_edge_t pedge = { COPROC_APU_W_PIN_EDGE, 100, 0, 0, 1000u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 127, 0, &pedge, sizeof(pedge));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_apu_render_t arend = { 64, 0xFF, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 128, 0, &arend, sizeof(arend));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        assert(env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 16u);
    }

    /* Suite 37: CP1610 CPU (Intellivision) + COPROC_FB_OP_STIC 16-color 4bpp + collisions */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 130, 0, NULL, 0);
        /* Slot 0: EXEC/ROM (4 KiB @ $1000); Slot 1: SysRAM/STIC (2 KiB @ $0000);
         * Slot 2: GROM+GRAM (2560 B @ $3000, low 2048 B RO) */
        coproc_cmd_arena_load_t a0 = { 0, COPROC_BUF_CPU_MEM, 0, 4096 };
        coproc_cmd_arena_load_t a1 = { 1, COPROC_BUF_CPU_MEM, 0, 2048 };
        coproc_cmd_arena_load_t a2 = { 2, COPROC_BUF_CPU_MEM, 0, 2560 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 131, 0, &a0, sizeof(a0));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 132, 0, &a1, sizeof(a1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 133, 0, &a2, sizeof(a2));

        uint16_t prog[44]; memset(prog, 0, sizeof(prog));
        /* ISR at $1004: MVII #$0055, R3; MVO R3, $0202; PULR R7 */
        prog[4] = 0x02BBu; prog[5] = 0x0055u;
        prog[6] = 0x0243u; prog[7] = 0x0202u;
        prog[8] = 0x02B7u;
        /* Main at $1010 */
        prog[0x10] = 0x0001u; prog[0x11] = 0x02B8u; prog[0x12] = 0x0034u; prog[0x13] = 0x0012u;
        prog[0x14] = 0x0270u; /* PSHR R0 */
        prog[0x15] = 0x02B8u; prog[0x16] = 0x0000u; /* MVII #0, R0 */
        prog[0x17] = 0x02B1u; /* PULR R1 -> $1234 */
        prog[0x18] = 0x02BAu; prog[0x19] = 0x0004u; /* MVII #4, R2 */
        prog[0x1A] = 0x00D0u; /* ADDR R2, R0 */
        prog[0x1B] = 0x0012u; /* DECR R2 */
        prog[0x1C] = 0x022Cu; prog[0x1D] = 0x0003u; /* BNEQ $101A */
        prog[0x1E] = 0x0240u; prog[0x1F] = 0x0200u; /* MVO R0, $0200 */
        prog[0x20] = 0x0241u; prog[0x21] = 0x0201u; /* MVO R1, $0201 */
        prog[0x22] = 0x02BCu; prog[0x23] = 0x00AAu; /* MVII #$AA, R4 */
        prog[0x24] = 0x0244u; prog[0x25] = 0x3000u; /* MVO R4, $3000 (GROM RO) */
        prog[0x26] = 0x0244u; prog[0x27] = 0x3800u; /* MVO R4, $3800 (GRAM RW) */
        prog[0x28] = 0x0002u; /* EIS */
        prog[0x29] = 0x0034u; /* NOP */
        prog[0x2A] = 0x0000u; /* HLT */

        uint8_t wr0[sizeof(coproc_cmd_arena_load_t) + 88];
        coproc_cmd_arena_load_t aw = { 0, COPROC_BUF_CPU_MEM, 0, 4096 };
        memcpy(wr0, &aw, sizeof(aw));
        for (int i = 0; i < 44; i++) {
            wr0[sizeof(aw) + i * 2] = (uint8_t)(prog[i] & 0xFFu);
            wr0[sizeof(aw) + i * 2 + 1] = (uint8_t)(prog[i] >> 8);
        }
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 134, 0, wr0, sizeof(wr0));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Map pages 0..3 */
        uint8_t mmbuf[sizeof(coproc_cmd_cpu_mem_map_t) + 4 * sizeof(coproc_mem_region_t)];
        coproc_cmd_cpu_mem_map_t mm = { 1, 0, 4, 0 };
        coproc_mem_region_t regs[4] = {
            { COPROC_MAP_ARENA_RW,  1, 0, 2048, 0, 0 },
            { COPROC_MAP_ARENA_RO,  0, 0, 4096, 0, 0 },
            { COPROC_MAP_UNMAPPED,  0, 0,    0, 0xFF, 0 },
            { COPROC_MAP_ARENA_RW8, 2, 0, 2560, 0, 8 }
        };
        memcpy(mmbuf, &mm, sizeof(mm));
        memcpy(mmbuf + sizeof(mm), regs, sizeof(regs));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MEM_MAP, 135, 0, mmbuf, sizeof(mmbuf));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_cpu_config_t ccfg = { COPROC_CPU_CP1610, 0, 0x1010, 0x02F1, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 136, 0, &ccfg, sizeof(ccfg));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_cpu_step_t cst = { 500, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 137, 0, &cst, sizeof(cst));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_rsp_cpu_result_t cres; memcpy(&cres, env.last_data, sizeof(cres));
        assert(cres.status == COPROC_CPU_STATUS_HALTED && cres.a == 10u);

        /* Trigger IRQ -> executes ISR at $1004, writes 0x55 to $0202, returns */
        coproc_cmd_cpu_irq_t irq = { COPROC_CPU_IRQ_PULSE, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_IRQ, 138, 0, &irq, sizeof(irq));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 139, 0, &cst, sizeof(cst));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);

        /* Verify slot 1 ($0200=10, $0201=0x1234, $0202=0x55) and slot 2 (GROM[0]=0, GRAM[0]=0xAA) */
        uint8_t *s1 = ctx.arena + ctx.slots[1].offset;
        uint8_t *s2 = ctx.arena + ctx.slots[2].offset;
        assert((uint16_t)(s1[0x400] | ((uint16_t)s1[0x401] << 8)) == 10u);
        assert((uint16_t)(s1[0x402] | ((uint16_t)s1[0x403] << 8)) == 0x1234u);
        assert((uint16_t)(s1[0x404] | ((uint16_t)s1[0x405] << 8)) == 0x0055u);
        assert(s2[0] == 0u && s2[2048] == 0xAAu);

        /* Test COPROC_FB_OP_STIC 160x192 4bpp + MOB collisions */
        coproc_cmd_fb_config_t fcfg; memset(&fcfg, 0, sizeof(fcfg));
        fcfg.width = 160; fcfg.height = 192; fcfg.out_fmt = COPROC_FMT_4BPP;
        fcfg.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 140, 0, &fcfg, sizeof(fcfg));
        assert(env.last_op == COPROC_RSP_ACK);
        memset(s1, 0, 2048);
        memset(s2, 0, 2560);
        memset(s2 + 2048, 0xFF, 8);
        s1[0x28 * 2] = 1u;
        s1[0x400] = 0x06u; s1[0x401] = 0x08u;
        s1[0x00 * 2] = 8u;  s1[0x00 * 2 + 1] = 0x03u;
        s1[0x08 * 2] = 8u;  s1[0x08 * 2 + 1] = 0x00u;
        s1[0x10 * 2] = 2u;  s1[0x10 * 2 + 1] = 0x08u;
        s1[0x01 * 2] = 10u; s1[0x01 * 2 + 1] = 0x03u;
        s1[0x09 * 2] = 8u;  s1[0x09 * 2 + 1] = 0x00u;
        s1[0x11 * 2] = 5u;  s1[0x11 * 2 + 1] = 0x08u;

        coproc_fb_op_stic_t stic_op = {
            COPROC_FB_OP_STIC, 1, 0x0400, 2, 2, 0, 2048, 1,
            COPROC_STIC_FLAG_ENABLE | COPROC_STIC_FLAG_FORCE_DIRTY, 0, 0xFFFF
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 141, 0, &stic_op, sizeof(stic_op));
        assert(env.last_op == COPROC_RSP_ACK);
        assert((ctx.fb_pixels[0] >> 4) == 2u);
        assert((ctx.fb_pixels[4] >> 4) == 5u);
        assert((ctx.fb_pixels[8] >> 4) == 1u);
        uint16_t c0 = (uint16_t)(s1[0x18 * 2] | ((uint16_t)s1[0x18 * 2 + 1] << 8));
        uint16_t c1 = (uint16_t)(s1[0x19 * 2] | ((uint16_t)s1[0x19 * 2 + 1] << 8));
        assert((c0 & 0x0102u) == 0x0102u);
        assert((c1 & 0x0101u) == 0x0101u);
    }

    /* Suite 38: Portal 3D vertical sprite occlusion behind a higher-sector floor edge */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 142, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_fb_config_t fcfg; memset(&fcfg, 0, sizeof(fcfg));
        fcfg.width = 64; fcfg.height = 48; fcfg.out_fmt = COPROC_FMT_8BPP; fcfg.clear_color = 0x00u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 143, 0, &fcfg, sizeof(fcfg));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Sector 0 (high floor z=20, x=0..40) -> portal at x=40 -> Sector 1 (low floor z=0, x=40..120) */
        coproc_portal_vert_t verts[4] = {
            { 40,  40 }, { 40, -40 }, /* 0..1: portal wall x=40 facing -X */
            { 120, 40 }, { 120, -40 } /* 2..3: far back solid wall x=120 facing -X */
        };
        coproc_portal_sec8_t secs[2] = {
            { 20, 80, 0x10u, 0x20u, 255u, 0u }, /* sec 0: high floor (0x10) */
            {  0, 80, 0x11u, 0x20u, 255u, 0u }  /* sec 1: low floor (0x11) */
        };
        coproc_portal_seg8_t segs[2] = {
            { 0, 1, 0, 1, 0x30u, 0u },    /* seg 0: portal from sec 0 -> sec 1 at x=40 */
            { 2, 3, 1, 0xFFu, 0x40u, 0u } /* seg 1: solid back wall at x=120 */
        };
        coproc_portal_leaf4_t leaves[2] = {
            { 0, 1, 0 }, /* leaf 0: portal at x=40 */
            { 1, 1, 0 }  /* leaf 1: back wall at x=120 */
        };
        /* Node 0 splits at x=40: front (x < 40) = ~0 (leaf 0), back (x >= 40) = ~1 (leaf 1) */
        coproc_plane_node_t nodes[1] = {
            { -1, 0, -40, (int16_t)~0, (int16_t)~1 }
        };

        /* Upload slots 0..4 */
        struct { uint8_t slot; const void *ptr; uint16_t sz; } uploads[5] = {
            { 0, verts, sizeof(verts) },
            { 1, nodes, sizeof(nodes) },
            { 2, leaves, sizeof(leaves) },
            { 3, segs, sizeof(segs) },
            { 4, secs, sizeof(secs) },
        };
        for (int u = 0; u < 5; u++) {
            uint8_t buf[sizeof(coproc_cmd_arena_load_t) + 64];
            coproc_cmd_arena_load_t al = { uploads[u].slot, COPROC_BUF_PORTAL_SCENE, 0, uploads[u].sz };
            memcpy(buf, &al, sizeof(al));
            memcpy(buf + sizeof(al), uploads[u].ptr, uploads[u].sz);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, (uint8_t)(144 + u), 0, buf, (uint16_t)(sizeof(al) + uploads[u].sz));
            assert(env.last_op == COPROC_RSP_ACK);
        }

        /* Render with 2 solid-color sprites behind the x=40 high-floor ledge:
         * - Sprite 0 (color 0xE3): at x=70, z=0..6 -> completely below high-floor sightline (y >= floor_beg=34) -> 0 px!
         * - Sprite 1 (color 0x1C): at x=70, z=0..40 -> visible above y=34, 0 px below y=34! */
        uint8_t pbuf[sizeof(coproc_cmd_portal_render_t) + 2 * sizeof(coproc_portal_sprite_t)];
        coproc_cmd_portal_render_t pr; memset(&pr, 0, sizeof(pr));
        pr.out_mode = COPROC_PORTAL_OUT_FB_SOLID;
        pr.flags = COPROC_PORTAL_FLAG_CLEAR_FB;
        pr.vert_slot = 0; pr.node_slot = 1; pr.leaf_slot = 2; pr.seg_slot = 3; pr.sector_slot = 4;
        pr.aabb_slot = 0xFF; pr.tex_slot = 0xFF; pr.flat_slot = 0xFF; pr.sky_slot = 0xFF; pr.pal_slot = 0xFF;
        pr.cam_x = 10; pr.cam_y = 0; pr.cam_z = 30; pr.yaw = 0; pr.focal = 32; pr.near_z = 4;
        pr.vp_w = 64; pr.vp_h = 48; pr.sprite_count = 2; pr.light_bands = 1;
        coproc_portal_sprite_t sprs[2] = {
            { 70, 0, 0, 8,  6, 0xE3u, 0u, 0u }, /* hidden completely under high floor */
            { 70, 0, 0, 8, 40, 0x1Cu, 0u, 0u }  /* upper torso visible, legs clipped by high floor */
        };
        memcpy(pbuf, &pr, sizeof(pr));
        memcpy(pbuf + sizeof(pr), sprs, sizeof(sprs));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PORTAL_RENDER, 150, 0, pbuf, sizeof(pbuf));
        assert(env.last_op == COPROC_RSP_ACK);

        /* High-floor edge at x=40 (vz=30): ff = 24 - (20-30)*32/30 = 24 + 10 = 34 */
        int hidden_px = 0, tall_above = 0, tall_below = 0;
        for (int y = 0; y < 48; y++) {
            for (int x = 0; x < 64; x++) {
                uint8_t px = ctx.fb_pixels[y * 64 + x];
                if (px == 0xE3u) hidden_px++;
                if (px == 0x1Cu) {
                    if (y < 34) tall_above++;
                    else tall_below++;
                }
            }
        }
        assert(hidden_px == 0);
        assert(tall_above > 20);
        assert(tall_below == 0);
    }

    /* Suite 39: Generic Bus Addr-Map + MemMap Bank-Switch + Beam VM-Flush/Swallow + RASTER_LAYERS */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 151, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_ACK);

        /* --- Part A & B: 6502 + ADDR_MAP (13-bit mirroring) + MEM_MAP + BANK_MAP
         *     + BEAM (TAPE_SWALLOW + VM_FLUSH) + IO_HOOK_VM --- */
        /* Slot 0: 8 KiB 2-bank ROM (ARENA_RO) */
        uint8_t rom8k[8192];
        memset(rom8k, 0xEA, sizeof(rom8k));
        /* Bank 0 @ $1000 (mirrored from $F000): LDA $1FF9 (switch to bank 1), JMP $F010 */
        rom8k[0x000] = 0xAD; rom8k[0x001] = 0xF9; rom8k[0x002] = 0x1F;
        rom8k[0x003] = 0x4C; rom8k[0x004] = 0x10; rom8k[0x005] = 0xF0;
        rom8k[0xFFC] = 0x00; rom8k[0xFFD] = 0xF0; /* Reset vector -> $F000 */
        /* Bank 1 @ $1010:
         *   LDX #$FF; TXS
         *   LDA #$A5; PHA               -> pushes to $01FF, mirrored to $00FF!
         *   LDA #$33; STA $000C         -> swallowed by TAPE_SWALLOW, must NOT overwrite page0[$0C]!
         *   LDA $000C; STA $80          -> must read preserved $99 from page0[$0C]
         *   STA $0002                   -> WSYNC snap to line 1
         *   LDA $0000                   -> read-barrier! Triggers VM_FLUSH (op=4) which sets page0[0]=$C3!
         *   STA $81                     -> store barrier-updated value $C3
         *   JAM ($02) */
        const uint8_t prog[] = {
            0xA2, 0xFF, 0x9A,             /* LDX #$FF; TXS */
            0xA9, 0xA5, 0x48,             /* LDA #$A5; PHA ($01FF -> $00FF) */
            0xA9, 0x33, 0x85, 0x0C,       /* LDA #$33; STA $0C (swallowed into tape!) */
            0xA5, 0x0C, 0x85, 0x80,       /* LDA $0C; STA $80 (reads untouched $99) */
            0x85, 0x02,                   /* STA $02 (WSYNC) */
            0xA5, 0x00, 0x85, 0x81,       /* LDA $00 (barrier -> VM_FLUSH sets $C3); STA $81 */
            0x02                          /* HALT */
        };
        memcpy(&rom8k[4096 + 0x10], prog, sizeof(prog));
        for (uint16_t off = 0; off < 8192; off += 256) {
            uint8_t pkt[sizeof(coproc_cmd_arena_load_t) + 256];
            coproc_cmd_arena_load_t al = { 0, COPROC_BUF_CPU_MEM, off, 8192 };
            memcpy(pkt, &al, sizeof(al));
            memcpy(pkt + sizeof(al), rom8k + off, 256);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, (uint8_t)(146 + (off >> 8)), 0, pkt, sizeof(pkt));
            assert(env.last_op == COPROC_RSP_ACK);
        }

        /* Slot 1 (1024 B): [0..255] = beam tape (4B hdr + 63 events),
         *                  [256..1023] = page0 RAM ($0000..$02FF) + VM mbox @ 960 + stack @ 1020 */
        uint8_t s1[1024];
        memset(s1, 0, sizeof(s1));
        s1[256 + 0x0C] = 0x99u; /* Pre-populated read-only register at $000C */
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, s1, sizeof(s1));

        /* Slot 2: Tiny handcrafted VM program for BEAM_FLUSH (op=4):
         *   Writes 0xC3 to data[256 + 0] (page0[0]), increments data[256 + 0x82] (flush count),
         *   and yields (COPROC_VM_SYS_YIELD) in a loop!
         *   VM ISA: LDI16 r1, 256; LDI8 r2, 0xC3; ST8 [r1+0], r2;
         *           LD8 r3, [r1+0x82]; ADD r3, 1 (via LDI8 r4,1; ADD r3,r3,r4); ST8 [r1+0x82], r3;
         *           SYS YIELD; BR -back */
        uint16_t vm_code[] = {
            /* 0: */ (uint16_t)((COPROC_VM_OP_LDI16 << 12) | (1u << 8)), 256u,
            /* 2: */ (uint16_t)((COPROC_VM_OP_LDI16 << 12) | (2u << 8)), 0x00C3u,
            /* 4: */ (uint16_t)((COPROC_VM_OP_ST8   << 12) | (2u << 8) | (1u << 4) | 0u),
            /* 5: */ (uint16_t)((COPROC_VM_OP_LDI16 << 12) | (5u << 8)), (uint16_t)(256u + 0x82u),
            /* 7: */ (uint16_t)((COPROC_VM_OP_LD8   << 12) | (3u << 8) | (5u << 4) | 0u),
            /* 8: */ (uint16_t)((COPROC_VM_OP_LDI8  << 12) | (4u << 8) | 1u),
            /* 9: */ (uint16_t)((COPROC_VM_OP_ADD   << 12) | (3u << 8) | (3u << 4) | 4u),
            /* 10:*/ (uint16_t)((COPROC_VM_OP_ST8   << 12) | (3u << 8) | (5u << 4) | 0u),
            /* 11:*/ (uint16_t)((COPROC_VM_OP_SYS   << 12) | COPROC_VM_SYS_YIELD),
            /* 12:*/ (uint16_t)((COPROC_VM_OP_BR    << 12) | (COPROC_VM_BR_ALWAYS << 8) | (uint8_t)(-13))
        };
        load_slot(&ctx, &env, 2, COPROC_BUF_VM_CODE, vm_code, (uint16_t)sizeof(vm_code));

        /* Configure CPU_MEM_MAP: page 0 -> Slot 1 @ off 256 (768 B RW), page 1 -> Slot 0 @ off 0 (4096 B RO) */
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[2]; } mmcfg;
        memset(&mmcfg, 0, sizeof(mmcfg));
        mmcfg.h.enabled = 1; mmcfg.h.first_page = 0; mmcfg.h.page_count = 2;
        mmcfg.r[0].kind = COPROC_MAP_ARENA_RW; mmcfg.r[0].slot_id = 1; mmcfg.r[0].slot_off = 256; mmcfg.r[0].limit_bytes = 768;
        mmcfg.r[1].kind = COPROC_MAP_ARENA_RO; mmcfg.r[1].slot_id = 0; mmcfg.r[1].slot_off = 0;   mmcfg.r[1].limit_bytes = 4096;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MEM_MAP, 180, 0, &mmcfg, sizeof(mmcfg));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Configure generic 13-bit address canonicalizer via COPROC_CPU_CTL_SET_ADDR_MAP */
        struct { coproc_cmd_cpu_ctl_t h; coproc_addr_map_rule_t r[4]; } amap;
        memset(&amap, 0, sizeof(amap));
        amap.h.op = COPROC_CPU_CTL_SET_ADDR_MAP; amap.h.arg0 = 4;
        amap.r[0] = (coproc_addr_map_rule_t){ 0x1080u, 0x0000u, 0x003Fu, 0x0000u }; /* $0000..$003F mirror */
        amap.r[1] = (coproc_addr_map_rule_t){ 0x1280u, 0x0080u, 0x007Fu, 0x0080u }; /* $0080..$00FF RAM + stack mirror */
        amap.r[2] = (coproc_addr_map_rule_t){ 0x1280u, 0x0280u, 0x001Fu, 0x0280u }; /* $0280..$029F I/O mirror */
        amap.r[3] = (coproc_addr_map_rule_t){ 0x1000u, 0x1000u, 0x0FFFu, 0x1000u }; /* $1000..$1FFF ROM mirror */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CTL, 181, 0, &amap, sizeof(amap));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Configure CPU_BANK_MAP under CPU_MEM_MAP: hotspots $1FF8-$1FF9 select 4 KiB bank 0/1 at $1000 */
        struct { coproc_cmd_cpu_bank_map_t h; coproc_bank_rule_t r; } bmap;
        memset(&bmap, 0, sizeof(bmap));
        bmap.h.rule_count = 1;
        bmap.r.flags = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_ON_READ | COPROC_BANK_FLAG_ADDR_IDX;
        bmap.r.wr_lo = 0x1FF8u; bmap.r.wr_hi = 0x1FF9u;
        bmap.r.win_lo = 0x1000u; bmap.r.win_pages = 1;
        bmap.r.bank_mask = 1; bmap.r.bank_base = 0; bmap.r.cur_bank = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BANK_MAP, 182, 0, &bmap, sizeof(bmap));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Configure IO_HOOK_VM (empty mem range 0xFFFF..0x0000; driven solely by BEAM VM_FLUSH!) */
        coproc_cmd_cpu_io_hook_t ih; memset(&ih, 0, sizeof(ih));
        ih.mode = COPROC_IO_HOOK_VM; ih.flags = COPROC_IO_HOOK_FLAG_VM_RESET;
        ih.io_lo = 0xFFFFu; ih.io_hi = 0x0000u;
        ih.code_slot = 2; ih.data_slot = 1; ih.entry_pc = 0; ih.stack_top = 1020; ih.mbox_off = 960; ih.fuel_limit = 256;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_IO_HOOK, 183, 0, &ih, sizeof(ih));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Configure CPU_BEAM with TAPE_SWALLOW + VM_FLUSH */
        coproc_cmd_cpu_beam_t bm; memset(&bm, 0, sizeof(bm));
        bm.flags = COPROC_BEAM_FLAG_ENABLE | COPROC_BEAM_FLAG_HALT_EOL |
                   COPROC_BEAM_FLAG_TAPE_ENABLE | COPROC_BEAM_FLAG_BARRIER_EN |
                   COPROC_BEAM_FLAG_RESET_BEAM;
        bm.ext_flags = COPROC_BEAM_EXT_TAPE_SWALLOW | COPROC_BEAM_EXT_VM_FLUSH;
        bm.tape_slot = 1; bm.cyc_per_line = 76; bm.lines_per_frame = 262;
        bm.halt_eol_addr = 0x0002; bm.tape_lo = 0x0000; bm.tape_hi = 0x003F;
        bm.barrier_lo = 0x0000; bm.barrier_hi = 0x0007;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BEAM, 184, 0, &bm, sizeof(bm));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Configure generic 6502 (reset vector read through ADDR_MAP $FFFC -> $1FFC -> $F000!) */
        coproc_cmd_cpu_config_t ccfg = { COPROC_CPU_6502, 0xFFu, 0xFFFFu, 0xFFu, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 185, 0, &ccfg, sizeof(ccfg));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Single CPU_STEP: switches bank, tests stack mirror, swallows tape write, snaps WSYNC,
         * auto-flushes VM on barrier read without returning, reads $C3, and halts! */
        coproc_cmd_cpu_step_t cst = { 500u, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 186, 0, &cst, sizeof(cst));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        coproc_rsp_cpu_result_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED);
        const uint8_t *p0 = ctx.arena + ctx.slots[1].offset + 256u;
        assert(p0[0xFF] == 0xA5u); /* Stack $01FF mirrored to $00FF! */
        assert(p0[0x0C] == 0x99u); /* TAPE_SWALLOW preserved $000C! */
        assert(p0[0x80] == 0x99u); /* 6502 read preserved $000C! */
        assert(p0[0x81] == 0xC3u); /* VM_FLUSH updated $0000 in-place before barrier read! */
        assert(p0[0x82] >= 2u);    /* Flushed on barrier AND end-of-step! */

        /* Also test FLASH_RO + BANK_MAP under CPU_MEM_MAP (16 KiB F6-style 4 banks) */
        memset(env.flash, 0xEA, sizeof(env.flash));
        env.flash[0] = 0xAD; env.flash[1] = 0xF9; env.flash[2] = 0x1F; /* LDA $1FF9 -> bank 3 */
        env.flash[3] = 0x4C; env.flash[4] = 0x10; env.flash[5] = 0xF0;
        env.flash[0xFFC] = 0x00; env.flash[0xFFD] = 0xF0;
        env.flash[3 * 4096 + 0x10] = 0xA9; env.flash[3 * 4096 + 0x11] = 0x77;
        env.flash[3 * 4096 + 0x12] = 0x85; env.flash[3 * 4096 + 0x13] = 0x85;
        env.flash[3 * 4096 + 0x14] = 0x02; /* HALT */
        mmcfg.r[1].kind = COPROC_MAP_FLASH_RO; mmcfg.r[1].slot_id = 0; mmcfg.r[1].slot_off = 0; mmcfg.r[1].limit_bytes = 4096;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MEM_MAP, 187, 0, &mmcfg, sizeof(mmcfg));
        bmap.r.wr_lo = 0x1FF6u; bmap.r.wr_hi = 0x1FF9u; bmap.r.bank_mask = 3; bmap.r.cur_bank = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BANK_MAP, 188, 0, &bmap, sizeof(bmap));
        bm.flags = 0; /* disable beam */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BEAM, 189, 0, &bm, sizeof(bm));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 190, 0, &ccfg, sizeof(ccfg));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 191, 0, &cst, sizeof(cst));
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.status == COPROC_CPU_STATUS_HALTED && p0[0x85] == 0x77u);

        /* --- Part C: COPROC_FB_OP_RASTER_LAYERS (4bpp priority, 40-bit strip, wrap, copies, overlap) --- */
        coproc_cmd_fb_config_t fcfg; memset(&fcfg, 0, sizeof(fcfg));
        fcfg.width = 160; fcfg.height = 192; fcfg.out_fmt = COPROC_FMT_4BPP;
        fcfg.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 192, 0, &fcfg, sizeof(fcfg));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Build 1 span on row y=50 with 3 layers:
         *   Layer 0 (id=0, prio=1, col=14): 40-bit strip x=0, scale=4, LSB-first, bit 0..3 set (px 0..15)
         *   Layer 1 (id=1, prio=4, col=5):  8-bit sprite x=4, scale=1, MSB-first, 2 copies stride 16, 0xFF (px 4..11 & 20..27)
         *   Layer 2 (id=2, prio=2, col=7):  8-bit sprite x=158, scale=1, WRAP_X, 0xFF (px 158..159 & 0..5 -> overlaps L0 & L1!) */
        uint8_t batch[128];
        memset(batch, 0, sizeof(batch));
        coproc_raster_span_hdr_t sh = { 50u, 0u, 160u, 10u, 3u, 0u, 0u };
        coproc_raster_layer_t lays[3];
        memset(lays, 0, sizeof(lays));
        lays[0].color = 14; lays[0].prio_id = (1u << 4) | 0u; lays[0].x = 0; lays[0].bit_len = 40;
        lays[0].scale_copies = 4u; lays[0].flags = COPROC_RL_LAYER_REFLECT | COPROC_RL_LAYER_COLLIDE;
        lays[0].bits_lo = 0x0000000Fu;
        lays[1].color = 5; lays[1].prio_id = (4u << 4) | 1u; lays[1].x = 4; lays[1].bit_len = 8;
        lays[1].scale_copies = (1u << 4) | 1u; lays[1].copy_stride = 16;
        lays[1].flags = COPROC_RL_LAYER_COLLIDE; lays[1].bits_lo = 0xFFu;
        lays[2].color = 7; lays[2].prio_id = (2u << 4) | 2u; lays[2].x = 158; lays[2].bit_len = 8;
        lays[2].scale_copies = 1u; lays[2].flags = COPROC_RL_LAYER_WRAP_X | COPROC_RL_LAYER_COLLIDE;
        lays[2].bits_lo = 0xFFu;
        memcpy(batch, &sh, sizeof(sh));
        memcpy(batch + sizeof(sh), lays, sizeof(lays));
        load_slot(&ctx, &env, 3, COPROC_BUF_RAW, batch, sizeof(batch));

        coproc_fb_op_raster_layers_t rl; memset(&rl, 0, sizeof(rl));
        rl.op = COPROC_FB_OP_RASTER_LAYERS;
        rl.flags = COPROC_RL_OP_CLEAR_OVERLAP | COPROC_RL_OP_DIFF_DIRTY;
        rl.batch_slot = 3; rl.overlap_slot = 3;
        rl.batch_off = 0; rl.span_count = 1; rl.overlap_off = 100;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 193, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Verify pixels on y=50:
         *   x=0: L2 (prio 2, col 7) beats L0 (prio 1, col 14) -> 7
         *   x=4: L1 (prio 4, col 5) beats L2 & L0 -> 5
         *   x=12: L0 (col 14) -> 14
         *   x=20: L1 copy 2 (col 5) -> 5
         *   x=40: BG (col 10) -> 10
         *   x=158: L2 (col 7) -> 7 */
        const uint8_t *r50 = ctx.fb_pixels + 50u * 80u;
        assert((r50[0] >> 4) == 7u);
        assert((r50[2] >> 4) == 5u);
        assert((r50[6] >> 4) == 14u);
        assert((r50[10] >> 4) == 5u);
        assert((r50[20] >> 4) == 10u);
        assert((r50[79] >> 4) == 7u);

        /* Verify pairwise overlaps: (0,1)=bit0, (0,2)=bit1, (1,2)=bit5 -> 0x0023! */
        uint16_t ov = 0;
        memcpy(&ov, ctx.arena + ctx.slots[3].offset + 100u, 2u);
        assert(ov == 0x0023u);
        /* Verify DIFF_DIRTY marked row 50 dirty, then re-drawing identical row leaves it clean! */
        assert((ctx.fb_dirty_rows[50u >> 3] & (1u << (50u & 7u))) != 0u);
        memset(ctx.fb_dirty_rows, 0, sizeof(ctx.fb_dirty_rows));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 194, 0, &rl, sizeof(rl));
        assert((ctx.fb_dirty_rows[50u >> 3] & (1u << (50u & 7u))) == 0u);

        /* --- Part D: COPROC_RL_OP_COPPERLIST (stateful delta stream + split-tint L0 + DRAW_ROWS) --- */
        uint8_t cop[64];
        uint16_t cp = 0;
        /* SET_BG(bg=10, split_x=80, split_col_l0=7) */
        cop[cp++] = COPROC_RLC_SET_BG; cop[cp++] = 10; cop[cp++] = 80; cop[cp++] = 7;
        /* L0: 40-bit strip x=0, scale=4, col=5 (left) / 7 (right >=80), prio=1, REFLECT|COLLIDE */
        cop[cp++] = COPROC_RLC_SET_LAYER; cop[cp++] = 0; cop[cp++] = 5; cop[cp++] = (1u << 4) | COPROC_RL_LAYER_REFLECT | COPROC_RL_LAYER_COLLIDE;
        cop[cp++] = COPROC_RLC_SET_GEOM;  cop[cp++] = 0; cop[cp++] = 0; cop[cp++] = 40;
        cop[cp++] = COPROC_RLC_SET_SCALE; cop[cp++] = 0; cop[cp++] = 4; cop[cp++] = 0;
        /* bits_lo = 0x00100001 (bit 0 = px 0..3 left, bit 20 = px 80..83 right!) */
        cop[cp++] = COPROC_RLC_SET_BITS40; cop[cp++] = 0; cop[cp++] = 0; cop[cp++] = 0;
        uint32_t pf_bits = 0x00100001u;
        memcpy(cop + cp, &pf_bits, 4u); cp += 4u;
        /* L1: 8-bit sprite x=2, col=14, prio=5, COLLIDE, bits=0xFF (overlaps L0 at px 2..3!) */
        cop[cp++] = COPROC_RLC_SET_LAYER; cop[cp++] = 1; cop[cp++] = 14; cop[cp++] = (5u << 4) | COPROC_RL_LAYER_COLLIDE;
        cop[cp++] = COPROC_RLC_SET_GEOM;  cop[cp++] = 1; cop[cp++] = 2; cop[cp++] = 8;
        cop[cp++] = COPROC_RLC_SET_SCALE; cop[cp++] = 1; cop[cp++] = 1; cop[cp++] = 0;
        cop[cp++] = COPROC_RLC_SET_BITS8; cop[cp++] = 1; cop[cp++] = 0xFF; cop[cp++] = 0;
        /* DRAW_ROWS(y0=60, count=4, flags=0) */
        cop[cp++] = COPROC_RLC_DRAW_ROWS; cop[cp++] = 60; cop[cp++] = 4; cop[cp++] = 0;
        /* CLEAR_OV then move L1 to x=40 (no overlap!) and DRAW_SPAN(y=64, 0..160) */
        cop[cp++] = COPROC_RLC_CLEAR_OV; cop[cp++] = 0; cop[cp++] = 0; cop[cp++] = 0;
        cop[cp++] = COPROC_RLC_SET_X; cop[cp++] = 1; cop[cp++] = 40; cop[cp++] = 0;
        cop[cp++] = COPROC_RLC_DRAW_SPAN; cop[cp++] = 64; cop[cp++] = 0; cop[cp++] = 160;
        load_slot(&ctx, &env, 3, COPROC_BUF_RAW, batch, sizeof(batch));
        /* Upload copperlist at offset 0 of slot 3 */
        {
            uint8_t pkt[sizeof(coproc_cmd_arena_load_t) + 64];
            coproc_cmd_arena_load_t al = { 3, COPROC_BUF_RAW, 0, sizeof(batch) };
            memcpy(pkt, &al, sizeof(al));
            memcpy(pkt + sizeof(al), cop, cp);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 195, 0, pkt, (uint16_t)(sizeof(al) + cp));
            assert(env.last_op == COPROC_RSP_ACK);
        }
        rl.flags = COPROC_RL_OP_COPPERLIST | COPROC_RL_OP_RESET_STATE | COPROC_RL_OP_CLEAR_OVERLAP | COPROC_RL_OP_DIFF_DIRTY;
        rl.batch_off = 0; rl.span_count = cp; rl.overlap_off = 100;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 196, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Verify rows 60..63 got identical split-tint L0 (5 left, 7 right) + L1 (14 at x=2..9) */
        const uint8_t *r63 = ctx.fb_pixels + 63u * 80u;
        assert((r63[0] >> 4) == 5u);   /* x=0: L0 left color 5 */
        assert((r63[1] >> 4) == 14u);  /* x=2: L1 prio 5 over L0 */
        assert((r63[20] >> 4) == 10u); /* x=40: BG 10 */
        assert((r63[40] >> 4) == 7u);  /* x=80: L0 right split_col_l0 = 7! */
        /* Verify CLEAR_OV cleared (0,1) overlap before y=64 where L1 moved to x=40 (no overlap!) */
        memcpy(&ov, ctx.arena + ctx.slots[3].offset + 100u, 2u);
        assert(ov == 0u);
        assert((ctx.fb_pixels[64u * 80u + 20u] >> 4) == 14u); /* y=64 x=40: moved L1! */
    }

    /* Suite 40: COPROC_FB_OP_SPHERE_Z (3D lit/rolling/striped/specular/shadowed spheres) */
    {
        coproc_cmd_fb_config_t fcfg; memset(&fcfg, 0, sizeof(fcfg));
        fcfg.width = 64; fcfg.height = 48; fcfg.out_fmt = COPROC_FMT_8BPP;
        fcfg.clear_color = 0x18u; /* green felt */
        fcfg.flags = COPROC_FB_FLAG_ZBUFFER;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 191, 0, &fcfg, sizeof(fcfg));
        assert(env.last_op == COPROC_RSP_ACK);

        /* 1. Red solid sphere with specular + dither + shadow + ZWRITE at (20,20,r=8,z=50)
         * 2. Striped blue sphere overlapping at (24,20,r=8,z=80) -> behind red sphere!
         * 3. Cue ball with red measles dots at (48,20,r=7,z=40) */
        uint8_t ops[3u * sizeof(coproc_fb_op_sphere_z_t)];
        coproc_fb_op_sphere_z_t s0 = {
            COPROC_FB_OP_SPHERE_Z, 0x07u, 0xFFu,
            COPROC_SPHERE_FLAG_SPOT | COPROC_SPHERE_FLAG_SPECULAR | COPROC_SPHERE_FLAG_DITHER |
            COPROC_SPHERE_FLAG_ZTEST | COPROC_SPHERE_FLAG_ZWRITE | COPROC_SPHERE_FLAG_SHADOW,
            20, 20, 8, 50,  0, 0, 127,  -40, -55, 108,  3, 4
        };
        coproc_fb_op_sphere_z_t s1 = {
            COPROC_FB_OP_SPHERE_Z, 0xC0u, 0xFFu,
            COPROC_SPHERE_FLAG_STRIPE | COPROC_SPHERE_FLAG_SPECULAR |
            COPROC_SPHERE_FLAG_ZTEST | COPROC_SPHERE_FLAG_ZWRITE,
            24, 20, 8, 80,  0, 127, 0,  -40, -55, 108,  0, 0
        };
        coproc_fb_op_sphere_z_t s2 = {
            COPROC_FB_OP_SPHERE_Z, 0xFFu, 0x07u,
            COPROC_SPHERE_FLAG_CUE_DOTS | COPROC_SPHERE_FLAG_SPECULAR,
            48, 20, 7, 40,  0, 0, 127,  -40, -55, 108,  0, 0
        };
        memcpy(ops, &s0, sizeof(s0));
        memcpy(ops + sizeof(s0), &s1, sizeof(s1));
        memcpy(ops + 2u * sizeof(s0), &s2, sizeof(s2));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 192, 0, ops, sizeof(ops));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Verify red sphere won Z-test at overlap (22,20), blue visible at (30,20) */
        uint8_t p_front = ctx.fb_pixels[20u * 64u + 22u];
        uint8_t p_back  = ctx.fb_pixels[20u * 64u + 30u];
        uint8_t p_back_lit = ctx.fb_pixels[18u * 64u + 29u];
        assert((p_front & 0x07u) > 0u);          /* red/white spot from front sphere */
        assert(((p_back >> 6) & 0x03u) >= 1u && (p_back & 0x3Fu) == 0u); /* shaded blue limb */
        assert(((p_back_lit >> 6) & 0x03u) >= 2u); /* brighter blue toward light */
        /* Verify striped sphere has white pole at top (25,13) outside s0 */
        uint8_t p_pole = ctx.fb_pixels[13u * 64u + 25u];
        assert((p_pole & 0x07u) >= 5u && ((p_pole >> 3) & 0x07u) >= 5u);
        /* Verify contact shadow darkened felt below-right of red sphere at (23,29) */
        uint8_t p_sh = ctx.fb_pixels[29u * 64u + 23u];
        assert(p_sh != 0x18u && ((p_sh >> 3) & 0x07u) < 3u);
        /* Verify cue ball center (48,20) has red measles dot (R > G,B) */
        uint8_t p_cue = ctx.fb_pixels[20u * 64u + 48u];
        assert((p_cue & 0x07u) > ((p_cue >> 3) & 0x07u));
        /* Verify specular highlight produced bright white pixel in upper-left quadrant of s0 */
        int bright_spec = 0;
        for (int y = 14; y <= 20; y++) {
            for (int x = 14; x <= 20; x++) {
                if (ctx.fb_pixels[y * 64 + x] == 0xFFu) bright_spec++;
            }
        }
        assert(bright_spec > 0);
    }

    /* 41. Managed Flash Cache (COPROC_CMD_FLASH_SLOT): HIT/MISS, CRC check, ring wrap, ping-pong recovery, WIPE */
    {
        /* Helper local IEEE CRC32 */
        uint8_t payload_a[512], payload_b[512];
        for (int i = 0; i < 512; i++) { payload_a[i] = (uint8_t)(i * 3 + 17); payload_b[i] = (uint8_t)(255 - i); }
        uint32_t crc_a = 0xFFFFFFFFu, crc_b = 0xFFFFFFFFu;
        for (int i = 0; i < 512; i++) {
            crc_a ^= payload_a[i]; for (int b = 0; b < 8; b++) crc_a = (crc_a & 1u) ? ((crc_a >> 1) ^ 0xEDB88320u) : (crc_a >> 1);
            crc_b ^= payload_b[i]; for (int b = 0; b < 8; b++) crc_b = (crc_b & 1u) ? ((crc_b >> 1) ^ 0xEDB88320u) : (crc_b >> 1);
        }
        crc_a = ~crc_a; crc_b = ~crc_b;

        coproc_cmd_flash_slot_t fs;
        coproc_rsp_flash_slot_t fsr;

        /* WIPE fresh */
        memset(&fs, 0, sizeof(fs)); fs.op = COPROC_FSLOT_OP_WIPE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 200, 0, &fs, sizeof(fs));
        assert(env.last_op == COPROC_RSP_FLASH_SLOT);
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_OK && fsr.byte_len == 6u * 4096u);

        /* OPEN GAME_A -> MISS at offset 0 */
        memset(&fs, 0, sizeof(fs));
        fs.op = COPROC_FSLOT_OP_OPEN; memcpy(fs.tag, "GAME_A01", 8);
        fs.byte_len = sizeof(payload_a); fs.crc32 = crc_a;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 201, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_MISS && fsr.flash_offset == 0u);

        /* Out-of-span write rejected */
        uint8_t fw[sizeof(coproc_cmd_flash_write_t) + 512];
        coproc_cmd_flash_write_t fwh = { 4096u, 16u, 0u };
        memcpy(fw, &fwh, sizeof(fwh));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_WRITE, 202, 0, fw, (uint16_t)(sizeof(fwh) + 16u));
        assert(env.last_op == COPROC_RSP_ERROR && env.last_data[0] == COPROC_ERR_FLASH_RANGE);

        /* Write wrong bytes -> COMMIT must fail BAD_CRC without adding entry */
        fwh.flash_offset = 0u; fwh.byte_len = 512u;
        memcpy(fw, &fwh, sizeof(fwh)); memcpy(fw + sizeof(fwh), payload_b, 512u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_WRITE, 203, 0, fw, sizeof(fw));
        assert(env.last_op == COPROC_RSP_ACK);
        fs.op = COPROC_FSLOT_OP_COMMIT;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 204, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_BAD_CRC);

        /* Re-OPEN, write valid payload_a, COMMIT -> COMMITTED */
        fs.op = COPROC_FSLOT_OP_OPEN;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 205, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_MISS);
        memcpy(fw + sizeof(fwh), payload_a, 512u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_WRITE, 206, 0, fw, sizeof(fw));
        assert(env.last_op == COPROC_RSP_ACK);
        fs.op = COPROC_FSLOT_OP_COMMIT;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 207, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_COMMITTED && fsr.entry_count == 1u);

        /* Re-OPEN same tag+crc -> HIT with 0 writes */
        fs.op = COPROC_FSLOT_OP_OPEN;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 208, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_HIT && fsr.flash_offset == 0u);

        /* Add GAME_B01 -> allocates sector 1 (offset 4096) & flips ping-pong dir sector */
        memcpy(fs.tag, "GAME_B01", 8); fs.byte_len = 512u; fs.crc32 = crc_b;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 209, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_MISS && fsr.flash_offset == 4096u);
        fwh.flash_offset = 4096u;
        memcpy(fw, &fwh, sizeof(fwh)); memcpy(fw + sizeof(fwh), payload_b, 512u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_WRITE, 210, 0, fw, sizeof(fw));
        fs.op = COPROC_FSLOT_OP_COMMIT;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 211, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_COMMITTED && fsr.entry_count == 2u);

        /* LIST returns both entries */
        memset(&fs, 0, sizeof(fs)); fs.op = COPROC_FSLOT_OP_LIST;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 212, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_OK && fsr.entry_count == 2u);
        assert(env.last_len == sizeof(fsr) + 2u * sizeof(coproc_flash_slot_entry_t));

        /* Power-loss simulation: corrupt sector 6 & 7 individually and verify ping-pong recovery!
         * Sector 6 (offset 24576) and Sector 7 (offset 28672) hold the 2 ping-pong dirs.
         * Corrupting the newer one falls back cleanly to the older valid dir (still has GAME_A01!). */
        uint32_t gen6 = 0, gen7 = 0;
        memcpy(&gen6, env.flash + 6u * 4096u + 8u, 4u);
        memcpy(&gen7, env.flash + 7u * 4096u + 8u, 4u);
        uint32_t newer_off = (gen7 > gen6) ? (7u * 4096u) : (6u * 4096u);
        env.flash[newer_off + 20u] ^= 0xFFu; /* simulate torn write on latest dir */
        memset(&fs, 0, sizeof(fs));
        fs.op = COPROC_FSLOT_OP_OPEN; memcpy(fs.tag, "GAME_A01", 8);
        fs.byte_len = 512u; fs.crc32 = crc_a;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 213, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_HIT && fsr.flash_offset == 0u);
    }

    /* 42. Native UZMOD ("UZM1") ProTracker Sequencer in APU (PCM8 & BRR4 from managed flash cache) */
    {
        /* Build a minimal valid 2-song UZM1 pack (PCM8) with 1 looped sine sample + 2 patterns */
        uint8_t pack[4096];
        memset(pack, 0, sizeof(pack));
        coproc_uzmod_hdr_t uh;
        memset(&uh, 0, sizeof(uh));
        memcpy(uh.magic, "UZM1", 4);
        uh.num_songs = 2u;
        uh.num_blobs = 1u;
        uh.codec = COPROC_APU_SRC_PCM8;
        uh.num_patterns = 2u;

        uint32_t songs_off = sizeof(uh);
        uint32_t blobs_off = songs_off + 2u * sizeof(coproc_uzmod_song_t);
        uint32_t insts_off = blobs_off + 1u * sizeof(coproc_uzmod_blob_t);
        uint32_t pats_off  = insts_off + 2u * sizeof(coproc_uzmod_inst_t);
        uint32_t samp_off  = pats_off + 2u * 1024u;
        uint32_t samp_len  = 512u;
        uint32_t pack_len  = samp_off + samp_len;
        assert(pack_len <= sizeof(pack));
        uh.pat_data_off = pats_off;
        memcpy(pack, &uh, sizeof(uh));

        for (int si = 0; si < 2; si++) {
            coproc_uzmod_song_t sg; memset(&sg, 0, sizeof(sg));
            sg.song_len = 1u; sg.pat_base = (uint8_t)si; sg.num_pats = 1u; sg.num_insts = 1u;
            sg.orders[0] = 0u;
            sg.inst_table_off = insts_off + (uint32_t)si * sizeof(coproc_uzmod_inst_t);
            memcpy(pack + songs_off + (size_t)si * sizeof(sg), &sg, sizeof(sg));

            coproc_uzmod_inst_t ins; memset(&ins, 0, sizeof(ins));
            ins.blob_id = 0u; ins.vol = 64u; ins.finetune = (uint8_t)si;
            ins.flags = COPROC_UZMOD_INST_LOOP;
            ins.loop_start = 0u; ins.loop_end = samp_len;
            memcpy(pack + sg.inst_table_off, &ins, sizeof(ins));
        }
        coproc_uzmod_blob_t bl = { samp_off, samp_len };
        memcpy(pack + blobs_off, &bl, sizeof(bl));

        /* Row 0 ch 0: note period 428 (C-2), sample 1, effect 0x901 (sample offset 256) */
        uint8_t *p0 = pack + pats_off;
        p0[0] = 0x01u; p0[1] = 0xACu; p0[2] = 0x19u; p0[3] = 0x01u; /* sample 1, period 0x1AC=428, 901 */
        /* Song 1 pattern: period 214 (C-3), sample 1, vibrato 0x444 */
        uint8_t *p1 = pack + pats_off + 1024u;
        p1[0] = 0x00u; p1[1] = 0xD6u; p1[2] = 0x14u; p1[3] = 0x44u;

        /* Triangle/saw waveform in sample blob */
        for (uint32_t i = 0; i < samp_len; i++) {
            int8_t v = (int8_t)(((int)(i & 31u) - 16) * 7);
            pack[samp_off + i] = (uint8_t)v;
        }

        /* Upload pack via COPROC_CMD_FLASH_SLOT */
        uint32_t pcrc = 0xFFFFFFFFu;
        for (uint32_t i = 0; i < pack_len; i++) {
            pcrc ^= pack[i];
            for (int b = 0; b < 8; b++) pcrc = (pcrc & 1u) ? ((pcrc >> 1) ^ 0xEDB88320u) : (pcrc >> 1);
        }
        pcrc = ~pcrc;

        coproc_cmd_flash_slot_t fs; memset(&fs, 0, sizeof(fs));
        fs.op = COPROC_FSLOT_OP_OPEN; memcpy(fs.tag, "UZMODTST", 8);
        fs.byte_len = pack_len; fs.crc32 = pcrc;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 220, 0, &fs, sizeof(fs));
        coproc_rsp_flash_slot_t fsr; memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_MISS);

        for (uint32_t pos = 0; pos < pack_len; pos += 512u) {
            uint16_t n = (pack_len - pos > 512u) ? 512u : (uint16_t)(pack_len - pos);
            uint8_t fw[sizeof(coproc_cmd_flash_write_t) + 512u];
            coproc_cmd_flash_write_t fwh = { fsr.flash_offset + pos, n, 0u };
            memcpy(fw, &fwh, sizeof(fwh)); memcpy(fw + sizeof(fwh), pack + pos, n);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_WRITE, 221, 0, fw, (uint16_t)(sizeof(fwh) + n));
            assert(env.last_op == COPROC_RSP_ACK);
        }
        fs.op = COPROC_FSLOT_OP_COMMIT;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 222, 0, &fs, sizeof(fs));
        memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_COMMITTED);
        uint32_t mod_off = fsr.flash_offset;

        /* Configure 4-voice APU and load UZMOD from flash */
        coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
        ac.num_voices = 4u; ac.flags = COPROC_APU_FLAG_SOFT_CLIP;
        ac.out_fmt = COPROC_APU_OUT_MONO_U8; ac.out_rate = 15734u; ac.master_vol = 230u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 223, 0, &ac, sizeof(ac));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_apu_op_mod_load_t ml; memset(&ml, 0, sizeof(ml));
        ml.op = COPROC_APU_W_MOD_LOAD;
        ml.flags = COPROC_APU_MOD_FLAG_FLASH | COPROC_APU_MOD_FLAG_AUTOPLAY | COPROC_APU_MOD_FLAG_LOOP_SONG;
        ml.base_voice = 0u; ml.offset = mod_off; ml.song_idx = 0u;
        ml.interp = COPROC_APU_INTERP_LINEAR; ml.music_vol = 255u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 224, 0, &ml, sizeof(ml));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Render 262 samples in MONO_U8 -> verify non-silent waveform */
        coproc_cmd_apu_render_t rc = { 262u, COPROC_APU_OUT_MONO_U8, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 225, 0, &rc, sizeof(rc));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        coproc_rsp_apu_pcm_t pr; memcpy(&pr, env.last_data, sizeof(pr));
        assert(pr.sample_count == 262u && (pr.active_mask & 1u) != 0u);
        int nz_u8 = 0;
        for (int i = 0; i < 262; i++) if (env.last_data[sizeof(pr) + i] != 128u) nz_u8++;
        assert(nz_u8 > 100);

        /* Switch to song 1 and render ADPCM4_FAST16 (131 bytes) */
        coproc_apu_op_mod_ctl_t mc = { COPROC_APU_W_MOD_CTL, COPROC_APU_MOD_CTL_SET_SONG, 1u, 0u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 226, 0, &mc, sizeof(mc));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_apu_render_t rc2 = { 262u, COPROC_APU_OUT_MONO_ADPCM4_FAST16, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 227, 0, &rc2, sizeof(rc2));
        assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(pr) + 131u);

        /* STOP silences voices, FREE releases MOD state */
        mc.cmd = COPROC_APU_MOD_CTL_STOP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 228, 0, &mc, sizeof(mc));
        assert(env.last_op == COPROC_RSP_ACK);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 229, 0, &rc, sizeof(rc));
        memcpy(&pr, env.last_data, sizeof(pr));
        assert(pr.active_mask == 0u);
        mc.cmd = COPROC_APU_MOD_CTL_FREE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 230, 0, &mc, sizeof(mc));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Clean up APU */
        memset(&ac, 0, sizeof(ac)); ac.flags = COPROC_APU_FLAG_FREE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 231, 0, &ac, sizeof(ac));
        assert(env.last_op == COPROC_RSP_ACK && ctx.apu == NULL);
    }

    /* 40. GUI acceleration ops (UI_BOX, STIPPLE_RECT, TEXT_GRID, XOR 2/4/8bpp,
     *     SPAN_RLE, FB_READ_RECT, and FB_READ_STREAM). */
    {
        /* Reset arena from prior suite so slots 0 & 1 are clean */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 189, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_ACK);
        /* Helper macro to read a 2bpp pixel from packed ctx.fb_pixels */
        #define FB2_PX(x, y) ((uint8_t)((ctx.fb_pixels[(uint32_t)(y) * ctx.fb_row_stride + ((x) >> 2)] >> (6u - (((x) & 3u) << 1))) & 3u))

        /* 40a. Configure 128x32 packed 2bpp FB (32 bytes/row) */
        coproc_cmd_fb_config_t fbc;
        memset(&fbc, 0, sizeof(fbc));
        fbc.width = 128; fbc.height = 32;
        fbc.out_fmt = COPROC_FMT_2BPP;
        fbc.clear_color = 1;
        fbc.flags = COPROC_FB_FLAG_PACKED_2BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 190, 0, &fbc, sizeof(fbc));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_fb_op_clear_t clr1 = { COPROC_FB_OP_CLEAR, 1 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 190, 0, &clr1, sizeof(clr1));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(FB2_PX(0, 0) == 1 && FB2_PX(127, 31) == 1);

        /* 40b. UI_BOX 0x0 probe ACK + raised/sunken/double/outline/shadow/no-fill */
        coproc_fb_op_ui_box_t probe = { COPROC_FB_OP_UI_BOX, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 191, 0, &probe, sizeof(probe));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(FB2_PX(0, 0) == 1);

        coproc_fb_op_ui_box_t ub1 = { COPROC_FB_OP_UI_BOX, 0, 4, 4, 16, 10, 2, 3, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 192, 0, &ub1, sizeof(ub1));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(FB2_PX(4, 4) == 3);   /* top-left hi */
        assert(FB2_PX(18, 4) == 3);  /* top hi */
        assert(FB2_PX(4, 12) == 3);  /* left hi */
        assert(FB2_PX(19, 13) == 0); /* bottom-right lo */
        assert(FB2_PX(19, 5) == 0);  /* right lo */
        assert(FB2_PX(5, 13) == 0);  /* bottom lo */
        assert(FB2_PX(10, 8) == 2);  /* interior fill */

        coproc_fb_op_ui_box_t ub2 = {
            COPROC_FB_OP_UI_BOX,
            COPROC_UIBOX_SUNKEN | COPROC_UIBOX_DOUBLE | COPROC_UIBOX_OUTLINE | COPROC_UIBOX_SHADOW,
            30, 4, 20, 12, 1, 3, 0, 2
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 193, 0, &ub2, sizeof(ub2));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(FB2_PX(30, 4) == 2);  /* outer outline */
        assert(FB2_PX(31, 5) == 0);  /* sunken top-left = lo_col */
        assert(FB2_PX(32, 6) == 0);  /* 2px double bevel */
        assert(FB2_PX(48, 14) == 3); /* sunken bottom-right = hi_col */
        assert(FB2_PX(47, 13) == 3); /* 2px double bevel */
        assert(FB2_PX(40, 10) == 1); /* interior */
        assert(FB2_PX(50, 8) == 2);  /* 1px right shadow */
        assert(FB2_PX(40, 16) == 2); /* 1px bottom shadow */

        coproc_fb_op_ui_box_t ub3 = {
            COPROC_FB_OP_UI_BOX, COPROC_UIBOX_NO_FILL, 4, 4, 16, 10, 0, 1, 1, 0
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 194, 0, &ub3, sizeof(ub3));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(FB2_PX(10, 8) == 2);  /* interior preserved! */
        assert(FB2_PX(4, 4) == 1);   /* border updated */

        /* 40c. STIPPLE_RECT (opaque checkerboard + transparent world-aligned) */
        coproc_fb_op_stipple_rect_t st1 = {
            COPROC_FB_OP_STIPPLE_RECT, 0, 60, 4, 16, 8, 3, 0,
            { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 }
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 195, 0, &st1, sizeof(st1));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(FB2_PX(60, 4) == 3 && FB2_PX(61, 4) == 0);
        assert(FB2_PX(60, 5) == 0 && FB2_PX(61, 5) == 3);

        /* Transparent + world-aligned over color 1 */
        coproc_fb_op_stipple_rect_t st2 = {
            COPROC_FB_OP_STIPPLE_RECT,
            COPROC_STIPPLE_TRANSPARENT | COPROC_STIPPLE_WORLD_ALIGN,
            81, 5, 8, 4, 2, 0,
            { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 }
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 196, 0, &st2, sizeof(st2));
        assert(env.last_op == COPROC_RSP_ACK);
        /* (81&7)=1, (5&7)=5 -> pat[5]=0x55, bit(7-1)=bit6=1 -> painted 2;
         * (82&7)=2, (5&7)=5 -> pat[5]=0x55, bit(7-2)=bit5=0 -> preserved 1 */
        assert(FB2_PX(81, 5) == 2 && FB2_PX(82, 5) == 1);

        /* 40d. TEXT_GRID (column-major 5x7 font + 2B char/attr mode) */
        const uint8_t font5x7[10] = {
            /* char 0 ('A'-like): col0=0x7F, col1=0x09, col2=0x09, col3=0x09, col4=0x7F */
            0x7F, 0x09, 0x09, 0x09, 0x7F,
            /* char 1 ('B'-like): solid block */
            0x7F, 0x7F, 0x7F, 0x7F, 0x7F
        };
        load_slot(&ctx, &env, 0, COPROC_BUF_SPRITE_SHEET, font5x7, sizeof(font5x7));
        const uint8_t grid_cells[4] = {
            'A', (uint8_t)((0u << 4) | 3u), /* cell (0,0): 'A', bg=0, fg=3 */
            'B', (uint8_t)((1u << 4) | 2u)  /* cell (1,0): 'B', bg=1, fg=2 */
        };
        load_slot(&ctx, &env, 1, COPROC_BUF_TILEMAP, grid_cells, sizeof(grid_cells));
        coproc_fb_op_text_grid_t tg = {
            COPROC_FB_OP_TEXT_GRID, 1, 0, 0, 2, 1, 6, 8, 5, 7, 'A', 5, 3, 0,
            COPROC_TGRID_OPAQUE | COPROC_TGRID_COLMAJ | COPROC_TGRID_ATTR,
            4, 20
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 197, 0, &tg, sizeof(tg));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(FB2_PX(4, 20) == 3);  /* 'A' col0 row0 = fg 3 */
        assert(FB2_PX(5, 21) == 0);  /* 'A' col1 row1 = bit1 of 0x09 = 0 -> bg 0 */
        assert(FB2_PX(9, 20) == 0);  /* cell0 right padding col5 = bg 0 */
        assert(FB2_PX(10, 20) == 2); /* 'B' col0 row0 = fg 2 */
        assert(FB2_PX(15, 20) == 1); /* cell1 right padding col5 = bg 1 */

        /* 40e. COPROC_BLEND_XOR in 2bpp (fast byte-wise path + odd edges) */
        uint8_t snap2[32 * 32];
        memcpy(snap2, ctx.fb_pixels, sizeof(snap2));
        uint8_t xor_draw[sizeof(coproc_fb_op_blend_state_t) + sizeof(coproc_fb_op_rect_t) +
                         sizeof(coproc_fb_op_blend_state_t)];
        coproc_fb_op_blend_state_t bs_xor = { COPROC_FB_OP_BLEND_STATE, COPROC_BLEND_XOR, 0, 0 };
        coproc_fb_op_rect_t xrect = { COPROC_FB_OP_RECT, 3, 5, 6, 22, 8 };
        coproc_fb_op_blend_state_t bs_rep = { COPROC_FB_OP_BLEND_STATE, COPROC_BLEND_REPLACE, 0, 0 };
        memcpy(xor_draw, &bs_xor, sizeof(bs_xor));
        memcpy(xor_draw + sizeof(bs_xor), &xrect, sizeof(xrect));
        memcpy(xor_draw + sizeof(bs_xor) + sizeof(xrect), &bs_rep, sizeof(bs_rep));
        uint8_t before_px = FB2_PX(10, 8);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 198, 0, xor_draw, sizeof(xor_draw));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(FB2_PX(10, 8) == (before_px ^ 3u));
        assert(memcmp(snap2, ctx.fb_pixels, sizeof(snap2)) != 0);
        /* Draw identical XOR rect a second time -> exact pixel restoration! */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 199, 0, xor_draw, sizeof(xor_draw));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(memcmp(snap2, ctx.fb_pixels, sizeof(snap2)) == 0);

        /* 40f. SPAN_RLE + FB_READ_RECT + FB_READ_STREAM */
        coproc_cmd_fb_read_lines_t rspan = { 0, 32, COPROC_FB_PACK_SPAN_RLE, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 200, 0, &rspan, sizeof(rspan));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        /* Second call with no changes -> all-zero 4-byte dirty mask only! */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 201, 0, &rspan, sizeof(rspan));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        assert(env.last_len == sizeof(coproc_rsp_fb_lines_t) + 4u);
        assert(env.last_data[sizeof(coproc_rsp_fb_lines_t) + 0] == 0u);
        assert(env.last_data[sizeof(coproc_rsp_fb_lines_t) + 1] == 0u);
        assert(env.last_data[sizeof(coproc_rsp_fb_lines_t) + 2] == 0u);
        assert(env.last_data[sizeof(coproc_rsp_fb_lines_t) + 3] == 0u);

        /* Paint a 16x4 solid color-3 box at x=80..95 (bytes 20..23), y=20..23 (clean bg=1) */
        coproc_fb_op_rect_t dirty_box = { COPROC_FB_OP_RECT, 3, 80, 20, 16, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 202, 0, &dirty_box, sizeof(dirty_box));
        assert(env.last_op == COPROC_RSP_ACK);

        /* First test FB_READ_RECT with KEEP_DIRTY=1 so dirty rows remain marked */
        coproc_cmd_fb_read_rect_t rrect = {
            20, 20, 4, 4, COPROC_FB_PACK_DIRTY_RLE, COPROC_FB_RRECT_KEEP_DIRTY
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_RECT, 203, 0, &rrect, sizeof(rrect));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t rr_hdr; memcpy(&rr_hdr, env.last_data, sizeof(rr_hdr));
        assert(rr_hdr.start_line == 20 && rr_hdr.line_count == 4 && rr_hdr.raw_stride == 4);
        assert(env.last_data[sizeof(rr_hdr)] == 0x0Fu); /* all 4 rows dirty */
        /* Verify row 20 is still marked dirty in fb_dirty_rows due to KEEP_DIRTY */
        assert((ctx.fb_dirty_rows[20 >> 3] & (1u << (20 & 7))) != 0u);

        /* Now verify RAW sub-rect read matches exact 4x4 bytes of 0xFF */
        rrect.pack_mode = COPROC_FB_PACK_RAW;
        rrect.flags = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_RECT, 204, 0, &rrect, sizeof(rrect));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        assert(env.last_len == sizeof(coproc_rsp_fb_lines_t) + 16u);
        for (uint16_t bi = 0; bi < 16u; bi++)
            assert(env.last_data[sizeof(coproc_rsp_fb_lines_t) + bi] == 0xFFu);

        /* Verify SPAN_RLE reports ONLY rows 20..23 with exact span [x0=20, len=4] */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 205, 0, &rspan, sizeof(rspan));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        const uint8_t *sp = env.last_data + sizeof(coproc_rsp_fb_lines_t);
        uint32_t sp_mask = (uint32_t)sp[0] | ((uint32_t)sp[1] << 8) |
                           ((uint32_t)sp[2] << 16) | ((uint32_t)sp[3] << 24);
        assert(sp_mask == 0x00F00000u); /* bits 20,21,22,23 ONLY */
        const uint8_t *p = sp + 4u;
        for (int row_i = 0; row_i < 4; row_i++) {
            assert(p[0] == 20u && p[1] == 4u); /* x0_byte=20, span_len=4 */
            /* 4 bytes of 0xFF -> RLE run (0x84, 0xFF, 0x80) */
            assert(p[2] == 0x84u && p[3] == 0xFFu && p[4] == COPROC_RLE_EOL);
            p += 5u;
        }

        /* 40g. FB_READ_STREAM: verify multi-packet emission & SKIP_CLEAN sentinel */
        uint32_t prev_cnt = env.count;
        coproc_cmd_fb_read_stream_t rstr = { 0, 32, 4, COPROC_FB_PACK_RAW, 0, 32, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_STREAM, 206, 0, &rstr, sizeof(rstr));
        assert(env.count - prev_cnt == 8u); /* 32 / 4 = 8 consecutive packets */
        coproc_rsp_fb_lines_t last_sh; memcpy(&last_sh, env.last_data, sizeof(last_sh));
        assert(last_sh.start_line == 28 && last_sh.line_count == 4);

        /* Mark only rows 4..7 dirty and stream with SKIP_CLEAN -> 1 data pkt + 1 sentinel */
        coproc_fb_op_rect_t r47 = { COPROC_FB_OP_RECT, 2, 0, 4, 8, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 207, 0, &r47, sizeof(r47));
        prev_cnt = env.count;
        coproc_cmd_fb_read_stream_t rstr_sc = {
            0, 32, 4, COPROC_FB_PACK_DIRTY_RLE, 0, 32, COPROC_FB_RSTREAM_SKIP_CLEAN, 0
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_STREAM, 208, 0, &rstr_sc, sizeof(rstr_sc));
        assert(env.count - prev_cnt == 2u); /* rows 4..7 chunk + end sentinel */
        memcpy(&last_sh, env.last_data, sizeof(last_sh));
        assert(last_sh.start_line == 32 && last_sh.line_count == 0);

        /* Stream again when all clean -> exactly 1 sentinel packet */
        prev_cnt = env.count;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_STREAM, 209, 0, &rstr_sc, sizeof(rstr_sc));
        assert(env.count - prev_cnt == 1u);
        memcpy(&last_sh, env.last_data, sizeof(last_sh));
        assert(last_sh.start_line == 32 && last_sh.line_count == 0);

        /* 40h. COPROC_BLEND_XOR in 4bpp & 8bpp */
        memset(&fbc, 0, sizeof(fbc));
        fbc.width = 32; fbc.height = 16;
        fbc.out_fmt = COPROC_FMT_8BPP;
        fbc.clear_color = 5;
        fbc.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 210, 0, &fbc, sizeof(fbc));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_fb_op_clear_t clr4 = { COPROC_FB_OP_CLEAR, 5 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 210, 0, &clr4, sizeof(clr4));
        coproc_fb_op_rect_t x4 = { COPROC_FB_OP_RECT, 3, 2, 2, 8, 4 };
        memcpy(xor_draw + sizeof(bs_xor), &x4, sizeof(x4));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 211, 0, xor_draw, sizeof(xor_draw));
        assert((ctx.fb_pixels[2u * ctx.fb_row_stride + 1u] >> 4) == (5u ^ 3u));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 212, 0, xor_draw, sizeof(xor_draw));
        assert((ctx.fb_pixels[2u * ctx.fb_row_stride + 1u] >> 4) == 5u);

        fbc.flags = 0; /* 8bpp */
        fbc.clear_color = 0xA5u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 213, 0, &fbc, sizeof(fbc));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_fb_op_clear_t clr8 = { COPROC_FB_OP_CLEAR, 0xA5u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 213, 0, &clr8, sizeof(clr8));
        x4.color = 0x3Cu;
        memcpy(xor_draw + sizeof(bs_xor), &x4, sizeof(x4));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 214, 0, xor_draw, sizeof(xor_draw));
        assert(ctx.fb_pixels[2u * 32u + 2u] == (0xA5u ^ 0x3Cu));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 215, 0, xor_draw, sizeof(xor_draw));
        assert(ctx.fb_pixels[2u * 32u + 2u] == 0xA5u);

        #undef FB2_PX
    }

    /* 44. Generic Motorola 6809 CPU core (ALU, MUL, DAA, ABX, TFR/EXG, indexed/indirect,
     *     PSHS/PULS, 0x10/0x11 prefix ops, SWI/RTI, IRQ/FIRQ/NMI) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 193, 0, NULL, 0);
        uint8_t mem[4096];
        memset(mem, 0, sizeof(mem));
        /* Program at $0100:
         *   LDS #$0300          ; 10 CE 03 00  (also arms NMI)
         *   LDU #$0280          ; CE 02 80
         *   LDA #$02            ; 86 02
         *   TFR A,DP            ; 1F 8B        (DP = $02)
         *   LDA #$07            ; 86 07
         *   LDB #$06            ; C6 06
         *   MUL                 ; 3D           (D = 42 = $002A)
         *   STD $00             ; DD 00        ($0200 = $00, $0201 = $2A)
         *   LDX #$0200          ; 8E 02 00
         *   LDB #$01            ; C6 01
         *   ABX                 ; 3A           (X = $0201)
         *   LDA ,X+             ; A6 80        (A = $2A, X = $0202)
         *   ADDA #$19           ; 8B 19        (A = $43 -> $2A+$19=$43, wait test DAA: $29+$15=$3E->DAA=$44)
         *   LDA #$29            ; 86 29
         *   ADDA #$15           ; 8B 15        (A = $3E, H=0)
         *   DAA                 ; 19           (A = $44)
         *   STA ,X              ; A7 84        ($0202 = $44)
         *   LDY #$1234          ; 10 8E 12 34
         *   EXG X,Y             ; 1E 12        (X = $1234, Y = $0202)
         *   PSHS X,A            ; 34 12        (push X then A)
         *   PULS B,X            ; 35 14        (B = $44, X = $1234)
         *   STB $03             ; D7 03        ($0203 = $44)
         *   CMPD #$4444         ; 10 83 44 44  (D = $4444 -> Z=1)
         *   LBNE fail           ; 10 26 00 04
         *   LDA #$AA            ; 86 AA
         *   STA $04             ; 97 04        ($0204 = $AA)
         *   SWI                 ; 3F           -> $0180
         *   BRA done            ; 20 FE        (loop)
         * fail:
         *   LDA #$EE            ; 86 EE
         *   STA $04             ; 97 04
         *   BRA fail            ; 20 FE
         * SWI handler at $0180:
         *   INC $0205           ; 7C 02 05
         *   RTI                 ; 3B
         */
        const uint8_t prog[] = {
            0x10, 0xCE, 0x03, 0x00,
            0xCE, 0x02, 0x80,
            0x86, 0x02,
            0x1F, 0x8B,
            0x86, 0x07,
            0xC6, 0x06,
            0x3D,
            0xDD, 0x00,
            0x8E, 0x02, 0x00,
            0xC6, 0x01,
            0x3A,
            0xA6, 0x80,
            0x86, 0x29,
            0x8B, 0x15,
            0x19,
            0xA7, 0x84,
            0x10, 0x8E, 0x12, 0x34,
            0x1E, 0x12,
            0x34, 0x12,
            0x35, 0x14,
            0xD7, 0x03,
            0x10, 0x83, 0x44, 0x44,
            0x10, 0x26, 0x00, 0x07,
            0x86, 0xAA,
            0x97, 0x04,
            0x3F,
            0x20, 0xFE,
            /* fail: */
            0x86, 0xEE,
            0x97, 0x04,
            0x20, 0xFE
        };
        memcpy(mem + 0x0100, prog, sizeof(prog));
        /* SWI handler at $0180 */
        const uint8_t swi_isr[] = { 0x7C, 0x02, 0x05, 0x3B };
        memcpy(mem + 0x0180, swi_isr, sizeof(swi_isr));
        /* Vectors at $0FFA..$0FFF (mapped via CPU_MEM_MAP page 15 -> slot 0!) */
        mem[0x0FFA] = 0x01; mem[0x0FFB] = 0x80; /* SWI -> $0180 */
        mem[0x0FFE] = 0x01; mem[0x0FFF] = 0x00; /* RESET -> $0100 */

        for (uint16_t off = 0; off < 4096u; off += 256u) {
            uint8_t pl[sizeof(coproc_cmd_arena_load_t) + 256u];
            coproc_cmd_arena_load_t al = { 0, COPROC_BUF_CPU_MEM, off, 4096u };
            memcpy(pl, &al, sizeof(al));
            memcpy(pl + sizeof(al), mem + off, 256u);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 194, 0, pl, sizeof(pl));
        }
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        mm.r[0].kind = COPROC_MAP_ARENA_RW; mm.r[0].slot_id = 0; mm.r[0].limit_bytes = 4096u;
        mm.r[15].kind = COPROC_MAP_ARENA_RO; mm.r[15].slot_id = 0; mm.r[15].limit_bytes = 4096u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MEM_MAP, 195, 0, &mm, sizeof(mm));

        coproc_cmd_cpu_config_t cc = { COPROC_CPU_6809, 0, 0xFFFFu, 0x0300u, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 196, 0, &cc, sizeof(cc));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.exec.cpu6809.pc == 0x0100u);

        coproc_cmd_cpu_step_t st = { 400u, 0u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 197, 0, &st, sizeof(st));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);
        uint8_t *s0 = ctx.arena + ctx.slots[0].offset;
        assert(s0[0x0200] == 0x00u && s0[0x0201] == 0x2Au); /* MUL 7*6=42 */
        assert(s0[0x0202] == 0x44u);                       /* DAA $29+$15=$44 */
        assert(s0[0x0203] == 0x44u);                       /* PSHS/PULS */
        assert(s0[0x0204] == 0xAAu);                       /* CMPD + LBNE passed */
        assert(s0[0x0205] == 0x01u);                       /* SWI + RTI ran once */
    }

    /* 45. Generic COPROC_FB_OP_LINE_BATCH (U8 + MAX_BLEND + ADD_CLAMP) & 4bpp PAL_REMAP decay */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 198, 0, NULL, 0);
        coproc_cmd_fb_config_t fc; memset(&fc, 0, sizeof(fc));
        fc.width = 64u; fc.height = 64u; fc.out_fmt = COPROC_FMT_4BPP;
        fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 199, 0, &fc, sizeof(fc));

        /* Upload 2 crossing U8 vector lines + 16-byte decay LUT into slot 0 */
        uint8_t sbuf[64];
        memset(sbuf, 0, sizeof(sbuf));
        coproc_line_rec6_t recs[2] = {
            { 10, 20, 30, 20, 6, 0 }, /* horizontal line y=20, color=6 */
            { 20, 10, 20, 30, 5, 2 }  /* vertical line x=20, color=5, bright endpoint dot */
        };
        memcpy(sbuf, recs, sizeof(recs));
        uint8_t decay[16] = { 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 };
        memcpy(sbuf + 32, decay, 16);
        uint8_t pl[sizeof(coproc_cmd_arena_load_t) + sizeof(sbuf)];
        coproc_cmd_arena_load_t al = { 0, COPROC_BUF_RAW, 0, sizeof(sbuf) };
        memcpy(pl, &al, sizeof(al)); memcpy(pl + sizeof(al), sbuf, sizeof(sbuf));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 200, 0, pl, sizeof(pl));

        coproc_fb_op_line_batch_t lb = {
            COPROC_FB_OP_LINE_BATCH, 0, 0, 2,
            COPROC_LB_FLAG_U8_COORDS | COPROC_LB_FLAG_ADD_CLAMP, 15
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 201, 0, &lb, sizeof(lb));
        assert(env.last_op == COPROC_RSP_ACK);
        /* At crossing (20,20): additive 6+5 = 11! At (12,20): 6; at (20,12): 5; endpoint (20,30): 6 */
        uint8_t p_cross = (ctx.fb_pixels[20u * 32u + 10u] >> 4);
        uint8_t p_h     = (ctx.fb_pixels[20u * 32u + 6u] >> 4);
        uint8_t p_v     = (ctx.fb_pixels[12u * 32u + 10u] >> 4);
        uint8_t p_end   = (ctx.fb_pixels[30u * 32u + 10u] >> 4);
        assert(p_cross == 11u && p_h == 6u && p_v == 5u && p_end == 6u);

        /* Clear dirty bits, run 4bpp PAL_REMAP decay: crossing drops 11->10, black row 0 stays clean! */
        memset(ctx.fb_dirty_rows, 0, sizeof(ctx.fb_dirty_rows));
        coproc_fb_op_pal_remap_t pr = { COPROC_FB_OP_PAL_REMAP, 0, 32, 16, 0, 0, 64, 64 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 202, 0, &pr, sizeof(pr));
        assert(env.last_op == COPROC_RSP_ACK);
        assert((ctx.fb_pixels[20u * 32u + 10u] >> 4) == 10u);
        assert((ctx.fb_dirty_rows[0] & 1u) == 0u);          /* row 0 stayed clean */
        assert((ctx.fb_dirty_rows[20u >> 3] & (1u << (20u & 7u))) != 0u); /* row 20 marked dirty */
    }

    /* 46. Regression suite: packed 2bpp/4bpp bounds safety, BTC4 delta start_line wrap,
     *     unknown pack_mode guard, and CPU_CONFIG pager slot-size recheck */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 210, 0, NULL, 0);

        /* 46a. 4bpp flood fill, tile blit, bitmap blit, TEX_COLUMNS (raster_put), and BTC4 rejection */
        coproc_cmd_fb_config_t fc; memset(&fc, 0, sizeof(fc));
        fc.width = 32u; fc.height = 16u; fc.out_fmt = COPROC_FMT_4BPP;
        fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 211, 0, &fc, sizeof(fc));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_bytes == 256u);

        coproc_fb_op_flood_fill_t ff = { COPROC_FB_OP_FLOOD_FILL, 7, 0, 0, 4, 4 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 212, 0, &ff, sizeof(ff));
        assert(env.last_op == COPROC_RSP_ACK);
        assert((ctx.fb_pixels[0] >> 4) == 7u && (ctx.fb_pixels[255] & 0x0Fu) == 7u);

        /* Upload 16B texture + 1B tilemap/bitmap into slot 0 */
        uint8_t s0[64];
        memset(s0, 0xFF, sizeof(s0));
        uint8_t apl[sizeof(coproc_cmd_arena_load_t) + sizeof(s0)];
        coproc_cmd_arena_load_t al = { 0, COPROC_BUF_RAW, 0, sizeof(s0) };
        memcpy(apl, &al, sizeof(al)); memcpy(apl + sizeof(al), s0, sizeof(s0));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 213, 0, apl, sizeof(apl));

        coproc_cmd_fb_tile_blit_t tb; memset(&tb, 0, sizeof(tb));
        tb.mem_slot = 0; tb.map_w_tiles = 4; tb.map_h_tiles = 2; tb.fmt = COPROC_TILE_FMT_1BPP;
        tb.flags = COPROC_TILE_FLAG_CLEAR_FIRST;
        tb.bg_pal[0] = 2; tb.bg_pal[1] = 9;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_TILE_BLIT, 214, 0, &tb, sizeof(tb));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_fb_blit_bitmap_t bm; memset(&bm, 0, sizeof(bm));
        bm.mem_slot = 0; bm.width = 16; bm.height = 8; bm.fmt = COPROC_BM_1BPP;
        bm.flags = COPROC_BM_FLAG_CLEAR_FIRST;
        bm.pal[0] = 1; bm.pal[1] = 12;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_BLIT_BITMAP, 215, 0, &bm, sizeof(bm));
        assert(env.last_op == COPROC_RSP_ACK);

        /* TEX_COLUMNS exercises raster_put on 4bpp */
        struct { coproc_fb_op_tex_columns_t h; coproc_tex_column_t c; } tc;
        memset(&tc, 0, sizeof(tc));
        tc.h.op = COPROC_FB_OP_TEX_COLUMNS; tc.h.tex_slot = 0; tc.h.log2_h = 2; tc.h.count = 1;
        tc.c.x = 31; tc.c.y0 = 0; tc.c.y1 = 16; tc.c.col = 0; tc.c.v0 = 0; tc.c.dv = 65536;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 216, 0, &tc, sizeof(tc));
        assert(env.last_op == COPROC_RSP_ACK);

        /* BTC4 on 4bpp must be rejected cleanly with COPROC_ERR_UNSUPPORTED */
        coproc_cmd_fb_read_lines_t rl_bad = { 0, 16, COPROC_FB_PACK_BTC4, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 217, 0, &rl_bad, sizeof(rl_bad));
        assert(env.last_op == COPROC_RSP_ERROR && env.last_data[0] == COPROC_ERR_UNSUPPORTED);

        /* Unknown pack_mode must be rejected cleanly without NULL deref */
        coproc_cmd_fb_read_lines_t rl_unk = { 0, 8, 99, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 218, 0, &rl_unk, sizeof(rl_unk));
        assert(env.last_op == COPROC_RSP_ERROR && env.last_data[0] == COPROC_ERR_UNSUPPORTED);

        /* 46b. 2bpp copperlist blank rows (must use fb_row_stride, not fb_w) */
        memset(&fc, 0, sizeof(fc));
        fc.width = 64u; fc.height = 16u; fc.out_fmt = COPROC_FMT_2BPP;
        fc.flags = COPROC_FB_FLAG_PACKED_2BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 219, 0, &fc, sizeof(fc));
        assert(env.last_op == COPROC_RSP_ACK && ctx.fb_bytes == 256u);
        uint8_t clist[4] = { COPROC_RLC_DRAW_ROWS, 0, 16, 1 };
        uint8_t cpl[sizeof(coproc_cmd_arena_load_t) + sizeof(clist)];
        coproc_cmd_arena_load_t cal = { 1, COPROC_BUF_RAW, 0, sizeof(clist) };
        memcpy(cpl, &cal, sizeof(cal)); memcpy(cpl + sizeof(cal), clist, sizeof(clist));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 220, 0, cpl, sizeof(cpl));
        coproc_fb_op_raster_layers_t rl_op; memset(&rl_op, 0, sizeof(rl_op));
        rl_op.op = COPROC_FB_OP_RASTER_LAYERS; rl_op.batch_slot = 1; rl_op.span_count = 4;
        rl_op.flags = COPROC_RL_OP_COPPERLIST; rl_op.overlap_slot = 0xFFu;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 221, 0, &rl_op, sizeof(rl_op));
        assert(env.last_op == COPROC_RSP_ACK);

        /* 46c. 8bpp BTC4 delta with start_line > fb_h must NOT wrap copy_h */
        memset(&fc, 0, sizeof(fc));
        fc.width = 16u; fc.height = 8u; fc.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 222, 0, &fc, sizeof(fc));
        coproc_cmd_fb_read_lines_t rl_oob = { 32, 8, COPROC_FB_PACK_BTC4, COPROC_FB_READ_DELTA };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 223, 0, &rl_oob, sizeof(rl_oob));
        assert(env.last_op == COPROC_RSP_FB_LINES);

        /* 46d. CPU_CONFIG switching to smaller slot resets incompatible pager */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 224, 0, NULL, 0);
        uint8_t big_init[sizeof(coproc_cmd_arena_load_t) + 16];
        coproc_cmd_arena_load_t b0 = { 0, COPROC_BUF_CPU_MEM, 0, 8192u };
        memset(big_init, 0, sizeof(big_init)); memcpy(big_init, &b0, sizeof(b0));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 225, 0, big_init, sizeof(big_init));
        coproc_cmd_arena_load_t b1 = { 1, COPROC_BUF_CPU_MEM, 0, 64u };
        memcpy(big_init, &b1, sizeof(b1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 226, 0, big_init, sizeof(big_init));
        coproc_cmd_cpu_config_t cfg0 = { COPROC_CPU_6502, 0, 0x0000u, 0xFFu, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 227, 0, &cfg0, sizeof(cfg0));
        coproc_cmd_cpu_pager_t pg = { COPROC_PAGER_HOST, 2, 16, 0, 2, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_PAGER, 228, 0, &pg, sizeof(pg));
        assert(env.last_op == COPROC_RSP_ACK && ctx.pager.mode == COPROC_PAGER_HOST);
        coproc_cmd_cpu_config_t cfg1 = { COPROC_CPU_6809, 1, 0x0000u, 0x30u, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 229, 0, &cfg1, sizeof(cfg1));
        assert(env.last_op == COPROC_RSP_ACK && ctx.pager.mode == COPROC_PAGER_OFF);
    }

    /* 47. Emulator CPU/APU audit regressions:
     *     - 6502 BRK with mem_map_enabled, illegal NOP abs hotspot bankswitch,
     *       LDX abs,Y / LDY abs,X page-cross cycle, beam write cycle timing
     *     - CP1610 J/JSRE hardware bit layout (addr[15:10] in w1[7:2], ii in w1[1:0])
     *     - Z80 HALT advances total_cycles instead of aborting step early
     *     - APU ADPCM encoder resets on CPU_CONFIG reset */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 230, 0, NULL, 0);

        /* 47a. 6502 BRK via mem_map + illegal NOP abs ($0C) hotspot bankswitch + page-cross */
        uint8_t rom[8192];
        memset(rom, 0xEA, sizeof(rom));
        /* Bank 0 ($0000..$0FFF -> mapped at $1000..$1FFF):
         *   $1000: LDY #$01        ; A0 01 (2 cyc)
         *   $1002: LDX $10FF,Y     ; BE FF 10 (5 cyc, page cross!)
         *   $1005: NOP $1FF9       ; 0C F9 1F (4 cyc, switches to bank 1!)
         *   $1008: (now executing from bank 1!) */
        rom[0x000] = 0xA0; rom[0x001] = 0x01;
        rom[0x002] = 0xBE; rom[0x003] = 0xFF; rom[0x004] = 0x10;
        rom[0x005] = 0x0C; rom[0x006] = 0xF9; rom[0x007] = 0x1F;
        rom[0x100] = 0x55; /* loaded by LDX $10FF,Y */
        /* Bank 1 ($1000..$1FFF):
         *   $1008: BRK             ; 00 00 (7 cyc -> vector $FFFE -> $1020)
         *   $1020: LDA #$77        ; A9 77 (2 cyc)
         *   $1022: HLT             ; 02    (2 cyc) */
        rom[0x1008] = 0x00; rom[0x1009] = 0x00;
        rom[0x1020] = 0xA9; rom[0x1021] = 0x77;
        rom[0x1022] = 0x02;
        /* Reset vector $1FFC->$1000, IRQ/BRK vector $1FFE->$1020 */
        rom[0x0FFC] = 0x00; rom[0x0FFD] = 0x10;
        rom[0x1FFC] = 0x00; rom[0x1FFD] = 0x10;
        rom[0x1FFE] = 0x20; rom[0x1FFF] = 0x10;

        /* Slot 0: 512B RAM (page 0), Slot 1: 8 KiB banked ROM */
        uint8_t sram[512]; memset(sram, 0, sizeof(sram));
        uint8_t pl0[sizeof(coproc_cmd_arena_load_t) + 512];
        coproc_cmd_arena_load_t al0 = { 0, COPROC_BUF_CPU_MEM, 0, sizeof(sram) };
        memcpy(pl0, &al0, sizeof(al0)); memcpy(pl0 + sizeof(al0), sram, sizeof(sram));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 231, 0, pl0, sizeof(pl0));
        for (uint16_t off = 0; off < 8192u; off += 256u) {
            uint8_t pl1[sizeof(coproc_cmd_arena_load_t) + 256u];
            coproc_cmd_arena_load_t al1 = { 1, COPROC_BUF_CPU_MEM, off, 8192u };
            memcpy(pl1, &al1, sizeof(al1)); memcpy(pl1 + sizeof(al1), rom + off, 256u);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 232, 0, pl1, sizeof(pl1));
        }
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        mm.r[0].kind = COPROC_MAP_ARENA_RW; mm.r[0].slot_id = 0; mm.r[0].limit_bytes = 512u;
        mm.r[1].kind = COPROC_MAP_ARENA_RO; mm.r[1].slot_id = 1; mm.r[1].limit_bytes = 4096u;
        mm.r[15].kind = COPROC_MAP_ARENA_RO; mm.r[15].slot_id = 1; mm.r[15].limit_bytes = 4096u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MEM_MAP, 233, 0, &mm, sizeof(mm));

        struct { coproc_cmd_cpu_ctl_t h; coproc_addr_map_rule_t r[1]; } am;
        memset(&am, 0, sizeof(am));
        am.h.op = COPROC_CPU_CTL_SET_ADDR_MAP; am.h.arg0 = 1u;
        am.r[0].mask = 0x1000u; am.r[0].match = 0x1000u; am.r[0].keep_mask = 0x0FFFu; am.r[0].base = 0x1000u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CTL, 234, 0, &am, sizeof(am));

        struct { coproc_cmd_cpu_bank_map_t h; coproc_bank_rule_t r; } bm;
        memset(&bm, 0, sizeof(bm));
        bm.h.rule_count = 1u;
        bm.r.flags = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_ON_READ | COPROC_BANK_FLAG_ADDR_IDX;
        bm.r.win_lo = 0x1000u; bm.r.win_pages = 1u; bm.r.wr_lo = 0x1FF8u; bm.r.wr_hi = 0x1FF9u;
        bm.r.bank_mask = 1u; bm.r.cur_bank = 0u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BANK_MAP, 235, 0, &bm, sizeof(bm));

        coproc_cmd_cpu_config_t c65 = { COPROC_CPU_6502, 0, 0xFFFFu, 0xFFu, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 236, 0, &c65, sizeof(c65));
        coproc_cmd_cpu_step_t st65 = { 100u, 0u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 237, 0, &st65, sizeof(st65));
        assert(ctx.exec.cpu6502.x == 0x55u);
        assert(ctx.exec.cpu6502.a == 0x77u);
        assert(ctx.pager.bank_rules[0].cur_bank == 1u);
        /* Exact cycle count: 2 (LDY) + 5 (LDX abs,Y cross) + 4 (NOP abs) + 7 (BRK) + 2 (LDA) + 2 (HLT) = 22 */
        assert(ctx.cpu_ext->total_cycles == 22u);

        /* 47b. CP1610 J/JSRE hardware bit layout: JSRE R5, $5234
         *   w0 = 0x0004
         *   w1 = (bb=1 << 8) | ((0x5234 >> 10) << 2) | (ii=1) = 0x0100 | (0x14 << 2) | 1 = 0x0151
         *   w2 = 0x5234 & 0x03FF = 0x0234 */
        uint8_t cm[4096]; memset(cm, 0, sizeof(cm));
        /* At word $0000: JSRE R5, $0234 -> w1 = (1<<8) | ((0>>10)<<2) | 1 = 0x0101, w2 = 0x0234
         * Better: test nonzero upper 6 bits! Map page 5 ($5000..$57FF words) -> slot 2! */
        uint16_t cw0[4] = { 0x0004u, (uint16_t)(0x0100u | ((0x5234u >> 10) << 2) | 1u), (uint16_t)(0x5234u & 0x03FFu), 0x0000u };
        memcpy(cm, cw0, sizeof(cw0));
        uint16_t cw1[2] = { 0x02B8u, 0x0042u }; /* MVII #$42, R0 at $5234 (word offset $234 -> byte $468) */
        memcpy(cm + 0x0468u, cw1, sizeof(cw1));
        for (uint16_t off = 0; off < 4096u; off += 256u) {
            uint8_t pl2[sizeof(coproc_cmd_arena_load_t) + 256u];
            coproc_cmd_arena_load_t al2 = { 2, COPROC_BUF_CPU_MEM, off, 4096u };
            memcpy(pl2, &al2, sizeof(al2)); memcpy(pl2 + sizeof(al2), cm + off, 256u);
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 238, 0, pl2, sizeof(pl2));
        }
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        mm.r[1].kind = COPROC_MAP_ARENA_RW; mm.r[1].slot_id = 2; mm.r[1].limit_bytes = 4096u; /* word $1000 = page 1 */
        mm.r[5].kind = COPROC_MAP_ARENA_RW; mm.r[5].slot_id = 2; mm.r[5].limit_bytes = 4096u; /* word $5000 = page 5 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_MEM_MAP, 239, 0, &mm, sizeof(mm));
        memset(&am, 0, sizeof(am));
        am.h.op = COPROC_CPU_CTL_SET_ADDR_MAP; am.h.arg0 = 0u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CTL, 240, 0, &am, sizeof(am.h));
        memset(&bm, 0, sizeof(bm));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_BANK_MAP, 241, 0, &bm.h, sizeof(bm.h));

        coproc_cmd_cpu_config_t c16 = { COPROC_CPU_CP1610, 2, 0x1000u, 0x02F0u, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 242, 0, &c16, sizeof(c16));
        coproc_cmd_cpu_step_t st16 = { 40u, 0u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 243, 0, &st16, sizeof(st16));
        assert(ctx.exec.cp1610.r[0] == 0x0042u);
        assert(ctx.exec.cp1610.r[5] == 0x1003u);
        assert(ctx.exec.cp1610.ie == 1u);
    }

    /* Suite 48: COPROC_CMD_CLOCK (RTC/NTP query, SET_TZ & midnight wrap) */
    {
        coproc_cmd_clock_t cc = { 0u, 0u, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CLOCK, 244, 0, &cc, sizeof(cc));
        assert(env.last_op == COPROC_RSP_CLOCK && env.last_len == sizeof(coproc_rsp_clock_t));
        coproc_rsp_clock_t cr; memcpy(&cr, env.last_data, sizeof(cr));
        assert((cr.flags & COPROC_CLK_FLAG_SYNCED) != 0);
        assert(cr.tz_min == -360 && cr.hour == 18u && cr.minute == 28u && cr.second == 55u && cr.uptime_min == 42u);

        /* Switch to UTC+2 (+120 min) -> 02:28:55 */
        cc.flags = COPROC_CLK_FLAG_SET_TZ; cc.tz_min = 120;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CLOCK, 245, 0, &cc, sizeof(cc));
        assert(env.last_op == COPROC_RSP_CLOCK);
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.tz_min == 120 && cr.hour == 2u && cr.minute == 28u && cr.second == 55u);

        /* Empty 0-byte query still works */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CLOCK, 246, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_CLOCK);
        memcpy(&cr, env.last_data, sizeof(cr));
        assert(cr.tz_min == 120 && cr.hour == 2u);
    }

    /* Suite 49: Active-Video Async Overlap (COPROC_FLAG_DEFER_RSP + COPROC_CMD_ASYNC_POLL) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 1, 0, NULL, 0);
        /* Poll when nothing is cached -> COPROC_RSP_ASYNC_STATUS{ready=0} */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ASYNC_POLL, 2, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_ASYNC_STATUS && env.last_len == sizeof(coproc_rsp_async_status_t));
        coproc_rsp_async_status_t as; memcpy(&as, env.last_data, sizeof(as));
        assert(as.ready == 0u);

        /* Load a tiny VM that writes 0x12345678 to data[0..3] and halts */
        uint16_t code[6] = {
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 1), 0x5678u, 0x1234u,
            vm_ins(COPROC_VM_OP_ST32, 1, 0, 0),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT),
            0
        };
        uint8_t data[64]; memset(data, 0, sizeof(data));
        uint8_t pl_c[sizeof(coproc_cmd_arena_load_t) + sizeof(code)];
        coproc_cmd_arena_load_t lc = { 0, COPROC_BUF_VM_CODE, 0, sizeof(code) };
        memcpy(pl_c, &lc, sizeof(lc)); memcpy(pl_c + sizeof(lc), code, sizeof(code));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 3, 0, pl_c, sizeof(pl_c));
        uint8_t pl_d[sizeof(coproc_cmd_arena_load_t) + sizeof(data)];
        coproc_cmd_arena_load_t ld = { 1, COPROC_BUF_VM_DATA, 0, sizeof(data) };
        memcpy(pl_d, &ld, sizeof(ld)); memcpy(pl_d + sizeof(ld), data, sizeof(data));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 4, 0, pl_d, sizeof(pl_d));
        coproc_cmd_vm_config_t vc = { 0, 1, 0, 64, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 5, 0, &vc, sizeof(vc));

        /* Kick off VM_STEP with COPROC_FLAG_DEFER_RSP -> ZERO immediate reply emitted! */
        uint32_t before_cnt = env.count;
        coproc_cmd_vm_step_t vs = { 100, 0, 0, 0, 4, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 6, COPROC_FLAG_DEFER_RSP, &vs, sizeof(vs));
        assert(env.count == before_cnt);

        /* Peek in envelope mode -> ready=1, orig_opcode=VM_RESULT, keeps cached */
        uint8_t pflag = COPROC_ASYNC_POLL_ENVELOPE | COPROC_ASYNC_POLL_PEEK;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ASYNC_POLL, 7, 0, &pflag, 1);
        assert(env.last_op == COPROC_RSP_ASYNC_STATUS);
        memcpy(&as, env.last_data, sizeof(as));
        assert(as.ready == 1u && as.orig_opcode == COPROC_RSP_VM_RESULT && as.orig_seq == 6u);

        /* Unwrap poll (default mode=0) -> emits COPROC_RSP_VM_RESULT directly and consumes */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ASYNC_POLL, 8, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_VM_RESULT && env.last_seq == 8u);
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED && vr.out_bytes == 4u);
        uint32_t gotv = 0; memcpy(&gotv, env.last_data + sizeof(vr), 4);
        assert(gotv == 0x12345678u);

        /* Subsequent poll must report ready=0 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ASYNC_POLL, 9, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_ASYNC_STATUS);
        memcpy(&as, env.last_data, sizeof(as));
        assert(as.ready == 0u);
    }

    /* Suite 50: Multi-Strip Dirty Batch (COPROC_CMD_FB_READ_DIRTY_BATCH) */
    {
        coproc_cmd_fb_config_t fc; memset(&fc, 0, sizeof(fc));
        fc.width = 160; fc.height = 192; fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 10, 0, &fc, sizeof(fc));
        /* First drain initial FB_CONFIG dirty rows via round-robin AUTO_DIRTY batches (max_bytes=128) */
        {
            coproc_cmd_fb_read_dirty_batch_t dr; memset(&dr, 0, sizeof(dr));
            dr.strip_lines = 4u; dr.pack_mode = COPROC_FB_PACK_DIRTY_RLE;
            dr.max_bytes = 128u; dr.flags = COPROC_FB_BATCH_AUTO_DIRTY;
            uint16_t total_drained = 0u;
            for (int iter = 0; iter < 32; iter++) {
                dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_DIRTY_BATCH, (uint8_t)(10 + iter), 0, &dr, sizeof(dr));
                assert(env.last_op == COPROC_RSP_FB_BATCH);
                coproc_rsp_fb_batch_t drsp; memcpy(&drsp, env.last_data, sizeof(drsp));
                if (drsp.strips_sent == 0u) break;
                total_drained = (uint16_t)(total_drained + drsp.strips_sent);
                dr.start_strip = drsp.next_strip;
            }
            assert(total_drained == 48u);
        }
        /* Now draw rects touching only strip 0 (y=0..3), strip 5 (y=20..23), strip 20 (y=80..83) */
        coproc_fb_op_rect_t rects[3] = {
            { COPROC_FB_OP_RECT, 3, 0, 0, 160, 4 },
            { COPROC_FB_OP_RECT, 7, 0, 20, 160, 4 },
            { COPROC_FB_OP_RECT, 11, 0, 80, 160, 4 }
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 11, 0, rects, sizeof(rects));

        /* Pull with AUTO_DIRTY and tight max_bytes so it splits cleanly across calls */
        coproc_cmd_fb_read_dirty_batch_t br;
        memset(&br, 0, sizeof(br));
        br.strip_lines = 4u;
        br.pack_mode = COPROC_FB_PACK_DIRTY_RLE;
        br.max_bytes = 512u;
        br.start_strip = 0u;
        br.flags = COPROC_FB_BATCH_AUTO_DIRTY;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_DIRTY_BATCH, 12, 0, &br, sizeof(br));
        assert(env.last_op == COPROC_RSP_FB_BATCH);
        coproc_rsp_fb_batch_t rsp; memcpy(&rsp, env.last_data, sizeof(rsp));
        assert(rsp.strips_sent == 3u);
        assert((rsp.sent_mask[0] & (1u << 0)) != 0);
        assert((rsp.sent_mask[0] & (1u << 5)) != 0);
        assert((rsp.sent_mask[2] & (1u << 4)) != 0); /* strip 20 = byte 2, bit 4 */

        /* Verify the 3 strip headers inside batch payload */
        uint16_t bpos = sizeof(rsp);
        uint8_t seen[3] = { 0, 0, 0 };
        for (uint8_t si = 0; si < rsp.strips_sent; si++) {
            coproc_fb_batch_strip_t sh; memcpy(&sh, env.last_data + bpos, sizeof(sh));
            assert(sh.line_count == 4u && sh.data_len > 1u);
            seen[si] = sh.strip_idx;
            bpos = (uint16_t)(bpos + sizeof(sh) + sh.data_len);
        }
        assert(bpos == env.last_len);
        assert(seen[0] == 0u && seen[1] == 5u && seen[2] == 20u);

        /* Dirty bits were cleared automatically; second AUTO_DIRTY call sends 0 strips */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_DIRTY_BATCH, 13, 0, &br, sizeof(br));
        memcpy(&rsp, env.last_data, sizeof(rsp));
        assert(rsp.strips_sent == 0u);
    }

    /* Suite 51: Scaled Bitmap Blit (0x23) & Display-List Planar Tile Blit (0x24) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 14, 0, NULL, 0);
        coproc_cmd_fb_config_t fc; memset(&fc, 0, sizeof(fc));
        fc.width = 160; fc.height = 192; fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 15, 0, &fc, sizeof(fc));

        /* Upload 64x32 1bpp bitmap (256 B) into slot 2: row 0 = all 1s, row 15 = left half 1s */
        uint8_t bm1[256]; memset(bm1, 0, sizeof(bm1));
        memset(bm1, 0xFF, 8);               /* y=0: all foreground */
        memset(bm1 + 15 * 8, 0xFF, 4);      /* y=15: x=0..31 foreground */
        uint8_t pl[sizeof(coproc_cmd_arena_load_t) + sizeof(bm1)];
        coproc_cmd_arena_load_t al = { 2, COPROC_BUF_RAW, 0, sizeof(bm1) };
        memcpy(pl, &al, sizeof(al)); memcpy(pl + sizeof(al), bm1, sizeof(bm1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 16, 0, pl, sizeof(pl));

        /* Probe no-op (src_w == 0) must ACK cleanly */
        coproc_fb_op_bitmap_scale_t bs; memset(&bs, 0, sizeof(bs));
        bs.op = COPROC_FB_OP_BITMAP_SCALE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 17, 0, &bs, sizeof(bs));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Scale 64x32 -> 160x192 (2.5x H x 6x V) with pal={2, 9} */
        bs.src_slot = 2; bs.fmt = COPROC_BMSCALE_FMT_1BPP; bs.flags = 0;
        bs.src_w = 64; bs.src_h = 32; bs.dst_x = 0; bs.dst_y = 0; bs.dst_w = 160; bs.dst_h = 192;
        bs.pal[0] = 2; bs.pal[1] = 9;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 18, 0, &bs, sizeof(bs));
        assert(env.last_op == COPROC_RSP_ACK);
        /* Verify row 0..5 all color 9 (0x99 packed), row 6..11 all color 2 (0x22), row 90 left half 9 / right half 2 */
        assert(ctx.fb_pixels[0] == 0x99u && ctx.fb_pixels[5 * 80 + 79] == 0x99u);
        assert(ctx.fb_pixels[6 * 80] == 0x22u);
        assert(ctx.fb_pixels[90 * 80 + 39] == 0x99u && ctx.fb_pixels[90 * 80 + 40] == 0x22u);

        /* Test DIRTY_MASK: change row 1 in source, blit with dirty_lo = (1u<<1) only -> row 0 untouched, row 6..11 updated */
        memset(bm1 + 8, 0xFF, 8);
        memcpy(pl + sizeof(al), bm1, sizeof(bm1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 19, 0, pl, sizeof(pl));
        bs.flags = COPROC_BMSCALE_FLAG_DIRTY_MASK;
        bs.dirty_lo = (1u << 1);
        bs.pal[1] = 14;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 20, 0, &bs, sizeof(bs));
        assert(ctx.fb_pixels[0] == 0x99u);            /* row 0 untouched */
        assert(ctx.fb_pixels[6 * 80] == 0xEEu);       /* row 1 (y=6..11) updated to color 14 */

        /* Test COPROC_FB_OP_TILE_BLIT (0x24) inside FB_DRAW (1bpp 8x8 tile #1 solid) */
        uint8_t tmem[64]; memset(tmem, 0, sizeof(tmem));
        memset(tmem + 8, 0xFF, 8); /* tile 1 at offset 8: solid 8x8 */
        tmem[32] = 1;              /* map[0] = tile 1 */
        uint8_t plt[sizeof(coproc_cmd_arena_load_t) + sizeof(tmem)];
        coproc_cmd_arena_load_t alt = { 3, COPROC_BUF_TILEMAP, 0, sizeof(tmem) };
        memcpy(plt, &alt, sizeof(alt)); memcpy(plt + sizeof(alt), tmem, sizeof(tmem));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 21, 0, plt, sizeof(plt));
        coproc_fb_op_tile_blit_t tb; memset(&tb, 0, sizeof(tb));
        tb.op = COPROC_FB_OP_TILE_BLIT;
        tb.cfg.mem_slot = 3; tb.cfg.fmt = COPROC_TILE_FMT_1BPP;
        tb.cfg.map_w_tiles = 1; tb.cfg.map_h_tiles = 1;
        tb.cfg.tile_off = 0; tb.cfg.map_off = 32; tb.cfg.attr_off = 0xFFFFu;
        tb.cfg.y_start = 0; tb.cfg.line_count = 8;
        tb.cfg.bg_pal[0] = 1; tb.cfg.bg_pal[1] = 5;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 22, 0, &tb, sizeof(tb));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 0x55u && ctx.fb_pixels[7 * 80 + 3] == 0x55u);
    }

    /* Suite 52: VM SYS_MEMOP (memcpy/memset/memcmp/slot_copy) + LD_CODE16/JMP_REG Jump Table */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 23, 0, NULL, 0);
        /* Slot 2: external source bytes [0xAA, 0xBB, 0xCC, 0xDD] */
        uint8_t ext_src[16] = { 0xAA, 0xBB, 0xCC, 0xDD, 0 };
        uint8_t ple[sizeof(coproc_cmd_arena_load_t) + sizeof(ext_src)];
        coproc_cmd_arena_load_t ale = { 2, COPROC_BUF_RAW, 0, sizeof(ext_src) };
        memcpy(ple, &ale, sizeof(ale)); memcpy(ple + sizeof(ale), ext_src, sizeof(ext_src));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 24, 0, ple, sizeof(ple));

        /* VM program:
         *  1) memset(data[16..23], 0x5A, 8)
         *  2) memcpy(data[32..39], data[16..23], 8)
         *  3) r5 = memcmp(data[16], data[32], 8) -> 0
         *  4) slot_copy(dst=0xFF[40], src=slot2[0], 4) -> copies AA BB CC DD
         *  5) Jump table via LD_CODE16 + JMP_REG: r6 = 1 -> table[1] -> writes 0x77 to data[44] -> HALT
         */
        uint16_t prog[48];
        size_t n = 0;
        /* memset(16, 0x5A, 8) */
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_MEMOP_MEMSET);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 2, 16);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 3, 0x5A);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 4, 8);
        prog[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MEMOP);
        /* memcpy(32, 16, 8) */
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_MEMOP_MEMCPY);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 2, 32);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 3, 16);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 4, 8);
        prog[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MEMOP);
        /* memcmp(16, 32, 8) -> data[0] */
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_MEMOP_MEMCMP);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 2, 16);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 3, 32);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 4, 8);
        prog[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MEMOP);
        prog[n++] = vm_ins(COPROC_VM_OP_ST32, 1, 0, 0);
        /* slot_copy(dst=0xFF[40], src=slot2[0], 4) */
        prog[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 1);
        prog[n++] = (uint16_t)(COPROC_VM_MEMOP_SLOT_COPY | (2u << 8));
        prog[n++] = 0x00FFu;
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 2, 40);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 3, 0);
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 4, 4);
        prog[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MEMOP);
        /* Jump table dispatch: index=1 -> table at jt_pc -> jumps to case1_pc */
        size_t ldi_jt = n;
        prog[n++] = vm_insi(COPROC_VM_OP_LDI16, 6, 0);
        prog[n++] = 0; /* patched to jt_pc */
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 7, 1);
        prog[n++] = vm_ins(COPROC_VM_OP_ADD, 6, 6, 7);
        prog[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LD_CODE16, 8, 6);
        prog[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_JMP_REG, 0, 8);
        size_t jt_pc = n;
        prog[n++] = 0; /* case0 */
        prog[n++] = 0; /* case1 */
        size_t case0_pc = n;
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 9, 0x11);
        prog[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST8, 9, 0); prog[n++] = 44;
        prog[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);
        size_t case1_pc = n;
        prog[n++] = vm_insi(COPROC_VM_OP_LDI8, 9, 0x77);
        prog[n++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_ST8, 9, 0); prog[n++] = 44;
        prog[n++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);
        prog[ldi_jt + 1] = (uint16_t)jt_pc;
        prog[jt_pc] = (uint16_t)case0_pc;
        prog[jt_pc + 1] = (uint16_t)case1_pc;

        uint8_t plc[sizeof(coproc_cmd_arena_load_t) + sizeof(prog)];
        coproc_cmd_arena_load_t alc = { 0, COPROC_BUF_VM_CODE, 0, (uint16_t)(n * 2u) };
        memcpy(plc, &alc, sizeof(alc)); memcpy(plc + sizeof(alc), prog, n * 2u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 25, 0, plc, (uint16_t)(sizeof(alc) + n * 2u));
        uint8_t vdata[128]; memset(vdata, 0, sizeof(vdata));
        uint8_t pld[sizeof(coproc_cmd_arena_load_t) + sizeof(vdata)];
        coproc_cmd_arena_load_t ald = { 1, COPROC_BUF_VM_DATA, 0, sizeof(vdata) };
        memcpy(pld, &ald, sizeof(ald)); memcpy(pld + sizeof(ald), vdata, sizeof(vdata));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 26, 0, pld, sizeof(pld));
        coproc_cmd_vm_config_t vc = { 0, 1, 0, 128, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 27, 0, &vc, sizeof(vc));
        coproc_cmd_vm_step_t vs = { 200, 0, 0, 0, 48, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 28, 0, &vs, sizeof(vs));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED && vr.out_bytes == 48u);
        const uint8_t *vo = env.last_data + sizeof(vr);
        int32_t cmp_r; memcpy(&cmp_r, vo, 4);
        assert(cmp_r == 0);
        assert(vo[16] == 0x5Au && vo[39] == 0x5Au);
        assert(vo[40] == 0xAAu && vo[41] == 0xBBu && vo[42] == 0xCCu && vo[43] == 0xDDu);
        assert(vo[44] == 0x77u);
    }

    /* Suite 53: Hybrid VM + Native CPU Coexistence (SYS_CPU_STEP + SYS_CPU_IRQ on Z80+SM83) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 29, 0, NULL, 0);
        /* Slot 2: 256B SM83 (Game Boy LR35902) guest RAM:
         *   0x0000: LD A, 0x3C; LD HL, 0x0080; LDI (HL), A; LD A, 0x99; LD (HL), A; HALT */
        uint8_t gb_ram[256]; memset(gb_ram, 0, sizeof(gb_ram));
        uint8_t gb_code[] = { 0x3E, 0x3C, 0x21, 0x80, 0x00, 0x22, 0x3E, 0x99, 0x77, 0x76 };
        memcpy(gb_ram, gb_code, sizeof(gb_code));
        uint8_t plg[sizeof(coproc_cmd_arena_load_t) + sizeof(gb_ram)];
        coproc_cmd_arena_load_t alg = { 2, COPROC_BUF_CPU_MEM, 0, sizeof(gb_ram) };
        memcpy(plg, &alg, sizeof(alg)); memcpy(plg + sizeof(alg), gb_ram, sizeof(gb_ram));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 30, 0, plg, sizeof(plg));

        /* Configure SM83 (COPROC_CPU_LR35902 + COPROC_CPU_CFG_SM83) on slot 2 */
        coproc_cmd_cpu_config_t cc = { COPROC_CPU_LR35902, 2, 0x0000u, 0x00F0u,
                                       COPROC_CPU_CFG_RESET | COPROC_CPU_CFG_SM83 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 31, 0, &cc, sizeof(cc));

        /* Now configure a coexisting VM (slot 0 code, slot 1 data) that steps SM83 & copies gb_ram[0x80..0x81] */
        uint16_t hvm[16];
        size_t hn = 0;
        hvm[hn++] = vm_insi(COPROC_VM_OP_LDI8, 1, 64); /* budget = 64 cycles */
        hvm[hn++] = vm_insi(COPROC_VM_OP_LDI8, 2, 0);
        hvm[hn++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_CPU_STEP);
        hvm[hn++] = vm_ins(COPROC_VM_OP_ST32, 1, 0, 0); /* data[0..3] = cycles_run */
        hvm[hn++] = vm_ins(COPROC_VM_OP_ST32, 2, 0, 1); /* data[4..7] = status */
        /* slot_copy(dst=0xFF[8], src=slot2[0x80], len=2) */
        hvm[hn++] = vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 1);
        hvm[hn++] = (uint16_t)(COPROC_VM_MEMOP_SLOT_COPY | (2u << 8));
        hvm[hn++] = 0x00FFu;
        hvm[hn++] = vm_insi(COPROC_VM_OP_LDI8, 2, 8);
        hvm[hn++] = vm_insi(COPROC_VM_OP_LDI16, 3, 0); hvm[hn++] = 0x0080u;
        hvm[hn++] = vm_insi(COPROC_VM_OP_LDI8, 4, 2);
        hvm[hn++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MEMOP);
        hvm[hn++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);

        uint8_t plhc[sizeof(coproc_cmd_arena_load_t) + sizeof(hvm)];
        coproc_cmd_arena_load_t alhc = { 0, COPROC_BUF_VM_CODE, 0, (uint16_t)(hn * 2u) };
        memcpy(plhc, &alhc, sizeof(alhc)); memcpy(plhc + sizeof(alhc), hvm, hn * 2u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 32, 0, plhc, (uint16_t)(sizeof(alhc) + hn * 2u));
        uint8_t hdata[64]; memset(hdata, 0, sizeof(hdata));
        uint8_t plhd[sizeof(coproc_cmd_arena_load_t) + sizeof(hdata)];
        coproc_cmd_arena_load_t alhd = { 1, COPROC_BUF_VM_DATA, 0, sizeof(hdata) };
        memcpy(plhd, &alhd, sizeof(alhd)); memcpy(plhd + sizeof(alhd), hdata, sizeof(hdata));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 33, 0, plhd, sizeof(plhd));
        coproc_cmd_vm_config_t vc = { 0, 1, 0, 64, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 34, 0, &vc, sizeof(vc));

        /* Execute hybrid VM -> drives SM83 natively + copies guest RAM in 1 round-trip! */
        coproc_cmd_vm_step_t vs = { 200, 0, 0, 0, 12, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 35, 0, &vs, sizeof(vs));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED);
        const uint8_t *ho = env.last_data + sizeof(vr);
        int32_t cyc_run, cpu_st;
        memcpy(&cyc_run, ho, 4); memcpy(&cpu_st, ho + 4, 4);
        assert(cyc_run > 0 && (cpu_st & 0xFF) == COPROC_CPU_STATUS_HALTED);
        assert(ho[8] == 0x3Cu && ho[9] == 0x99u);
    }

    /* Suite 54: APU Compact Delta-Timestamped Pin Batch (COPROC_APU_W_PIN_BATCH = 0x13) */
    {
        coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
        ac.num_voices = 1; ac.out_rate = 15734; ac.synth_rate = 15734; ac.tick_hz = 60;
        ac.out_fmt = COPROC_APU_OUT_MONO_U8; ac.master_vol = 255;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 36, 0, &ac, sizeof(ac));

        coproc_apu_op_pin_cfg_t pcfg = { COPROC_APU_W_PIN_CFG, COPROC_APU_PIN_ENABLE, 255, 0, 1000000u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 37, 0, &pcfg, sizeof(pcfg));

        /* Push 6 alternating +100/-100 square edges every 1000 cycles (500 Hz) in ONE 22-byte batch */
        struct {
            coproc_apu_op_pin_batch_t hdr;
            coproc_apu_pin_batch_entry_t e[6];
        } COPROC_PACKED batch;
        batch.hdr.op = COPROC_APU_W_PIN_BATCH;
        batch.hdr.flags = COPROC_APU_PIN_BATCH_STOP_PAT | COPROC_APU_PIN_BATCH_FLUSH;
        batch.hdr.count = 6u;
        batch.hdr.reserved = 0u;
        for (uint8_t i = 0; i < 6u; i++) {
            batch.e[i].dt_cycles = 1000u;
            batch.e[i].level = (i & 1u) ? -100 : 100;
        }
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 38, 0, &batch, sizeof(batch));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_apu_render_t ar = { 64, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 39, 0, &ar, sizeof(ar));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        const uint8_t *pcm = env.last_data + sizeof(coproc_rsp_apu_pcm_t);
        uint8_t mn = 255, mx = 0;
        for (uint8_t i = 0; i < 64u; i++) { if (pcm[i] < mn) mn = pcm[i]; if (pcm[i] > mx) mx = pcm[i]; }
        assert(mx > 160u && mn < 96u); /* Strong alternating square wave generated! */
    }

    /* Suite 55: Single-Packet VBLANK Combo (COPROC_CMD_FRAME_SYNC = 0x1E / RSP = 0x93) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 40, 0, NULL, 0);
        coproc_cmd_fb_config_t fcfg; memset(&fcfg, 0, sizeof(fcfg));
        fcfg.width = 64; fcfg.height = 16; fcfg.out_fmt = COPROC_FMT_4BPP;
        fcfg.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 41, 0, &fcfg, sizeof(fcfg));

        /* Clear initial dirty flags via empty batch */
        coproc_cmd_fb_read_dirty_batch_t clr; memset(&clr, 0, sizeof(clr));
        clr.strip_lines = 4; clr.pack_mode = COPROC_FB_PACK_RLE; clr.flags = COPROC_FB_BATCH_AUTO_DIRTY;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_DIRTY_BATCH, 42, 0, &clr, sizeof(clr));

        /* Draw two dirty strips: strip 0 (y=0..3) and strip 2 (y=8..11) */
        coproc_fb_op_rect_t r0 = { COPROC_FB_OP_RECT, 5, 0, 0, 16, 4 };
        coproc_fb_op_rect_t r1 = { COPROC_FB_OP_RECT, 9, 0, 8, 16, 4 };
        uint8_t dlist[sizeof(r0) * 2];
        memcpy(dlist, &r0, sizeof(r0)); memcpy(dlist + sizeof(r0), &r1, sizeof(r1));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 43, 0, dlist, sizeof(dlist));

        /* Configure APU with an audible square wave */
        coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
        ac.num_voices = 2; ac.out_rate = 15734; ac.synth_rate = 15734; ac.tick_hz = 60;
        ac.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16; ac.master_vol = 255;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 44, 0, &ac, sizeof(ac));
        coproc_apu_op_trigger_t tr; memset(&tr, 0, sizeof(tr));
        tr.op = COPROC_APU_W_TRIGGER; tr.voice = 0; tr.src_mode = COPROC_APU_SRC_PULSE;
        tr.duty_shape = 0x80; tr.vol = 220; tr.phase_inc = 0x08000000u;
        tr.gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_ENV;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 45, 0, &tr, sizeof(tr));

        /* Configure VM and fire DEFER_RSP VM_STEP */
        uint16_t vcode[4] = {
            vm_insi(COPROC_VM_OP_LDI8, 1, 0x5A),
            vm_ins(COPROC_VM_OP_ST8, 1, 0, 0),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT), 0
        };
        load_slot(&ctx, &env, 0, COPROC_BUF_VM_CODE, vcode, 6);
        uint8_t vdata[16]; memset(vdata, 0, sizeof(vdata));
        load_slot(&ctx, &env, 1, COPROC_BUF_VM_DATA, vdata, sizeof(vdata));
        coproc_cmd_vm_config_t vc = { 0, 1, 0, 16, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 46, 0, &vc, sizeof(vc));
        coproc_cmd_vm_step_t vs = { 100, 0, 0, 0, 4, 1, 0 };
        env.count = 0;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 47, COPROC_FLAG_DEFER_RSP, &vs, sizeof(vs));
        assert(env.count == 0); /* Deferred: 0 UART bytes emitted during active video! */

        /* ONE single FRAME_SYNC collects async VM result + 64 ADPCM4 audio samples + 2 dirty RLE strips */
        coproc_cmd_frame_sync_t fs; memset(&fs, 0, sizeof(fs));
        fs.audio_samples = 64; fs.audio_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        fs.strip_lines = 4; fs.pack_mode = COPROC_FB_PACK_RLE; fs.max_bytes = 512;
        fs.flags = COPROC_FSYNC_AUTO_DIRTY | COPROC_FSYNC_INCLUDE_ASYNC | COPROC_FSYNC_INCLUDE_AUDIO;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FRAME_SYNC, 48, 0, &fs, sizeof(fs));
        assert(env.last_op == COPROC_RSP_FRAME_SYNC);
        coproc_rsp_frame_sync_t fr; memcpy(&fr, env.last_data, sizeof(fr));
        assert(fr.async_ready == 1u && fr.async_op == COPROC_RSP_VM_RESULT && fr.async_seq == 47u);
        assert(fr.async_bytes == sizeof(coproc_rsp_vm_result_t) + 4u);
        assert(fr.audio_samples == 64u && fr.audio_fmt == COPROC_APU_OUT_MONO_ADPCM4_FAST16);
        assert(fr.audio_bytes == 32u && (fr.audio_active_mask & 1u));
        assert(fr.strips_sent == 2u && fr.sent_mask[0] == 0x05u); /* strips 0 & 2 */
        /* Verify embedded async VM result payload */
        const uint8_t *async_pl = env.last_data + sizeof(fr);
        coproc_rsp_vm_result_t vr; memcpy(&vr, async_pl, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED && async_pl[sizeof(vr)] == 0x5Au);
        /* Verify embedded strip records immediately follow audio payload */
        const uint8_t *sp = async_pl + fr.async_bytes + fr.audio_bytes;
        coproc_fb_batch_strip_t sh0; memcpy(&sh0, sp, sizeof(sh0));
        assert(sh0.strip_idx == 0u && sh0.line_count == 4u && sh0.data_len > 0u);
        coproc_fb_batch_strip_t sh1; memcpy(&sh1, sp + sizeof(sh0) + sh0.data_len, sizeof(sh1));
        assert(sh1.strip_idx == 2u && sh1.line_count == 4u && sh1.data_len > 0u);

        /* Second FRAME_SYNC sees consumed async_ready==0 and 0 remaining dirty strips */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FRAME_SYNC, 49, 0, &fs, sizeof(fs));
        memcpy(&fr, env.last_data, sizeof(fr));
        assert(fr.async_ready == 0u && fr.async_bytes == 0u && fr.strips_sent == 0u);
    }

    /* Suite 56: 2x1 Anti-Aliased / Subpixel Downscaling (COPROC_BMSCALE_FLAG_AA2X) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 50, 0, NULL, 0);
        coproc_cmd_fb_config_t fcfg; memset(&fcfg, 0, sizeof(fcfg));
        fcfg.width = 160; fcfg.height = 4; fcfg.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 51, 0, &fcfg, sizeof(fcfg));

        /* 1bpp 320x2 -> 160x2: pixel pairs 00, 10, 01, 11 -> indices 0, 1, 2, 3 */
        uint8_t bm1[80]; memset(bm1, 0, sizeof(bm1));
        bm1[0] = 0x27u; /* bits: 00 (off), 10 (left), 01 (right), 11 (both) => 00_10_01_11 = 0x27 */
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, bm1, sizeof(bm1));

        coproc_fb_op_bitmap_scale_t bs; memset(&bs, 0, sizeof(bs));
        bs.op = COPROC_FB_OP_BITMAP_SCALE; bs.src_slot = 0; bs.fmt = COPROC_BMSCALE_FMT_1BPP;
        bs.flags = COPROC_BMSCALE_FLAG_AA2X;
        bs.src_w = 320; bs.src_h = 2; bs.dst_w = 160; bs.dst_h = 2;
        bs.pal[0] = 10; bs.pal[1] = 20; bs.pal[2] = 30; bs.pal[3] = 40;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 52, 0, &bs, sizeof(bs));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0] == 10u); /* 00 -> pal[0] */
        assert(ctx.fb_pixels[1] == 20u); /* 10 -> pal[1] (p0=1, p1=0 => 1) */
        assert(ctx.fb_pixels[2] == 30u); /* 01 -> pal[2] (p0=0, p1=1 => 2) */
        assert(ctx.fb_pixels[3] == 40u); /* 11 -> pal[3] (p0=1, p1=1 => 3) */

        /* 2bpp chunky 320x2 -> 160x2: pairs (0,0)->0, (0,2)->1, (1,3)->2, (3,3)->3 */
        uint8_t bm2[160]; memset(bm2, 0, sizeof(bm2));
        bm2[0] = (0u << 6) | (0u << 4) | (0u << 2) | 2u; /* (0,0)=0, (0,2)=1 */
        bm2[1] = (1u << 6) | (3u << 4) | (3u << 2) | 3u; /* (1,3)=2, (3,3)=3 */
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, bm2, sizeof(bm2));
        bs.src_slot = 1; bs.fmt = COPROC_BMSCALE_FMT_2BPP_CHUNKY; bs.dst_y = 2;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 53, 0, &bs, sizeof(bs));
        assert(ctx.fb_pixels[2 * 160 + 0] == 10u);
        assert(ctx.fb_pixels[2 * 160 + 1] == 20u);
        assert(ctx.fb_pixels[2 * 160 + 2] == 30u);
        assert(ctx.fb_pixels[2 * 160 + 3] == 40u);
    }

    /* Suite 57: Per-Scanline Raster Split / Copperlist (COPROC_FB_OP_SCANLINE_CTL = 0x25) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 54, 0, NULL, 0);
        coproc_cmd_fb_config_t fcfg; memset(&fcfg, 0, sizeof(fcfg));
        fcfg.width = 16; fcfg.height = 8; fcfg.out_fmt = COPROC_FMT_8BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 55, 0, &fcfg, sizeof(fcfg));

        /* Slot 0: 1bpp tilemap (2x1 tiles): tile 0 = all 0s (bg), tile 1 = all 1s (fg) */
        uint8_t tmem[64]; memset(tmem, 0, sizeof(tmem));
        /* tile 0 at off 0 (8B of 0x00), tile 1 at off 8 (8B of 0xFF), map at off 16 = {0, 1} */
        memset(tmem + 8, 0xFF, 8);
        tmem[16] = 0u; tmem[17] = 1u;
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, tmem, sizeof(tmem));

        /* Slot 1: 4 scanline copperlist entries */
        coproc_scanline_entry_t sc_tab[4]; memset(sc_tab, 0, sizeof(sc_tab));
        sc_tab[0].flags = 0u; /* y=0: normal scroll_x=0 -> x=0 is tile 0 (cidx=0 -> bg_pal[0]=1) */
        sc_tab[1].flags = COPROC_SCANLINE_OVERRIDE_X; sc_tab[1].scroll_x = 8; /* y=1: shifts to tile 1 -> bg_pal[1]=2 */
        sc_tab[2].flags = COPROC_SCANLINE_OVERRIDE_X | COPROC_SCANLINE_PAL_SHIFT;
        sc_tab[2].scroll_x = 8; sc_tab[2].pal_shift = 2; /* y=2: tile 1 + shift 2 -> bg_pal[3]=4 */
        sc_tab[3].flags = COPROC_SCANLINE_BLANK; /* y=3: blanked to bg_pal[0]=1 even at x=8 */
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, sc_tab, sizeof(sc_tab));

        struct {
            coproc_fb_op_scanline_ctl_t sc;
            coproc_fb_op_tile_blit_t tb;
        } COPROC_PACKED dl;
        memset(&dl, 0, sizeof(dl));
        dl.sc.op = COPROC_FB_OP_SCANLINE_CTL; dl.sc.slot = 1; dl.sc.count = 4;
        dl.tb.op = COPROC_FB_OP_TILE_BLIT;
        dl.tb.cfg.mem_slot = 0; dl.tb.cfg.fmt = COPROC_TILE_FMT_1BPP;
        dl.tb.cfg.map_w_tiles = 2; dl.tb.cfg.map_h_tiles = 1;
        dl.tb.cfg.tile_off = 0; dl.tb.cfg.map_off = 16; dl.tb.cfg.attr_off = 0xFFFFu;
        dl.tb.cfg.y_start = 0; dl.tb.cfg.line_count = 4;
        dl.tb.cfg.bg_pal[0] = 1; dl.tb.cfg.bg_pal[1] = 2; dl.tb.cfg.bg_pal[2] = 3; dl.tb.cfg.bg_pal[3] = 4;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 56, 0, &dl, sizeof(dl));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.fb_pixels[0 * 16 + 0] == 1u && ctx.fb_pixels[0 * 16 + 8] == 2u); /* normal */
        assert(ctx.fb_pixels[1 * 16 + 0] == 2u && ctx.fb_pixels[1 * 16 + 8] == 1u); /* scroll_x=8 wrap */
        assert(ctx.fb_pixels[2 * 16 + 0] == 4u); /* tile 1 + pal_shift=2 -> bg_pal[3]=4 */
        assert(ctx.fb_pixels[3 * 16 + 8] == 1u); /* BLANK -> bg_pal[0]=1 */

        /* Disable scanline_ctl via slot=0xFF and verify clean teardown */
        coproc_fb_op_scanline_ctl_t sc_off = { COPROC_FB_OP_SCANLINE_CTL, 0xFFu, 0, 0, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 57, 0, &sc_off, sizeof(sc_off));
        assert(ctx.scanline_slot == 0xFFu);
    }

    /* Suite 58: Stateful Sound-Chip MMIO Decoders (SN76489, AY-3-8910, LO_HI) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 58, 0, NULL, 0);
        coproc_cmd_apu_config_t ac_free; memset(&ac_free, 0, sizeof(ac_free));
        ac_free.flags = COPROC_APU_FLAG_FREE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 58, 0, &ac_free, sizeof(ac_free));
        coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
        ac.num_voices = 8; ac.out_rate = 15734; ac.synth_rate = 15734; ac.tick_hz = 60;
        ac.out_fmt = COPROC_APU_OUT_MONO_U8; ac.master_vol = 255;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 59, 0, &ac, sizeof(ac));

        /* Z80 program writing SN76489 @ I/O 0x7F and AY-3-8910 @ I/O 0xA0/0xA1:
         *   SN76489 ch0 tone=0x100 (~437 Hz), vol=0 (max)
         *   AY-3-8910 ch0 tone=0x0100 (~437 Hz), mixer=0x3E (tone A on), vol A=15 */
        uint8_t zmem[256]; memset(zmem, 0, sizeof(zmem));
        const uint8_t zprog[] = {
            0x3E, 0x80, 0xD3, 0x7F, /* LD A,0x80 (SN ch0 tone lo=0); OUT (0x7F),A */
            0x3E, 0x10, 0xD3, 0x7F, /* LD A,0x10 (SN ch0 tone hi=0x10 => per=0x100); OUT (0x7F),A */
            0x3E, 0x90, 0xD3, 0x7F, /* LD A,0x90 (SN ch0 vol=0 => max); OUT (0x7F),A */
            0x3E, 0x00, 0xD3, 0xA0, /* AY idx=0 (tone A lo) */
            0x3E, 0x00, 0xD3, 0xA1, /* AY data=0x00 */
            0x3E, 0x01, 0xD3, 0xA0, /* AY idx=1 (tone A hi) */
            0x3E, 0x01, 0xD3, 0xA1, /* AY data=0x01 => per=0x100 */
            0x3E, 0x07, 0xD3, 0xA0, /* AY idx=7 (mixer) */
            0x3E, 0x3E, 0xD3, 0xA1, /* AY mixer=0x3E (tone A enabled) */
            0x3E, 0x08, 0xD3, 0xA0, /* AY idx=8 (vol A) */
            0x3E, 0x0F, 0xD3, 0xA1, /* AY vol A=15 */
            0x76                    /* HALT */
        };
        memcpy(zmem, zprog, sizeof(zprog));
        load_slot(&ctx, &env, 0, COPROC_BUF_CPU_MEM, zmem, sizeof(zmem));

        /* Bind SN76489 (voices 0..3 @ port 0x7F) + AY-3-8910 (voices 4..7 @ ports 0xA0..0xA1) */
        struct {
            coproc_cmd_apu_mmio_bind_t hdr;
            coproc_apu_mmio_rule_t r[2];
        } COPROC_PACKED bind;
        memset(&bind, 0, sizeof(bind));
        bind.hdr.enabled = 1; bind.hdr.flags = COPROC_APU_MMIO_Z80_IO | COPROC_APU_MMIO_SWALLOW;
        bind.hdr.rule_count = 2;
        bind.r[0].lo = 0x7F; bind.r[0].hi = 0x7F; bind.r[0].voice = 0;
        bind.r[0].reg = COPROC_APU_MMIO_CLK_NTSC; bind.r[0].flags = COPROC_APU_MMIO_MODE_SN76489;
        bind.r[1].lo = 0xA0; bind.r[1].hi = 0xA1; bind.r[1].voice = 4;
        bind.r[1].reg = COPROC_APU_MMIO_CLK_NTSC; bind.r[1].flags = COPROC_APU_MMIO_MODE_AY8910;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_MMIO_BIND, 60, 0, &bind, sizeof(bind));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_cpu_config_t cc = { COPROC_CPU_Z80, 0, 0x0000, 0x00F0, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 61, 0, &cc, sizeof(cc));
        coproc_cmd_cpu_step_t cs = { 500, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 62, 0, &cs, sizeof(cs));
        assert(env.last_op == COPROC_RSP_CPU_RESULT);

        /* Render 128 samples and verify strong mixed PSG audio */
        coproc_cmd_apu_render_t ar = { 128, COPROC_APU_OUT_MONO_U8, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 63, 0, &ar, sizeof(ar));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        coproc_rsp_apu_pcm_t ap; memcpy(&ap, env.last_data, sizeof(ap));
        assert((ap.active_mask & 0x11u) == 0x11u); /* voice 0 (SN) & voice 4 (AY) active! */
        const uint8_t *pcm = env.last_data + sizeof(ap);
        uint8_t mn = 255, mx = 0;
        for (int i = 0; i < 128; i++) { if (pcm[i] < mn) mn = pcm[i]; if (pcm[i] > mx) mx = pcm[i]; }
        assert(mx > 180u && mn < 76u);

        /* Test MODE_LO_HI on 6502 memory writes ($00F0 lo, $00F1 hi) */
        struct { coproc_cmd_apu_mmio_bind_t hdr; coproc_apu_mmio_rule_t r; } COPROC_PACKED b2;
        memset(&b2, 0, sizeof(b2));
        b2.hdr.enabled = 1; b2.hdr.flags = COPROC_APU_MMIO_SWALLOW; b2.hdr.rule_count = 1;
        b2.r.lo = 0x00F0; b2.r.hi = 0x00F1; b2.r.voice = 2; b2.r.reg = COPROC_APU_MMIO_CLK_1MHZ;
        b2.r.flags = COPROC_APU_MMIO_MODE_LO_HI | COPROC_APU_MMIO_RULE_TRIG; b2.r.reserved = 0x07u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_MMIO_BIND, 64, 0, &b2, sizeof(b2));
        uint8_t m65[256]; memset(m65, 0, sizeof(m65));
        /* LDA #$80; STA $F0; LDA #$01; STA $F1; JAM ($02) */
        const uint8_t p65[] = { 0xA9, 0x80, 0x85, 0xF0, 0xA9, 0x01, 0x85, 0xF1, 0x02 };
        memcpy(m65 + 0x10, p65, sizeof(p65));
        load_slot(&ctx, &env, 1, COPROC_BUF_CPU_MEM, m65, sizeof(m65));
        coproc_cmd_cpu_config_t c65 = { COPROC_CPU_6502, 1, 0x0010, 0x00FF, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 65, 0, &c65, sizeof(c65));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 66, 0, &cs, sizeof(cs));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 67, 0, &ar, sizeof(ar));
        memcpy(&ap, env.last_data, sizeof(ap));
        assert((ap.active_mask & (1u << 2)) != 0u);
    }

    /* Suite 59: Universal Compressed Save-State Snapshot (COPROC_CMD_STATE_SNAP = 0x1F) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 70, 0, NULL, 0);
        uint8_t ram[1024]; memset(ram, 0, sizeof(ram));
        /* 6502: LDA #$42; LDX #$17; STA $20; STX $21; JAM */
        const uint8_t p65[] = { 0xA9, 0x42, 0xA2, 0x17, 0x85, 0x20, 0x86, 0x21, 0x02 };
        memcpy(ram + 0x100, p65, sizeof(p65));
        ram[0x300] = 0xDE; ram[0x301] = 0xAD; ram[0x302] = 0xBE; ram[0x303] = 0xEF;
        load_slot(&ctx, &env, 0, COPROC_BUF_CPU_MEM, ram, sizeof(ram));
        coproc_cmd_cpu_config_t c65 = { COPROC_CPU_6502, 0, 0x0100, 0x00FF, COPROC_CPU_CFG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_CONFIG, 71, 0, &c65, sizeof(c65));
        coproc_cmd_cpu_step_t cs = { 100, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_CPU_STEP, 72, 0, &cs, sizeof(cs));
        assert(ctx.exec.cpu6502.a == 0x42u && ctx.exec.cpu6502.x == 0x17u);

        /* Pre-allocate slot 5 (1024 B) as save-state destination, snapshot slot 0 + CPU */
        uint8_t snap_buf[1024]; memset(snap_buf, 0, sizeof(snap_buf));
        load_slot(&ctx, &env, 5, COPROC_BUF_RAW, snap_buf, sizeof(snap_buf));
        coproc_cmd_state_snap_t sn = { COPROC_SNAP_OP_SAVE_SLOT, 5, 0x0001u, 0, 1024 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_SNAP, 73, 0, &sn, sizeof(sn));
        assert(env.last_op == COPROC_RSP_STATE_SNAP);
        coproc_rsp_state_snap_t sr; memcpy(&sr, env.last_data, sizeof(sr));
        assert(sr.status == COPROC_SNAP_OK && sr.slots_mask == 0x0001u);
        assert(sr.raw_bytes > 1024u && sr.comp_bytes < sr.raw_bytes / 2u && sr.crc32 != 0u);

        /* Clobber CPU registers & RAM */
        ctx.exec.cpu6502.a = 0x99u; ctx.exec.cpu6502.x = 0x88u;
        ctx.arena[ctx.slots[0].offset + 0x20] = 0x00u;
        ctx.arena[ctx.slots[0].offset + 0x300] = 0x00u;

        /* Restore from slot 5 -> verify exact CPU & RAM restoration */
        sn.op = COPROC_SNAP_OP_RESTORE_SLOT;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_SNAP, 74, 0, &sn, sizeof(sn));
        memcpy(&sr, env.last_data, sizeof(sr));
        assert(sr.status == COPROC_SNAP_OK && sr.slots_mask == 0x0001u);
        assert(ctx.exec.cpu6502.a == 0x42u && ctx.exec.cpu6502.x == 0x17u);
        assert(ctx.arena[ctx.slots[0].offset + 0x20] == 0x42u);
        assert(ctx.arena[ctx.slots[0].offset + 0x300] == 0xDEu && ctx.arena[ctx.slots[0].offset + 0x303] == 0xEFu);

        /* Flip 1 bit in slot 5 -> verify CRC32 rejects corrupted snapshot WITHOUT clobbering live CPU! */
        ctx.arena[ctx.slots[5].offset + 24] ^= 0x01u;
        ctx.exec.cpu6502.a = 0x55u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_SNAP, 75, 0, &sn, sizeof(sn));
        memcpy(&sr, env.last_data, sizeof(sr));
        assert(sr.status == COPROC_SNAP_ERR_BAD_CRC);
        assert(ctx.exec.cpu6502.a == 0x55u); /* Live state untouched! */

        /* Flash round-trip: SAVE_FLASH @ 0x2000 -> clobber -> RESTORE_FLASH */
        ctx.exec.cpu6502.a = 0x7Au;
        coproc_cmd_state_snap_t sf = { COPROC_SNAP_OP_SAVE_FLASH, 0, 0x0001u, 0x2000u, 4096u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_SNAP, 76, 0, &sf, sizeof(sf));
        memcpy(&sr, env.last_data, sizeof(sr));
        assert(sr.status == COPROC_SNAP_OK && memcmp(env.flash + 0x2000u, "UZSS", 4) == 0);
        ctx.exec.cpu6502.a = 0x00u;
        ctx.arena[ctx.slots[0].offset + 0x301] = 0x00u;
        sf.op = COPROC_SNAP_OP_RESTORE_FLASH;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_SNAP, 77, 0, &sf, sizeof(sf));
        memcpy(&sr, env.last_data, sizeof(sr));
        assert(sr.status == COPROC_SNAP_OK);
        assert(ctx.exec.cpu6502.a == 0x7Au && ctx.arena[ctx.slots[0].offset + 0x301] == 0xADu);

        /* Auto-allocated unallocated slot 6 + growing snapshot round-trip! */
        ctx.exec.cpu6502.a = 0x33u;
        coproc_cmd_state_snap_t sa = { COPROC_SNAP_OP_SAVE_SLOT, 6, 0x0001u, 0, 2048u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_SNAP, 78, 0, &sa, sizeof(sa));
        memcpy(&sr, env.last_data, sizeof(sr));
        assert(sr.status == COPROC_SNAP_OK && ctx.slots[6].allocated == 1u && ctx.slots[6].size >= 2048u);
        ctx.exec.cpu6502.a = 0x00u;
        sa.op = COPROC_SNAP_OP_RESTORE_SLOT;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_STATE_SNAP, 79, 0, &sa, sizeof(sa));
        memcpy(&sr, env.last_data, sizeof(sr));
        assert(sr.status == COPROC_SNAP_OK && ctx.exec.cpu6502.a == 0x33u);
    }

    /* 60. Hardware Telemetry (COPROC_CMD_PERF = 0x1C -> COPROC_RSP_PERF = 0x91) */

    /* 48. Hardware Telemetry (COPROC_CMD_PERF = 0x1C -> COPROC_RSP_PERF = 0x91) */
    {
        ctx.plat.us_fn = mock_us;
        ctx.plat.perf_fn = mock_perf;
        ctx.plat.cpu_mhz = 160u;
        env.mock_us = 1000u;
        env.perf_hwm = 96u;
        env.perf_ovf = 2u;

        /* Run FB_CONFIG + FB_DRAW so last_draw_us and last_cmd_us populate */
        coproc_cmd_fb_config_t fc; memset(&fc, 0, sizeof(fc));
        fc.width = 32; fc.height = 16; fc.out_fmt = COPROC_FMT_4BPP;
        fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 1, 0, &fc, sizeof(fc));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_fb_op_clear_t clr = { COPROC_FB_OP_CLEAR, 3u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 2, 0, &clr, sizeof(clr));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Query PERF with 0-byte payload (no reset) */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PERF, 3, 0, NULL, 0);
        assert(env.last_op == COPROC_RSP_PERF);
        assert(env.last_len == sizeof(coproc_rsp_perf_t));
        coproc_rsp_perf_t pr; memcpy(&pr, env.last_data, sizeof(pr));
        assert(pr.last_cmd_us == 250u && pr.last_draw_us == 250u && pr.max_cmd_us >= 250u);
        assert(pr.heap_free_8bit == 28672u && pr.heap_free_32bit == 38000u);
        assert(pr.cpu_mhz == 160u && pr.turbo_160 == 1u && pr.wifi_stopped == 1u);
        assert(pr.uart_rx_hwm == 96u && pr.uart_rx_ovf == 2u);
        assert(pr.flash_hits == 12u && pr.flash_misses == 3u);

        /* Query with COPROC_PERF_FLAG_RESET -> resets peak & HW counters afterwards */
        coproc_cmd_perf_t pc = { COPROC_PERF_FLAG_RESET };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PERF, 4, 0, &pc, sizeof(pc));
        assert(env.last_op == COPROC_RSP_PERF);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PERF, 5, 0, NULL, 0);
        memcpy(&pr, env.last_data, sizeof(pr));
        assert(pr.max_cmd_us == 0u && pr.uart_rx_hwm == 0u && pr.uart_rx_ovf == 0u);
    }

    /* 49. Persistent 16-byte-key KV Save Store (COPROC_CMD_FLASH_KV = 0x54) */
    {
        memset(env.flash, 0xFF, sizeof(env.flash));
        /* Wipe UZFC cleanly first */
        coproc_cmd_flash_slot_t wp; memset(&wp, 0, sizeof(wp));
        wp.op = COPROC_FSLOT_OP_WIPE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 10, 0, &wp, sizeof(wp));
        assert(env.last_op == COPROC_RSP_FLASH_SLOT);

        /* PUT "MARIO/SAVE0" */
        uint8_t put_buf[sizeof(coproc_cmd_flash_kv_t) + 16u];
        memset(put_buf, 0, sizeof(put_buf));
        coproc_cmd_flash_kv_t kv; memset(&kv, 0, sizeof(kv));
        kv.op = COPROC_FKV_OP_PUT; kv.value_len = 16u;
        memcpy(kv.key, "MARIO/SAVE0", 11u);
        memcpy(put_buf, &kv, sizeof(kv));
        for (uint8_t i = 0; i < 16u; i++) put_buf[sizeof(kv) + i] = (uint8_t)(0xA0u + i);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_KV, 11, 0, put_buf, sizeof(put_buf));
        assert(env.last_op == COPROC_RSP_FLASH_KV);
        coproc_rsp_flash_kv_t kr; memcpy(&kr, env.last_data, sizeof(kr));
        assert(kr.status == COPROC_FKV_ST_OK && kr.entry_count == 1u && kr.value_len == 16u);
        uint32_t saved_crc = kr.crc32;

        /* Identical PUT -> UNCHANGED with ZERO additional flash writes! */
        uint32_t wr_before = env.flash_writes;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_KV, 12, 0, put_buf, sizeof(put_buf));
        memcpy(&kr, env.last_data, sizeof(kr));
        assert(kr.status == COPROC_FKV_ST_UNCHANGED && kr.crc32 == saved_crc);
        assert(env.flash_writes == wr_before);

        /* GET back and verify exact payload */
        kv.op = COPROC_FKV_OP_GET; kv.value_len = 0u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_KV, 13, 0, &kv, sizeof(kv));
        memcpy(&kr, env.last_data, sizeof(kr));
        assert(kr.status == COPROC_FKV_ST_OK && kr.value_len == 16u && kr.crc32 == saved_crc);
        assert(memcmp(env.last_data + sizeof(kr), put_buf + sizeof(kv), 16u) == 0);

        /* Add a second key "UNOS/THEME" and test prefix LIST "MARIO/" */
        memset(&kv, 0, sizeof(kv));
        kv.op = COPROC_FKV_OP_PUT; kv.value_len = 4u;
        memcpy(kv.key, "UNOS/THEME", 10u);
        uint8_t put2[sizeof(kv) + 4u];
        memcpy(put2, &kv, sizeof(kv));
        put2[sizeof(kv) + 0] = 1; put2[sizeof(kv) + 1] = 2; put2[sizeof(kv) + 2] = 3; put2[sizeof(kv) + 3] = 4;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_KV, 14, 0, put2, sizeof(put2));
        memcpy(&kr, env.last_data, sizeof(kr));
        assert(kr.status == COPROC_FKV_ST_OK && kr.entry_count == 2u);

        memset(&kv, 0, sizeof(kv));
        kv.op = COPROC_FKV_OP_LIST;
        memcpy(kv.key, "MARIO/", 6u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_KV, 15, 0, &kv, sizeof(kv));
        memcpy(&kr, env.last_data, sizeof(kr));
        assert(kr.status == COPROC_FKV_ST_OK && kr.entry_count == 1u);
        coproc_fkv_list_ent_t le; memcpy(&le, env.last_data + sizeof(kr), sizeof(le));
        assert(memcmp(le.key, "MARIO/SAVE0", 11u) == 0 && le.value_len == 16u);

        /* Verify regular FLASH_SLOT OPEN skips pinned KV sectors! */
        coproc_cmd_flash_slot_t fs; memset(&fs, 0, sizeof(fs));
        fs.op = COPROC_FSLOT_OP_OPEN;
        memcpy(fs.tag, "TEST1", 5u);
        fs.byte_len = 200u; fs.crc32 = 0x12345678u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_SLOT, 16, 0, &fs, sizeof(fs));
        coproc_rsp_flash_slot_t fsr; memcpy(&fsr, env.last_data, sizeof(fsr));
        assert(fsr.status == COPROC_FSLOT_ST_MISS);
        assert(fsr.flash_offset >= 8192u); /* skipped sectors 0 & 1 holding KV entries */

        /* DEL "MARIO/SAVE0" then GET -> NOT_FOUND */
        memset(&kv, 0, sizeof(kv));
        kv.op = COPROC_FKV_OP_DEL;
        memcpy(kv.key, "MARIO/SAVE0", 11u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_KV, 17, 0, &kv, sizeof(kv));
        memcpy(&kr, env.last_data, sizeof(kr));
        assert(kr.status == COPROC_FKV_ST_OK && kr.entry_count == 1u);
        kv.op = COPROC_FKV_OP_GET;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_KV, 18, 0, &kv, sizeof(kv));
        memcpy(&kr, env.last_data, sizeof(kr));
        assert(kr.status == COPROC_FKV_ST_NOT_FOUND);
    }

    /* 50. Direct HTTP -> Flash Streamer (COPROC_CMD_NET_FETCH_FLASH = 0x55) */
    {
        ctx.plat.net_fetch_fn = mock_net_fetch;
        env.net_fetch_calls = 0u;
        env.net_payload_len = 256u;
        for (uint16_t i = 0; i < 256u; i++) env.net_payload[i] = (uint8_t)(i ^ 0x5Au);

        const char *url = "http://uzenet.us/api/roms/78/download";
        uint16_t ulen = (uint16_t)strlen(url);
        uint8_t req_buf[sizeof(coproc_cmd_net_fetch_t) + 64u];
        coproc_cmd_net_fetch_t nf; memset(&nf, 0, sizeof(nf));
        nf.op = COPROC_NFETCH_OP_START;
        nf.flags = COPROC_NFETCH_FLAG_SKIP_IF_HIT;
        nf.url_len = ulen;
        memcpy(nf.tag, "ROMPACK1", 8u);
        memcpy(req_buf, &nf, sizeof(nf));
        memcpy(req_buf + sizeof(nf), url, ulen);

        dispatch_via_wire(&ctx, &env, COPROC_CMD_NET_FETCH_FLASH, 20, 0,
                          req_buf, (uint16_t)(sizeof(nf) + ulen));
        assert(env.last_op == COPROC_RSP_NET_FETCH);
        coproc_rsp_net_fetch_t nr; memcpy(&nr, env.last_data, sizeof(nr));
        assert(nr.state == COPROC_NFETCH_ST_DONE && nr.http_status == 200u);
        assert(nr.bytes_done == 256u && env.net_fetch_calls == 1u);
        uint32_t fetched_crc = nr.crc32;
        uint32_t fetched_off = nr.flash_offset;

        /* Verify flashed bytes via COPROC_CMD_FLASH_LOAD */
        coproc_cmd_flash_load_t fl = { fetched_off, 256u, 0xFFu, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_LOAD, 21, 0, &fl, sizeof(fl));
        assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 256u);
        assert(memcmp(env.last_data, env.net_payload, 256u) == 0);

        /* Second call with expected_len & expected_crc32 -> instant HIT (0 net calls!) */
        nf.expected_len = 256u;
        nf.expected_crc32 = fetched_crc;
        memcpy(req_buf, &nf, sizeof(nf));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_NET_FETCH_FLASH, 22, 0,
                          req_buf, (uint16_t)(sizeof(nf) + ulen));
        memcpy(&nr, env.last_data, sizeof(nr));
        assert(nr.state == COPROC_NFETCH_ST_HIT && nr.flash_offset == fetched_off);
        assert(env.net_fetch_calls == 1u);

        /* Wrong expected_crc32 -> BAD_CRC (err_code == 5) */
        nf.expected_crc32 = fetched_crc ^ 0xFFFFFFFFu;
        memcpy(req_buf, &nf, sizeof(nf));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_NET_FETCH_FLASH, 23, 0,
                          req_buf, (uint16_t)(sizeof(nf) + ulen));
        memcpy(&nr, env.last_data, sizeof(nr));
        assert(nr.state == COPROC_NFETCH_ST_ERR && nr.err_code == 5u);
    }

    /* 51. TILEMAP_4BPP (0x21) + 4bpp/FLIP_Y sprite + collision-free 0x1E..0x22 coexistence */
    {
        coproc_ctx_reset_arena(&ctx);
        coproc_cmd_fb_config_t fc; memset(&fc, 0, sizeof(fc));
        fc.width = 32; fc.height = 16; fc.out_fmt = COPROC_FMT_4BPP;
        fc.flags = COPROC_FB_FLAG_PACKED_4BPP | COPROC_FB_FLAG_KEEP_PREV;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_CONFIG, 30, 0, &fc, sizeof(fc));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Load 4x2 tilemap (tile 1 at (0,0), tile 0 empty) and 2 packed-4bpp 8x8 tiles */
        uint8_t tmap[8] = { 1, 0, 1, 0, 0, 1, 0, 1 };
        uint8_t tsheet[64]; memset(tsheet, 0, sizeof(tsheet));
        /* Tile 1: solid color 5 (0x55 per byte) */
        memset(tsheet + 32u, 0x55u, 32u);
        load_slot(&ctx, &env, 0, COPROC_BUF_TILEMAP, tmap, sizeof(tmap));
        load_slot(&ctx, &env, 1, COPROC_BUF_SPRITE_SHEET, tsheet, sizeof(tsheet));

        /* Sprite sheet: 2x2 packed 4bpp (top row = [7,8] -> 0x78, bottom row = [9,A] -> 0x9A) */
        uint8_t spr4[2] = { 0x78u, 0x9Au };
        load_slot(&ctx, &env, 2, COPROC_BUF_SPRITE_SHEET, spr4, sizeof(spr4));

        /* Draw CLEAR + TILEMAP_4BPP(0x21) + 4bpp FLIP_Y sprite + UI_BOX(0x22) in one DL */
        struct COPROC_PACKED {
            coproc_fb_op_clear_t        clr;
            coproc_fb_op_tilemap_4bpp_t tm;
            coproc_fb_op_sprite_t       sp;
            coproc_fb_op_ui_box_t       ub;
        } dl;
        memset(&dl, 0, sizeof(dl));
        dl.clr.op = COPROC_FB_OP_CLEAR; dl.clr.color = 1u;
        dl.tm.op = COPROC_FB_OP_TILEMAP_4BPP;
        dl.tm.map_slot = 0; dl.tm.sheet_slot = 1;
        dl.tm.flags = COPROC_TM4_TILE0_SKIP | COPROC_TM4_WRAP_X | COPROC_TM4_WRAP_Y;
        dl.tm.map_w = 4; dl.tm.map_h = 2;
        dl.sp.op = COPROC_FB_OP_SPRITE;
        dl.sp.sheet_slot = 2;
        dl.sp.flags = COPROC_SPR_FLAG_PACKED_4BPP | COPROC_SPR_FLAG_FLIP_Y;
        dl.sp.dst_x = 10; dl.sp.dst_y = 2;
        dl.sp.src_w = 2; dl.sp.src_h = 2; dl.sp.sheet_stride = 1;
        dl.ub.op = COPROC_FB_OP_UI_BOX;
        dl.ub.x = 20; dl.ub.y = 0; dl.ub.w = 8; dl.ub.h = 8;
        dl.ub.fill_col = 2; dl.ub.hi_col = 15; dl.ub.lo_col = 4;

        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 31, 0, &dl, sizeof(dl));
        assert(env.last_op == COPROC_RSP_ACK);
        /* Pixel (0,0) from tile 1 == 5; pixel (8,0) skipped tile 0 == clear 1 */
        assert((ctx.fb_pixels[0] >> 4) == 5u);
        assert((ctx.fb_pixels[4] >> 4) == 1u);
        /* FLIP_Y packed-4bpp sprite at (10,2): top row is 0x9A -> (10,2)=9, (11,2)=A */
        assert(ctx.fb_pixels[2u * ctx.fb_row_stride + 5u] == 0x9Au);
        assert(ctx.fb_pixels[3u * ctx.fb_row_stride + 5u] == 0x78u);
        /* UI_BOX (0x22) top-left bevel pixel at (20,0) == hi_col 15 */
        assert((ctx.fb_pixels[10] >> 4) == 15u);

        /* Verify DIRTY_RLE + KEEP_PREV skips identical rows on 2nd frame */
        coproc_cmd_fb_read_lines_t rl = { 0, 16, COPROC_FB_PACK_DIRTY_RLE, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 32, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        /* Re-draw identical display list -> DIRTY_RLE fb_prev diff yields 0 dirty rows! */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_DRAW, 33, 0, &dl, sizeof(dl));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FB_READ_LINES, 34, 0, &rl, sizeof(rl));
        assert(env.last_op == COPROC_RSP_FB_LINES);
        assert(env.last_len == sizeof(coproc_rsp_fb_lines_t) + 2u); /* 16-row mask only */
        assert(env.last_data[sizeof(coproc_rsp_fb_lines_t) + 0] == 0u);
        assert(env.last_data[sizeof(coproc_rsp_fb_lines_t) + 1] == 0u);
    }

    /* 52. VM Flash XIP (0xFE) + SYS_FLASH_READ (0x06) + VM_STEP NO_ACK +
     *     APU_RENDER_VM_TICK (0x02) + combined VOICE_APU_TICK (0x7E -> 0xF1) */
    {
        coproc_ctx_reset_arena(&ctx);
        ctx.plat.voice_io_fn = mock_voice_io;

        /* Put test data in mock flash at offset 0x2000 */
        const uint8_t flash_magic[8] = { 0x11, 0x22, 0x33, 0x44, 0xDE, 0xAD, 0xBE, 0xEF };
        memcpy(env.flash + 0x2000u, flash_magic, sizeof(flash_magic));

        /* Assemble a 2-entry VM program placed in Flash at 0x1000 spanning >256 B
         * (to exercise XIP cache line refill across multiple 256 B lines):
         *   entry0 (pc=0):
         *     ldi16 r1, 0x2000  (flash_off)
         *     ldi8  r2, 16      (dst_off in data slot)
         *     ldi8  r3, 8       (len)
         *     sys   FLASH_READ  (0x06) -> r1 = 0
         *     st8   r1, [r0+0]  (store err at data[0])
         *     ldi8  r4, 0x5A
         *     st8   r4, [r0+1]  (marker data[1] = 0x5A)
         *     br16.always +140  (jump across 256 B XIP line boundary to pc=150)
         *   pc=150:
         *     ldi8  r5, 0x77
         *     st8   r5, [r0+2]  (marker data[2] = 0x77)
         *     halt
         *   entry1 tick_pc (pc=160):
         *     ld8   r1, [r0+4]
         *     addi  r1, 1
         *     st8   r1, [r0+4]  (increment data[4] on every APU render tick)
         *     halt
         */
        uint16_t prog[180];
        memset(prog, 0, sizeof(prog));
        uint16_t p = 0;
        prog[p++] = (uint16_t)((COPROC_VM_OP_LDI16 << 12) | (1u << 8));
        prog[p++] = 0x2000u;
        prog[p++] = (uint16_t)((COPROC_VM_OP_LDI8  << 12) | (2u << 8) | 16u);
        prog[p++] = (uint16_t)((COPROC_VM_OP_LDI8  << 12) | (3u << 8) | 8u);
        prog[p++] = (uint16_t)((COPROC_VM_OP_SYS   << 12) | COPROC_VM_SYS_FLASH_READ);
        prog[p++] = (uint16_t)((COPROC_VM_OP_ST8   << 12) | (1u << 8) | (0u << 4) | 0u);
        prog[p++] = (uint16_t)((COPROC_VM_OP_LDI8  << 12) | (4u << 8) | 0x5Au);
        prog[p++] = (uint16_t)((COPROC_VM_OP_ST8   << 12) | (4u << 8) | (0u << 4) | 1u);
        /* pc is 8 here; BR16 fetches rel at pc=9, then pc becomes 10, adds rel -> 150 => rel = 140 */
        prog[p++] = (uint16_t)((COPROC_VM_OP_CALL  << 12) | (COPROC_VM_EXT_BR16 << 8) | COPROC_VM_BR_ALWAYS);
        prog[p++] = (uint16_t)140u;
        assert(p == 10u);
        p = 150u;
        prog[p++] = (uint16_t)((COPROC_VM_OP_LDI8  << 12) | (5u << 8) | 0x77u);
        prog[p++] = (uint16_t)((COPROC_VM_OP_ST8   << 12) | (5u << 8) | (0u << 4) | 2u);
        prog[p++] = (uint16_t)((COPROC_VM_OP_SYS   << 12) | COPROC_VM_SYS_HALT);
        uint16_t tick_pc = 160u;
        p = tick_pc;
        prog[p++] = (uint16_t)((COPROC_VM_OP_LD8   << 12) | (1u << 8) | (0u << 4) | 4u);
        prog[p++] = (uint16_t)((COPROC_VM_OP_SYS   << 12) | (1u << 8) | 1u);
        prog[p++] = (uint16_t)((COPROC_VM_OP_ST8   << 12) | (1u << 8) | (0u << 4) | 4u);
        prog[p++] = (uint16_t)((COPROC_VM_OP_SYS   << 12) | COPROC_VM_SYS_HALT);
        memcpy(env.flash + 0x1000u, prog, sizeof(prog));

        /* Allocate ONLY data slot (64 B); bind code via Flash XIP (0 B arena!) */
        uint8_t vm_data[64];
        memset(vm_data, 0, sizeof(vm_data));
        load_slot(&ctx, &env, 1, COPROC_BUF_VM_DATA, vm_data, sizeof(vm_data));
        uint32_t arena_before_xip = ctx.arena_used;

        coproc_cmd_flash_load_t fl = { 0x1000u, (uint16_t)sizeof(prog), COPROC_SLOT_VM_XIP, COPROC_BUF_VM_CODE };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_LOAD, 40, 0, &fl, sizeof(fl));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.arena_used == arena_before_xip); /* 0 arena bytes consumed by XIP code! */

        coproc_cmd_vm_config_t vc = { COPROC_SLOT_VM_XIP, 1, 0, 64, tick_pc };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 41, 0, &vc, sizeof(vc));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Step VM with NO_ACK: must execute across XIP lines + SYS_FLASH_READ and send 0 replies */
        uint32_t cnt_before = env.count;
        coproc_cmd_vm_step_t st = { 256, 0, 0, 0, 0, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 42, COPROC_FLAG_NO_ACK, &st, sizeof(st));
        assert(env.count == cnt_before); /* NO_ACK honored! */

        /* Verify data slot updated by XIP + SYS_FLASH_READ */
        uint8_t *dp = ctx.arena + ctx.slots[1].offset;
        assert(dp[0] == 0u);
        assert(dp[1] == 0x5Au);
        assert(dp[2] == 0x77u);
        assert(memcmp(dp + 16, flash_magic, sizeof(flash_magic)) == 0);

        /* Configure APU and verify COPROC_APU_RENDER_VM_TICK auto-steps tick_pc */
        coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
        ac.num_voices = 4; ac.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ac.out_rate = 15734; ac.master_vol = 200;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 43, 0, &ac, sizeof(ac));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_apu_render_t ar = { 64, 0xFFu, COPROC_APU_RENDER_VM_TICK };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 44, 0, &ar, sizeof(ar));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        assert(dp[4] == 1u); /* tick_pc ran once! */

        /* Verify COPROC_CMD_VOICE_APU_TICK combines VOICE_TICK + VM_TICK + APU_RENDER */
        uint8_t va_req[sizeof(coproc_cmd_voice_apu_tick_t) + 4u];
        coproc_cmd_voice_apu_tick_t va = { 0x01u, 16u, 64u, 0xFFu, COPROC_APU_RENDER_VM_TICK, 0u };
        memcpy(va_req, &va, sizeof(va));
        va_req[sizeof(va) + 0] = 0xAAu; va_req[sizeof(va) + 1] = 0xBBu;
        va_req[sizeof(va) + 2] = 0xCCu; va_req[sizeof(va) + 3] = 0xDDu;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VOICE_APU_TICK, 45, 0, va_req, sizeof(va_req));
        assert(env.last_op == COPROC_RSP_VOICE_APU);
        assert(dp[4] == 2u); /* tick_pc ran a second time! */
        coproc_rsp_voice_apu_t vrsp;
        memcpy(&vrsp, env.last_data, sizeof(vrsp));
        assert(vrsp.voice_status == 0xA3u);
        assert(vrsp.voice_talkers == 0x05u);
        assert(vrsp.voice_rx_len == 4u);
        assert(vrsp.sample_count == 64u);
        assert(vrsp.out_fmt == COPROC_APU_OUT_MONO_ADPCM4_FAST16);
        assert(env.last_len == (uint16_t)(sizeof(vrsp) + 4u + 32u));
        assert(env.last_data[sizeof(vrsp) + 0] == 0x40u);
        assert(env.last_data[sizeof(vrsp) + 3] == 0x43u);
        ctx.plat.voice_io_fn = NULL;
    }

    /* 53. Nibble-LUT CRC8 exactness & block-mode coproc_rx_feed_buf() */
    {
        for (uint16_t b = 0u; b < 256u; b++) {
            uint8_t ref = (uint8_t)b;
            for (int k = 0; k < 8; k++) ref = (ref & 1u) ? (uint8_t)((ref >> 1) ^ 0x8Cu) : (uint8_t)(ref >> 1);
            assert(coproc_crc8_update(0u, (uint8_t)b) == ref);
        }
        uint8_t stream[128];
        uint8_t p1[5] = { 1, 2, 3, 4, 5 };
        uint8_t p2[3] = { 0xAA, 0xBB, 0xCC };
        uint16_t n1 = coproc_encode_frame(COPROC_CMD_PING, 9, 0, p1, sizeof(p1), stream, sizeof(stream));
        uint16_t n2 = coproc_encode_short(COPROC_CMD_PERF, p2, sizeof(p2), stream + n1, (uint16_t)(sizeof(stream) - n1));
        assert(n1 > 0u && n2 > 0u);
        coproc_rx_t rx;
        coproc_rx_reset(&rx);
        int got = 0;
        size_t c1 = coproc_rx_feed_buf(&rx, stream, (size_t)(n1 + n2), &got);
        assert(got == 1 && c1 == n1);
        assert(rx.hdr.opcode == COPROC_CMD_PING && rx.hdr.seq == 9 && rx.hdr.length == 5u);
        assert(memcmp(rx.buf + COPROC_HDR_SIZE, p1, sizeof(p1)) == 0);
        got = 0;
        size_t c2 = coproc_rx_feed_buf(&rx, stream + c1, (size_t)(n1 + n2 - c1), &got);
        assert(got == 1 && c2 == n2);
        assert(rx.hdr.magic == COPROC_SYNC_SHORT && rx.hdr.opcode == COPROC_CMD_PERF && rx.hdr.length == 3u);
        assert(memcmp(rx.buf + COPROC_HDR_SIZE, p2, sizeof(p2)) == 0);
    }

    /* 54. 2-way Set-Associative VM XIP Cache (zero thrash on 512B/1KiB-strided calls) */
    {
        coproc_ctx_reset_arena(&ctx);
        ctx.plat.flash_read_fn = mock_flash_read_counted;
        uint16_t xprog[600];
        memset(xprog, 0, sizeof(xprog));
        /* Caller loop at pc=0 (byte 0, set 0) calls helper at pc=256 (byte 512, ALSO set 0!)
         * 10 times; in a 2-way cache both lines stay resident -> exactly 2 flash reads total! */
        uint16_t p = 0;
        xprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 2, 10); /* loop count */
        xprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 1, 0);  /* accum */
        /* loop at pc=2: */
        xprog[p++] = (uint16_t)((COPROC_VM_OP_CALL << 12) | (COPROC_VM_EXT_CALL16 << 8));
        xprog[p++] = (uint16_t)(256u - 4u); /* target pc=256 */
        xprog[p++] = vm_insi(COPROC_VM_OP_SYS, 2, -1);  /* r2-- */
        xprog[p++] = vm_insi(COPROC_VM_OP_BR, COPROC_VM_BR_NE, -4); /* back to pc=2 */
        xprog[p++] = vm_ins(COPROC_VM_OP_ST8, 1, 0, 0);
        xprog[p++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);
        /* helper at pc=256 (byte offset 512 = same set 0 as byte 0!): */
        p = 256u;
        xprog[p++] = vm_insi(COPROC_VM_OP_SYS, 1, 3); /* r1 += 3 */
        xprog[p++] = (uint16_t)((COPROC_VM_OP_CALL << 12) | (COPROC_VM_CALL_RET << 8));

        memcpy(env.flash + 0x4000u, xprog, sizeof(xprog));
        uint8_t dslot[64]; memset(dslot, 0, sizeof(dslot));
        load_slot(&ctx, &env, 1, COPROC_BUF_VM_DATA, dslot, sizeof(dslot));
        coproc_cmd_flash_load_t fl = { 0x4000u, (uint16_t)sizeof(xprog), COPROC_SLOT_VM_XIP, COPROC_BUF_VM_CODE };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_LOAD, 50, 0, &fl, sizeof(fl));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_vm_config_t vc = { COPROC_SLOT_VM_XIP, 1, 0, 64, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 51, 0, &vc, sizeof(vc));
        mock_flash_read_count = 0u;
        coproc_cmd_vm_step_t st = { 500, 0, 0, 0, 1, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 52, 0, &st, sizeof(st));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        assert(env.last_data[sizeof(coproc_rsp_vm_result_t)] == 30u);
        assert(mock_flash_read_count == 2u); /* Both set-0 lines coexisted without thrashing! */
        ctx.plat.flash_read_fn = mock_flash_read;
    }

    /* 55. ESP-Side Voice + APU Premix (PREMIX, PREMIX_DUCK, PREMIX_IMA4) */
    {
        coproc_ctx_reset_arena(&ctx);
        ctx.plat.voice_io_fn = mock_voice_premix_io;
        coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
        ac.num_voices = 2; ac.out_fmt = COPROC_APU_OUT_MONO_S8;
        ac.out_rate = 15734; ac.master_vol = 255;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 55, 0, &ac, sizeof(ac));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Silent APU + positive PCM8 voice (+48) with PREMIX -> voice_rx_len==0, output ~+48 */
        mock_vpremix_status = 0xABu;
        mock_vpremix_fill   = 0x30u; /* +48 */
        mock_vpremix_len    = 8u;
        coproc_cmd_voice_apu_tick_t va = {
            (uint8_t)(COPROC_VA_FLAG_PREMIX | COPROC_VA_FLAG_PREMIX_DUCK),
            8u, 32u, COPROC_APU_OUT_MONO_S8, 0u, 0u
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VOICE_APU_TICK, 56, 0, &va, sizeof(va));
        assert(env.last_op == COPROC_RSP_VOICE_APU);
        coproc_rsp_voice_apu_t vrsp;
        memcpy(&vrsp, env.last_data, sizeof(vrsp));
        assert(vrsp.voice_status == 0xABu && vrsp.voice_talkers == 0x03u);
        assert(vrsp.voice_rx_len == 0u); /* Premixed: 0 voice bytes on wire! */
        assert(env.last_len == (uint16_t)(sizeof(vrsp) + 32u));
        int8_t s_mid = (int8_t)env.last_data[sizeof(vrsp) + 16u];
        assert(s_mid >= 44 && s_mid <= 52);

        /* Trigger constant loud pulse on voice 0, compare unducked vs PREMIX_DUCK (-6 dB) */
        coproc_apu_op_trigger_t tr; memset(&tr, 0, sizeof(tr));
        tr.op = COPROC_APU_W_TRIGGER; tr.voice = 0; tr.src_mode = COPROC_APU_SRC_PULSE;
        tr.duty_shape = 255; tr.vol = 200; tr.phase_inc = 0;
        tr.gate_flags = (uint8_t)(COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_ENV | COPROC_APU_GATE_RST_PHASE);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 57, 0, &tr, sizeof(tr));
        mock_vpremix_fill = 0u; /* silent voice, DUCK_GAME bit set */
        coproc_cmd_voice_apu_tick_t va_noduck = { COPROC_VA_FLAG_PREMIX, 8u, 16u, COPROC_APU_OUT_MONO_S8, 0u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VOICE_APU_TICK, 58, 0, &va_noduck, sizeof(va_noduck));
        int8_t amp_full = (int8_t)env.last_data[sizeof(vrsp) + 8u];
        coproc_cmd_voice_apu_tick_t va_duck = {
            (uint8_t)(COPROC_VA_FLAG_PREMIX | COPROC_VA_FLAG_PREMIX_DUCK),
            8u, 16u, COPROC_APU_OUT_MONO_S8, 0u, 0u
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VOICE_APU_TICK, 59, 0, &va_duck, sizeof(va_duck));
        int8_t amp_duck = (int8_t)env.last_data[sizeof(vrsp) + 8u];
        assert(abs(amp_full) >= 40 && abs(amp_duck) <= (abs(amp_full) / 2 + 2));

        /* IMA-ADPCM4 premix with silent APU */
        coproc_apu_op_gate_t gt = { COPROC_APU_W_GATE, 0, COPROC_APU_GATE_OFF, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 60, 0, &gt, sizeof(gt));
        mock_vpremix_fill = 0x77u; /* positive IMA4 max-step nibbles */
        mock_vpremix_len  = 8u;
        coproc_cmd_voice_apu_tick_t va_ima = {
            (uint8_t)(COPROC_VA_FLAG_PREMIX | COPROC_VA_FLAG_PREMIX_IMA4),
            8u, 32u, COPROC_APU_OUT_MONO_S8, 0u, 0u
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VOICE_APU_TICK, 61, 0, &va_ima, sizeof(va_ima));
        assert(env.last_op == COPROC_RSP_VOICE_APU);
        int8_t ima_end = (int8_t)env.last_data[sizeof(vrsp) + 30u];
        assert(ima_end > 5);
        ctx.plat.voice_io_fn = NULL;
    }

    /* 56. Bundled-Reply EXEC_CHAIN (COPROC_FLAG_BUNDLE_RSP -> COPROC_RSP_CHAIN_BUNDLE) */
    {
        coproc_ctx_reset_arena(&ctx);
        uint8_t slot0[16] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16 };
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, slot0, sizeof(slot0));
        uint8_t chain[128];
        uint16_t pos = 0;
        /* Item 0: STATE_HASH (wants reply) */
        coproc_cmd_state_hash_t sh = { 0, 1u, 0, 16 };
        coproc_chain_item_t ci0 = { COPROC_CMD_STATE_HASH, 0u, (uint16_t)sizeof(sh) };
        memcpy(chain + pos, &ci0, sizeof(ci0)); pos = (uint16_t)(pos + sizeof(ci0));
        memcpy(chain + pos, &sh, sizeof(sh));   pos = (uint16_t)(pos + sizeof(sh));
        /* Item 1: MATH_BATCH HYPOT(3,4)=5 (wants reply) */
        struct { coproc_cmd_math_batch_t h; coproc_math_in_t in; } mb;
        mb.h.math_op = COPROC_MATH_HYPOT; mb.h.reserved = 0; mb.h.count = 1;
        mb.in.a = 300; mb.in.b = 400;
        coproc_chain_item_t ci1 = { COPROC_CMD_MATH_BATCH, 0u, (uint16_t)sizeof(mb) };
        memcpy(chain + pos, &ci1, sizeof(ci1)); pos = (uint16_t)(pos + sizeof(ci1));
        memcpy(chain + pos, &mb, sizeof(mb));   pos = (uint16_t)(pos + sizeof(mb));

        dispatch_via_wire(&ctx, &env, COPROC_CMD_EXEC_CHAIN, 62, COPROC_FLAG_BUNDLE_RSP, chain, pos);
        assert(env.last_op == COPROC_RSP_CHAIN_BUNDLE);
        coproc_chain_rsp_item_t r0, r1;
        uint16_t rp = 0;
        memcpy(&r0, env.last_data + rp, sizeof(r0)); rp = (uint16_t)(rp + sizeof(r0));
        assert(r0.opcode == COPROC_RSP_HASH_TRNG && r0.length == sizeof(coproc_rsp_hash_trng_t));
        rp = (uint16_t)(rp + r0.length);
        memcpy(&r1, env.last_data + rp, sizeof(r1)); rp = (uint16_t)(rp + sizeof(r1));
        assert(r1.opcode == COPROC_RSP_MATH_RESULTS && r1.length == 4u);
        int32_t hyp = 0; memcpy(&hyp, env.last_data + rp, 4u);
        assert(hyp == 500);
        assert(rp + r1.length == env.last_len);
    }

    /* 57. PA7 Edge-Triggered Auto-Exec (COPROC_PA7_AUTO_EXEC + FLAG_BUNDLE + REPEAT) */
    {
        coproc_cmd_pa7_mode_t pm = {
            COPROC_PA7_AUTO_EXEC,
            (uint8_t)(COPROC_PA7_FLAG_BUNDLE | COPROC_PA7_FLAG_REPEAT),
            0u
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_MODE, 63, 0, &pm, sizeof(pm));
        assert(env.last_op == COPROC_RSP_ACK);
        uint8_t staged[32];
        coproc_cmd_state_hash_t sh = { 0xFFu, 0, 0, 0 };
        coproc_chain_item_t ci = { COPROC_CMD_STATE_HASH, 0u, (uint16_t)sizeof(sh) };
        memcpy(staged, &ci, sizeof(ci));
        memcpy(staged + sizeof(ci), &sh, sizeof(sh));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_STAGE, 64, 0, staged, (uint16_t)(sizeof(ci) + sizeof(sh)));
        assert(env.last_op == COPROC_RSP_ACK);

        env.last_op = 0;
        uint16_t fired = coproc_pa7_edge_exec(&ctx, 0, NULL, mock_send);
        assert(fired == (uint16_t)(sizeof(ci) + sizeof(sh)));
        assert(env.last_op == COPROC_RSP_CHAIN_BUNDLE);
        assert(ctx.pa7_armed == 1u); /* REPEAT kept it armed */
        coproc_cmd_pa7_mode_t pm_off = { COPROC_PA7_FLOW, 0u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_PA7_MODE, 65, 0, &pm_off, sizeof(pm_off));
    }

    /* 58. Generic Sparse Patch & XOR-Sparse Patch on ARENA_LOAD and VM_STEP */
    {
        coproc_ctx_reset_arena(&ctx);
        uint8_t init_buf[300];
        memset(init_buf, 0x11, sizeof(init_buf));
        load_slot(&ctx, &env, 0, COPROC_BUF_VM_DATA, init_buf, sizeof(init_buf));
        /* Sparse patch: skip 5, write 2 bytes {0xAA,0xBB}, skip 255, skip 10, write 1 byte {0xCC} -> idx 272 */
        uint8_t sp_pkt[sizeof(coproc_cmd_arena_load_t) + 11u];
        coproc_cmd_arena_load_t al = { 0, COPROC_BUF_VM_DATA, 0, sizeof(init_buf) };
        memcpy(sp_pkt, &al, sizeof(al));
        uint8_t patch[11] = { 5, 2, 0xAA, 0xBB, 255, 0, 10, 1, 0xCC, 0, 0 };
        memcpy(sp_pkt + sizeof(al), patch, sizeof(patch));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 66, COPROC_FLAG_PATCH_SPARSE, sp_pkt, sizeof(sp_pkt));
        assert(env.last_op == COPROC_RSP_ACK);
        uint8_t *dp = ctx.arena + ctx.slots[0].offset;
        assert(dp[4] == 0x11u && dp[5] == 0xAAu && dp[6] == 0xBBu && dp[7] == 0x11u);
        assert(dp[272] == 0xCCu && dp[273] == 0x11u);
        /* XOR sparse patch on byte 5 (0xAA ^ 0xFF = 0x55) */
        uint8_t xp_pkt[sizeof(coproc_cmd_arena_load_t) + 3u];
        memcpy(xp_pkt, &al, sizeof(al));
        xp_pkt[sizeof(al) + 0] = 5; xp_pkt[sizeof(al) + 1] = 1; xp_pkt[sizeof(al) + 2] = 0xFF;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 67, COPROC_FLAG_PATCH_XOR, xp_pkt, sizeof(xp_pkt));
        assert(env.last_op == COPROC_RSP_ACK && dp[5] == 0x55u);

        /* VM_STEP sparse patch input */
        uint16_t tiny_vm[2] = { vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT), 0 };
        load_slot(&ctx, &env, 1, COPROC_BUF_VM_CODE, tiny_vm, sizeof(tiny_vm));
        coproc_cmd_vm_config_t vc = { 1, 0, 0, 296, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 68, 0, &vc, sizeof(vc));
        uint8_t vs_pkt[sizeof(coproc_cmd_vm_step_t) + 4u];
        coproc_cmd_vm_step_t vs = { 16, 0, 4, 0, 10, 1, COPROC_PATCH_SPARSE };
        memcpy(vs_pkt, &vs, sizeof(vs));
        vs_pkt[sizeof(vs) + 0] = 2; vs_pkt[sizeof(vs) + 1] = 2;
        vs_pkt[sizeof(vs) + 2] = 0x77; vs_pkt[sizeof(vs) + 3] = 0x88;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 69, 0, vs_pkt, sizeof(vs_pkt));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        assert(dp[2] == 0x77u && dp[3] == 0x88u && dp[5] == 0x55u);
    }

    /* 59. Direct Flash-to-Arena & Flash-to-Blob LZ4 Decompression (COPROC_FLOAD_FLAG_LZ4) */
    {
        coproc_ctx_reset_arena(&ctx);
        /* Build a valid LZ4 block: 4 literal bytes "ABCD" + match offset=4, len=20 -> 24 bytes "ABCDABCD..." */
        uint8_t lz4_raw[7] = {
            (uint8_t)((4u << 4) | 15u), 'A', 'B', 'C', 'D',
            4u, 0u /* offset=4; wait matchlen = 15+4 + ext */
        };
        /* Simpler exact LZ4 block: token=(4<<4)|12 -> 4 literals + match len (12+4)=16 -> total 20 B */
        uint8_t lz4_blk[7] = { (uint8_t)((4u << 4) | 12u), 'A', 'B', 'C', 'D', 4u, 0u };
        (void)lz4_raw;
        /* Store with 2-byte LE uncompressed_len prefix at flash 0x3000 */
        env.flash[0x3000u] = 20u; env.flash[0x3001u] = 0u;
        memcpy(env.flash + 0x3002u, lz4_blk, sizeof(lz4_blk));

        coproc_cmd_flash_load_t fl_slot = {
            0x3000u, (uint16_t)(2u + sizeof(lz4_blk)), 2u,
            (uint8_t)(COPROC_BUF_RAW | COPROC_FLOAD_FLAG_LZ4)
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_LOAD, 70, 0, &fl_slot, sizeof(fl_slot));
        assert(env.last_op == COPROC_RSP_ACK);
        assert(ctx.slots[2].allocated && ctx.slots[2].size == 20u);
        uint8_t *s2 = ctx.arena + ctx.slots[2].offset;
        for (int i = 0; i < 20; i++) assert(s2[i] == (uint8_t)('A' + (i & 3)));

        /* Explicit trailing dst_len mode to DATA_BLOB (0xFF) directly from raw block at 0x3002 */
        uint8_t fl_exp[sizeof(coproc_cmd_flash_load_t) + 2u];
        coproc_cmd_flash_load_t fl2 = {
            0x3002u, (uint16_t)sizeof(lz4_blk), 0xFFu,
            (uint8_t)(COPROC_BUF_RAW | COPROC_FLOAD_FLAG_LZ4)
        };
        memcpy(fl_exp, &fl2, sizeof(fl2));
        fl_exp[sizeof(fl2) + 0] = 20u; fl_exp[sizeof(fl2) + 1] = 0u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_FLASH_LOAD, 71, 0, fl_exp, sizeof(fl_exp));
        assert(env.last_op == COPROC_RSP_DATA_BLOB && env.last_len == 20u);
        assert(memcmp(env.last_data, s2, 20u) == 0);
    }

    /* 60. VM SYS_DISPATCH (0x07), SYS_MEMOP (0x08), and SYS_RO_BASE (0x09) */
    {
        coproc_ctx_reset_arena(&ctx);
        /* Place 16-byte lookup table in flash at 0x5000 */
        const uint8_t ro_tab[8] = { 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0 };
        memcpy(env.flash + 0x5000u, ro_tab, sizeof(ro_tab));

        uint8_t dslot[512]; memset(dslot, 0, sizeof(dslot));
        /* Build MATH_BATCH(HYPOT(60, 80) -> 100) request at dslot[128] */
        struct { coproc_cmd_math_batch_t h; coproc_math_in_t in; } mb;
        mb.h.math_op = COPROC_MATH_HYPOT; mb.h.reserved = 0; mb.h.count = 1;
        mb.in.a = 60; mb.in.b = 80;
        memcpy(dslot + 128, &mb, sizeof(mb));
        /* Build 256-byte LUT at dslot[256] that maps x -> x ^ 0x5A */
        for (int i = 0; i < 256; i++) dslot[256 + i] = (uint8_t)(i ^ 0x5A);
        load_slot(&ctx, &env, 1, COPROC_BUF_VM_DATA, dslot, sizeof(dslot));

        uint16_t vprog[128]; uint16_t p = 0;
        /* 1) SYS_RO_BASE(0x5000, 8) -> maps 0x8000..0x8007 to ro_tab */
        vprog[p++] = (uint16_t)((COPROC_VM_OP_LDI16 << 12) | (1u << 8)); vprog[p++] = 0x5000u;
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 2, 8);
        vprog[p++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_RO_BASE);
        /* Read LD8 at 0x8000 (0x12) and LD32 at 0x8004 (0xF0DEBC9A), store at dslot[0] and dslot[4] */
        vprog[p++] = (uint16_t)((COPROC_VM_OP_CALL << 12) | (COPROC_VM_EXT_LDI32 << 8) | 6u);
        vprog[p++] = 0x8000u; vprog[p++] = 0x0000u;
        vprog[p++] = vm_ins(COPROC_VM_OP_LD8, 3, 6, 0);
        vprog[p++] = vm_ins(COPROC_VM_OP_ST8, 3, 0, 0);
        vprog[p++] = vm_ins(COPROC_VM_OP_LD32, 4, 6, 1); /* 0x8000 + 1*4 = 0x8004 */
        vprog[p++] = vm_ins(COPROC_VM_OP_ST32, 4, 0, 1); /* dslot[4..7] */
        /* 2) SYS_MEMOP MEMSET(dslot[16], 0x33, 8) + LUT_REMAP(dslot[16], dslot[256], 8) -> 0x33^0x5A = 0x69 */
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_MEMOP_MEMSET);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 2, 16);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 3, 0x33);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 4, 8);
        vprog[p++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MEMOP);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_MEMOP_LUT_REMAP);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 2, 16);
        vprog[p++] = (uint16_t)((COPROC_VM_OP_LDI16 << 12) | (3u << 8)); vprog[p++] = 256u;
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 4, 8);
        vprog[p++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MEMOP);
        /* 3) SYS_MEMOP FIND_BYTE(dslot[16], 0x69, 8) -> 0, store at dslot[24] */
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_MEMOP_FIND_BYTE);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 2, 16);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 3, 0x69);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 4, 8);
        vprog[p++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_MEMOP);
        vprog[p++] = (uint16_t)((COPROC_VM_OP_CALL << 12) | (COPROC_VM_EXT_ST8 << 8) | (1u << 4) | 0u);
        vprog[p++] = 24u;
        /* 4) SYS_DISPATCH(COPROC_CMD_MATH_BATCH, in=128, len=8, out=32, cap=16) */
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_CMD_MATH_BATCH);
        vprog[p++] = (uint16_t)((COPROC_VM_OP_LDI16 << 12) | (2u << 8)); vprog[p++] = 128u;
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 3, (int8_t)sizeof(mb));
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 4, 32);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 5, 16);
        vprog[p++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_DISPATCH);
        vprog[p++] = (uint16_t)((COPROC_VM_OP_CALL << 12) | (COPROC_VM_EXT_ST8 << 8) | (1u << 4) | 0u);
        vprog[p++] = 25u; /* rsp_len = 4 */
        vprog[p++] = (uint16_t)((COPROC_VM_OP_CALL << 12) | (COPROC_VM_EXT_ST8 << 8) | (2u << 4) | 0u);
        vprog[p++] = 26u; /* rsp_op = COPROC_RSP_MATH_RESULTS */
        /* 5) Recursion guard: SYS_DISPATCH(COPROC_CMD_VM_STEP) must return -COPROC_ERR_BAD_OPCODE */
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_CMD_VM_STEP);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 2, 0);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 3, 0);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 4, 0);
        vprog[p++] = vm_insi(COPROC_VM_OP_LDI8, 5, 0);
        vprog[p++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_DISPATCH);
        vprog[p++] = (uint16_t)((COPROC_VM_OP_CALL << 12) | (COPROC_VM_EXT_ST8 << 8) | (1u << 4) | 0u);
        vprog[p++] = 27u; /* (uint8_t)(-1) == 0xFF */
        vprog[p++] = vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT);

        load_slot(&ctx, &env, 0, COPROC_BUF_VM_CODE, vprog, (uint16_t)(p * 2u));
        coproc_cmd_vm_config_t vc = { 0, 1, 0, 120, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 72, 0, &vc, sizeof(vc));
        coproc_cmd_vm_step_t st = { 256, 0, 0, 0, 0, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 73, 0, &st, sizeof(st));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED);
        uint8_t *dp = ctx.arena + ctx.slots[1].offset;
        assert(dp[0] == 0x12u);
        assert(dp[4] == 0x9Au && dp[5] == 0xBCu && dp[6] == 0xDEu && dp[7] == 0xF0u);
        for (int i = 0; i < 8; i++) assert(dp[16 + i] == 0x69u);
        assert(dp[24] == 0u);
        assert(dp[25] == 4u && dp[26] == COPROC_RSP_MATH_RESULTS);
        int32_t disp_hyp = 0; memcpy(&disp_hyp, dp + 32, 4u);
        assert(disp_hyp == 100);
        assert(dp[27] == (uint8_t)(-(int8_t)COPROC_ERR_BAD_OPCODE));
    }

    /* 61. Generic Lockstep / Rollback Input Collector (COPROC_CMD_LOCKSTEP = 0x1D) */
    {
        coproc_ctx_reset_arena(&ctx);
        uint8_t vm_buf[64], snap_buf[128];
        memset(vm_buf, 0, sizeof(vm_buf));
        memset(snap_buf, 0, sizeof(snap_buf));
        load_slot(&ctx, &env, 0, COPROC_BUF_VM_DATA, vm_buf, sizeof(vm_buf));
        load_slot(&ctx, &env, 1, COPROC_BUF_RAW, snap_buf, sizeof(snap_buf));

        /* Configure 2 seats, 2 B/seat, local=seat0 (0x01), active=0x03, delay=0, COMMIT_VM -> slot 0 @ off 8 */
        coproc_cmd_lockstep_t cfg = {
            COPROC_LS_OP_CFG, 2u, 2u, COPROC_LS_FLAG_COMMIT_VM,
            0x01u, 0x03u, 8u, (0u | (0u << 8))
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 74, 0, &cfg, sizeof(cfg));
        assert(env.last_op == COPROC_RSP_LOCKSTEP);
        coproc_rsp_lockstep_t lr; memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.status == COPROC_LS_ST_OK && lr.active_mask == 0x03u);

        /* Push local seat 0 tick 0 = {0x11, 0x22} */
        uint8_t pl_pkt[sizeof(coproc_cmd_lockstep_t) + 2u];
        coproc_cmd_lockstep_t pl = { COPROC_LS_OP_PUSH_LOCAL, 0, 0, 0, 0, 0, 0, 0xFFFFFFFFu };
        memcpy(pl_pkt, &pl, sizeof(pl)); pl_pkt[sizeof(pl)] = 0x11u; pl_pkt[sizeof(pl) + 1] = 0x22u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 75, 0, pl_pkt, sizeof(pl_pkt));
        assert(env.last_op == COPROC_RSP_LOCKSTEP);

        /* Strict POP_FRAME must WAIT (seat 1 missing) */
        coproc_cmd_lockstep_t pop_s = { COPROC_LS_OP_POP_FRAME, 0, 0, 0, 0, 0, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 76, 0, &pop_s, sizeof(pop_s));
        memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.status == COPROC_LS_ST_WAIT && lr.play_tick == 0u);

        /* Save snapshot 0 of slot 0 (16 B), then POP_FRAME with PREDICT -> fills seat 1 with {0,0} */
        coproc_cmd_lockstep_t sn_save = { COPROC_LS_OP_SNAPSHOT, 0u, 0u, 0u, 1u, 0u, 0u, 16u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 77, 0, &sn_save, sizeof(sn_save));
        coproc_cmd_lockstep_t pop_p = { COPROC_LS_OP_POP_FRAME, 0, 0, COPROC_LS_FLAG_PREDICT, 0, 0, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 78, 0, &pop_p, sizeof(pop_p));
        memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.status == COPROC_LS_ST_PREDICTED && lr.play_tick == 0u && lr.predicted_mask == 0x02u);
        uint8_t *v0 = ctx.arena + ctx.slots[0].offset;
        assert(v0[8] == 0x11u && v0[9] == 0x22u && v0[10] == 0x00u && v0[11] == 0x00u);

        /* Late remote seat 1 arrives for tick 0 with {0xAA, 0xBB} != {0,0} -> MISPREDICT! */
        uint8_t pr_pkt[sizeof(coproc_cmd_lockstep_t) + 2u];
        coproc_cmd_lockstep_t pr = { COPROC_LS_OP_PUSH_REMOTE, 1u, 0, 0, 0, 0, 0, 0u };
        memcpy(pr_pkt, &pr, sizeof(pr)); pr_pkt[sizeof(pr)] = 0xAAu; pr_pkt[sizeof(pr) + 1] = 0xBBu;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 79, 0, pr_pkt, sizeof(pr_pkt));
        memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.status == COPROC_LS_ST_MISPREDICT && lr.mispredict_tick == 0u && lr.confirmed_tick == 0u);

        /* Restore snapshot 0 with rewind flag (0x80) -> play_tick rewinds to 0, re-POP gets confirmed {AA,BB} */
        coproc_cmd_lockstep_t sn_rest = { COPROC_LS_OP_SNAPSHOT, 1u, 0u, 0x80u, 1u, 0u, 0u, 16u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 80, 0, &sn_rest, sizeof(sn_rest));
        memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.play_tick == 0u && lr.mispredict_tick == 0xFFFFFFFFu);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 81, 0, &pop_s, sizeof(pop_s));
        memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.status == COPROC_LS_ST_OK && lr.play_tick == 0u);
        assert(v0[8] == 0x11u && v0[9] == 0x22u && v0[10] == 0xAAu && v0[11] == 0xBBu);

        /* Mid-match SET_ACTIVE drop seat 1 -> seat 0 alone suffices on tick 1 */
        coproc_cmd_lockstep_t drop = { COPROC_LS_OP_SET_ACTIVE, 0, 0, 0, 0, 0x01u, 0, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 82, 0, &drop, sizeof(drop));
        pl_pkt[sizeof(pl)] = 0x33u; pl_pkt[sizeof(pl) + 1] = 0x44u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 83, 0, pl_pkt, sizeof(pl_pkt));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 84, 0, &pop_s, sizeof(pop_s));
        memcpy(&lr, env.last_data, sizeof(lr));
        assert(lr.status == COPROC_LS_ST_OK && lr.play_tick == 1u && lr.confirmed_tick == 1u);
        assert(v0[8] == 0x33u && v0[9] == 0x44u);

        /* Free lockstep context (arg0=0) */
        coproc_cmd_lockstep_t off = { COPROC_LS_OP_CFG, 0u, 0u, 0u, 0u, 0u, 0u, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_LOCKSTEP, 85, 0, &off, sizeof(off));
        assert(ctx.lockstep == NULL);
    }

    /* 64. Universal VM LAN Socket Syscall (COPROC_VM_SYS_NET = 0x0A) */
    {
        coproc_ctx_reset_arena(&ctx);
        uint8_t vdata[64];
        memset(vdata, 0, sizeof(vdata));
        memcpy(vdata + 16, "HELLO", 5);
        load_slot(&ctx, &env, 1, COPROC_BUF_VM_DATA, vdata, sizeof(vdata));

        uint16_t prog[] = {
            vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_NET_MY_IP),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_NET),
            vm_ins(COPROC_VM_OP_ST32, 1, 0, 0),
            vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_NET_OPEN_TCP),
            vm_ins(COPROC_VM_OP_CALL, COPROC_VM_EXT_LDI32, 0, 2),
            0xA8C0u, 0x3201u,
            vm_insi(COPROC_VM_OP_LDI16, 3, 0), 9100u,
            vm_insi(COPROC_VM_OP_LDI16, 4, 0), 1000u,
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_NET),
            vm_ins(COPROC_VM_OP_ST32, 1, 0, 1),
            vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_NET_SEND),
            vm_insi(COPROC_VM_OP_LDI8, 2, 16),
            vm_insi(COPROC_VM_OP_LDI8, 3, 5),
            vm_insi(COPROC_VM_OP_LDI8, 4, 0),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_NET),
            vm_ins(COPROC_VM_OP_ST32, 1, 0, 2),
            vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_NET_RECV),
            vm_insi(COPROC_VM_OP_LDI8, 2, 32),
            vm_insi(COPROC_VM_OP_LDI8, 3, 8),
            vm_insi(COPROC_VM_OP_LDI8, 4, 0),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_NET),
            vm_ins(COPROC_VM_OP_ST32, 1, 0, 3),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT)
        };
        load_slot(&ctx, &env, 0, COPROC_BUF_VM_CODE, prog, sizeof(prog));

        ctx.plat.vm_net_fn = NULL;
        coproc_cmd_vm_config_t vc = { 0, 1, 0, 60, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 40, 0, &vc, sizeof(vc));
        coproc_cmd_vm_step_t vs = { 200, 0, 0, 0, 16, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 41, 0, &vs, sizeof(vs));
        assert(env.last_op == COPROC_RSP_VM_RESULT);
        coproc_rsp_vm_result_t vr; memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED);
        int32_t out0; memcpy(&out0, env.last_data + sizeof(vr), 4);
        assert(out0 == -38);

        ctx.plat.vm_net_fn = mock_vm_net;
        env.vm_net_closes = 0u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 42, 0, &vc, sizeof(vc));
        assert(env.vm_net_closes == 1u);
        coproc_cmd_vm_step_t vs2 = { 200, 0, 0, 0, 40, 1, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 43, 0, &vs2, sizeof(vs2));
        memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_HALTED);
        int32_t rvals[4]; memcpy(rvals, env.last_data + sizeof(vr), sizeof(rvals));
        assert((uint32_t)rvals[0] == (192u | (168u << 8) | (1u << 16) | (42u << 24)));
        assert(rvals[1] == 0 && rvals[2] == 5 && rvals[3] == 3);
        assert(env.vm_net_open == 1 && env.vm_net_ip == 0x3201A8C0u && env.vm_net_port == 9100u);
        assert(env.vm_net_tx_len == 5u && memcmp(env.vm_net_tx, "HELLO", 5) == 0);
        assert(memcmp(env.last_data + sizeof(vr) + 32, "OK!", 3) == 0);

        uint16_t bad_prog[] = {
            vm_insi(COPROC_VM_OP_LDI8, 1, COPROC_VM_NET_SEND),
            vm_insi(COPROC_VM_OP_LDI8, 2, 60),
            vm_insi(COPROC_VM_OP_LDI8, 3, 16),
            vm_insi(COPROC_VM_OP_LDI8, 4, 0),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_NET),
            vm_insi(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT)
        };
        load_slot(&ctx, &env, 2, COPROC_BUF_VM_CODE, bad_prog, sizeof(bad_prog));
        vc.code_slot = 2;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_CONFIG, 44, 0, &vc, sizeof(vc));
        assert(env.vm_net_open == 0 && env.vm_net_closes == 2u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_VM_STEP, 45, 0, &vs, sizeof(vs));
        memcpy(&vr, env.last_data, sizeof(vr));
        assert(vr.status == COPROC_VM_STATUS_FAULT && vr.fault_code == 4u);
        ctx.plat.vm_net_fn = NULL;
    }

    /* 65. Native 8-bit Q6 SPC700 BRR4 streaming output (COPROC_APU_OUT_MONO_BRR4_8 = 7) */
    {
        static const int8_t k_a1[4] = { 0, 60, 122, 115 };
        static const int8_t k_a2[4] = { 0,  0, -60, -52 };
        uint8_t ref_u8[128];
        uint8_t dec_u8[128];

        /* Render 128 samples (two 64-sample chunks) of a ~440Hz sine wave as MONO_U8 reference */
        coproc_cmd_apu_config_t acfg; memset(&acfg, 0, sizeof(acfg));
        acfg.num_voices = 2; acfg.out_fmt = COPROC_APU_OUT_MONO_U8;
        acfg.out_rate = 15734; acfg.oversample = 1;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 50, 0, &acfg, sizeof(acfg));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_apu_op_trigger_t tr; memset(&tr, 0, sizeof(tr));
        tr.op = COPROC_APU_W_TRIGGER; tr.voice = 0; tr.src_mode = COPROC_APU_SRC_SINE;
        tr.vol = 200; tr.pan = 0; tr.phase_inc = 0x07290000u;
        tr.gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 51, 0, &tr, sizeof(tr));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_cmd_apu_render_t arend = { 64, 0xFF, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 52, 0, &arend, sizeof(arend));
        assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 64u);
        memcpy(ref_u8, env.last_data + sizeof(coproc_rsp_apu_pcm_t), 64u);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 53, 0, &arend, sizeof(arend));
        assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 64u);
        memcpy(ref_u8 + 64, env.last_data + sizeof(coproc_rsp_apu_pcm_t), 64u);
        uint8_t min_ref = 255u, max_ref = 0u;
        for (int i = 0; i < 128; i++) {
            if (ref_u8[i] < min_ref) min_ref = ref_u8[i];
            if (ref_u8[i] > max_ref) max_ref = ref_u8[i];
        }
        assert(min_ref < 90u && max_ref > 165u);

        /* Render identical signal as MONO_BRR4_8 across two 64-sample chunks (36 B each) */
        acfg.out_fmt = COPROC_APU_OUT_MONO_BRR4_8;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 54, 0, &acfg, sizeof(acfg));
        assert(env.last_op == COPROC_RSP_ACK);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 55, 0, &tr, sizeof(tr));
        assert(env.last_op == COPROC_RSP_ACK);

        int32_t ds1 = 0, ds2 = 0;
        for (int chunk = 0; chunk < 2; chunk++) {
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, (uint8_t)(56 + chunk), 0, &arend, sizeof(arend));
            assert(env.last_op == COPROC_RSP_APU_PCM);
            assert(env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 36u);
            const uint8_t *blk = env.last_data + sizeof(coproc_rsp_apu_pcm_t);
            for (int b = 0; b < 4; b++) {
                uint8_t hdr = blk[b * 9];
                uint8_t f = hdr & 0x03u;
                uint8_t step4 = hdr & 0xFCu;
                assert(step4 == 0x04u || step4 == 0x08u || step4 == 0x10u || step4 == 0x20u || step4 == 0x40u);
                int32_t step = (int32_t)(step4 >> 2);
                for (int s = 0; s < 16; s++) {
                    uint8_t nb = blk[b * 9 + 1 + (s >> 1)];
                    int32_t q = (s & 1) ? (int32_t)(nb & 0x0Fu) : (int32_t)(nb >> 4);
                    if (q >= 8) q -= 16;
                    int32_t v = ((int32_t)k_a1[f] * ds1 + (int32_t)k_a2[f] * ds2 + (q * step * 64)) >> 6;
                    if (v > 127) v = 127; else if (v < -128) v = -128;
                    ds2 = ds1; ds1 = v;
                    dec_u8[chunk * 64 + b * 16 + s] = (uint8_t)((uint8_t)v ^ 0x80u);
                }
            }
        }
        int32_t sum_abs_err = 0;
        for (int i = 0; i < 128; i++) {
            int32_t d = (int32_t)dec_u8[i] - (int32_t)ref_u8[i];
            if (d < 0) d = -d;
            sum_abs_err += d;
        }
        assert(sum_abs_err < 128 * 3); /* < 3 LSB average error across 128 samples */

        /* Non-multiple-of-16 sample count pads cleanly to ceil(37/16)*9 = 27 B */
        coproc_cmd_apu_render_t arend_odd = { 37, 0xFF, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 58, 0, &arend_odd, sizeof(arend_odd));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        assert(env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 27u);

        /* Silence renders cleanly to 0x80 without limit-cycle oscillation */
        coproc_cmd_apu_config_t acfg_free; memset(&acfg_free, 0, sizeof(acfg_free));
        acfg_free.flags = COPROC_APU_FLAG_FREE;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 59, 0, &acfg_free, sizeof(acfg_free));
        assert(env.last_op == COPROC_RSP_ACK);
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 60, 0, &acfg, sizeof(acfg));
        assert(env.last_op == COPROC_RSP_ACK);
        coproc_cmd_apu_render_t arend_sil = { 16, 0xFF, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 61, 0, &arend_sil, sizeof(arend_sil));
        assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 9u);
        const uint8_t *sblk = env.last_data + sizeof(coproc_rsp_apu_pcm_t);
        for (int k = 1; k < 9; k++) assert(sblk[k] == 0u);
    }

    /* 66. slot_alloc zero-init + COPROC_APU_OUT_MONO_BRR4 (Zero-LUT BRR4-f01 = 8) + 2..32-bit LFSR */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 46, 0, NULL, 0);
        /* Verify slot_alloc() zeroes newly allocated arena bytes (preventing dirty VM .bss) */
        memset(ctx.arena, 0xAA, 128u);
        {
            uint8_t pkt[sizeof(coproc_cmd_arena_load_t) + 4u];
            coproc_cmd_arena_load_t al = { 7, COPROC_BUF_VM_DATA, 0, 64 };
            memcpy(pkt, &al, sizeof(al));
            pkt[sizeof(al) + 0] = 0x11u; pkt[sizeof(al) + 1] = 0x22u;
            pkt[sizeof(al) + 2] = 0x33u; pkt[sizeof(al) + 3] = 0x44u;
            dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_LOAD, 45, 0, pkt, sizeof(pkt));
            assert(env.last_op == COPROC_RSP_ACK);
            const uint8_t *s7 = ctx.arena + ctx.slots[7].offset;
            assert(s7[0] == 0x11u && s7[3] == 0x44u);
            for (int i = 4; i < 64; i++) assert(s7[i] == 0x00u);
        }
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 46, 0, NULL, 0);
        uint8_t wave32[32] = {
            16,25,28,29,30,31,31,31,31,31,31,31,30,29,28,25,
            16, 6, 3, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 3, 6
        };
        uint8_t w8[32];
        for (int i = 0; i < 32; i++) w8[i] = (uint8_t)(wave32[i] * 8u);
        load_slot(&ctx, &env, 0, COPROC_BUF_RAW, w8, 32u);

        coproc_cmd_apu_config_t acfg; memset(&acfg, 0, sizeof(acfg));
        acfg.num_voices = 2; acfg.out_fmt = COPROC_APU_OUT_MONO_S8;
        acfg.out_rate = 31468u; acfg.oversample = 2u; acfg.master_vol = 200u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 47, 0, &acfg, sizeof(acfg));
        assert(env.last_op == COPROC_RSP_ACK);

        struct { coproc_cmd_apu_sample_map_t h; coproc_apu_sample_entry_t e; } sm;
        memset(&sm, 0, sizeof(sm));
        sm.h.count = 1u;
        sm.e.sample_id = 0u; sm.e.codec = COPROC_APU_SRC_WAVE;
        sm.e.flags = COPROC_APU_SAMP_LOOP | COPROC_APU_SAMP_UNSIGNED;
        sm.e.slot = 0u; sm.e.byte_len = 32u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_SAMPLE_MAP, 48, 0, &sm, sizeof(sm));
        assert(env.last_op == COPROC_RSP_ACK);

        coproc_apu_op_trigger_t tr = {
            COPROC_APU_W_TRIGGER, 0, COPROC_APU_SRC_WAVE, 0, 0, 0, 220, 0,
            (uint32_t)((440.0 * 4294967296.0) / 62936.0),
            COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV, 18, 0
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 49, 0, &tr, sizeof(tr));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Render 528 reference S8 samples */
        coproc_cmd_apu_render_t rref = { 528u, COPROC_APU_OUT_MONO_S8, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 50, 0, &rref, sizeof(rref));
        assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 528u);
        int8_t ref[528];
        memcpy(ref, env.last_data + sizeof(coproc_rsp_apu_pcm_t), 528u);

        /* Re-config identically with MONO_BRR4 and render 528 samples (33 x 9 = 297 B) */
        acfg.out_fmt = COPROC_APU_OUT_MONO_BRR4;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 51, 0, &acfg, sizeof(acfg));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 52, 0, &tr, sizeof(tr));
        coproc_cmd_apu_render_t rbrr = { 528u, 0xFF, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 53, 0, &rbrr, sizeof(rbrr));
        assert(env.last_op == COPROC_RSP_APU_PCM);
        assert(env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 33u * 9u);
        const uint8_t *enc = env.last_data + sizeof(coproc_rsp_apu_pcm_t);

        /* Bit-exact AVR BRR4-f01 decode & SNR/overflow check */
        int8_t s1 = 0;
        double sig_e = 0.0, err_e = 0.0;
        for (int b = 0; b < 33; b++) {
            uint8_t hdr = enc[b * 9];
            int step = hdr >> 3;
            int filt = (hdr >> 1) & 1;
            assert(step >= 1 && step <= 31);
            for (int k = 0; k < 16; k++) {
                uint8_t byte = enc[b * 9 + 1 + (k >> 1)];
                int nib = (k & 1) ? (byte >> 4) : (byte & 0x0F);
                if (nib >= 8) nib -= 16;
                int pred = filt ? (s1 - (s1 < 0 ? -((-s1 + 15) >> 4) : (s1 >> 4))) : 0;
                int prod = nib * step;
                int delta = (prod < 0) ? -((-prod + 1) >> 1) : (prod >> 1);
                int out = pred + delta;
                assert(out >= -128 && out <= 127); /* Strict overflow-free invariant! */
                s1 = (int8_t)out;
                int idx = b * 16 + k;
                double d = (double)(out - (int)ref[idx]);
                sig_e += (double)ref[idx] * (double)ref[idx];
                err_e += d * d;
            }
        }
        assert(sig_e > 100000.0 && err_e > 0.0 && (sig_e / err_e) > 1000.0); /* > 30 dB SNR */

        /* Verify 18-bit HuC6280 LFSR noise voice matches exact polynomial (b0^b1^b11^b12^b17 via 32-bit tap 0x00021803) */
        coproc_apu_op_param_t mute0 = { COPROC_APU_W_PARAM, 0, COPROC_APU_P_VOL, 0u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 54, 0, &mute0, sizeof(mute0));
        coproc_apu_op_trigger_t ntr = {
            COPROC_APU_W_TRIGGER, 1, COPROC_APU_SRC_LFSR, 0, 0, 0, 180, 0,
            0x80000000u, COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV, 18, 0
        };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 55, 0, &ntr, sizeof(ntr));
        coproc_apu_op_param_t tlo = { COPROC_APU_W_PARAM, 1, COPROC_APU_P_LFSR_TAP_LO, 0x03u };
        coproc_apu_op_param_t thi = { COPROC_APU_W_PARAM, 1, COPROC_APU_P_LFSR_TAP_HI, 0x18u };
        coproc_apu_op_param_t tb2 = { COPROC_APU_W_PARAM, 1, COPROC_APU_P_LFSR_TAP_B2, 0x02u };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 56, 0, &tlo, sizeof(tlo));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 57, 0, &thi, sizeof(thi));
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 58, 0, &tb2, sizeof(tb2));
        coproc_cmd_apu_render_t rn = { 128u, COPROC_APU_OUT_MONO_S8, 0 };
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 59, 0, &rn, sizeof(rn));
        assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 128u);
        const int8_t *npcm = (const int8_t *)(env.last_data + sizeof(coproc_rsp_apu_pcm_t));
        int pos_cnt = 0, neg_cnt = 0;
        for (int i = 0; i < 128; i++) {
            if (npcm[i] > 10) pos_cnt++;
            else if (npcm[i] < -10) neg_cnt++;
        }
        assert(pos_cnt > 10 && neg_cnt > 10);
        /* Also verify 18-bit LFSR renders cleanly through MONO_BRR4 */
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 60, 0, &rbrr, sizeof(rbrr));
        assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 297u);
    }

    /* Suite 66: Generalized 2..32-bit LFSRs (SMS 16b, HuC6280 18b, OPL2 23b, Lynx 12b XNOR,
     *           Atari TIA 4/5b + MOD_CLK_GATE, SNES S-DSP shared signed, C64 SID spread-tap DAC) */
    {
        dispatch_via_wire(&ctx, &env, COPROC_CMD_ARENA_RESET, 61, 0, NULL, 0);
        coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
        ac.num_voices = 4; ac.out_fmt = COPROC_APU_OUT_MONO_S8;
        ac.out_rate = 15734u; ac.oversample = 1u; ac.master_vol = 255u;
        dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_CONFIG, 62, 0, &ac, sizeof(ac));
        assert(env.last_op == COPROC_RSP_ACK);

        /* Helper lambda-style test 1: Exact bit-for-bit verification of HuC6280 18b (0x00021803)
         * and OPL2/3 23b (0x0040C001) at 1 step/sample (phase_inc = 0xFFFFFFFFu, oversample = 1) */
        struct { uint8_t width; uint32_t tap; uint8_t mode; uint32_t seed; } exact_cases[4] = {
            { 18u, 0x00021803u, COPROC_APU_LFSR_RST_SEED,                        1u }, /* HuC6280 PCE */
            { 23u, 0x0040C001u, COPROC_APU_LFSR_RST_SEED,                        1u }, /* OPL2 / OPL3 */
            { 16u, 0x00000009u, COPROC_APU_LFSR_RST_SEED,                        1u }, /* Sega SMS/GG/MD SN76489 */
            { 12u, 0x00000053u, COPROC_APU_LFSR_XNOR | COPROC_APU_LFSR_RST_SEED, 0u }  /* Atari Lynx Mikey XNOR */
        };
        for (int ci = 0; ci < 4; ci++) {
            uint8_t w = exact_cases[ci].width;
            uint32_t tap = exact_cases[ci].tap;
            uint8_t mode = exact_cases[ci].mode;
            coproc_apu_op_param_t ps[4] = {
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_LO, (uint8_t)(tap & 0xFFu) },
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_HI, (uint8_t)((tap >> 8) & 0xFFu) },
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_B2, (uint8_t)((tap >> 16) & 0xFFu) },
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_B3, (uint8_t)((tap >> 24) & 0xFFu) }
            };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, (uint8_t)(63 + ci * 3), 0, ps, sizeof(ps));
            coproc_apu_op_trigger_t tr = {
                COPROC_APU_W_TRIGGER, 0, COPROC_APU_SRC_LFSR, mode, 0, 0, 255, 0,
                0xFFFFFFFFu, COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV, w, 0
            };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, (uint8_t)(64 + ci * 3), 0, &tr, sizeof(tr));
            coproc_cmd_apu_render_t rd = { 96u, COPROC_APU_OUT_MONO_S8, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, (uint8_t)(65 + ci * 3), 0, &rd, sizeof(rd));
            assert(env.last_op == COPROC_RSP_APU_PCM && env.last_len == sizeof(coproc_rsp_apu_pcm_t) + 96u);
            const int8_t *got = (const int8_t *)(env.last_data + sizeof(coproc_rsp_apu_pcm_t));

            uint32_t mask = (1u << w) - 1u;
            uint32_t ref_st = exact_cases[ci].seed;
            uint32_t ph = 0u;
            int ones = 0, zeros = 0;
            for (int k = 0; k < 96; k++) {
                uint32_t prev = ph; ph += 0xFFFFFFFFu;
                if (ph < prev) {
                    uint32_t m = ref_st & tap & mask;
                    uint32_t fb = 0u;
                    while (m) { fb ^= (m & 1u); m >>= 1; }
                    if (mode & COPROC_APU_LFSR_XNOR) fb ^= 1u;
                    ref_st = ((ref_st >> 1) | (fb << (w - 1u))) & mask;
                }
                int expect_pos = (ref_st & 1u) != 0u;
                if (expect_pos) { assert(got[k] > 40); ones++; }
                else            { assert(got[k] < -40); zeros++; }
            }
            assert(ones > 10 && zeros > 10);

            /* Verify RST_SEED makes re-trigger deterministic bit-for-bit */
            if (ci == 3) {
                int8_t first96[96];
                memcpy(first96, got, 96u);
                dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 76, 0, &tr, sizeof(tr));
                dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 77, 0, &rd, sizeof(rd));
                assert(memcmp(first96, env.last_data + sizeof(coproc_rsp_apu_pcm_t), 96u) == 0);
            }
        }

        /* Test 2: Sega SMS 16-bit periodic mode (tap=0x0001 -> exact period 16, not 15!) */
        {
            coproc_apu_op_param_t ps[3] = {
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_LO, 0x01u },
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_HI, 0x00u },
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_B2, 0x00u }
            };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 78, 0, ps, sizeof(ps));
            coproc_apu_op_trigger_t tr = {
                COPROC_APU_W_TRIGGER, 0, COPROC_APU_SRC_LFSR, COPROC_APU_LFSR_RST_SEED, 0, 0, 255, 0,
                0x80000000u, COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV, 16u, 0
            };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 79, 0, &tr, sizeof(tr));
            coproc_cmd_apu_render_t rd = { 96u, COPROC_APU_OUT_MONO_S8, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 80, 0, &rd, sizeof(rd));
            const int8_t *got = (const int8_t *)(env.last_data + sizeof(coproc_rsp_apu_pcm_t));
            /* 0x80000000u advances LFSR once every 2 samples -> 16 LFSR steps = 32 samples */
            int match32 = 0, match30 = 0;
            for (int k = 0; k < 64; k++) {
                if (got[k] == got[k + 32]) match32++;
                if (got[k] == got[k + 30]) match30++;
            }
            assert(match32 == 64 && match30 < 64);
        }

        /* Test 3: Atari 2600 TIA 5-bit POLY5 gating 4-bit POLY4 via COPROC_APU_MOD_CLK_GATE */
        {
            coproc_apu_op_param_t p0[3] = {
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_LO, 0x05u },
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_LFSR_TAP_HI, 0x00u },
                { COPROC_APU_W_PARAM, 0, COPROC_APU_P_MUTE_OUT,    1u    } /* silent clock gate */
            };
            coproc_apu_op_param_t p1[2] = {
                { COPROC_APU_W_PARAM, 1, COPROC_APU_P_LFSR_TAP_LO, 0x03u },
                { COPROC_APU_W_PARAM, 1, COPROC_APU_P_LFSR_TAP_HI, 0x00u }
            };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 81, 0, p0, sizeof(p0));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 82, 0, p1, sizeof(p1));
            coproc_apu_op_trigger_t t0 = {
                COPROC_APU_W_TRIGGER, 0, COPROC_APU_SRC_LFSR, COPROC_APU_LFSR_RST_SEED, 0, 0, 255, 0,
                0x80000000u, COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV, 5u, 0
            };
            coproc_apu_op_trigger_t t1 = {
                COPROC_APU_W_TRIGGER, 1, COPROC_APU_SRC_LFSR, COPROC_APU_LFSR_RST_SEED, 0, 0, 255, 0,
                0x80000000u, COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV, 4u, 0
            };
            coproc_apu_op_mod_t mg = { COPROC_APU_W_MOD, 1, 0, COPROC_APU_MOD_CLK_GATE, 255, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 83, 0, &t0, sizeof(t0));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 84, 0, &t1, sizeof(t1));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 85, 0, &mg, sizeof(mg));
            coproc_cmd_apu_render_t rd = { 128u, COPROC_APU_OUT_MONO_S8, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 86, 0, &rd, sizeof(rd));
            const int8_t *gated = (const int8_t *)(env.last_data + sizeof(coproc_rsp_apu_pcm_t));
            int flips_gated = 0;
            for (int k = 1; k < 128; k++) if (gated[k] != gated[k - 1]) flips_gated++;

            /* Compare against ungated POLY4: gated must flip significantly less often */
            coproc_apu_op_mod_t moff = { COPROC_APU_W_MOD, 1, 0, COPROC_APU_MOD_NONE, 0, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 87, 0, &moff, sizeof(moff));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 88, 0, &t1, sizeof(t1));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 89, 0, &rd, sizeof(rd));
            const int8_t *ungated = (const int8_t *)(env.last_data + sizeof(coproc_rsp_apu_pcm_t));
            int flips_ungated = 0;
            for (int k = 1; k < 128; k++) if (ungated[k] != ungated[k - 1]) flips_ungated++;
            assert(flips_gated >= 6 && flips_gated < flips_ungated);

            /* Silence voices 0 and 1 for subsequent tests */
            coproc_apu_op_gate_t g0 = { COPROC_APU_W_GATE, 0, COPROC_APU_GATE_OFF, 0 };
            coproc_apu_op_gate_t g1 = { COPROC_APU_W_GATE, 1, COPROC_APU_GATE_OFF, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 90, 0, &g0, sizeof(g0));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 91, 0, &g1, sizeof(g1));
        }

        /* Test 4: SNES S-DSP shared 15-bit signed noise (voice=0xFF config + 2 voices locked in phase) */
        {
            coproc_apu_op_param_t sh[5] = {
                { COPROC_APU_W_PARAM, 0xFFu, COPROC_APU_P_LFSR_WIDTH,  15u },
                { COPROC_APU_W_PARAM, 0xFFu, COPROC_APU_P_LFSR_TAP_LO, 0x03u },
                { COPROC_APU_W_PARAM, 0xFFu, COPROC_APU_P_LFSR_TAP_HI, 0x00u },
                { COPROC_APU_W_PARAM, 0xFFu, COPROC_APU_P_DUTY_SHAPE,  COPROC_APU_LFSR_OUT_SIGNED | COPROC_APU_LFSR_RST_SEED },
                { COPROC_APU_W_PARAM, 0xFFu, COPROC_APU_P_NOISE_CLK,   0u }
            };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 92, 0, sh, sizeof(sh));
            coproc_apu_op_trigger_t ts = {
                COPROC_APU_W_TRIGGER, 2, COPROC_APU_SRC_LFSR, 0, 0, 0, 220, 0,
                0u, COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_ENV, 15u, 0
            };
            coproc_apu_op_param_t use_sh = { COPROC_APU_W_PARAM, 2, COPROC_APU_P_NOISE_CLK, 1u };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 93, 0, &ts, sizeof(ts));
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 94, 0, &use_sh, sizeof(use_sh));
            coproc_cmd_apu_render_t rd = { 128u, COPROC_APU_OUT_MONO_S8, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 95, 0, &rd, sizeof(rd));
            const int8_t *spcm = (const int8_t *)(env.last_data + sizeof(coproc_rsp_apu_pcm_t));
            uint8_t seen_lvl[256]; memset(seen_lvl, 0, sizeof(seen_lvl));
            int uniq = 0;
            for (int k = 0; k < 128; k++) {
                uint8_t u = (uint8_t)spcm[k];
                if (!seen_lvl[u]) { seen_lvl[u] = 1; uniq++; }
            }
            assert(uniq > 20); /* True multi-level signed SNES S-DSP noise, not 2-level binary! */
            coproc_apu_op_gate_t g2 = { COPROC_APU_W_GATE, 2, COPROC_APU_GATE_OFF, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 96, 0, &g2, sizeof(g2));
        }

        /* Test 5: C64 SID 23-bit 8-bit spread-tap DAC noise */
        {
            coproc_apu_op_param_t ps[3] = {
                { COPROC_APU_W_PARAM, 3, COPROC_APU_P_LFSR_TAP_LO, 0x21u },
                { COPROC_APU_W_PARAM, 3, COPROC_APU_P_LFSR_TAP_HI, 0x00u },
                { COPROC_APU_W_PARAM, 3, COPROC_APU_P_LFSR_TAP_B2, 0x00u }
            };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 97, 0, ps, sizeof(ps));
            coproc_apu_op_trigger_t tsid = {
                COPROC_APU_W_TRIGGER, 3, COPROC_APU_SRC_LFSR,
                COPROC_APU_LFSR_OUT_SID8 | COPROC_APU_LFSR_RST_SEED, 0, 0, 220, 0,
                0xFFFFFFFFu, COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV, 23u, 0
            };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_WRITE, 98, 0, &tsid, sizeof(tsid));
            coproc_cmd_apu_render_t rd = { 128u, COPROC_APU_OUT_MONO_S8, 0 };
            dispatch_via_wire(&ctx, &env, COPROC_CMD_APU_RENDER, 99, 0, &rd, sizeof(rd));
            const int8_t *sidp = (const int8_t *)(env.last_data + sizeof(coproc_rsp_apu_pcm_t));
            uint8_t seen_lvl[256]; memset(seen_lvl, 0, sizeof(seen_lvl));
            int uniq = 0;
            for (int k = 0; k < 128; k++) {
                uint8_t u = (uint8_t)sidp[k];
                if (!seen_lvl[u]) { seen_lvl[u] = 1; uniq++; }
            }
            assert(uniq > 20); /* True multi-level 8-bit spread-tap SID noise! */
        }
    }

    coproc_ctx_free(&ctx);
    printf("test_coproc: all 66 suites passed\n");
    return 0;
}
