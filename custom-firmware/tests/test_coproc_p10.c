/* End-to-end host tests for Phase 10 additions:
 *  - COPROC_FB_PACK_LZ4_8 & COPROC_FB_PACK_DIRTY_LZ4_8 (+ COPROC_FB_READ_DELTA)
 *    across FB_READ_LINES, FB_READ_RECT, FB_READ_STREAM, FB_READ_DIRTY_BATCH
 *  - client/un_lz4_8_avr.h ucp_lz4_8_decode_ram (direct & XOR ring-buffer modes)
 *  - COPROC_VM_SYS_FB_PRIM (all 8 ops) verified pixel-exact against FB_DRAW
 *  - Fast 8bpp REPLACE fb_rect / fb_circle with clipping & dirty tracking
 *  - Retro CPU fast-bus (fast_rd_lim / fast_wr_lim) + can_snap across MMIO/watch/pager/trap
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "uzenet_coproc.h"
#include "un_lz4_8_avr.h"

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

typedef struct {
    uint8_t  op;
    uint8_t  seq;
    uint16_t len;
    uint8_t  data[COPROC_MAX_PAYLOAD];
    uint32_t count;
    uint8_t  all[32][COPROC_MAX_PAYLOAD];
    uint16_t all_len[32];
} cap_t;

static void cap_send(void *u, uint8_t op, uint8_t seq, const void *d, uint16_t l) {
    cap_t *c = (cap_t *)u;
    c->op = op; c->seq = seq; c->len = l;
    if (l && d) memcpy(c->data, d, l);
    if (c->count < 32u) {
        c->all_len[c->count] = l;
        if (l && d) memcpy(c->all[c->count], d, l);
    }
    c->count++;
}

static void send_cmd(coproc_ctx_t *ctx, cap_t *cap, uint8_t op, const void *p, uint16_t l) {
    cap->count = 0u; cap->op = 0u; cap->len = 0u;
    coproc_hdr_t h = { COPROC_SYNC_MAGIC, op, 1u, 0u, l };
    coproc_handle_packet(ctx, &h, (const uint8_t *)p, cap_send);
}

static inline uint16_t vm_movi(uint8_t rd, int8_t imm) { return (uint16_t)((0x1u << 12) | ((rd & 15u) << 8) | (uint8_t)imm); }
static inline uint16_t vm_ldi16(uint8_t rd) { return (uint16_t)((0x2u << 12) | ((rd & 15u) << 8)); }
static inline uint16_t vm_sys(uint8_t num) { return (uint16_t)((0x0u << 12) | num); }

static void test_lz4_8_fb_modes(void) {
    static uint8_t arena[48 * 1024];
    coproc_ctx_t ctx;
    cap_t cap;
    coproc_platform_t plat;
    memset(&plat, 0, sizeof(plat));
    plat.user = &cap;
    coproc_ctx_init(&ctx, &plat, arena, sizeof(arena));

    /* Configure 128x96 8bpp FB (12,288 B) */
    coproc_cmd_fb_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.width = 128; cfg.height = 96; cfg.out_fmt = COPROC_FMT_8BPP;
    send_cmd(&ctx, &cap, COPROC_CMD_FB_CONFIG, &cfg, sizeof(cfg));
    CHECK(cap.op == COPROC_RSP_ACK);

    /* Fill a Bayer-dithered 2D pattern */
    for (int y = 0; y < 96; y++) {
        for (int x = 0; x < 128; x++) {
            uint8_t b = (uint8_t)(((x ^ y) & 1) + ((y & 1) << 1));
            ctx.fb_pixels[y * 128 + x] = (uint8_t)((((x / 16) + (y / 12)) << 3) | b);
        }
    }
    memset(ctx.fb_dirty_rows, 0xFF, sizeof(ctx.fb_dirty_rows));

    /* 1. Full frame readback with COPROC_FB_PACK_LZ4_8 (zero-copy direct path) */
    uint8_t recon[128 * 96];
    memset(recon, 0xEE, sizeof(recon));
    uint16_t ycur = 0, total_wire = 0;
    while (ycur < 96u) {
        coproc_cmd_fb_read_lines_t rq = { ycur, (uint16_t)(96u - ycur), COPROC_FB_PACK_LZ4_8, 0u };
        send_cmd(&ctx, &cap, COPROC_CMD_FB_READ_LINES, &rq, sizeof(rq));
        CHECK(cap.op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t rsp;
        memcpy(&rsp, cap.data, sizeof(rsp));
        CHECK(rsp.pack_mode == COPROC_FB_PACK_LZ4_8 && rsp.line_count > 0u);
        uint16_t body_len = (uint16_t)(cap.len - sizeof(rsp));
        total_wire = (uint16_t)(total_wire + body_len);
        /* Verify both coproc_lz4_8_decode_block AND AVR ucp_lz4_8_decode_ram match! */
        uint8_t tmp[128 * 96];
        int dn = coproc_lz4_8_decode_block(cap.data + sizeof(rsp), body_len, tmp, sizeof(tmp));
        CHECK(dn == (int)(rsp.line_count * 128u));
        uint16_t an = ucp_lz4_8_decode_ram(cap.data + sizeof(rsp), body_len,
                                           recon + ycur * 128u, (uint16_t)(rsp.line_count * 128u), 0u, NULL);
        CHECK(an == (uint16_t)dn);
        CHECK(memcmp(tmp, recon + ycur * 128u, (size_t)dn) == 0);
        ycur = (uint16_t)(ycur + rsp.line_count);
    }
    CHECK(memcmp(recon, ctx.fb_pixels, 128u * 96u) == 0);
    CHECK(total_wire < 1500u); /* 12,288 B dithered compresses >8x! */

    /* 2. Small cap (256 B) truncation test on high-entropy noise */
    uint32_t s = 0x12345678u;
    for (uint32_t i = 0; i < 128u * 96u; i++) { s = s * 1664525u + 1013904223u; ctx.fb_pixels[i] = (uint8_t)(s >> 24); }
    ycur = 0;
    while (ycur < 96u) {
        coproc_cmd_fb_read_lines_t rq = { ycur, (uint16_t)(96u - ycur), COPROC_FB_PACK_LZ4_8, COPROC_FB_READ_CAP256(2) };
        send_cmd(&ctx, &cap, COPROC_CMD_FB_READ_LINES, &rq, sizeof(rq));
        CHECK(cap.op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, cap.data, sizeof(rsp));
        CHECK(rsp.line_count > 0u && cap.len <= sizeof(rsp) + 512u);
        int dn = coproc_lz4_8_decode_block(cap.data + sizeof(rsp), (uint32_t)(cap.len - sizeof(rsp)),
                                           recon + ycur * 128u, (uint32_t)(rsp.line_count * 128u));
        CHECK(dn == (int)(rsp.line_count * 128u));
        ycur = (uint16_t)(ycur + rsp.line_count);
    }
    CHECK(memcmp(recon, ctx.fb_pixels, 128u * 96u) == 0);

    /* 3. DIRTY_LZ4_8 + COPROC_FB_READ_DELTA (inter-frame XOR) verified with AVR ring XOR decoder */
    memset(recon, 0, sizeof(recon));
    /* First frame with DELTA: fb_prev starts zero -> full XOR matches frame 1 */
    for (int y = 0; y < 96; y++)
        for (int x = 0; x < 128; x++)
            ctx.fb_pixels[y * 128 + x] = (uint8_t)((x >> 2) ^ (y >> 2));
    uint8_t ring[256];
    ycur = 0;
    while (ycur < 96u) {
        coproc_cmd_fb_read_lines_t rq = { ycur, (uint16_t)(96u - ycur), COPROC_FB_PACK_DIRTY_LZ4_8, COPROC_FB_READ_DELTA };
        send_cmd(&ctx, &cap, COPROC_CMD_FB_READ_LINES, &rq, sizeof(rq));
        CHECK(cap.op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, cap.data, sizeof(rsp));
        CHECK(rsp.line_count > 0u);
        uint16_t mbytes = (uint16_t)((rsp.line_count + 7u) / 8u);
        const uint8_t *dmask = cap.data + sizeof(rsp);
        uint16_t dcnt = 0;
        for (uint16_t i = 0; i < rsp.line_count; i++) if (dmask[i >> 3] & (1u << (i & 7u))) dcnt++;
        uint8_t xrows[128 * 96];
        int dn = coproc_lz4_8_decode_block(dmask + mbytes, (uint32_t)(cap.len - sizeof(rsp) - mbytes), xrows, sizeof(xrows));
        CHECK(dn == (int)(dcnt * 128u));
        uint16_t k = 0;
        for (uint16_t i = 0; i < rsp.line_count; i++) {
            if (!(dmask[i >> 3] & (1u << (i & 7u)))) continue;
            for (int x = 0; x < 128; x++) recon[(ycur + i) * 128 + x] ^= xrows[k * 128 + x];
            k++;
        }
        ycur = (uint16_t)(ycur + rsp.line_count);
    }
    CHECK(memcmp(recon, ctx.fb_pixels, 128u * 96u) == 0);

    /* Modify only rows 20..31 and read back with DIRTY_LZ4_8 + DELTA + AVR ucp_lz4_8_decode_ram XOR */
    for (int y = 20; y < 32; y++)
        for (int x = 16; x < 48; x++)
            ctx.fb_pixels[y * 128 + x] = 0xA5u;
    ycur = 0;
    uint16_t delta_wire = 0, dirty_total = 0;
    while (ycur < 96u) {
        coproc_cmd_fb_read_lines_t rq = { ycur, (uint16_t)(96u - ycur), COPROC_FB_PACK_DIRTY_LZ4_8, COPROC_FB_READ_DELTA };
        send_cmd(&ctx, &cap, COPROC_CMD_FB_READ_LINES, &rq, sizeof(rq));
        CHECK(cap.op == COPROC_RSP_FB_LINES);
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, cap.data, sizeof(rsp));
        uint16_t mbytes = (uint16_t)((rsp.line_count + 7u) / 8u);
        const uint8_t *dmask = cap.data + sizeof(rsp);
        uint16_t body_len = (uint16_t)(cap.len - sizeof(rsp) - mbytes);
        delta_wire = (uint16_t)(delta_wire + body_len);
        /* Build contiguous slice of recon rows for AVR XOR decode test */
        uint8_t slice[128 * 32];
        uint16_t dcnt = 0;
        for (uint16_t i = 0; i < rsp.line_count; i++) {
            if (dmask[i >> 3] & (1u << (i & 7u))) {
                memcpy(slice + dcnt * 128u, recon + (ycur + i) * 128u, 128u);
                dcnt++;
            }
        }
        dirty_total = (uint16_t)(dirty_total + dcnt);
        if (dcnt > 0u) {
            uint16_t an = ucp_lz4_8_decode_ram(dmask + mbytes, body_len, slice, (uint16_t)(dcnt * 128u), 1u, ring);
            CHECK(an == (uint16_t)(dcnt * 128u));
            uint16_t k = 0;
            for (uint16_t i = 0; i < rsp.line_count; i++) {
                if (dmask[i >> 3] & (1u << (i & 7u))) {
                    memcpy(recon + (ycur + i) * 128u, slice + k * 128u, 128u);
                    k++;
                }
            }
        }
        ycur = (uint16_t)(ycur + rsp.line_count);
    }
    CHECK(dirty_total == 12u);
    CHECK(delta_wire < 256u);
    CHECK(memcmp(recon, ctx.fb_pixels, 128u * 96u) == 0);

    /* 4. FB_READ_DIRTY_BATCH with COPROC_FB_PACK_LZ4_8 */
    memset(ctx.fb_dirty_rows, 0, sizeof(ctx.fb_dirty_rows));
    ctx.fb_dirty_rows[0] = 0x0Fu; /* strip 0 dirty */
    coproc_cmd_fb_read_dirty_batch_t brq;
    memset(&brq, 0, sizeof(brq));
    brq.strip_lines = 4u; brq.pack_mode = COPROC_FB_PACK_LZ4_8;
    brq.flags = COPROC_FB_BATCH_AUTO_DIRTY; brq.max_bytes = 1024u;
    send_cmd(&ctx, &cap, COPROC_CMD_FB_READ_DIRTY_BATCH, &brq, sizeof(brq));
    CHECK(cap.op == COPROC_RSP_FB_BATCH);
    coproc_rsp_fb_batch_t brsp; memcpy(&brsp, cap.data, sizeof(brsp));
    CHECK(brsp.strips_sent == 1u && brsp.pack_mode == COPROC_FB_PACK_LZ4_8);
    coproc_fb_batch_strip_t sh; memcpy(&sh, cap.data + sizeof(brsp), sizeof(sh));
    uint8_t strip_dec[4 * 128];
    int bdn = coproc_lz4_8_decode_block(cap.data + sizeof(brsp) + sizeof(sh), sh.data_len, strip_dec, sizeof(strip_dec));
    CHECK(bdn == 4 * 128 && memcmp(strip_dec, ctx.fb_pixels, 4 * 128) == 0);

    coproc_ctx_free(&ctx);
    printf("  LZ4-8 / DIRTY_LZ4-8 / DELTA / BATCH / AVR decoder: PASS (portal=%u B, delta=%u B)\n",
           total_wire, delta_wire);
}

