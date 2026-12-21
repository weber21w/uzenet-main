#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../include/uzenet_coproc.h"
#include "../client/un_coproc_avr.h"

/* End-to-end loopback: AVR client (un_coproc_avr.h) <-> ESP coprocessor (uzenet_coproc.c) */
typedef struct {
    coproc_rx_t  esp_rx;
    ucp_avr_rx_t avr_rx;
    uint8_t      avr_buf[COPROC_MAX_FRAME_BYTES];
    uint8_t      tx_wire[COPROC_MAX_FRAME_BYTES];
    uint16_t     tx_len;
    int          avr_got;
    uint16_t     mmio_hits;
    uint16_t     last_addr;
    uint8_t      last_val;
    uint32_t     last_baud;
    coproc_ctx_t ctx;
} loop_t;

static void avr_put(void *user, uint8_t b) {
    loop_t *L = (loop_t *)user;
    assert(L->tx_len < sizeof(L->tx_wire));
    L->tx_wire[L->tx_len++] = b;
}

static void esp_send(void *user, uint8_t op, uint8_t seq, const void *d, uint16_t n) {
    loop_t *L = (loop_t *)user;
    uint8_t frame[COPROC_MAX_FRAME_BYTES];
    uint16_t fn;
    if (L->esp_rx.hdr.magic == COPROC_SYNC_SHORT && n <= 255u) {
        fn = coproc_encode_short(op, d, (uint8_t)n, frame, sizeof(frame));
    } else {
        uint8_t flags = (uint8_t)(L->esp_rx.hdr.flags & COPROC_FLAG_NO_CRC);
        fn = coproc_encode_frame(op, seq, flags, d, n, frame, sizeof(frame));
    }
    assert(fn > 0);
    for (uint16_t i = 0; i < fn; i++) {
        if (ucp_avr_rx_feed(&L->avr_rx, frame[i])) L->avr_got = 1;
    }
}

static int mock_set_baud(void *user, uint32_t baud) {
    ((loop_t *)user)->last_baud = baud;
    return 0;
}

static void pump(loop_t *L) {
    L->avr_got = 0;
    for (uint16_t i = 0; i < L->tx_len; i++) {
        if (coproc_rx_feed(&L->esp_rx, L->tx_wire[i])) {
            coproc_handle_packet(&L->ctx, &L->esp_rx.hdr,
                                 L->esp_rx.buf + COPROC_HDR_SIZE, esp_send);
        }
    }
    L->tx_len = 0;
}

static void mixer_cb(void *user, uint16_t addr, uint8_t val) {
    loop_t *L = (loop_t *)user;
    L->mmio_hits++;
    L->last_addr = addr;
    L->last_val = val;
}

