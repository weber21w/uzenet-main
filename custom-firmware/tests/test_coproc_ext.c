/* Tests for COPROC_CMD_INFLATE_STREAM and the APU features that came with
 * COPROC_APU_W_AT. With a file name: inflates that file every way there is, for
 * comparison with another inflater (see usage in main). */
#include "uzenet_coproc.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 4447 bytes of text, gzip -9 with a file name in the header */
#define FIX_LEN 4447u
static const uint8_t k_fix[959] = {
    31,139,8,8,0,0,0,0,2,255,115,111,110,103,46,118,103,109,0,237,
    87,187,110,20,49,20,237,16,186,63,64,201,86,108,129,132,198,111,91,162,
    164,227,43,172,104,162,141,178,202,74,100,21,122,186,180,144,142,130,154,31,
    225,83,40,144,72,129,4,66,84,204,204,245,227,120,188,212,52,145,54,19,
    143,125,125,159,231,92,123,142,187,113,243,246,205,197,113,220,28,206,55,199,
    195,213,184,185,58,92,92,143,155,179,253,225,236,50,141,143,147,76,220,12,
    180,44,243,194,245,254,226,108,68,249,105,247,244,227,49,47,42,71,168,42,
    171,143,141,80,228,73,167,41,78,227,44,3,218,121,51,123,120,115,152,167,
    133,16,52,9,242,20,186,25,147,0,110,225,21,161,253,162,63,233,221,157,
    10,50,121,34,188,161,44,184,31,111,198,61,184,191,203,83,49,253,151,82,
    210,60,203,118,121,19,219,229,241,41,191,164,9,196,187,171,62,94,207,153,
    89,101,77,6,75,172,244,88,106,197,219,78,85,44,110,148,82,139,83,249,
    47,174,156,70,35,202,13,196,198,113,109,81,154,125,66,15,39,131,122,112,
    172,125,150,169,113,176,91,57,130,52,63,139,104,173,137,147,193,42,48,61,
    140,25,180,204,171,218,11,42,17,114,88,184,121,53,57,189,26,225,23,167,
    166,33,22,1,117,162,93,126,26,99,8,162,136,13,200,248,185,44,23,163,
    38,72,98,195,156,214,8,145,231,228,47,59,172,204,37,46,69,44,63,76,
    208,244,106,173,37,128,60,82,131,101,48,18,54,235,6,69,80,246,68,170,
    158,14,73,90,15,40,157,89,87,8,148,2,101,89,199,181,237,113,194,51,
    253,147,119,123,161,9,115,93,237,35,182,208,195,197,35,111,68,130,70,205,
    106,39,132,149,102,189,222,123,66,66,213,109,243,8,21,226,51,72,67,117,
    61,54,72,40,176,193,205,193,74,224,233,226,11,240,2,195,207,42,67,8,
    144,190,76,63,204,123,95,94,101,169,54,37,92,136,25,76,85,155,83,132,
    53,41,94,99,122,83,155,74,109,79,12,84,8,86,176,135,124,72,121,171,
    48,23,218,81,108,52,198,210,3,214,245,17,94,19,246,218,154,35,108,72,
    197,47,118,86,202,92,116,200,38,54,8,60,95,152,97,210,180,5,47,216,
    101,131,208,149,83,135,13,134,74,143,64,135,113,12,16,75,149,80,146,114,
    196,144,16,124,102,51,169,119,218,64,160,101,246,163,135,29,82,137,103,244,
    208,48,30,67,239,114,135,77,68,235,134,246,181,36,177,52,31,76,157,246,
    109,103,239,157,66,105,100,153,17,142,112,109,5,175,2,190,234,129,49,153,
    255,133,79,248,138,228,173,68,53,65,16,182,32,76,49,178,165,88,98,1,
    43,61,97,143,47,133,78,200,47,64,155,95,172,101,210,215,134,180,42,21,
    246,50,190,136,12,146,146,166,156,85,132,30,242,143,205,56,21,26,86,254,
    227,248,88,157,95,206,89,42,167,87,15,75,100,92,106,122,66,209,169,51,
    9,141,2,58,82,95,54,3,229,43,8,166,20,11,2,177,207,214,188,207,
    197,159,148,231,43,0,176,13,129,193,10,130,212,77,29,193,63,44,127,79,
    238,96,197,9,132,174,79,37,232,18,203,48,4,79,181,209,96,210,16,201,
    8,163,68,111,67,43,60,149,48,17,252,72,74,39,225,196,104,218,43,196,
    8,73,23,67,88,23,181,189,32,163,161,56,181,90,75,29,251,17,234,152,
    10,40,147,240,5,10,59,196,114,245,181,235,172,82,14,4,199,100,46,246,
    234,58,210,222,82,29,245,103,98,135,48,36,245,114,85,157,239,241,139,84,
    190,155,98,245,219,75,177,82,162,57,62,98,123,199,198,232,39,97,235,169,
    131,225,201,38,159,25,164,135,116,189,107,177,95,177,83,91,17,175,104,45,
    105,5,142,53,208,16,80,236,153,118,1,47,145,216,188,177,99,224,152,37,
    141,200,29,0,243,137,41,71,99,229,8,55,70,209,246,231,135,39,227,246,
    245,231,119,31,95,61,250,245,244,247,173,60,252,185,123,255,253,254,254,229,
    249,167,231,63,30,223,125,219,126,189,253,114,121,249,236,197,241,225,211,238,
    225,211,238,225,211,238,191,126,218,253,5,208,120,82,171,95,17,0,0,
};

static uint8_t r_op, r_data[COPROC_MAX_PAYLOAD];
static uint16_t r_len;
static uint8_t arena[65536];
static coproc_ctx_t ctx;
static long heap_blocks;

static void send_fn(void *u, uint8_t op, uint8_t seq, const void *d, uint16_t n) {
    (void)u; (void)seq;
    r_op = op; r_len = n;
    assert(n <= sizeof(r_data));
    if (n && d) memcpy(r_data, d, n);
}
static void *t_alloc(void *u, size_t n) { (void)u; heap_blocks++; return malloc(n); }
static void t_free(void *u, void *p) { (void)u; if (p) heap_blocks--; free(p); }
static void cmd(uint8_t op, const void *p, uint16_t n) {
    coproc_hdr_t h = { COPROC_SYNC_MAGIC, op, 1, 0, n };
    uint8_t *q = (uint8_t *)malloc(n ? n : 1u); /* exact size, so a sanitizer sees overreads */
    assert(q);
    if (n) memcpy(q, p, n);
    r_op = 0;
    coproc_handle_packet(&ctx, &h, q, send_fn);
    free(q);
}
static void open_ctx(void) {
    static coproc_platform_t pl;
    pl.alloc_fn = t_alloc; pl.free_fn = t_free;
    coproc_ctx_init(&ctx, &pl, arena, sizeof(arena));
}
static void slot(uint8_t id, uint16_t size, const void *d, uint16_t n) {
    uint8_t b[6 + 1024] = { id, COPROC_BUF_RAW, 0, 0, (uint8_t)size, (uint8_t)(size >> 8) };
    if (n) memcpy(b + 6, d, n);
    cmd(COPROC_CMD_ARENA_LOAD, b, (uint16_t)(6u + n));
    assert(r_op == COPROC_RSP_ACK);
}

/* ---- inflate ----------------------------------------------------------- */
static uint32_t rnd_s = 1u;
static uint32_t rnd(uint32_t n) { rnd_s = rnd_s * 1103515245u + 12345u; return (rnd_s >> 8) % n; }

static uint8_t begin(uint8_t fmt, uint8_t sink, uint8_t sl, uint8_t bits, uint32_t limit) {
    coproc_cmd_infs_begin_t b = { COPROC_INFS_OP_BEGIN, fmt, sink, sl, 0, bits, 0, limit };
    cmd(COPROC_CMD_INFLATE_STREAM, &b, sizeof(b));
    return r_op;
}
/* Feed all of src as a program would, with packets of up to `most` bytes
 * (random sizes if rs), and put what comes back together in dst. */