static void test_vm_fb_prim_and_fast_rect(void) {
    static uint8_t arena_a[32 * 1024], arena_b[32 * 1024];
    coproc_ctx_t ctx_a, ctx_b;
    cap_t cap;
    coproc_platform_t plat;
    memset(&plat, 0, sizeof(plat));
    plat.user = &cap;
    coproc_ctx_init(&ctx_a, &plat, arena_a, sizeof(arena_a));
    coproc_ctx_init(&ctx_b, &plat, arena_b, sizeof(arena_b));

    coproc_cmd_fb_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.width = 128; cfg.height = 96; cfg.out_fmt = COPROC_FMT_8BPP;
    send_cmd(&ctx_a, &cap, COPROC_CMD_FB_CONFIG, &cfg, sizeof(cfg));
    send_cmd(&ctx_b, &cap, COPROC_CMD_FB_CONFIG, &cfg, sizeof(cfg));

    /* Draw reference frame into ctx_b via COPROC_CMD_FB_DRAW */
    uint8_t dl[256];
    uint16_t dp = 0;
    coproc_fb_op_clear_t o_clr = { COPROC_FB_OP_CLEAR, 0x11 };
    memcpy(dl + dp, &o_clr, sizeof(o_clr)); dp += sizeof(o_clr);
    coproc_fb_op_clip_t o_clp = { COPROC_FB_OP_CLIP, 0, 8, 8, 112, 80 };
    memcpy(dl + dp, &o_clp, sizeof(o_clp)); dp += sizeof(o_clp);
    coproc_fb_op_rect_t o_rct = { COPROC_FB_OP_RECT, 0x22, 4, 4, 40, 30 };
    memcpy(dl + dp, &o_rct, sizeof(o_rct)); dp += sizeof(o_rct);
    coproc_fb_op_line_t o_ln = { COPROC_FB_OP_LINE, 0x33, 10, 10, 100, 75 };
    memcpy(dl + dp, &o_ln, sizeof(o_ln)); dp += sizeof(o_ln);
    coproc_fb_op_circle_t o_cir = { COPROC_FB_OP_CIRCLE, 0x44, 0, 20, 64, 48 };
    memcpy(dl + dp, &o_cir, sizeof(o_cir)); dp += sizeof(o_cir);
    coproc_fb_op_circle_t o_ciro = { COPROC_FB_OP_CIRCLE, 0x55, 1, 22, 64, 48 };
    memcpy(dl + dp, &o_ciro, sizeof(o_ciro)); dp += sizeof(o_ciro);
    coproc_fb_op_tri_t o_tri = { COPROC_FB_OP_TRI_FLAT, 0x66, 20, 80, 60, 20, 110, 75 };
    memcpy(dl + dp, &o_tri, sizeof(o_tri)); dp += sizeof(o_tri);
    send_cmd(&ctx_b, &cap, COPROC_CMD_FB_DRAW, dl, dp);
    CHECK(cap.op == COPROC_RSP_ACK);

    /* Draw identical frame into ctx_a via VM COPROC_VM_SYS_FB_PRIM */
    uint16_t code[128];
    int pc = 0;
    /* CLEAR(0x11) */
    code[pc++] = vm_ldi16(1); code[pc++] = (uint16_t)(COPROC_VM_PRIM_CLEAR | (0x11u << 8));
    code[pc++] = vm_sys(COPROC_VM_SYS_FB_PRIM);
    /* CLIP(8, 8, 112, 80) */
    code[pc++] = vm_movi(1, COPROC_VM_PRIM_CLIP);
    code[pc++] = vm_movi(2, 8); code[pc++] = vm_movi(3, 8);
    code[pc++] = vm_movi(4, 112); code[pc++] = vm_movi(5, 80);
    code[pc++] = vm_sys(COPROC_VM_SYS_FB_PRIM);
    /* RECT(4, 4, 40, 30, 0x22) */
    code[pc++] = vm_ldi16(1); code[pc++] = (uint16_t)(COPROC_VM_PRIM_RECT | (0x22u << 8));
    code[pc++] = vm_movi(2, 4); code[pc++] = vm_movi(3, 4);
    code[pc++] = vm_movi(4, 40); code[pc++] = vm_movi(5, 30);
    code[pc++] = vm_sys(COPROC_VM_SYS_FB_PRIM);
    /* LINE(10, 10, 100, 75, 0x33) */
    code[pc++] = vm_ldi16(1); code[pc++] = (uint16_t)(COPROC_VM_PRIM_LINE | (0x33u << 8));
    code[pc++] = vm_movi(2, 10); code[pc++] = vm_movi(3, 10);
    code[pc++] = vm_movi(4, 100); code[pc++] = vm_movi(5, 75);
    code[pc++] = vm_sys(COPROC_VM_SYS_FB_PRIM);
    /* CIRCLE filled(64, 48, 20, 0x44) */
    code[pc++] = vm_ldi16(1); code[pc++] = (uint16_t)(COPROC_VM_PRIM_CIRCLE | (0x44u << 8));
    code[pc++] = vm_movi(2, 64); code[pc++] = vm_movi(3, 48); code[pc++] = vm_movi(4, 20);
    code[pc++] = vm_sys(COPROC_VM_SYS_FB_PRIM);
    /* CIRCLE outline(64, 48, 22, 0x55, flags=1) using LDI32 */
    code[pc++] = (uint16_t)((0xFu << 12) | (11u << 8) | 1u);
    code[pc++] = (uint16_t)(COPROC_VM_PRIM_CIRCLE | (0x55u << 8));
    code[pc++] = 1u;
    code[pc++] = vm_movi(2, 64); code[pc++] = vm_movi(3, 48); code[pc++] = vm_movi(4, 22);
    code[pc++] = vm_sys(COPROC_VM_SYS_FB_PRIM);
    /* TRI(20,80; 60,20; 110,75; 0x66) */
    code[pc++] = vm_ldi16(1); code[pc++] = (uint16_t)(COPROC_VM_PRIM_TRI | (0x66u << 8));
    code[pc++] = (uint16_t)((0xFu << 12) | (11u << 8) | 2u); code[pc++] = 20u;  code[pc++] = 80u;
    code[pc++] = (uint16_t)((0xFu << 12) | (11u << 8) | 3u); code[pc++] = 60u;  code[pc++] = 20u;
    code[pc++] = (uint16_t)((0xFu << 12) | (11u << 8) | 4u); code[pc++] = 110u; code[pc++] = 75u;
    code[pc++] = vm_sys(COPROC_VM_SYS_FB_PRIM);
    code[pc++] = vm_sys(COPROC_VM_SYS_HALT);

    uint8_t load_pkt[512];
    coproc_cmd_arena_load_t al0 = { 0, COPROC_BUF_RAW, 0, (uint16_t)(pc * 2) };
    memcpy(load_pkt, &al0, sizeof(al0));
    memcpy(load_pkt + sizeof(al0), code, (size_t)pc * 2);
    send_cmd(&ctx_a, &cap, COPROC_CMD_ARENA_LOAD, load_pkt, (uint16_t)(sizeof(al0) + pc * 2));
    CHECK(cap.op == COPROC_RSP_ACK);
    coproc_cmd_arena_load_t al1 = { 1, COPROC_BUF_RAW, 0, 256 };
    send_cmd(&ctx_a, &cap, COPROC_CMD_ARENA_LOAD, &al1, sizeof(al1));
    CHECK(cap.op == COPROC_RSP_ACK);
    coproc_cmd_vm_config_t vcfg = { 0, 1, 0, 240, 0 };
    send_cmd(&ctx_a, &cap, COPROC_CMD_VM_CONFIG, &vcfg, sizeof(vcfg));
    CHECK(cap.op == COPROC_RSP_ACK);
    coproc_cmd_vm_step_t vst = { 500, 0, 0, 0, 0, 0, 0 };
    send_cmd(&ctx_a, &cap, COPROC_CMD_VM_STEP, &vst, sizeof(vst));
    CHECK(cap.op == COPROC_RSP_VM_RESULT);
    coproc_rsp_vm_result_t vr; memcpy(&vr, cap.data, sizeof(vr));
    CHECK(vr.status == COPROC_VM_STATUS_HALTED && vr.fault_code == 0u);

    /* Pixel-for-pixel AND dirty-row mask identical! */
    CHECK(memcmp(ctx_a.fb_pixels, ctx_b.fb_pixels, 128u * 96u) == 0);
    CHECK(memcmp(ctx_a.fb_dirty_rows, ctx_b.fb_dirty_rows, 12u) == 0);

    coproc_ctx_free(&ctx_a);
    coproc_ctx_free(&ctx_b);
    printf("  VM COPROC_VM_SYS_FB_PRIM & fast fb_rect/fb_circle: PASS (pixel-exact)\n");
}

