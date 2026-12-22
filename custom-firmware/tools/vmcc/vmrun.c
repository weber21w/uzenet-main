/* vmrun - run a vmcc program on the real coprocessor VM (uzenet_coproc.c)
 * through its command interface: ARENA_LOAD, VM_CONFIG, VM_STEP.
 *
 * usage: vmrun CODE.bin DATA.bin [options]
 *   --entry PC         entry word address (default 0)
 *   --out OFF:LEN      print LEN bytes of the data slot at OFF as hex when done
 *   --in OFF:HEX       write bytes into the data slot before each step
 *   --frames N         stop after N yields (default: run until halt)
 *   --max-steps N      give up after N instructions (default 200000000)
 *   --fb WxH           FB_CONFIG an 8bpp framebuffer first (for SYS FB_DRAW)
 *   --fb-out FILE      write the framebuffer to FILE as raw 8bpp when done
 *
 * Prints "status=... steps=... yields=... pc=..." and, with --out, "out=HEX".
 * Exit code 0 on halt (or reaching --frames), 2 on a VM fault.
 */
#include "uzenet_coproc.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t last_op;
static uint16_t last_len;
static uint8_t last_data[COPROC_MAX_PAYLOAD];

static void send_fn(void *u, uint8_t op, uint8_t seq, const void *d, uint16_t len) {
    (void)u; (void)seq;
    last_op = op;
    last_len = len;
    if (len && d) memcpy(last_data, d, len);
}

static uint32_t trng(void *u) { (void)u; return 0x12345678u; }

static void cmd(coproc_ctx_t *ctx, uint8_t op, const void *payload, uint16_t len) {
    coproc_hdr_t h = { COPROC_SYNC_MAGIC, op, 1, 0, len };
    last_op = 0;
    coproc_handle_packet(ctx, &h, (const uint8_t *)payload, send_fn);
    if (last_op == COPROC_RSP_ERROR) {
        coproc_rsp_error_t e; memcpy(&e, last_data, sizeof(e));
        fprintf(stderr, "vmrun: command 0x%02x failed: err %u detail %u\n", op, e.err_code, e.detail);
        exit(3);
    }
}

static uint8_t *read_file(const char *path, long *n) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(3); }
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*n ? *n : 1);
    if (fread(b, 1, *n, f) != (size_t)*n) { perror(path); exit(3); }
    fclose(f);
    return b;
}

