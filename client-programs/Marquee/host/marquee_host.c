/* marquee_host - render Marquee test shots on the real coprocessor code.
 *
 * Loads the art into arena slots, configures a 128x80 8bpp framebuffer and
 * renders each shot either natively (render.c built for the host, its op
 * batches sent as COPROC_CMD_FB_DRAW) or on the coprocessor VM (the vmcc
 * build of vm_main.c, stepped with VM_STEP until it yields). For every shot
 * it writes OUT/NAME.fb (raw RGB332) and OUT/NAME.ccc (FB_READ_LINES in the
 * CCC layout the 644 kernel displays), and prints draw statistics.
 *
 * usage: marquee_host ASSETS.bin OUT_DIR [--vm CODE.bin DATA.bin MAP] [--walk N] [--boom N] [--arms]
 */
#include "uzenet_coproc.h"
#include "render.h"
#include "assets.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOT_VM_CODE 14
#define SLOT_VM_DATA 15

static coproc_ctx_t ctx;
static uint8_t last_op;
static uint16_t last_len;
static uint8_t last_data[COPROC_MAX_PAYLOAD + 64];

static void send_fn(void *u, uint8_t op, uint8_t seq, const void *d, uint16_t len)
{
    (void)u; (void)seq;
    last_op = op;
    last_len = len;
    if (len && d) memcpy(last_data, d, len);
}

static uint32_t trng(void *u) { (void)u; return 0x2468ACE1u; }

static int cmd(uint8_t op, const void *payload, uint16_t len, int fatal)
{
    coproc_hdr_t h = { COPROC_SYNC_MAGIC, op, 1, 0, len };
    last_op = 0;
    coproc_handle_packet(&ctx, &h, (const uint8_t *)payload, send_fn);
    if (last_op == COPROC_RSP_ERROR) {
        coproc_rsp_error_t e;
        memcpy(&e, last_data, sizeof(e));
        if (fatal) {
            fprintf(stderr, "marquee_host: command 0x%02x failed: err %u detail %u\n",
                    op, e.err_code, e.detail);
            exit(3);
        }
        return e.err_code ? e.err_code : 255;
    }
    return 0;
}

/* render.c's __fb_draw() in a host build */
static int dump_ops;

static void dump(const uint8_t *b, unsigned n)
{
    unsigned pos = 0;
    while (pos < n) {
        uint8_t op = b[pos];
        if (op == COPROC_FB_OP_TEX_COLUMNS) {
            coproc_fb_op_tex_columns_t h; memcpy(&h, b + pos, sizeof(h));
            printf("TEX_COLUMNS slot=%u flags=%u n=%u\n", h.tex_slot, h.flags, h.count);
            for (unsigned i = 0; i < h.count; i++) {
                coproc_tex_column_t c; memcpy(&c, b + pos + 8 + 20 * i, 20);
                printf("  x=%d y=%d..%d col=%u v0=%d dv=%d l=%u\n", c.x, c.y0, c.y1, c.col, c.v0, c.dv, c.light);
            }
            pos += 8 + 20u * h.count;
        } else if (op == COPROC_FB_OP_TEX_SPANS) {
            coproc_fb_op_tex_spans_t h; memcpy(&h, b + pos, sizeof(h));
            printf("TEX_SPANS slot=%u n=%u\n", h.tex_slot, h.count);
            for (unsigned i = 0; i < h.count; i++) {
                coproc_tex_span_t c; memcpy(&c, b + pos + 8 + 24 * i, 24);
                printf("  y=%d x=%d..%d l=%u\n", c.y, c.x0, c.x1, c.light);
            }
            pos += 8 + 24u * h.count;
        } else if (op == COPROC_FB_OP_BILLBOARD_Z) {
            coproc_fb_op_billboard_z_t h; memcpy(&h, b + pos, sizeof(h));
            printf("BILLBOARD light=%u x=%d y=%d w=%u h=%u src=%u flags=%u\n", h.light, h.dst_x, h.dst_y,
                   h.dst_w, h.dst_h, h.src_offset, h.flags);
            pos += sizeof(h);
        } else if (op == COPROC_FB_OP_COL_CLIP) {
            coproc_fb_op_col_clip_t h; memcpy(&h, b + pos, sizeof(h));
            pos += sizeof(h) + (h.mode == COPROC_COLCLIP_OPEN ? 0u : 4u * h.count);
        } else return;
    }
}