static uint8_t inflate_all(uint8_t sink, const uint8_t *src, uint32_t n, uint32_t most, int rs, uint16_t max_out,
                           uint8_t *dst, uint32_t cap, uint32_t *out_n, coproc_rsp_inflate_t *r) {
    uint32_t at = 0, o = 0, idle = 0;
    for (;;) {
        uint8_t b[COPROC_MAX_PAYLOAD];
        uint32_t k = rs ? rnd(most + 1u) : most;
        if (k > n - at) k = n - at;
        coproc_cmd_infs_feed_t f = { COPROC_INFS_OP_FEED, 0, max_out };
        memcpy(b, &f, sizeof(f)); memcpy(b + sizeof(f), src + at, k);
        cmd(COPROC_CMD_INFLATE_STREAM, b, (uint16_t)(sizeof(f) + k));
        assert(r_op == COPROC_RSP_INFLATE && r_len >= sizeof(*r));
        memcpy(r, r_data, sizeof(*r));
        assert(r->consumed <= k);
        at += r->consumed;
        const uint8_t *p = r_data + sizeof(*r), *e = r_data + r_len;
        if (max_out) assert(e - p <= (max_out < 16 ? 16 : max_out));
        if (sink == COPROC_INFS_SINK_HOST) { assert(o + (uint32_t)(e - p) <= cap); memcpy(dst + o, p, (size_t)(e - p)); o += (uint32_t)(e - p); }
        else if (sink == COPROC_INFS_SINK_OPS) while (p < e) {
            uint32_t c = *p++;
            if (c < 0x80u) { c++; assert(p + c <= e && o + c <= cap); memcpy(dst + o, p, c); p += c; o += c; }
            else {
                assert(p + 2 <= e);
                uint32_t d = (uint32_t)p[0] | ((uint32_t)p[1] << 8); p += 2; c = (c & 0x7Fu) + 3u;
                assert(d && d <= o && o + c <= cap);
                while (c--) { dst[o] = dst[o - d]; o++; }
            }
        } else o = r->total_out;
        assert(o == r->total_out);
        if (r->status == COPROC_INFS_ST_NEED) {
            assert(r->consumed == k);
            if (at == n && ++idle > 2u) break; /* cut short */
        } else if (r->status != COPROC_INFS_ST_MORE) break;
    }
    *out_n = o;
    return r->status;
}
static uint32_t crc(const uint8_t *d, uint32_t n) {
    uint32_t c = 0xFFFFFFFFu;
    while (n--) { c ^= *d++; for (int i = 0; i < 8; i++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); }
    return ~c;
}

static void test_inflate(void) {
    static uint8_t out[70000];
    coproc_rsp_inflate_t r;
    uint32_t n, want;
    memcpy(&want, k_fix + sizeof(k_fix) - 8, 4);
    open_ctx();
    slot(2, 32768, NULL, 0);
    long blocks = heap_blocks;
    static const uint16_t most[] = { 1, 2, 7, 64, 300, 2000 }, outs[] = { 0, 16, 37, 256 };
    for (int sink = 0; sink < 3; sink++) for (unsigned i = 0; i < 6; i++) for (unsigned j = 0; j < 4; j++) for (int rs = 0; rs < 2; rs++) {
        assert(begin(COPROC_INFS_FMT_GZIP, (uint8_t)sink, 2, 15, 0) == COPROC_RSP_INFLATE);
        memset(out, 0, sizeof(out));
        uint8_t st = inflate_all((uint8_t)sink, k_fix, sizeof(k_fix), most[i], rs, outs[j], out, sizeof(out), &n, &r);
        assert(st == COPROC_INFS_ST_DONE && n == FIX_LEN && r.check == want);
        assert((r.flags & COPROC_INFS_FLAG_CHECKED) == (sink != COPROC_INFS_SINK_OPS));
        if (sink == COPROC_INFS_SINK_SLOT) memcpy(out, arena + ctx.slots[2].offset, n);
        assert(crc(out, n) == want);
        /* DONE stays DONE */
        coproc_cmd_infs_feed_t f = { COPROC_INFS_OP_FEED, 0, 0 };
        cmd(COPROC_CMD_INFLATE_STREAM, &f, sizeof(f));
        assert(r_data[0] == COPROC_INFS_ST_DONE);
    }
    /* A window that is too small, output that is too long, a damaged checksum */
    begin(COPROC_INFS_FMT_GZIP, COPROC_INFS_SINK_HOST, 2, 8, 0);
    assert(inflate_all(0, k_fix, sizeof(k_fix), 500, 0, 0, out, sizeof(out), &n, &r) == COPROC_INFS_ST_WINDOW);
    for (int sink = 0; sink < 3; sink++) {
        begin(COPROC_INFS_FMT_GZIP, (uint8_t)sink, 2, 15, FIX_LEN - 1u);
        assert(inflate_all((uint8_t)sink, k_fix, sizeof(k_fix), 500, 0, 0, out, sizeof(out), &n, &r) == COPROC_INFS_ST_FULL && n < FIX_LEN);
        begin(COPROC_INFS_FMT_GZIP, (uint8_t)sink, 2, 15, FIX_LEN);
        assert(inflate_all((uint8_t)sink, k_fix, sizeof(k_fix), 500, 0, 0, out, sizeof(out), &n, &r) == COPROC_INFS_ST_DONE);
    }
    static uint8_t bad[sizeof(k_fix)];
    memcpy(bad, k_fix, sizeof(bad)); bad[sizeof(bad) - 8] ^= 1u;
    begin(COPROC_INFS_FMT_GZIP, COPROC_INFS_SINK_HOST, 2, 15, 0);
    assert(inflate_all(0, bad, sizeof(bad), 500, 0, 0, out, sizeof(out), &n, &r) == COPROC_INFS_ST_CHECK);
    begin(COPROC_INFS_FMT_ZLIB, COPROC_INFS_SINK_HOST, 2, 15, 0);
    assert(inflate_all(0, k_fix, sizeof(k_fix), 500, 0, 0, out, sizeof(out), &n, &r) == COPROC_INFS_ST_DATA);
    memcpy(bad, k_fix, sizeof(bad)); bad[sizeof(bad) - 4] ^= 1u;
    for (int sink = 0; sink < 3; sink++) {
        begin(COPROC_INFS_FMT_GZIP, (uint8_t)sink, 2, 15, 0);
        assert(inflate_all((uint8_t)sink, bad, sizeof(bad), 500, 0, 0, out, sizeof(out), &n, &r) == COPROC_INFS_ST_CHECK);
    }
    /* A stored block that arrives in pieces */
    static uint8_t raw[5 + 900] = { 1, 900 & 255, 900 >> 8, (uint8_t)~(900 & 255), (uint8_t)~(900 >> 8) };
    for (int i = 0; i < 900; i++) raw[5 + i] = (uint8_t)(i * 7);
    for (int sink = 0; sink < 3; sink++) for (unsigned j = 0; j < 4; j++) {
        begin(COPROC_INFS_FMT_RAW, (uint8_t)sink, 2, 15, 0);
        assert(inflate_all((uint8_t)sink, raw, sizeof(raw), 50, 1, outs[j], out, sizeof(out), &n, &r) == COPROC_INFS_ST_DONE && n == 900u);
        assert(!memcmp(sink == 1 ? arena + ctx.slots[2].offset : out, raw + 5, 900));
    }
    /* A slot of its own size; the slot going away under the stream; no stream */
    slot(3, 512, NULL, 0);
    begin(COPROC_INFS_FMT_GZIP, COPROC_INFS_SINK_SLOT, 3, 0, 0);
    assert(inflate_all(1, k_fix, sizeof(k_fix), 500, 0, 0, out, sizeof(out), &n, &r) == COPROC_INFS_ST_FULL && n == 512u);
    assert(begin(COPROC_INFS_FMT_GZIP, COPROC_INFS_SINK_HOST, 3, 15, 0) == COPROC_RSP_ERROR);
    assert(begin(COPROC_INFS_FMT_GZIP, COPROC_INFS_SINK_SLOT, 9, 15, 0) == COPROC_RSP_ERROR);
    begin(COPROC_INFS_FMT_GZIP, COPROC_INFS_SINK_OPS, 0, 0, 0);
    assert(ctx.infs && heap_blocks > blocks);
    uint8_t op = COPROC_INFS_OP_END;
    cmd(COPROC_CMD_INFLATE_STREAM, &op, 1);
    assert(r_op == COPROC_RSP_INFLATE && !ctx.infs);
    begin(COPROC_INFS_FMT_GZIP, COPROC_INFS_SINK_SLOT, 2, 15, 0);
    cmd(COPROC_CMD_ARENA_RESET, NULL, 0);
    coproc_cmd_infs_feed_t f = { COPROC_INFS_OP_FEED, 0, 0 };
    cmd(COPROC_CMD_INFLATE_STREAM, &f, sizeof(f));
    assert(r_data[0] == COPROC_INFS_ST_NOSTREAM);
    begin(COPROC_INFS_FMT_GZIP, COPROC_INFS_SINK_OPS, 0, 0, 0);
    coproc_ctx_free(&ctx);
    assert(heap_blocks == 0);
}