static void load(coproc_ctx_t *ctx, uint8_t slot, uint8_t type, const uint8_t *d, long n) {
    static uint8_t buf[sizeof(coproc_cmd_arena_load_t) + 1024];
    if (n > 65535) { fprintf(stderr, "vmrun: slot image too big (%ld)\n", n); exit(3); }
    for (long off = 0; off < n || off == 0; off += 1024) {
        uint16_t chunk = (uint16_t)((n - off) > 1024 ? 1024 : (n - off));
        coproc_cmd_arena_load_t h = { slot, type, (uint16_t)off, (uint16_t)n };
        memcpy(buf, &h, sizeof(h));
        memcpy(buf + sizeof(h), d + off, chunk);
        cmd(ctx, COPROC_CMD_ARENA_LOAD, buf, (uint16_t)(sizeof(h) + chunk));
        if (n == 0) break;
    }
}

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: vmrun CODE.bin DATA.bin [--entry PC] [--out OFF:LEN] "
                        "[--in OFF:HEX] [--frames N] [--max-steps N]\n");
        return 3;
    }
    long cn, dn;
    uint8_t *code = read_file(argv[1], &cn);
    uint8_t *data = read_file(argv[2], &dn);
    unsigned entry = 0, out_off = 0, out_len = 0, in_off = 0, in_len = 0;
    long frames = -1;
    unsigned long long max_steps = 200000000ull;
    static uint8_t in_bytes[1024];
    unsigned fb_w = 0, fb_h = 0;
    const char *fb_out = NULL;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--entry") && i + 1 < argc) entry = (unsigned)strtoul(argv[++i], 0, 0);
        else if (!strcmp(argv[i], "--out") && i + 1 < argc) {
            if (sscanf(argv[++i], "%u:%u", &out_off, &out_len) != 2) return 3;
        } else if (!strcmp(argv[i], "--in") && i + 1 < argc) {
            char *s = argv[++i];
            char *c = strchr(s, ':');
            if (!c) return 3;
            in_off = (unsigned)strtoul(s, 0, 0);
            for (c++; c[0] && c[1] && in_len < sizeof(in_bytes); c += 2)
                in_bytes[in_len++] = (uint8_t)(hexval(c[0]) * 16 + hexval(c[1]));
        } else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = strtol(argv[++i], 0, 0);
        else if (!strcmp(argv[i], "--max-steps") && i + 1 < argc) max_steps = strtoull(argv[++i], 0, 0);
        else if (!strcmp(argv[i], "--fb") && i + 1 < argc) {
            if (sscanf(argv[++i], "%ux%u", &fb_w, &fb_h) != 2) return 3;
        } else if (!strcmp(argv[i], "--fb-out") && i + 1 < argc) fb_out = argv[++i];
        else { fprintf(stderr, "vmrun: unknown option %s\n", argv[i]); return 3; }
    }

    static uint8_t arena[160 * 1024];
    coproc_platform_t plat;
    memset(&plat, 0, sizeof(plat));
    plat.trng_fn = trng;
    plat.cpu_mhz = 160;
    static coproc_ctx_t ctx;
    coproc_ctx_init(&ctx, &plat, arena, sizeof(arena));

    if (fb_w && fb_h) {
        coproc_cmd_fb_config_t fc;
        memset(&fc, 0, sizeof(fc));
        fc.width = (uint16_t)fb_w;
        fc.height = (uint16_t)fb_h;
        fc.out_fmt = COPROC_FMT_8BPP;
        cmd(&ctx, COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));
    }
    load(&ctx, 1, COPROC_BUF_VM_CODE, code, cn);
    load(&ctx, 2, COPROC_BUF_VM_DATA, data, dn);
    coproc_cmd_vm_config_t vc = { 1, 2, (uint16_t)entry, (uint16_t)dn, 0 };
    cmd(&ctx, COPROC_CMD_VM_CONFIG, &vc, sizeof(vc));

    static uint8_t stepbuf[sizeof(coproc_cmd_vm_step_t) + 1024];
    unsigned long long steps = 0;
    long yields = 0;
    int first = 1;
    coproc_rsp_vm_result_t r;
    memset(&r, 0, sizeof(r));
    for (;;) {
        coproc_cmd_vm_step_t st;
        memset(&st, 0, sizeof(st));
        st.fuel_limit = 65535;
        st.in_offset = (uint16_t)in_off;
        st.in_bytes = (uint16_t)in_len;
        st.reset_pc = (uint8_t)first;
        first = 0;
        memcpy(stepbuf, &st, sizeof(st));
        memcpy(stepbuf + sizeof(st), in_bytes, in_len);
        cmd(&ctx, COPROC_CMD_VM_STEP, stepbuf, (uint16_t)(sizeof(st) + in_len));
        if (last_op != COPROC_RSP_VM_RESULT) { fprintf(stderr, "vmrun: no VM result\n"); return 3; }
        memcpy(&r, last_data, sizeof(r));
        steps += r.steps_run;
        if (r.status == COPROC_VM_STATUS_HALTED || r.status == COPROC_VM_STATUS_FAULT) break;
        if (r.status == COPROC_VM_STATUS_YIELDED) {
            yields++;
            if (frames >= 0 && yields >= frames) break;
        }
        if (steps > max_steps) { fprintf(stderr, "vmrun: step limit reached\n"); break; }
    }
    const char *names[] = { "halted", "yielded", "no_fuel" };
    printf("status=%s fault=%u steps=%llu yields=%ld pc=%u\n",
           r.status == COPROC_VM_STATUS_FAULT ? "fault" : (r.status < 3 ? names[r.status] : "?"),
           r.fault_code, steps, yields, r.pc);
    if (out_len) {
        /* read back through VM_STEP with zero fuel, as the AVR would */
        coproc_cmd_vm_step_t st;
        memset(&st, 0, sizeof(st));
        st.out_offset = (uint16_t)out_off;
        st.out_bytes = (uint16_t)out_len;
        cmd(&ctx, COPROC_CMD_VM_STEP, &st, sizeof(st));
        coproc_rsp_vm_result_t rr; memcpy(&rr, last_data, sizeof(rr));
        if (rr.out_bytes != out_len) { fprintf(stderr, "vmrun: --out range rejected\n"); return 3; }
        printf("out=");
        for (unsigned i = 0; i < out_len; i++) printf("%02x", last_data[sizeof(rr) + i]);
        printf("\n");
    }
    if (fb_out && ctx.fb_pixels) {
        FILE *f = fopen(fb_out, "wb");
        if (!f || fwrite(ctx.fb_pixels, 1, (size_t)ctx.fb_w * ctx.fb_h, f) != (size_t)ctx.fb_w * ctx.fb_h) {
            perror(fb_out); return 3;
        }
        fclose(f);
    }
    return r.status == COPROC_VM_STATUS_FAULT ? 2 : 0;
}