int __vmcc_host_fb_draw(const void *p, unsigned n)
{
    if (dump_ops) {
        const uint8_t *b = p;
        if (b[0] == COPROC_FB_OP_BLEND_STATE && n >= 20) dump(b + 20, n - 20); else dump(b, n);
    }
    return cmd(COPROC_CMD_FB_DRAW, p, (uint16_t)n, 0);
}

static uint8_t *read_file(const char *path, long *n)
{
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

static void load_slot(uint8_t slot, uint8_t type, const uint8_t *d, long n)
{
    static uint8_t buf[sizeof(coproc_cmd_arena_load_t) + 1024];
    if (n > 65535) { fprintf(stderr, "marquee_host: slot %u too big\n", slot); exit(3); }
    for (long off = 0; off < n || off == 0; off += 1024) {
        uint16_t chunk = (uint16_t)((n - off) > 1024 ? 1024 : (n - off));
        coproc_cmd_arena_load_t h = { slot, type, (uint16_t)off, (uint16_t)n };
        memcpy(buf, &h, sizeof(h));
        memcpy(buf + sizeof(h), d + off, chunk);
        cmd(COPROC_CMD_ARENA_LOAD, buf, (uint16_t)(sizeof(h) + chunk), 1);
        if (n == 0) break;
    }
}

static long map_lookup(const char *map, const char *name)
{
    FILE *f = fopen(map, "r");
    char line[256], sym[128];
    long addr;
    if (!f) { perror(map); exit(3); }
    int data = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "# data")) { data = 1; continue; }
        if (line[0] == '#') { data = 0; continue; }
        if (data && sscanf(line, " %ld %127s", &addr, sym) == 2 && !strcmp(sym, name)) {
            fclose(f);
            return addr;
        }
    }
    fclose(f);
    fprintf(stderr, "marquee_host: %s not in %s\n", name, map);
    exit(3);
}

/* ---- shots ---------------------------------------------------------------- */

struct shot {
    const char *name;
    int x, y, ang;                       /* the viewer, player 0 */
    int ox[3], oy[3], oang[3];           /* players 1..3; x < 0 = not present */
};

#define NONE { -1, -1, -1 }, { 0, 0, 0 }, { 0, 0, 0 }

static const struct shot shots[] = {
    { "street",       256,  60, 256, { 300, -1, -1 }, { 150, 0, 0 }, { 128, 0, 0 } },
    { "street_side",  420,  90, 160, NONE },
    { "entrance",     256, 170, 256, { 250, -1, -1 }, { 320, 0, 0 }, { 768, 0, 0 } },
    { "foyer",        200, 260, 300, { 300, 230, -1 }, { 380, 300, 0 }, { 600, 768, 0 } },
    { "foyer_back",   256, 400, 768, NONE },
    { "auditorium",   256, 500, 256, { 200, 330, -1 }, { 620, 700, 0 }, { 768, 768, 0 } },
    { "stage_view",   300, 760, 768, NONE },
    { "washroom_in",  330, 320,   0, NONE },
    { "mirror",       440, 320,   0, { 470, -1, -1 }, { 300, 0, 0 }, { 512, 0, 0 } },
    { "mirror_angle", 420, 290,  80, { 460, -1, -1 }, { 350, 0, 0 }, { 300, 0, 0 } },
    { "mirror_close", 495, 320,   0, NONE },
    { "stage_angled", 300, 590, 240, { 230, -1, -1 }, { 770, 0, 0 }, { 768, 0, 0 } },
    { "courtyard",    540, 100,   0, { 600, 740, -1 }, { 40, 170, 0 }, { 512, 512, 0 } },
    { "canal",        650, -40,  90, { 736, -1, -1 }, { 30, 0, 0 }, { 700, 0, 0 } },
    { "in_canal",     736, -20, 256, { 736, 740, -1 }, { 96, 200, 0 }, { 768, 768, 0 } },
    { "wading",       600, 200,  15, { 730, -1, -1 }, { 215, 0, 0 }, { 500, 0, 0 } },
    { "far_bank",     810, 200, 600, NONE },
    { "foyer_corner", 220, 320, 610, { 160, -1, -1 }, { 280, 0, 0 }, { 100, 0, 0 } },
};

