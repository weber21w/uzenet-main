/* COPROC_FB_PACK_RUN4 / DIRTY_RUN4: every readback command, decoded with the AVR client's
 * code, must give the same picture as RAW, and no line may exceed raw + 2 bytes. */
#include "uzenet_coproc.h"
#define UCP_AVR_RUN4 1
#include "../client/un_coproc_avr.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static coproc_ctx_t C;
static uint8_t g_op[32], g_rsp[32][COPROC_MAX_PAYLOAD + 8];
static uint16_t g_len[32], g_n;

static void on_send(void *u, uint8_t op, uint8_t seq, const void *d, uint16_t n) {
    (void)u; (void)seq;
    assert(g_n < 32u && n <= COPROC_MAX_PAYLOAD);
    g_op[g_n] = op; g_len[g_n] = n;
    if (n) memcpy(g_rsp[g_n], d, n);
    g_n++;
}

static void cmd(uint8_t op, const void *p, uint16_t n) {
    coproc_hdr_t h; memset(&h, 0, sizeof(h));
    h.magic = COPROC_SYNC_MAGIC; h.opcode = op; h.seq = 1; h.length = n;
    g_n = 0;
    coproc_handle_packet(&C, &h, (const uint8_t *)p, on_send);
}

static uint32_t g_seed = 1;
static uint32_t rnd(uint32_t n) { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) % n; }

static uint16_t config(uint16_t w, uint16_t h, uint8_t fmt, uint8_t flags) {
    coproc_cmd_fb_config_t cfg; memset(&cfg, 0, sizeof(cfg));
    cfg.width = w; cfg.height = h; cfg.out_fmt = fmt; cfg.flags = flags;
    cmd(COPROC_CMD_FB_CONFIG, &cfg, sizeof(cfg));
    assert(C.fb_pixels);
    return (uint16_t)(fmt == COPROC_FMT_8BPP ? w : fmt == COPROC_FMT_4BPP ? (w + 1u) / 2u :
                      fmt == COPROC_FMT_2BPP ? (w + 3u) / 4u : (w + 7u) / 8u);
}

static void draw(uint16_t w, uint16_t h, unsigned count, unsigned maxw) {
    uint8_t list[1200]; uint16_t n = 0;
    for (unsigned i = 0; i < count && n + sizeof(coproc_fb_op_rect_t) <= sizeof(list); i++) {
        coproc_fb_op_rect_t r = { COPROC_FB_OP_RECT, (uint8_t)rnd(256), (int16_t)rnd(w), (int16_t)rnd(h),
                                  (uint16_t)(1u + rnd(maxw)), (uint16_t)(1u + rnd(maxw)) };
        memcpy(list + n, &r, sizeof(r)); n = (uint16_t)(n + sizeof(r));
    }
    cmd(COPROC_CMD_FB_DRAW, list, n);
}

static void *test_alloc(void *u, size_t n) { (void)u; return malloc(n); }
static void test_free(void *u, void *p) { (void)u; free(p); }

static uint8_t g_raw[32768], g_got[32768];