/* ---- APU --------------------------------------------------------------- */
#define RATE 31468u
static int8_t pcm[2048];
static void apu_open(uint8_t voices, uint16_t tick_hz) {
    coproc_cmd_apu_config_t c;
    memset(&c, 0, sizeof(c));
    c.num_voices = voices; c.out_fmt = COPROC_APU_OUT_MONO_S8; c.oversample = 1; c.out_rate = RATE; c.tick_hz = tick_hz;
    cmd(COPROC_CMD_APU_CONFIG, &c, sizeof(c));
    assert(r_op == COPROC_RSP_ACK);
}
static void voice(uint8_t v, uint8_t src, uint8_t duty, uint8_t interp, uint8_t vol, uint32_t inc, uint8_t width) {
    coproc_apu_op_trigger_t t;
    memset(&t, 0, sizeof(t));
    t.op = COPROC_APU_W_TRIGGER; t.voice = v; t.src_mode = src; t.duty_shape = duty; t.interp = interp; t.vol = vol;
    t.phase_inc = inc; t.gate_flags = COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_PHASE | COPROC_APU_GATE_RST_ENV; t.lfsr_width = width;
    cmd(COPROC_CMD_APU_WRITE, &t, sizeof(t));
    assert(r_op == COPROC_RSP_ACK);
}
static void param(uint8_t v, uint8_t reg, uint8_t val) {
    uint8_t p[4] = { COPROC_APU_W_PARAM, v, reg, val };
    cmd(COPROC_CMD_APU_WRITE, p, 4);
    assert(r_op == COPROC_RSP_ACK);
}
static void mod(uint8_t v, uint8_t src, uint8_t op, uint8_t depth) {
    uint8_t p[6] = { COPROC_APU_W_MOD, v, src, op, depth, 0 };
    cmd(COPROC_CMD_APU_WRITE, p, 6);
    assert(r_op == COPROC_RSP_ACK);
}
static void render(int8_t *d, uint16_t n) {
    coproc_cmd_apu_render_t r = { n, 0xFF, 0 };
    cmd(COPROC_CMD_APU_RENDER, &r, sizeof(r));
    assert(r_op == COPROC_RSP_APU_PCM && r_len == sizeof(coproc_rsp_apu_pcm_t) + n);
    memcpy(d, r_data + sizeof(coproc_rsp_apu_pcm_t), n);
}
static uint32_t hz(double f) { return (uint32_t)(f / RATE * 4294967296.0); }
static double level(const int8_t *d, int n, double f) { /* of one frequency, Hann window */
    double re = 0, im = 0;
    for (int i = 0; i < n; i++) {
        double w = 0.5 - 0.5 * cos(6.283185307 * i / n);
        re += w * d[i] * cos(6.283185307 * f * i / RATE); im += w * d[i] * sin(6.283185307 * f * i / RATE);
    }
    return 4.0 * sqrt(re * re + im * im) / n;
}
static void at_vol(uint8_t *p, uint16_t at, uint8_t flags, uint8_t vol) {
    uint8_t q[8] = { COPROC_APU_W_AT, flags, (uint8_t)at, (uint8_t)(at >> 8), COPROC_APU_W_VOL_PAN, 0, vol, 0 };
    memcpy(p, q, 8);
}