#define NSHOTS ((int)(sizeof(shots) / sizeof(shots[0])))

static void shot_input(const struct shot *s, struct game_in *g)
{
    memset(g, 0, sizeof(*g));
    g->self = 0;
    g->pl[0].x = s->x << 16;
    g->pl[0].y = s->y << 16;
    g->pl[0].ang = s->ang;
    g->pl[0].alive = 1;
    g->pl[0].weapon = WPN_SHOTGUN;                   /* what everyone spawns with */
    for (int i = 0; i < 3; i++) {
        if (s->ox[i] < 0) continue;
        g->pl[1 + i].x = s->ox[i] << 16;
        g->pl[1 + i].y = s->oy[i] << 16;
        g->pl[1 + i].ang = s->oang[i];
        g->pl[1 + i].alive = 1;
    }
}

/* ---- rendering -------------------------------------------------------------- */

static int use_vm;
static long arena_cap;                   /* --arena N: the coprocessor's arena size */
static unsigned long *prof;              /* --profile: VM steps per code word */
static long prof_words;
static long vm_gin, vm_stats;

static uint8_t *wpn_blocks;              /* --weapons: trimmed builds swap the held weapon in */
static int wpn_loaded = -1;
static void load_slot(uint8_t slot, uint8_t type, const uint8_t *d, long n);

static void render(const struct game_in *g, struct render_stats *st, unsigned long *steps)
{
    *steps = 0;
    if (wpn_blocks && g->pl[g->self].weapon != wpn_loaded) {   /* as the 644 does */
        wpn_loaded = g->pl[g->self].weapon;
        load_slot(SLOT_WEAPON, COPROC_BUF_SPRITE_SHEET,
                  wpn_blocks + (long)wpn_loaded * 2 * WPN_W * WPN_H, 2L * WPN_W * WPN_H);
    }
    if (!use_vm) {
        gin = *g;
        render_frame();
        *st = rstats;
        return;
    }
    static uint8_t stepbuf[sizeof(coproc_cmd_vm_step_t) + sizeof(struct game_in)];
    static int first = 1;
    int in_given = 0;
    for (;;) {
        coproc_cmd_vm_step_t s;
        memset(&s, 0, sizeof(s));
        s.fuel_limit = prof ? 1 : 65535;
        s.reset_pc = (uint8_t)first;
        first = 0;
        uint16_t len = sizeof(s);
        if (!in_given) {
            s.in_offset = (uint16_t)vm_gin;
            s.in_bytes = sizeof(struct game_in);
            memcpy(stepbuf + sizeof(s), g, sizeof(*g));
            len += sizeof(*g);
            in_given = 1;
        }
        memcpy(stepbuf, &s, sizeof(s));
        cmd(COPROC_CMD_VM_STEP, stepbuf, len, 1);
        coproc_rsp_vm_result_t r;
        memcpy(&r, last_data, sizeof(r));
        if (prof && r.steps_run && r.pc < prof_words) prof[r.pc]++;
        *steps += r.steps_run;
        if (r.status == COPROC_VM_STATUS_YIELDED) break;
        if (r.status != COPROC_VM_STATUS_NO_FUEL) {
            fprintf(stderr, "marquee_host: VM stopped: status %u fault %u pc %u\n",
                    r.status, r.fault_code, r.pc);
            exit(2);
        }
    }
    coproc_cmd_vm_step_t s;
    memset(&s, 0, sizeof(s));
    s.out_offset = (uint16_t)vm_stats;
    s.out_bytes = sizeof(struct render_stats);
    cmd(COPROC_CMD_VM_STEP, &s, sizeof(s), 1);
    memcpy(st, last_data + sizeof(coproc_rsp_vm_result_t), sizeof(*st));
}