/* Read the whole picture with FB_READ_LINES into dst; returns body bytes. */
static uint32_t read_all(uint16_t h, uint8_t mode, uint8_t *dst) {
    uint32_t bytes = 0;
    for (uint16_t y = 0; y < h;) {
        coproc_cmd_fb_read_lines_t rl = { y, (uint16_t)(h - y), mode, 0 };
        cmd(COPROC_CMD_FB_READ_LINES, &rl, sizeof(rl));
        assert(g_n == 1u && g_op[0] == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t r; memcpy(&r, g_rsp[0], sizeof(r));
        assert(r.pack_mode == mode && r.start_line == y && r.line_count);
        uint16_t body = (uint16_t)(g_len[0] - sizeof(r));
        assert(body <= (uint32_t)r.line_count * (r.raw_stride + 2u) + (r.line_count + 7u) / 8u);
        ucp_avr_decode_fb_lines(&r, g_rsp[0] + sizeof(r), body, dst, 1);
        y = (uint16_t)(y + r.line_count); bytes += body;
    }
    return bytes;
}

static uint16_t line(const uint8_t *px, uint16_t stride, const uint8_t **body) {
    memcpy(C.fb_pixels, px, stride);
    coproc_cmd_fb_read_lines_t rl = { 0, 1, COPROC_FB_PACK_RUN4, 0 };
    cmd(COPROC_CMD_FB_READ_LINES, &rl, sizeof(rl));
    *body = g_rsp[0] + sizeof(coproc_rsp_fb_lines_t);
    return (uint16_t)(g_len[0] - sizeof(coproc_rsp_fb_lines_t));
}

int main(void) {
    static uint8_t arena[1024];
    coproc_platform_t plat; memset(&plat, 0, sizeof(plat));
    plat.alloc_fn = test_alloc; plat.free_fn = test_free;
    coproc_ctx_init(&C, &plat, arena, sizeof(arena));
    const uint8_t *b;

    /* 1. exact bytes */
    config(16, 1, COPROC_FMT_4BPP, COPROC_FB_FLAG_PACKED_4BPP);
    assert(line((const uint8_t *)"\x33\x33\x33\x33\x33\x33\x33\x33", 8, &b) == 1 && b[0] == 0x30);
    assert(line((const uint8_t *)"\x12\x22\x20\x00\x00\x00\x00\x00", 8, &b) == 3 && !memcmp(b, "\x11\x24\x00", 3));
    assert(line((const uint8_t *)"\x44\x44\x44\x44\x44\x44\x44\x45", 8, &b) == 3 && !memcmp(b, "\x4F\x0F\x50", 3));
    assert(line((const uint8_t *)"\x12\x34\x56\x78\x9A\xBC\xDE\xF0", 8, &b) == 10 && !memcmp(b, "\x0F\x00\x12\x34", 4));
    config(600, 1, COPROC_FMT_4BPP, COPROC_FB_FLAG_PACKED_4BPP);
    static uint8_t wide[300]; memset(wide, 0x77, sizeof(wide)); wide[299] = 0x78;
    assert(line(wide, 300, &b) == 7 && !memcmp(b, "\x7F\xFF\x7F\xFF\x7F\x59\x80", 7));

    /* 2. random pictures, every format and command */
    static const uint8_t fmts[4] = { COPROC_FMT_4BPP, COPROC_FMT_8BPP, COPROC_FMT_2BPP, COPROC_FMT_1BPP };
    unsigned pictures = 0;
    for (unsigned it = 0; it < 1600; it++) {
        uint16_t w = (uint16_t)(1u + rnd(170)), h = (uint16_t)(1u + rnd(90));
        uint8_t fmt = fmts[it & 3u];
        uint16_t st = config(w, h, fmt, (uint8_t)(((it & 4u) ? COPROC_FB_FLAG_KEEP_PREV : 0) |
                             ((it & 16u) && fmt == COPROC_FMT_4BPP ? COPROC_FB_FLAG_PACKED_4BPP : 0)));
        draw(w, h, 1u + rnd(100), (it & 8u) ? 3 : 60);
        memset(g_got, 0xEE, sizeof(g_got));
        read_all(h, COPROC_FB_PACK_RAW, g_raw);
        read_all(h, COPROC_FB_PACK_RUN4, g_got);
        assert(!memcmp(g_raw, g_got, (size_t)st * h));

        /* part of each row */
        coproc_cmd_fb_read_rect_t rr; memset(&rr, 0, sizeof(rr));
        rr.x_byte = (uint16_t)rnd(st); rr.w_bytes = (uint16_t)(1u + rnd((uint32_t)st - rr.x_byte));
        rr.start_line = (uint16_t)rnd(h); rr.line_count = 5; rr.pack_mode = COPROC_FB_PACK_RUN4;
        cmd(COPROC_CMD_FB_READ_RECT, &rr, sizeof(rr));
        coproc_rsp_fb_lines_t r; memcpy(&r, g_rsp[0], sizeof(r));
        assert(g_n == 1u && r.raw_stride == rr.w_bytes);
        uint16_t pos = sizeof(r); uint8_t row[256];
        for (uint16_t i = 0; i < r.line_count; i++) {
            pos = (uint16_t)(pos + ucp_avr_decode_run4_line(g_rsp[0] + pos, (uint16_t)(g_len[0] - pos), row, r.raw_stride));
            assert(!memcmp(row, g_raw + (size_t)(rr.start_line + i) * st + rr.x_byte, r.raw_stride));
        }
        assert(pos == g_len[0]);

        /* changed rows only, by lines, stream and batch. The first read starts from a black
         * picture, as KEEP_PREV does: changes are against what this mode last sent. */
        memset(g_got, 0, sizeof(g_got));
        read_all(h, COPROC_FB_PACK_DIRTY_RUN4, g_got);
        assert(!memcmp(g_raw, g_got, (size_t)st * h));
        for (unsigned way = 0; way < 3; way++) {
            draw(w, h, 1u + rnd(3), 9);
            memcpy(g_raw, g_got, sizeof(g_raw));
            if (way == 0) {
                read_all(h, COPROC_FB_PACK_DIRTY_RUN4, g_got);
            } else if (way == 1) {
                coproc_cmd_fb_read_stream_t rs; memset(&rs, 0, sizeof(rs));
                rs.line_count = h; rs.chunk_rows = 16; rs.pack_mode = COPROC_FB_PACK_DIRTY_RUN4;
                cmd(COPROC_CMD_FB_READ_STREAM, &rs, sizeof(rs));
                for (uint16_t k = 0; k < g_n; k++) {
                    memcpy(&r, g_rsp[k], sizeof(r));
                    assert(g_op[k] == COPROC_RSP_FB_LINES && r.pack_mode == COPROC_FB_PACK_DIRTY_RUN4);
                    ucp_avr_decode_fb_lines(&r, g_rsp[k] + sizeof(r), (uint16_t)(g_len[k] - sizeof(r)), g_got, 1);
                }
            } else {
                coproc_cmd_fb_read_dirty_batch_t br; memset(&br, 0, sizeof(br));
                br.strip_lines = 8; br.pack_mode = COPROC_FB_PACK_DIRTY_RUN4; br.flags = COPROC_FB_BATCH_AUTO_DIRTY;
                for (unsigned guard = 0;; guard++) {
                    assert(guard < 40u);
                    cmd(COPROC_CMD_FB_READ_DIRTY_BATCH, &br, sizeof(br));
                    coproc_rsp_fb_batch_t m; memcpy(&m, g_rsp[0], sizeof(m));
                    assert(g_op[0] == COPROC_RSP_FB_BATCH && m.pack_mode == COPROC_FB_PACK_DIRTY_RUN4);
                    if (!m.strips_sent) break;
                    uint16_t p = sizeof(m);
                    for (uint8_t k = 0; k < m.strips_sent; k++) {
                        coproc_fb_batch_strip_t sh; memcpy(&sh, g_rsp[0] + p, sizeof(sh)); p = (uint16_t)(p + sizeof(sh));
                        coproc_rsp_fb_lines_t v = { (uint16_t)(sh.strip_idx * 8u), sh.line_count, st, fmt, m.pack_mode };
                        ucp_avr_decode_fb_lines(&v, g_rsp[0] + p, sh.data_len, g_got, 1);
                        p = (uint16_t)(p + sh.data_len);
                    }
                    assert(p == g_len[0]);
                    br.start_strip = m.next_strip;
                }
            }
            read_all(h, COPROC_FB_PACK_RAW, g_raw);
            assert(!memcmp(g_raw, g_got, (size_t)st * h));
            pictures++;
        }
    }

    /* 3. damaged input never writes outside one line */
    for (unsigned it = 0; it < 200000; it++) {
        uint8_t src[64], out[40]; uint16_t n = (uint16_t)rnd(65), st = (uint16_t)rnd(33);
        for (unsigned i = 0; i < sizeof(src); i++) src[i] = (uint8_t)rnd(256);
        memset(out, 0xEE, sizeof(out));
        assert(ucp_avr_decode_run4_line(src, n, out, st) <= n);
        for (unsigned i = st; i < sizeof(out); i++) assert(out[i] == 0xEE);
    }
    coproc_ctx_free(&C);
    printf("PASS: RUN4 exact bytes, %u changed pictures by lines/rect/stream/batch, damaged input\n", pictures);
    return 0;
}