static void test_apu(void) {
    open_ctx();

    /* Writes on time: a held-high pulse is a level to look at. */
    apu_open(1, 0);
    voice(0, COPROC_APU_SRC_PULSE, 255, 0, 0, 0, 0);
    uint8_t w[2048];
    at_vol(w, 10, 0, 100); at_vol(w + 8, 11, 0, 50); at_vol(w + 16, 90, 0, 200); at_vol(w + 24, 130, 0, 20);
    cmd(COPROC_CMD_APU_WRITE, w, 32);
    assert(r_op == COPROC_RSP_ACK);
    render(pcm, 100); render(pcm + 100, 100);
    int8_t l100 = pcm[10], l50 = pcm[11], l200 = pcm[90], l20 = pcm[130];
    assert(l200 > l100 && l100 > l50 && l50 > l20 && l20 > 0);
    for (int i = 0; i < 200; i++) assert(pcm[i] == (i < 10 ? 0 : i < 11 ? l100 : i < 90 ? l50 : i < 130 ? l200 : l20));
    /* too many: the oldest go early, none are lost, the order stays */
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < 50; i++) at_vol(w + i * 8, (uint16_t)(k * 50 + i), 0, (uint8_t)(k * 50 + i + 1));
        cmd(COPROC_CMD_APU_WRITE, w, 400);
        assert(r_op == COPROC_RSP_ACK);
    }
    render(pcm, 250);
    for (int i = 1; i < 250; i++) assert(pcm[i] >= pcm[i - 1]);
    assert(pcm[249] == l200);
    /* clear; and an unknown op refuses the group */
    at_vol(w, 5, 0, 0); at_vol(w + 8, 5, COPROC_APU_AT_CLEAR, 100);
    cmd(COPROC_CMD_APU_WRITE, w, 16);
    render(pcm, 20);
    assert(pcm[4] == l200 && pcm[5] == l100);
    w[4] = 0x7F;
    cmd(COPROC_CMD_APU_WRITE, w, 8);
    assert(r_op == COPROC_RSP_ERROR && r_data[0] == COPROC_ERR_BAD_OPCODE);

    /* a queue of its own size; pin edges keep their own time inside a group */
    apu_open(0, 0); apu_open(1, 0);
    voice(0, COPROC_APU_SRC_PULSE, 255, 0, 0, 0, 0);
    {
        coproc_apu_op_pin_cfg_t pc = { COPROC_APU_W_PIN_CFG, COPROC_APU_PIN_ENABLE, 255, 0, RATE, 0 };
        coproc_apu_op_pin_edge_t e1 = { COPROC_APU_W_PIN_EDGE, 90, 0, 0, 10 }, e2 = { COPROC_APU_W_PIN_EDGE, 0, 0, 0, 20 }, e3 = { COPROC_APU_W_PIN_EDGE, 0, 0, 0, 100 };
        uint16_t n = 0;
        memcpy(w + n, &pc, sizeof(pc)); n = (uint16_t)(n + sizeof(pc));
        at_vol(w + n, 60, COPROC_APU_AT_QUEUE(1), 200); n = (uint16_t)(n + 8);
        memcpy(w + n, &e1, sizeof(e1)); n = (uint16_t)(n + sizeof(e1));
        memcpy(w + n, &e2, sizeof(e2)); n = (uint16_t)(n + sizeof(e2));
        memcpy(w + n, w + sizeof(pc) + 4, 4); w[n + 2] = 100; n = (uint16_t)(n + 4);
        memcpy(w + n, &e3, sizeof(e3)); n = (uint16_t)(n + sizeof(e3));
        cmd(COPROC_CMD_APU_WRITE, w, n);
        assert(r_op == COPROC_RSP_ACK);
    }
    render(pcm, 100);
    for (int i = 0; i < 100; i++) assert(i >= 10 && i < 20 ? pcm[i] > 80 : i < 60 ? pcm[i] == 0 : pcm[i] == l100);

    /* AND and latched XOR against a model; sources come first and are muted */
    static int8_t a[1000], b[1000];
    for (int inv = 0; inv < 2; inv++) {
        apu_open(0, 0); apu_open(2, 0);
        voice(0, COPROC_APU_SRC_PULSE, 128, 0, 255, hz(410), 0); voice(1, COPROC_APU_SRC_PULSE, 128, 0, 255, hz(1900), 0);
        param(1, COPROC_APU_P_MUTE_OUT, 1); render(a, 1000);
        voice(0, COPROC_APU_SRC_PULSE, 128, 0, 255, hz(410), 0); voice(1, COPROC_APU_SRC_PULSE, 128, 0, 255, hz(1900), 0);
        param(1, COPROC_APU_P_MUTE_OUT, 0); param(0, COPROC_APU_P_MUTE_OUT, 1); render(b, 1000);
        mod(1, 0, COPROC_APU_MOD_AND, (uint8_t)inv);
        voice(0, COPROC_APU_SRC_PULSE, 128, 0, 255, hz(410), 0); voice(1, COPROC_APU_SRC_PULSE, 128, 0, 255, hz(1900), 0);
        render(pcm, 1000);
        int high = 0;
        for (int i = 0; i < 1000; i++) { int h = b[i] > 0 && (a[i] > 0) != inv; assert((pcm[i] > 0) == h); high += h; }
        assert(high > 200 && high < 300);
    }
    mod(1, 0, COPROC_APU_MOD_LATCH_XOR, 1);
    voice(0, COPROC_APU_SRC_PULSE, 128, 0, 255, hz(410), 0); voice(1, COPROC_APU_SRC_PULSE, 128, 0, 255, hz(1900), 0);
    render(pcm, 1000);
    int latch = 0, edges = 0;
    for (int i = 0; i < 999; i++) { /* it latches on the source's last sample before a turn */
        if ((a[i] > 0) != (a[i + 1] > 0)) { latch = b[i] > 0; edges++; }
        assert((pcm[i] > 0) == ((b[i] > 0) != latch));
    }
    assert(edges > 20);

    /* Noise faster than the sample rate: four steps a sample, averaged */
    apu_open(0, 0); apu_open(1, 0);
    param(0, COPROC_APU_P_LFSR_TAP_LO, 9); param(0, COPROC_APU_P_LFSR_TAP_HI, 0);
    param(0, COPROC_APU_P_LFSR_STEPS, 4);
    voice(0, COPROC_APU_SRC_LFSR, COPROC_APU_LFSR_RST_SEED, 0, 255, 0xFFFFFFFFu, 17);
    render(pcm, 1000);
    uint32_t st = 1u;
    int8_t lv[5] = { 0, 0, 0, 0, 0 };
    for (int i = 1; i < 1000; i++) { /* the first sample has no wrap yet */
        int ones = 0;
        for (int k = 0; k < 4; k++) { st = (st >> 1) | (((st ^ (st >> 3)) & 1u) << 16); ones += (int)(st & 1u); }
        if (!lv[ones]) lv[ones] = pcm[i] ? pcm[i] : 1;
        assert(abs(pcm[i] - lv[ones]) <= 1);
    }
    assert(lv[0] < -80 && lv[4] > 80 && lv[1] < lv[2] && lv[2] < lv[3]);
    /* as a gate it lets through its share, not all or nothing */
    apu_open(0, 0); apu_open(2, 0);
    param(0, COPROC_APU_P_LFSR_TAP_LO, 9); param(0, COPROC_APU_P_LFSR_TAP_HI, 0); param(0, COPROC_APU_P_LFSR_STEPS, 4);
    param(0, COPROC_APU_P_MUTE_OUT, 1); mod(1, 0, COPROC_APU_MOD_AND, 0);
    voice(0, COPROC_APU_SRC_LFSR, COPROC_APU_LFSR_RST_SEED, 0, 255, 0xFFFFFFFFu, 17);
    voice(1, COPROC_APU_SRC_PULSE, 255, 0, 255, 0, 0);
    {
        static int8_t g[1000];
        render(g, 1000);
        for (int i = 2; i < 1000; i++) assert(abs(g[i] - pcm[i]) <= 2); /* held high, it is the noise itself */
    }

    /* Band-limited edges: the same tone, much less of what folds back */
    static const uint8_t shp[3] = { 128, 64, 255 };
    for (int k = 0; k < 3; k++) {
        double f = 5230.7, tone[2], fold[2];
        for (int bl = 0; bl < 2; bl++) {
            apu_open(0, 0); apu_open(1, 0);
            voice(0, k == 2 ? COPROC_APU_SRC_TRI_SAW : COPROC_APU_SRC_PULSE, shp[k], bl ? COPROC_APU_INTERP_BLEP : 0, 200, hz(f), 0);
            render(pcm, 2000);
            tone[bl] = level(pcm, 2000, f);
            fold[bl] = 0;
            for (int h = 4; h < 12; h++) { /* harmonics above half the rate */
                double g = fmod(h * f, RATE); if (g > RATE / 2.0) g = RATE - g;
                double e = level(pcm, 2000, g); fold[bl] += e * e;
            }
            fold[bl] = sqrt(fold[bl]);
        }
        assert(tone[1] > 0.75 * tone[0] && tone[1] < 1.05 * tone[0]);
        assert(fold[1] < 0.45 * fold[0]);
    }

    /* A voice's own vibrato and tremolo, on two LFOs, beside a steady voice */
    apu_open(0, 0); apu_open(1, 1000);
    uint8_t lfo[12] = { COPROC_APU_W_LFO, 1, 16, 0, 0, 0, COPROC_APU_W_LFO, COPROC_APU_LFO_SHAPE_B | 3, 32, 0, 0, 0 };
    cmd(COPROC_CMD_APU_WRITE, lfo, 12);
    assert(r_op == COPROC_RSP_ACK);
    int cross[2];
    for (int on = 0; on < 2; on++) {
        param(0, COPROC_APU_P_VIB_DEPTH, on ? 255 : 0);
        voice(0, COPROC_APU_SRC_PULSE, 128, 0, 200, hz(2000), 0);
        int lo = 9999, hi = 0;
        for (int i = 0; i < 40; i++) { /* 32 samples each, two LFO turns */
            int c = 0;
            render(pcm, 128);
            for (int j = 1; j < 128; j++) c += (pcm[j] > 0) != (pcm[j - 1] > 0);
            if (c < lo) lo = c;
            if (c > hi) hi = c;
        }
        cross[on] = hi - lo;
    }
    assert(cross[0] <= 1 && cross[1] >= 3 && cross[1] <= 6);
    param(0, COPROC_APU_P_VIB_DEPTH, 0); param(0, COPROC_APU_P_TREM_DEPTH, 255); param(0, COPROC_APU_P_LFO_FLAGS, COPROC_APU_LFO_TREM_B);
    voice(0, COPROC_APU_SRC_PULSE, 255, 0, 200, 0, 0);
    int lo = 127, hi = 0, drops = 0, prev = 0;
    for (int i = 0; i < 40; i++) { /* a ramp of 32 ms, fading out each time */
        render(pcm, 100);
        for (int j = 0; j < 100; j++) { if (pcm[j] < lo) lo = pcm[j]; if (pcm[j] > hi) hi = pcm[j]; if (pcm[j] > prev + 40) drops++; prev = pcm[j]; }
    }
    assert(lo <= 4 && hi > 70 && drops >= 3 && drops <= 5);

    /* The tick's step budget: three steps a count */
    uint16_t code[3] = { 0x0101, 0xD120, 0xE6FD };
    slot(0, 6, code, 6); slot(1, 256, NULL, 0);
    static const uint16_t fuel[4] = { 0, 300, 30000, 0 };
    for (int i = 0; i < 4; i++) {
        uint8_t c[10] = { 0, 1, 0, 0, 0, 1, 0, 0, (uint8_t)fuel[i], (uint8_t)(fuel[i] >> 8) };
        /* tick_pc 0 means off, so start one word in: the count then begins at 0 */
        c[6] = 1;
        cmd(COPROC_CMD_VM_CONFIG, c, i == 3 ? 8 : 10);
        assert(r_op == COPROC_RSP_ACK);
        uint32_t zero = 0, n;
        memcpy(arena + ctx.slots[1].offset, &zero, 4);
        coproc_cmd_apu_render_t r = { 16, 0xFF, COPROC_APU_RENDER_VM_TICK };
        cmd(COPROC_CMD_APU_RENDER, &r, sizeof(r));
        memcpy(&n, arena + ctx.slots[1].offset, 4);
        uint32_t f = fuel[i] ? fuel[i] : COPROC_VM_TICK_FUEL;
        assert(n >= f / 3u - 1u && n <= f / 3u + 1u);
    }
    coproc_ctx_free(&ctx);
    assert(heap_blocks == 0);
}