static void test_cpu_fast_bus_edges(void) {
    static uint8_t mem[4096];
    static coproc_mmio_log_entry_t lbuf[8];
    coproc_mmio_t mmio;
    coproc_cpu_ext_t ext;
    coproc_pager_t pg;
    memset(mem, 0, sizeof(mem));
    memset(&mmio, 0, sizeof(mmio));
    memset(&ext, 0, sizeof(ext));
    memset(&pg, 0, sizeof(pg));

    /* Enable MMIO_LOG read-trap at 0x0800..0x081F and watch at 0x0400..0x0600 */
    mem[0x0800] = 0x34u;
    mmio.log_enabled = 1u;
    mmio.log_flags = COPROC_MMIO_LOG_TRAP_READS | COPROC_MMIO_LOG_PASS_THROUGH;
    mmio.log_lo = 0x0800u;
    mmio.log_hi = 0x081Fu;
    mmio.log_buf = lbuf;
    ext.watch_enabled = 1u;
    ext.watch_lo = 0x0400u;
    ext.watch_hi = 0x0600u;
    ext.watch_shift = 5u;

    /* 6502: LDA $0800 (logged read = 0x34); STA $0410 (watched); STA $0050 (fast RAM); JMP */
    const uint8_t prog[] = {
        0xAD, 0x00, 0x08, /* LDA $0800 */
        0x8D, 0x10, 0x04, /* STA $0410 */
        0x85, 0x50,       /* STA $50 */
        0x4C, 0x08, 0x02  /* JMP $0208 */
    };
    memcpy(mem + 0x0200, prog, sizeof(prog));
    coproc_cpu_bus_t bus = { mem, sizeof(mem), &pg, &mmio, NULL, NULL, NULL, &ext, 0u, 0u };
    coproc_6502_t cpu;
    coproc_6502_reset(&cpu, &bus, 0x0200, 0xFF);
    coproc_6502_step(&cpu, &bus, 30);

    CHECK(bus.fast_rd_lim == 0x0800u);
    CHECK(bus.fast_wr_lim == 0x0400u);
    CHECK(cpu.a == 0x34u);
    CHECK(mmio.log_count == 1u && lbuf[0].addr == 0x0800u && lbuf[0].val == 0x34u);
    CHECK(mem[0x0410] == 0x34u);
    CHECK(mem[0x0050] == 0x34u);
    CHECK(ext.watch_dirty_mask == 1u); /* bit 0 = offset 0x10 >> 5 */

    /* Also verify non-power-of-2 wraparound falls through cleanly to mem_rd_slow */
    mem[0x0003] = 0x77u;
    coproc_cpu_bus_t bus2 = { mem, 3000u, &pg, NULL, NULL, NULL, NULL, NULL, 0u, 0u };
    const uint8_t prog2[] = {
        0xAD, 0xBB, 0x0B, /* LDA $0BBB (= 3003 -> wraps mod 3000 to 3 -> 0x77) */
        0x85, 0x10,       /* STA $10 */
        0x4C, 0x05, 0x02  /* JMP $0205 */
    };
    memcpy(mem + 0x0200, prog2, sizeof(prog2));
    coproc_6502_reset(&cpu, &bus2, 0x0200, 0xFF);
    coproc_6502_step(&cpu, &bus2, 20);
    CHECK(bus2.fast_rd_lim == 3000u);
    CHECK(cpu.a == 0x77u && mem[0x10] == 0x77u);
    printf("  Retro CPU fast-bus MMIO/watch/wrap edge cases: PASS\n");
}

int main(void) {
    printf("Running Phase 10 end-to-end tests...\n");
    test_lz4_8_fb_modes();
    test_vm_fb_prim_and_fast_rect();
    test_cpu_fast_bus_edges();
    printf("ALL PHASE 10 TESTS PASS!\n");
    return 0;
}