int main(void) {
    static uint8_t arena[16384];
    static loop_t L;
    memset(&L, 0, sizeof(L));
    coproc_platform_t plat; memset(&plat, 0, sizeof(plat));
    plat.user = &L;
    plat.set_baud_fn = mock_set_baud;
    plat.cpu_mhz = 160;
    coproc_ctx_init(&L.ctx, &plat, arena, sizeof(arena));
    coproc_rx_reset(&L.esp_rx);
    ucp_avr_rx_init(&L.avr_rx, L.avr_buf, sizeof(L.avr_buf));

    /* 1. PING with CRC, then NO_CRC */
    ucp_avr_ping(1, 0, avr_put, &L);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.opcode == COPROC_RSP_PONG && L.avr_rx.hdr.seq == 1);

    ucp_avr_ping(2, COPROC_FLAG_NO_CRC, avr_put, &L);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.opcode == COPROC_RSP_PONG &&
           L.avr_rx.hdr.seq == 2 && (L.avr_rx.hdr.flags & COPROC_FLAG_NO_CRC));

    /* 2. SET_BAUD + PA7_MODE */
    ucp_avr_set_baud(3, 1789772u, 0, avr_put, &L);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.opcode == COPROC_RSP_ACK && L.last_baud == 1789772u);

    ucp_avr_pa7_mode(4, COPROC_PA7_TX_ARM, 0, 64, 0, avr_put, &L);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.opcode == COPROC_RSP_ACK && L.ctx.pa7_mode == COPROC_PA7_TX_ARM);

    /* 3. FB DIRTY_XOR decode round-trip (16x8 8bpp) */
    coproc_cmd_fb_config_t cfg; memset(&cfg, 0, sizeof(cfg));
    cfg.width = 16; cfg.height = 8; cfg.out_fmt = COPROC_FMT_8BPP;
    cfg.flags = COPROC_FB_FLAG_KEEP_PREV;
    ucp_avr_tx_frame(COPROC_CMD_FB_CONFIG, 5, 0, &cfg, sizeof(cfg), avr_put, &L);
    pump(&L);
    coproc_fb_op_rect_t rc = { COPROC_FB_OP_RECT, 0x5A, 2, 1, 6, 3 };
    ucp_avr_tx_frame(COPROC_CMD_FB_DRAW, 6, 0, &rc, sizeof(rc), avr_put, &L);
    pump(&L);
    coproc_cmd_fb_read_lines_t rl = { 0, 8, COPROC_FB_PACK_DIRTY_XOR, 0 };
    ucp_avr_tx_frame(COPROC_CMD_FB_READ_LINES, 7, 0, &rl, sizeof(rl), avr_put, &L);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.opcode == COPROC_RSP_FB_LINES);
    uint8_t dec_fb[16 * 8]; memset(dec_fb, 0, sizeof(dec_fb));
    coproc_rsp_fb_lines_t fl; memcpy(&fl, ucp_avr_rx_payload(&L.avr_rx), sizeof(fl));
    uint16_t upd = ucp_avr_decode_fb_lines(&fl, ucp_avr_rx_payload(&L.avr_rx) + sizeof(fl),
                                           (uint16_t)(L.avr_rx.hdr.length - sizeof(fl)), dec_fb, 1);
    assert(upd == 3 && memcmp(dec_fb, L.ctx.fb_pixels, sizeof(dec_fb)) == 0);

    /* 4. BTC4 + delta decode round-trip */
    cfg.flags = 0;
    ucp_avr_tx_frame(COPROC_CMD_FB_CONFIG, 8, 0, &cfg, sizeof(cfg), avr_put, &L);
    pump(&L);
    ucp_avr_tx_frame(COPROC_CMD_FB_DRAW, 9, 0, &rc, sizeof(rc), avr_put, &L);
    pump(&L);
    rl.pack_mode = COPROC_FB_PACK_BTC4; rl.reserved = COPROC_FB_READ_DELTA;
    ucp_avr_tx_frame(COPROC_CMD_FB_READ_LINES, 10, 0, &rl, sizeof(rl), avr_put, &L);
    pump(&L);
    uint8_t btc_fb[16 * 8]; memset(btc_fb, 0, sizeof(btc_fb));
    memcpy(&fl, ucp_avr_rx_payload(&L.avr_rx), sizeof(fl));
    uint16_t blk = ucp_avr_decode_btc4(&fl, ucp_avr_rx_payload(&L.avr_rx) + sizeof(fl),
                                       (uint16_t)(L.avr_rx.hdr.length - sizeof(fl)),
                                       btc_fb, 16, 8, 1);
    assert(blk > 0 && btc_fb[2 * 16 + 4] == 0x5A && btc_fb[0] == 0x00);

    /* 5. SM83 writes audio register -> MMIO_LOG drain -> AVR mixer callback */
    uint8_t mem[512]; memset(mem, 0, sizeof(mem));
    uint8_t prog[] = { 0x3E, 0x7E, 0xE0, 0x11, 0x76 }; /* LD A,0x7E; LDH (0x11),A; HALT */
    memcpy(mem, prog, sizeof(prog));
    coproc_cmd_arena_load_t al = { 0, COPROC_BUF_CPU_MEM, 0, sizeof(mem) };
    uint8_t abuf[sizeof(al) + sizeof(mem)];
    memcpy(abuf, &al, sizeof(al)); memcpy(abuf + sizeof(al), mem, sizeof(mem));
    ucp_avr_tx_frame(COPROC_CMD_ARENA_LOAD, 11, 0, abuf, sizeof(abuf), avr_put, &L);
    pump(&L);
    coproc_cmd_cpu_config_t cc = { COPROC_CPU_Z80, 0, 0, 0x01FF,
                                   COPROC_CPU_CFG_RESET | COPROC_CPU_CFG_SM83 };
    ucp_avr_tx_frame(COPROC_CMD_CPU_CONFIG, 12, 0, &cc, sizeof(cc), avr_put, &L);
    pump(&L);
    ucp_avr_mmio_log_req(13, 1, COPROC_MMIO_LOG_PASS_THROUGH, 0xFF10, 0xFF3F, 0, avr_put, &L);
    pump(&L);
    coproc_cmd_cpu_step_t cs = { 100, 0, 0 };
    ucp_avr_tx_frame(COPROC_CMD_CPU_STEP, 14, 0, &cs, sizeof(cs), avr_put, &L);
    pump(&L);
    ucp_avr_mmio_log_req(15, 1, COPROC_MMIO_LOG_DRAIN, 0xFF10, 0xFF3F, 0, avr_put, &L);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.opcode == COPROC_RSP_MMIO_LOG);
    ucp_avr_apply_mmio_log(ucp_avr_rx_payload(&L.avr_rx), L.avr_rx.hdr.length, mixer_cb, &L);
    assert(L.mmio_hits == 1 && L.last_addr == 0xFF11 && L.last_val == 0x7E);

    /* 6. 0xA6 short frame PING + payload command + compact MMIO_LOG round-trip */
    ucp_avr_tx_short(COPROC_CMD_PING, NULL, 0, avr_put, &L);
    assert(L.tx_len == 3 && L.tx_wire[0] == COPROC_SYNC_SHORT);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.magic == COPROC_SYNC_SHORT &&
           L.avr_rx.hdr.opcode == COPROC_RSP_PONG);

    uint8_t sb[8] = {
        (uint8_t)(1789772u & 0xFFu), (uint8_t)((1789772u >> 8) & 0xFFu),
        (uint8_t)((1789772u >> 16) & 0xFFu), (uint8_t)(1789772u >> 24),
        0, 0, 0, 0
    };
    L.last_baud = 0;
    ucp_avr_tx_short(COPROC_CMD_SET_BAUD, sb, sizeof(sb), avr_put, &L);
    assert(L.tx_len == 11);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.magic == COPROC_SYNC_SHORT &&
           L.avr_rx.hdr.opcode == COPROC_RSP_ACK && L.last_baud == 1789772u);

    cc.flags = COPROC_CPU_CFG_RESET | COPROC_CPU_CFG_SM83;
    ucp_avr_tx_short(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), avr_put, &L);
    pump(&L);
    ucp_avr_tx_short(COPROC_CMD_CPU_STEP, &cs, sizeof(cs), avr_put, &L);
    pump(&L);
    uint8_t mreq[8] = {
        1, COPROC_MMIO_LOG_PASS_THROUGH | COPROC_MMIO_LOG_DRAIN | COPROC_MMIO_LOG_COMPACT,
        0x10, 0xFF, 0x3F, 0xFF, 0, 0
    };
    ucp_avr_tx_short(COPROC_CMD_CPU_MMIO_LOG, mreq, sizeof(mreq), avr_put, &L);
    pump(&L);
    assert(L.avr_got && L.avr_rx.hdr.magic == COPROC_SYNC_SHORT &&
           L.avr_rx.hdr.opcode == COPROC_RSP_MMIO_LOG_COMPACT &&
           L.avr_rx.hdr.length == sizeof(coproc_rsp_mmio_log_t) + 2u);
    L.mmio_hits = 0; L.last_addr = 0; L.last_val = 0;
    ucp_avr_apply_mmio_log_compact(ucp_avr_rx_payload(&L.avr_rx), L.avr_rx.hdr.length,
                                   0xFF10u, mixer_cb, &L);
    assert(L.mmio_hits == 1 && L.last_addr == 0xFF11u && L.last_val == 0x7Eu);

    /* 7. Verify CRC-8/MAXIM (both LUT and bit-loop) against reference bit loop */
    for (uint16_t b = 0; b < 256u; b++) {
        uint8_t ref = (uint8_t)(0x5Au ^ (uint8_t)b);
        for (uint8_t i = 0; i < 8u; i++) {
            ref = (ref & 1u) ? (uint8_t)((ref >> 1) ^ 0x8Cu) : (uint8_t)(ref >> 1);
        }
        assert(ucp_avr_crc8_update(0x5Au, (uint8_t)b) == ref);
    }

    coproc_ctx_free(&L.ctx);
    printf("test_coproc_client: all 7 loopback tests passed (CRC8_FAST=%d)\n", UCP_AVR_CRC8_FAST);
    return 0;
}