/* A patch with every kind of link between voices, also from a voice further on */
static void patch(int k) {
    apu_open(0, 0); apu_open(20, 240);
    uint8_t lfo[6] = { COPROC_APU_W_LFO, 1, 40, 90, 60, 0 };
    cmd(COPROC_CMD_APU_WRITE, lfo, 6);
    mod(0, 0, COPROC_APU_MOD_PHASE_MOD, 40);               /* FM: feedback, chain, two sources */
    mod(1, 0, COPROC_APU_MOD_PHASE_MOD, 90); mod(2, 1, COPROC_APU_MOD_PHASE_MOD, 120);
    param(2, COPROC_APU_P_MOD_SRC2, 0);
    mod(3, 9, COPROC_APU_MOD_PHASE_MOD, 100);              /* its source comes after it */
    mod(5, 4, COPROC_APU_MOD_HARD_SYNC, 0); mod(7, 6, COPROC_APU_MOD_AND, 1); mod(8, 6, COPROC_APU_MOD_RING_MOD, 0);
    mod(10, 11, COPROC_APU_MOD_LATCH_XOR, 1); mod(12, 4, COPROC_APU_MOD_PITCH_MOD, 30); mod(13, 4, COPROC_APU_MOD_CLK_GATE, 0);
    if (k) mod(9, 3, COPROC_APU_MOD_PHASE_MOD, 50);        /* and 3 and 9 now depend on each other */
    param(6, COPROC_APU_P_LFSR_STEPS, 5); param(1, COPROC_APU_P_LFO_FLAGS, 3); param(14, COPROC_APU_P_VIB_DEPTH, 200);
    static const uint8_t src[20] = { 11, 11, 11, 11, 1, 2, 3, 1, 11, 11, 1, 1, 2, 1, 1, 12, 3, 11, 2, 1 };
    for (int i = 0; i < 20; i++)
        voice((uint8_t)i, src[i], (uint8_t)(src[i] == 11 ? i & 7 : src[i] == 12 ? 0x4B : 60 + i * 9), (uint8_t)(i >= 18 ? 3 : 0), 28, hz(130.0 * (i + 1)), 23);
}

/* A run of DAC levels is the same as its single edges */
static void test_pin_run(void) {
    static uint8_t w[1200];
    static int8_t edges[700];
    uint32_t rnd = 1;
    open_ctx();
    for (int k = 0; k < 60; k++) {
        uint8_t lv[200], wt[100];
        uint32_t n = k % 7 ? 1 + k * 3 : 0, step = 256 * 20 + k * 977, start = 50 + k * 13;
        uint8_t flags = (uint8_t)(k & 3), frac = (uint8_t)(k * 37);
        for (uint32_t i = 0; i < 200; i++) { rnd = rnd * 1664525u + 1013904223u; lv[i] = (uint8_t)(rnd >> 24); wt[i / 2] = (uint8_t)(rnd >> 9); }
        for (int run = 0; run < 2; run++) {
            apu_open(1, 0);
            coproc_apu_op_pin_cfg_t pc = { .op = COPROC_APU_W_PIN_CFG, .flags = COPROC_APU_PIN_ENABLE, .vol = 200, .cpu_hz = 7670454 };
            cmd(COPROC_CMD_APU_WRITE, &pc, sizeof(pc));
            uint32_t len = 0, at = start * 256u + frac;
            at_vol(w, 3, 0, 9); /* a timed write stays apart from it */
            len = 8;
            if (run) {
                coproc_apu_op_pin_run_t pr = { COPROC_APU_W_PIN_RUN, flags, (uint8_t)n, frac, start, step };
                memcpy(w + len, &pr, sizeof(pr)); len += sizeof(pr);
                memcpy(w + len, lv, n); len += n;
                if (flags & COPROC_APU_PIN_RUN_WAITS) { memcpy(w + len, wt, (n + 1) / 2); len += (n + 1) / 2; }
            } else for (uint32_t i = 0; i < n; i++) {
                coproc_apu_op_pin_edge_t pe = { .op = COPROC_APU_W_PIN_EDGE, .cycle = at >> 8,
                    .level = (int8_t)(lv[i] ^ (flags & COPROC_APU_PIN_RUN_UNSIGNED ? 128 : 0)) };
                memcpy(w + len, &pe, sizeof(pe)); len += sizeof(pe);
                at += step * (!(flags & COPROC_APU_PIN_RUN_WAITS) ? 1 : i & 1 ? wt[i / 2] & 15 : wt[i / 2] >> 4);
                if (len > 1000) { cmd(COPROC_CMD_APU_WRITE, w, (uint16_t)len); assert(r_op == COPROC_RSP_ACK); len = 0; }
            }
            if (len) { cmd(COPROC_CMD_APU_WRITE, w, (uint16_t)len); assert(r_op == COPROC_RSP_ACK); }
            coproc_apu_op_pin_edge_t end = { .op = COPROC_APU_W_PIN_EDGE, .flags = COPROC_APU_PIN_EDGE_KEEP_LVL, .cycle = 120000 };
            cmd(COPROC_CMD_APU_WRITE, &end, sizeof(end));
            render(run ? pcm : edges, 480);
        }
        assert(!memcmp(pcm, edges, 480));
    }
    /* cut short: refused, wherever the cut is */
    coproc_apu_op_pin_run_t pr = { COPROC_APU_W_PIN_RUN, COPROC_APU_PIN_RUN_WAITS, 9, 0, 0, 256 };
    memset(w, 1, 64); memcpy(w, &pr, sizeof(pr));
    for (uint16_t len = 1; len < 12 + 9 + 5; len++) { cmd(COPROC_CMD_APU_WRITE, w, len); assert(r_op == COPROC_RSP_ERROR); }
    cmd(COPROC_CMD_APU_WRITE, w, 12 + 9 + 5);
    assert(r_op == COPROC_RSP_ACK);
    coproc_ctx_free(&ctx);
}

/* A program stopped after every step ends like one that runs through: the flags
 * of a compare, a sum or a load still hold for the branch in the next piece. */
static void test_vm_pieces(void) {
    static const int8_t val[] = { 0, 1, -1, 5, 127, -128 };
    open_ctx();
    for (int op = 0; op < 4; op++) for (int i = 0; i < 36; i++) {
        uint16_t c[40];
        uint8_t out[2][16], n = 0;
        c[n++] = (uint16_t)(0x1100 | (uint8_t)val[i / 6]);          /* ldi8 r1 */
        c[n++] = (uint16_t)(0x1200 | (uint8_t)val[i % 6]);          /* ldi8 r2 */
        c[n++] = 0x1501;                                            /* ldi8 r5, 1 */
        c[n++] = (uint16_t)(op == 0 ? 0x7128 : op == 1 ? 0x3312 : op == 2 ? 0x4312 : 0x7127); /* cmp, add, sub, mov */
        for (uint16_t cc = 0; cc < 15; cc++) {
            c[n++] = (uint16_t)(0xE001 | cc << 8);                  /* br.cc over */
            c[n++] = (uint16_t)(0xB500 | cc);                       /* st8 r5, [r0+cc] */
        }
        c[n++] = 0;                                                 /* halt */
        for (int k = 0; k < 2; k++) {
            uint8_t zero[64] = { 0 };
            slot(0, sizeof(c), c, sizeof(c)); slot(1, 64, zero, 64);
            coproc_cmd_vm_config_t vc = { 0, 1, 0, 64, 0 };
            cmd(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc));
            coproc_cmd_vm_step_t st = { .fuel_limit = k ? 1 : 1000, .out_bytes = 16, .reset_pc = 1 };
            int steps = 0;
            do { cmd(COPROC_CMD_VM_STEP, &st, sizeof(st)); assert(r_op == COPROC_RSP_VM_RESULT); st.reset_pc = 0; }
            while (r_data[0] == COPROC_VM_STATUS_NO_FUEL && ++steps < 100);
            assert(r_data[0] == COPROC_VM_STATUS_HALTED);
            memcpy(out[k], r_data + 8, 16);
        }
        assert(!memcmp(out[0], out[1], 16) && out[0][6] == 0 && out[0][0] != out[0][1]);
    }
    coproc_ctx_free(&ctx);
}