static void save(const char *dir, const char *name)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.fb", dir, name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(3); }
    fwrite(ctx.fb_pixels, 1, (size_t)ctx.fb_w * ctx.fb_h, f);
    fclose(f);

    snprintf(path, sizeof(path), "%s/%s.ccc", dir, name);
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(3); }
    for (int y = 0; y < VIEW_H; y += 40) {           /* 1280 bytes per request */
        coproc_cmd_fb_read_lines_t rq = { (uint16_t)y, 40, COPROC_FB_PACK_CCC, 0 };
        cmd(COPROC_CMD_FB_READ_LINES, &rq, sizeof(rq), 1);
        if (last_op != COPROC_RSP_FB_LINES) { fprintf(stderr, "marquee_host: no FB_LINES\n"); exit(3); }
        fwrite(last_data + sizeof(coproc_rsp_fb_lines_t), 1,
               last_len - sizeof(coproc_rsp_fb_lines_t), f);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: marquee_host ASSETS.bin OUT_DIR [--vm CODE.bin DATA.bin MAP] "
                        "[--walk N] [--clear COLOR]\n");
        return 3;
    }
    const char *assets = argv[1], *out = argv[2];
    const char *vcode = NULL, *vdata = NULL, *vmap = NULL;
    int walk = 0, boom = 0, arms = 0;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--vm") && i + 3 < argc) {
            vcode = argv[++i]; vdata = argv[++i]; vmap = argv[++i];
            use_vm = 1;
        } else if (!strcmp(argv[i], "--weapons") && i + 1 < argc) {
            long wn;
            wpn_blocks = read_file(argv[++i], &wn);
        } else if (!strcmp(argv[i], "--arena") && i + 1 < argc) {
            arena_cap = atol(argv[++i]);
        } else if (!strcmp(argv[i], "--arms")) {
            arms = 1;
        } else if (!strcmp(argv[i], "--boom") && i + 1 < argc) {
            boom = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--walk") && i + 1 < argc) {
            walk = atoi(argv[++i]);
        } else if (!strcmp(argv[i], "--profile")) {
            prof_words = 65536;
            prof = calloc(65536, sizeof(*prof));
        } else if (!strcmp(argv[i], "--dump")) {
            dump_ops = 1;
        } else if (!strcmp(argv[i], "--clear") && i + 1 < argc) {
            clear_color = (int)strtol(argv[++i], 0, 0);
        } else {
            fprintf(stderr, "marquee_host: unknown option %s\n", argv[i]);
            return 3;
        }
    }

    static uint8_t arena[160 * 1024];
    if (arena_cap <= 0 || arena_cap > (long)sizeof(arena))
        arena_cap = sizeof(arena);
    static coproc_platform_t plat;
    plat.trng_fn = trng;
    plat.cpu_mhz = 160;
    coproc_ctx_init(&ctx, &plat, arena, (uint32_t)arena_cap);

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width = VIEW_W;
    fc.height = VIEW_H;
    fc.out_fmt = COPROC_FMT_8BPP;
    cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), 1);

    long an;
    uint8_t *a = read_file(assets, &an);
    long arena_used = 0;
    for (long p = 0; p + 6 <= an;) {
        uint8_t slot = a[p], type = a[p + 1];
        uint32_t n = (uint32_t)a[p + 2] | (uint32_t)a[p + 3] << 8 |
                     (uint32_t)a[p + 4] << 16 | (uint32_t)a[p + 5] << 24;
        load_slot(slot, type, a + p + 6, n);
        arena_used += n;
        p += 6 + n;
    }
    if (use_vm) {
        long cn, dn;
        uint8_t *code = read_file(vcode, &cn);
        uint8_t *data = read_file(vdata, &dn);
        vm_gin = map_lookup(vmap, "gin");
        vm_stats = map_lookup(vmap, "rstats");
        if (clear_color)
            data[map_lookup(vmap, "clear_color")] = (uint8_t)clear_color;
        load_slot(SLOT_VM_CODE, COPROC_BUF_VM_CODE, code, cn);
        load_slot(SLOT_VM_DATA, COPROC_BUF_VM_DATA, data, dn);
        arena_used += cn + dn;
        coproc_cmd_vm_config_t vc = { SLOT_VM_CODE, SLOT_VM_DATA, 0, (uint16_t)dn, 0 };
        cmd(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc), 1);
        free(code);
        free(data);
    }
    printf("mode=%s arena=%ld bytes loaded, %u of %ld in use\n", use_vm ? "vm" : "native",
           arena_used, (unsigned)ctx.arena_used, arena_cap);

    struct game_in g;
    struct render_stats st;
    unsigned long steps;
    for (int i = 0; i < NSHOTS; i++) {
        shot_input(&shots[i], &g);
        render(&g, &st, &steps);
        save(out, shots[i].name);
        printf("%-13s sectors=%2d columns=%3d spans=%3d sprites=%d flushes=%d mirror=%d err=%d",
               shots[i].name, st.sectors, st.columns, st.spans, st.sprites, st.flushes,
               st.mirror, st.err);
        if (use_vm) printf(" vm_steps=%lu", steps);
        printf("\n");
    }

    /* a walk from the street into the washroom, turning to face the mirror */
    static const int path[][3] = {
        { 256, 40, 256 }, { 256, 200, 256 }, { 256, 300, 256 }, { 330, 320, 0 },
        { 470, 320, 0 }, { 470, 320, 128 }, { 400, 300, 600 }, { 256, 470, 256 },
        { 256, 700, 256 },
    };
    unsigned long maxsteps = 0, sumsteps = 0, bmax = 0, bsum = 0;
    int fxmax = 0;
    unsigned long fmax = 0, fsum = 0;
    for (int f = 0; f < walk; f++) {
        int seg = (int)(sizeof(path) / sizeof(path[0])) - 1;
        int k = f * seg * 256 / walk;
        int s = k >> 8, t = k & 255;
        int da = ((path[s + 1][2] - path[s][2] + 512) & 1023) - 512;
        struct shot sh = { "walk", 0, 0, 0, { 300, 250, -1 }, { 150, 600, 0 }, { 0, 512, 0 } };
        sh.x = path[s][0] + (path[s + 1][0] - path[s][0]) * t / 256;
        sh.y = path[s][1] + (path[s + 1][1] - path[s][1]) * t / 256;
        sh.ang = (path[s][2] + da * t / 256) & 1023;
        shot_input(&sh, &g);
        g.pl[1].ang = (f * 16) & 1023;
        render(&g, &st, &steps);
        char name[32];
        snprintf(name, sizeof(name), "walk%03d", f);
        save(out, name);
        if (st.err) printf("%s err=%d\n", name, st.err);
        if (steps > maxsteps) maxsteps = steps;
        sumsteps += steps;
    }
    /* boom: fire two rockets down the foyer past a player at the far wall */
    for (int f = 0; f < boom; f++) {
        if (f < 60) {           /* close: down the foyer */
            struct shot sh = { "boom", 256, 236, 256, { 300, 190, -1 }, { 396, 330, 0 }, { 768, 0, 0 } };
            shot_input(&sh, &g);
            g.pl[0].ang = f < 22 ? 292 : 292 - (f - 22 < 6 ? (f - 22) * 4 : 24);
            g.pl[0].weapon = WPN_LAUNCHER;
            g.pl[0].fire = f == 2 || f == 30;
        } else {                /* far: across the canal into the hedge, 300 units off */
            struct shot sh = { "boom", 530, 100, 0, { 600, -1, -1 }, { 40, 0, 0 }, { 512, 0, 0 } };
            shot_input(&sh, &g);
            g.pl[0].ang = (f & 1) ? 4 : 0;
            g.pl[0].weapon = WPN_LAUNCHER;
            g.pl[0].fire = f == 62 || f == 66 || f == 70;
        }
        render(&g, &st, &steps);
        char name[32];
        snprintf(name, sizeof(name), "boom%03d", f);
        save(out, name);
        if (st.err) printf("%s err=%d\n", name, st.err);
        if (steps > bmax) bmax = steps;
        bsum += steps;
        if (f >= 60) { if (steps > fmax) fmax = steps; fsum += steps; }
        if (st.fx > fxmax) fxmax = st.fx;
    }
    if (boom && use_vm)
        printf("boom: %d frames, vm_steps max=%lu mean=%lu, particles max=%d\n",
               boom, bmax, bsum / boom, fxmax);
    if (boom > 60 && use_vm)
        printf("boom far (frames 60..%d): vm_steps max=%lu mean=%lu\n", boom - 1, fmax, fsum / (boom - 60));
    /* arms: each weapon in turn at the foyer pillar, ARMS_SEG frames apiece */
    enum { ARMS_SEG = 20 };
    unsigned long amax[NWEAPONS] = { 0 }, asum[NWEAPONS] = { 0 };
    for (int f = 0; f < arms * NWEAPONS * ARMS_SEG; f++) {
        int w = f / ARMS_SEG, t = f % ARMS_SEG;
        struct shot sh = { "arms", 256, 236, 292, { 300, 190, -1 }, { 396, 330, 0 }, { 768, 0, 0 } };
        shot_input(&sh, &g);
        g.pl[0].weapon = w;
        switch (w) {
        case WPN_KNIFE:    g.pl[0].fire = t == 2 || t == 10; break;
        case WPN_SHOTGUN:  g.pl[0].fire = t == 2 || t == 14; break;
        case WPN_COACHGUN: g.pl[0].fire = t == 2 || t == 6; break;          /* both barrels */
        case WPN_SMG:      g.pl[0].fire = t >= 2 && t < 17 && t % 3 == 2; break;
        case WPN_PLASMA:   g.pl[0].fire = t >= 2 && t < 17 && t % 2 == 0; break;
        case WPN_LAUNCHER: g.pl[0].fire = t == 2; break;
        default:                                     /* the cannon, then player 2's across the view */
            g.pl[0].fire = t == 2;
            g.pl[2].weapon = WPN_CANNON;
            g.pl[2].ang = 12;
            g.pl[2].fire = t == 9;
            break;
        }
        render(&g, &st, &steps);
        char name[32];
        snprintf(name, sizeof(name), "arms%03d", f);
        save(out, name);
        if (st.err) printf("%s err=%d\n", name, st.err);
        if (steps > amax[w]) amax[w] = steps;
        asum[w] += steps;
    }
    if (arms && use_vm)
        for (int w = 0; w < NWEAPONS; w++)
            printf("arms %d: vm_steps max=%lu mean=%lu\n", w, amax[w], asum[w] / ARMS_SEG);

    if (prof) {
        FILE *f = fopen("profile.txt", "w");
        for (long i = 0; i < prof_words; i++) if (prof[i]) fprintf(f, "%ld %lu\n", i, prof[i]);
        fclose(f);
    }
    if (walk && use_vm)
        printf("walk: %d frames, vm_steps max=%lu mean=%lu\n", walk, maxsteps, sumsteps / walk);
    return 0;
}