static void test_level_1(void) {
    open_ctx();

    /* Rendered in blocks or one sample at a time, it sounds the same */
    static int8_t one[1500];
    for (int k = 0; k < 2; k++) {
        patch(k); render(pcm, 1500);
        patch(k); for (int i = 0; i < 1500; i++) render(one + i, 1);
        assert(!memcmp(pcm, one, 1500));
        int hi = 0;
        for (int i = 0; i < 1500; i++) if (abs(pcm[i]) > hi) hi = abs(pcm[i]);
        assert(hi > 40);
    }

    /* Sine shapes 4..7 */
    for (uint8_t w = 4; w < 8; w++) {
        apu_open(0, 0); apu_open(1, 0);
        voice(0, COPROC_APU_SRC_SINE, w, 0, 255, hz(100), 0);
        render(pcm, 600);
        for (int i = 0; i < 600; i++) {
            double t = fmod(i * 100.0 / RATE, 1.0), y;
            double d = fmin(fabs(t - 0.5), fmin(t, 1.0 - t));
            if (w == 4) y = t < 0.5 ? sin(t * 12.566371) : 0;
            else if (w == 5) y = t < 0.5 ? fabs(sin(t * 12.566371)) : 0;
            else if (w == 6) y = t < 0.5 ? 1 : -1;
            else y = t < 0.5 ? pow(2, -32 * t) : -pow(2, -32 * (1 - t));
            if (d > 0.005) assert(fabs(pcm[i] - 126.0 * y) < (w == 7 ? 7 : 3)); /* the ramp: straight pieces, 4.3 % off at most */
        }
    }

    /* The precise filter against the formula, low, band and high pass */
    for (int kind = 0; kind < 3; kind++) for (int c = 0; c < 4; c++) for (int q = 0; q < 2; q++) {
        static const double cut[4] = { 200, 900, 3000, 9000 };
        double k = q ? 0.25 : 1.4142, g = tan(3.14159265 * cut[c] / RATE), a1 = 1 / (1 + g * (g + k));
        for (int m = -1; m < 2; m++) {
            double f = cut[c] * (m < 0 ? 0.6 : m ? 1.5 : 1.0), x = tan(3.14159265 * f / RATE) / g, dry, wet;
            double want = (kind == 0 ? 1 : kind == 1 ? x : x * x) / sqrt((1 - x * x) * (1 - x * x) + k * k * x * x);
            coproc_apu_op_svf_t s = { COPROC_APU_W_SVF, (uint8_t)(1 << kind), (uint16_t)(a1 * 32768 + 0.5), (uint16_t)(g * a1 * 32768 + 0.5),
                                      (uint16_t)(g * g * a1 * 32768 + 0.5), (uint16_t)(k * 16384 + 0.5) };
            apu_open(0, 0); apu_open(1, 0);
            voice(0, COPROC_APU_SRC_SINE, 0, 0, 60, hz(f), 0);
            render(pcm, 2000); dry = level(pcm, 2000, f);
            cmd(COPROC_CMD_APU_WRITE, &s, sizeof(s)); assert(r_op == COPROC_RSP_ACK);
            render(pcm, 2000); render(pcm, 2000); wet = level(pcm, 2000, f); /* once to settle */
            assert(fabs(wet - dry * want) < 0.6 + 0.02 * dry * want);
        }
    }

    /* ADPCM by table: OKI's rules, 49 rows, 12 bits */
    static const int8_t adj[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    static uint8_t rules[12 + 49 * 16], data[500];
    rules[0] = 49; rules[1] = 1 | 4;
    memcpy(rules + 2, adj, 8);
    int16_t del[49][8];
    for (int i = 0; i < 49; i++) for (int j = 0; j < 8; j++) {
        int st = (int)(16 * pow(1.1, i) + 1e-9);
        del[i][j] = (int16_t)((2 * j + 1) * st / 8);
        rules[12 + (i * 8 + j) * 2] = (uint8_t)del[i][j]; rules[13 + (i * 8 + j) * 2] = (uint8_t)(del[i][j] >> 8);
    }
    for (int i = 0; i < 500; i++) data[i] = (uint8_t)rnd(256);
    slot(4, sizeof(rules), rules, sizeof(rules)); slot(5, sizeof(data), data, sizeof(data));
    apu_open(0, 0); apu_open(1, 0);
    uint8_t mp[2 + sizeof(coproc_apu_sample_entry_t)] = { 1, 0 };
    coproc_apu_sample_entry_t e;
    memset(&e, 0, sizeof(e));
    e.sample_id = 0; e.codec = COPROC_APU_SRC_ADPCM4_TAB; e.slot = 5; e.byte_len = sizeof(data); e.reserved = 4;
    memcpy(mp + 2, &e, sizeof(e));
    cmd(COPROC_CMD_APU_SAMPLE_MAP, mp, sizeof(mp)); assert(r_op == COPROC_RSP_ACK);
    voice(0, COPROC_APU_SRC_ADPCM4_TAB, 0, 0, 255, 0x10000u, 0);
    render(pcm, 1010);
    int acc = 0, row = 0, big = 0;
    for (int i = 0; i < 1000; i++) {
        int c = (i & 1) ? data[i >> 1] & 15 : data[i >> 1] >> 4;
        acc += (c & 8) ? -del[row][c & 7] : del[row][c & 7];
        acc = acc > 2047 ? 2047 : acc < -2048 ? -2048 : acc;
        row += adj[c & 7]; row = row < 0 ? 0 : row > 48 ? 48 : row;
        assert(abs(pcm[i] - acc / 16) <= 2);
        big += abs(acc) > 500;
    }
    assert(big > 100 && !pcm[1005]);

    /* 64 voices, each heard */
    apu_open(0, 0); apu_open(64, 0);
    int last = 0;
    for (uint8_t i = 0; i < 64; i++) {
        voice(i, COPROC_APU_SRC_PULSE, 255, 0, 5, 0, 0);
        if ((i & 7u) == 7u) { render(pcm, 4); assert(pcm[3] > last); last = pcm[3]; }
    }

    /* Vibrato four times as deep */
    int span[2];
    apu_open(0, 0); apu_open(1, 1000);
    uint8_t lfo[6] = { COPROC_APU_W_LFO, 1, 16, 0, 0, 0 };
    cmd(COPROC_CMD_APU_WRITE, lfo, 6);
    for (int x4 = 0; x4 < 2; x4++) {
        param(0, COPROC_APU_P_VIB_DEPTH, 250); param(0, COPROC_APU_P_LFO_FLAGS, x4 ? COPROC_APU_LFO_VIB_X4 : 0);
        voice(0, COPROC_APU_SRC_PULSE, 128, 0, 200, hz(4000), 0);
        int lo = 9999, hi = 0;
        for (int i = 0; i < 40; i++) {
            int c = 0;
            render(pcm, 128);
            for (int j = 1; j < 128; j++) c += (pcm[j] > 0) != (pcm[j - 1] > 0);
            if (c < lo) lo = c;
            if (c > hi) hi = c;
        }
        span[x4] = hi - lo;
    }
    assert(span[1] > 5 * span[0] / 2 && span[1] < 6 * span[0]);
    coproc_ctx_free(&ctx);
    assert(heap_blocks == 0);
}

static int fw_info(void *u, coproc_rsp_fw_info_t *o) { (void)u; memset(o, 0, sizeof(*o)); o->build_id = 7u; return 0; }
/* HuC6280: one line per instruction. Code at $8000; memory is flat, so the zero page
 * is at $2000 and the stack at $2100. A hook stands in for the bank registers. */
static struct { uint32_t addr, val, op; } hk[8];
static int hk_n;
static uint8_t hk_mem[65536];
static uint8_t *hk_slot(void *u, uint8_t id, uint16_t *sz) { (void)u; (void)id; *sz = 65535u; return hk_mem; }
static uint8_t hk_vm(void *u, coproc_vm_state_t *vm, uint16_t fuel, uint16_t *steps, uint8_t *fault) {
    (void)u; (void)vm; (void)fuel; (void)steps; (void)fault;
    coproc_io_vm_mbox_t m;
    memcpy(&m, hk_mem, sizeof(m));
    if (hk_n < 8) { hk[hk_n].addr = m.addr; hk[hk_n].val = m.val; hk[hk_n].op = m.op; hk_n++; }
    if (m.op == 6u) m.val = 0x5Au;
    if (m.op == 2u) { m.ctl_flags = 16u; m.next_event_cyc = 0u; }
    memcpy(hk_mem, &m, sizeof(m));
    return COPROC_VM_STATUS_YIELDED;
}
#define HC 1u
#define HZ 2u
#define HI 4u
#define HV 64u
#define HN 128u
static void test_huc6280(void) {
    static const struct {
        uint8_t code[7], a, x, y, p;          /* before; $2010 = $C3, $2011 = $30, $3010 = $0F */
        uint8_t a1, x1, y1, p1, cyc;          /* after; p without bit 5 */
        uint16_t pc, at; uint8_t v;           /* and what is at 'at' */
        uint8_t n;                            /* instructions to run */
    } t[] = {
        {{0x02}, 1,2,3,0, 1,3,2,0, 3, 0x8001, 0x2010,0xC3, 1},                 /* SXY */
        {{0x22}, 1,2,3,0, 2,1,3,0, 3, 0x8001, 0x2010,0xC3, 1},                 /* SAX */
        {{0x42}, 1,2,3,0, 3,2,1,0, 3, 0x8001, 0x2010,0xC3, 1},                 /* SAY */
        {{0x62}, 1,2,3,HN, 0,2,3,HN, 2, 0x8001, 0x2010,0xC3, 1},               /* CLA: no flags */
        {{0x82}, 1,2,3,0, 1,0,3,0, 2, 0x8001, 0x2010,0xC3, 1},                 /* CLX */
        {{0xC2}, 1,2,3,0, 1,2,0,0, 2, 0x8001, 0x2010,0xC3, 1},                 /* CLY */
        {{0x27,0x10}, 1,2,3,0, 1,2,3,0, 7, 0x8002, 0x2010,0xC3, 1},            /* RMB2, already clear */
        {{0x07,0x10}, 1,2,3,0, 1,2,3,0, 7, 0x8002, 0x2010,0xC2, 1},            /* RMB0 */
        {{0xD7,0x10}, 1,2,3,0, 1,2,3,0, 7, 0x8002, 0x2010,0xE3, 1},            /* SMB5 */
        {{0x0F,0x10,0x20}, 1,2,3,0, 1,2,3,0, 6, 0x8003, 0x2010,0xC3, 1},       /* BBR0: set, stays */
        {{0x2F,0x10,0x20}, 1,2,3,0, 1,2,3,0, 8, 0x8023, 0x2010,0xC3, 1},       /* BBR2 */
        {{0xFF,0x10,0xF0}, 1,2,3,0, 1,2,3,0, 8, 0x7FF3, 0x2010,0xC3, 1},       /* BBS7, back */
        {{0xAF,0x10,0xF0}, 1,2,3,0, 1,2,3,0, 6, 0x8003, 0x2010,0xC3, 1},       /* BBS2 */
        {{0xB2,0x10}, 1,2,3,0, 0x77,2,3,0, 7, 0x8002, 0x2010,0xC3, 1},         /* LDA ($10) = $30C3 */
        {{0x92,0x10}, 9,2,3,0, 9,2,3,0, 7, 0x8002, 0x30C3,9, 1},               /* STA ($10) */
        {{0x72,0x10}, 9,2,3,HC, 0x81,2,3,HV|HN, 7, 0x8002, 0x30C3,0x77, 1},    /* ADC ($10) */
        {{0xF2,0x10}, 0x77,2,3,0, 0xFF,2,3,HN, 7, 0x8002, 0x30C3,0x77, 1},     /* SBC ($10) */
        {{0xB5,0x0E}, 1,2,3,0, 0xC3,2,3,HN, 4, 0x8002, 0x2010,0xC3, 1},        /* LDA $0E,X */
        {{0xA5,0x10}, 1,2,3,0, 0xC3,2,3,HN, 4, 0x8002, 0x2010,0xC3, 1},        /* LDA $10 */
        {{0xAD,0x10,0x30}, 1,2,3,0, 0x0F,2,3,0, 5, 0x8003, 0x2010,0xC3, 1},    /* LDA $3010 */
        {{0xB1,0x10}, 1,2,0,0, 0x77,2,0,0, 7, 0x8002, 0x2010,0xC3, 1},         /* LDA ($10),Y */
        {{0xA1,0x0E}, 1,2,3,0, 0x77,2,3,0, 7, 0x8002, 0x2010,0xC3, 1},         /* LDA ($0E,X) */
        {{0xBD,0x0E,0x30}, 1,2,3,0, 0x0F,2,3,0, 5, 0x8003, 0x2010,0xC3, 1},    /* LDA $300E,X */
        {{0xE6,0x10}, 1,2,3,0, 1,2,3,HN, 6, 0x8002, 0x2010,0xC4, 1},           /* INC $10 */
        {{0xDE,0x0E,0x30}, 1,2,3,0, 1,2,3,0, 7, 0x8003, 0x3010,0x0E, 1},       /* DEC $300E,X */
        {{0x83,0x3C,0x10}, 1,2,3,0, 1,2,3,HN|HV|HZ, 7, 0x8003, 0x2010,0xC3, 1},      /* TST #$3C,$10 */
        {{0xA3,0x02,0x0E}, 1,2,3,HZ, 1,2,3,HN|HV, 7, 0x8003, 0x2010,0xC3, 1},        /* TST #2,$0E,X */
        {{0x93,0xF0,0x10,0x30}, 1,2,3,0, 1,2,3,HZ, 8, 0x8004, 0x2010,0xC3, 1},       /* TST #$F0,$3010 */
        {{0xB3,0x08,0x0E,0x30}, 1,2,3,HN, 1,2,3,0, 8, 0x8004, 0x2010,0xC3, 1},       /* TST #8,$300E,X */
        {{0x04,0x10}, 0x3C,2,3,0, 0x3C,2,3,HN|HV|HZ, 6, 0x8002, 0x2010,0xFF, 1},     /* TSB $10 */
        {{0x0C,0x10,0x30}, 0x81,2,3,0, 0x81,2,3,0, 7, 0x8003, 0x3010,0x8F, 1},       /* TSB $3010 */
        {{0x14,0x10}, 0x03,2,3,0, 0x03,2,3,HN|HV, 6, 0x8002, 0x2010,0xC0, 1},        /* TRB $10 */
        {{0x1C,0x10,0x30}, 0xF0,2,3,0, 0xF0,2,3,HZ, 7, 0x8003, 0x3010,0x0F, 1},      /* TRB $3010 */
        {{0x89,0x40}, 0x3F,2,3,0, 0x3F,2,3,HV|HZ, 2, 0x8002, 0x2010,0xC3, 1},        /* BIT #$40 */
        {{0x34,0x0E}, 1,2,3,0, 1,2,3,HN|HV, 4, 0x8002, 0x2010,0xC3, 1},              /* BIT $0E,X */
        {{0x3C,0x0E,0x30}, 0xF0,2,3,0, 0xF0,2,3,HZ, 5, 0x8003, 0x2010,0xC3, 1},      /* BIT $300E,X */
        {{0x64,0x10}, 1,2,3,0, 1,2,3,0, 4, 0x8002, 0x2010,0, 1},               /* STZ */
        {{0x74,0x0E}, 1,2,3,0, 1,2,3,0, 4, 0x8002, 0x2010,0, 1},
        {{0x9C,0x10,0x30}, 1,2,3,0, 1,2,3,0, 5, 0x8003, 0x3010,0, 1},
        {{0x9E,0x0E,0x30}, 1,2,3,0, 1,2,3,0, 5, 0x8003, 0x3010,0, 1},
        {{0x80,0x10}, 1,2,3,0, 1,2,3,0, 4, 0x8012, 0x2010,0xC3, 1},            /* BRA */
        {{0x44,0x10}, 1,2,3,0, 1,2,3,0, 8, 0x8012, 0x21FF,0x80, 1},            /* BSR */
        {{0x44,0x01,0xEA,0x60}, 1,2,3,0, 1,2,3,0, 15, 0x8002, 0x21FE,0x01, 2}, /* BSR, RTS */
        {{0x54}, 1,2,3,0, 1,2,3,0, 3, 0x8001, 0x2010,0xC3, 1},                 /* CSL */
        {{0x1A}, 0xFF,2,3,0, 0,2,3,HZ, 2, 0x8001, 0x2010,0xC3, 1},             /* INC A */
        {{0x3A}, 0,2,3,0, 0xFF,2,3,HN, 2, 0x8001, 0x2010,0xC3, 1},             /* DEC A */
        {{0xDA,0x7A}, 1,0x92,3,0, 1,0x92,0x92,HN, 7, 0x8002, 0x21FF,0x92, 2},  /* PHX, PLY */
        {{0x5A,0xFA}, 1,2,0,0, 1,0,0,HZ, 7, 0x8002, 0x21FF,0, 2},              /* PHY, PLX */
        {{0x6C,0xFF,0x30}, 1,2,3,0, 1,2,3,0, 7, 0x5634, 0x2010,0xC3, 1},       /* JMP ($30FF): no page bug */
        {{0x7C,0xFD,0x30}, 1,2,3,0, 1,2,3,0, 7, 0x5634, 0x2010,0xC3, 1},       /* JMP ($30FD,X) */
        {{0xF4,0x09,0x3C}, 1,0x10,3,0, 1,0x10,3,HN, 7, 0x8003, 0x2010,0xFF, 2},      /* SET, ORA #$3C */
        {{0xF4,0x72,0x10}, 1,0x11,3,HC, 1,0x11,3,HN|HV, 12, 0x8003, 0x2011,0xA8, 2}, /* SET, ADC ($10): $30+$77+1 */
        {{0xF4,0xA9,0x00}, 1,0x10,3,0, 0,0x10,3,HZ, 4, 0x8003, 0x2010,0xC3, 2},      /* SET is gone after LDA */
        {{0x00}, 1,2,3,8, 1,2,3,HI, 8, 0x9ABC, 0x21FD,0x38, 1},                /* BRK: D off, own vector */
        {{0x73,0x10,0x20,0x00,0x40,0x02,0x00}, 1,2,3,0, 1,2,3,0, 29, 0x8007, 0x4001,0x30, 1}, /* TII */
        {{0xC3,0x11,0x20,0x01,0x40,0x02,0x00}, 1,2,3,0, 1,2,3,0, 29, 0x8007, 0x4000,0xC3, 1}, /* TDD */
        {{0xD3,0x10,0x20,0x00,0x40,0x02,0x00}, 1,2,3,0, 1,2,3,0, 29, 0x8007, 0x4000,0x30, 1}, /* TIN */
        {{0xE3,0x10,0x20,0x00,0x40,0x02,0x00}, 1,2,3,0, 1,2,3,0, 29, 0x8007, 0x4001,0x30, 1}, /* TIA */
        {{0xF3,0x10,0x20,0x00,0x40,0x03,0x00}, 1,2,3,0, 1,2,3,0, 35, 0x8007, 0x4002,0xC3, 1}, /* TAI */
        {{0x20,0x00,0x90}, 1,2,3,0, 1,2,3,0, 7, 0x9000, 0x21FE,0x02, 1},       /* JSR */
        {{0xF0,0x10}, 1,2,3,HZ, 1,2,3,HZ, 4, 0x8012, 0x2010,0xC3, 1},          /* BEQ */
        {{0x0B}, 1,2,3,0, 1,2,3,0, 2, 0x8001, 0x2010,0xC3, 1},                 /* not ANC here */
    };
    static uint8_t mem[65536];
    coproc_pager_t pg;
    coproc_cpu_ext_t ext;
    coproc_6502_t c;
    memset(&pg, 0, sizeof(pg));
    memset(&ext, 0, sizeof(ext));
    ext.slot_ptr_cb = hk_slot; ext.vm_step_cb = hk_vm;
    ext.io_mode = COPROC_IO_HOOK_VM; ext.io_lo = 0u; ext.io_hi = 0x1FFFu;
    coproc_cpu_bus_t bus = { mem, 65535u, &pg, NULL, NULL, NULL, NULL, &ext, 0u, 0u };
    for (size_t i = 0; i <= sizeof(t) / sizeof(t[0]); i++) {
        memset(mem, 0, sizeof(mem));
        mem[0x2010] = 0xC3; mem[0x2011] = 0x30; mem[0x3010] = 0x0F; mem[0x30C3] = 0x77;
        mem[0x30FF] = 0x34; mem[0x3100] = 0x56;
        mem[0xFFF6] = 0xBC; mem[0xFFF7] = 0x9A; mem[0xFFFA] = 0x00; mem[0xFFFB] = 0xA0;
        coproc_6502_reset(&c, &bus, 0x8000u, 0xFFu);
        c.zb = 0x2000u;
        if (i == sizeof(t) / sizeof(t[0])) break;
        memcpy(mem + 0x8000, t[i].code, 7);
        c.a = t[i].a; c.x = t[i].x; c.y = t[i].y; c.p = t[i].p | 0x20u;
        uint32_t cyc = 0;
        for (int k = 0; k < t[i].n; k++) cyc += coproc_6502_step(&c, &bus, 1u);
        if (c.a != t[i].a1 || c.x != t[i].x1 || c.y != t[i].y1 || (c.p & 0xDFu) != t[i].p1 ||
            cyc != t[i].cyc || c.pc != t[i].pc || mem[t[i].at] != t[i].v || c.t) {
            printf("HuC6280 op %02X (line %d): a %02X x %02X y %02X p %02X cyc %u pc %04X mem %02X\n",
                   t[i].code[0], (int)i, c.a, c.x, c.y, c.p, (unsigned)cyc, c.pc, mem[t[i].at]);
            assert(0);
        }
    }
    /* TAM and TMA ask the hook; ST0-2 are I/O writes; CLI, then a jump to itself waits for the timer */
    static const uint8_t prog[] = { 0xA9, 0x07, 0x53, 0x10, 0x43, 0x10, 0x03, 0x05, 0x13, 0x06, 0x23, 0x08, 0x58, 0x80, 0xFE };
    memcpy(mem + 0x8000, prog, sizeof(prog));
    hk_n = 0; ext.total_cycles = 0u; ext.io_next_event = 5000u;
    assert(coproc_6502_step(&c, &bus, 4999u) == 4999u);
    assert(c.pc == 0x800Du && c.a == 0x5Au && hk_n == 5);
    assert(hk[0].op == 5u && hk[0].addr == 0x10u && hk[0].val == 7u);
    assert(hk[1].op == 6u && hk[1].addr == 0x10u);
    assert(hk[2].op == 1u && hk[2].addr == 0u && hk[2].val == 5u);
    assert(hk[3].addr == 2u && hk[3].val == 6u && hk[4].addr == 3u && hk[4].val == 8u);
    (void)coproc_6502_step(&c, &bus, 10u);
    assert(hk_n == 6 && hk[5].op == 2u && (c.pc & 0xFF00u) == 0xA000u && (c.p & 4u));
    /* so does polling a byte, but a loop that counts in memory runs in full */
    static const uint8_t poll[] = { 0xA5, 0x40, 0xF0, 0xFC }, count[] = { 0xC6, 0x40, 0xD0, 0xFC, 0x80, 0xFE };
    for (int k = 0; k < 2; k++) {
        memcpy(mem + 0x8000, k ? count : poll, k ? 6u : 4u);
        coproc_6502_reset(&c, &bus, 0x8000u, 0xFFu);
        c.zb = 0x2000u; mem[0x2040] = k ? 200u : 0u;
        hk_n = 0; ext.total_cycles = 0u; ext.io_next_event = 0u; ext.io_firq_level = 0u;
        assert(coproc_6502_step(&c, &bus, 1500u) >= 1500u);
        assert(mem[0x2040] == (k ? 50u : 0u)); /* 10 clocks a turn */
    }
}

static void test_feature_level(void) {
    static coproc_platform_t pl;
    pl.alloc_fn = t_alloc; pl.free_fn = t_free; pl.fw_info_fn = fw_info;
    coproc_ctx_init(&ctx, &pl, arena, sizeof(arena));
    cmd(COPROC_CMD_FW_INFO, NULL, 0);
    coproc_rsp_fw_info_t r;
    assert(r_op == COPROC_RSP_FW_INFO && r_len == 12u && sizeof(r) == 12u);
    memcpy(&r, r_data, sizeof(r));
    assert(r.build_id == 7u && r.feature_level == 1u);
    coproc_ctx_free(&ctx);
}

/* test_coproc_ext FILE FORMAT SINK SEED: writes the output to stdout, exits with
 * the status (0: complete, 1: cut short). */
static int inflate_file(char **v) {
    static uint8_t src[1 << 20], out[1 << 22];
    FILE *f = fopen(v[1], "rb");
    if (!f) return 99;
    uint32_t n = (uint32_t)fread(src, 1, sizeof(src), f), o = 0;
    fclose(f);
    uint8_t sink = (uint8_t)atoi(v[3]);
    coproc_rsp_inflate_t r;
    static const uint16_t most[] = { 3, 40, 400, 2000 }, outs[] = { 0, 40, 500, 0 };
    rnd_s = (uint32_t)atoi(v[4]);
    open_ctx();
    slot(2, sink == COPROC_INFS_SINK_SLOT ? 65532 : 32768, NULL, 0);
    if (begin((uint8_t)atoi(v[2]), sink, 2, 15, sizeof(out)) != COPROC_RSP_INFLATE) return 98;
    uint8_t st = inflate_all(sink, src, n, most[rnd_s % 4u], (rnd_s & 4u) != 0, outs[(rnd_s >> 3) % 4u], out, sizeof(out), &o, &r);
    if (sink == COPROC_INFS_SINK_SLOT) memcpy(out, arena + ctx.slots[2].offset, o);
    fwrite(out, 1, o, stdout);
    coproc_ctx_free(&ctx);
    return st == COPROC_INFS_ST_DONE ? 0 : st == COPROC_INFS_ST_NEED ? 1 : 2;
}

int main(int argc, char **argv) {
    if (argc == 5) return inflate_file(argv);
    test_inflate();
    test_apu();
    test_level_1();
    test_pin_run();
    test_vm_pieces();
    test_huc6280();
    test_feature_level();
    printf("test_coproc_ext: streaming inflate and APU additions passed\n");
    return 0;
}
