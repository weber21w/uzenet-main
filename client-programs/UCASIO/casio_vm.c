/*
 * UCASIO — Casio CFX-9850G / 9850GB+ / 9950GB+ 3-Color Graphing Calculator VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Authentic 128x64 3-Color Casio Passive LCD (Orange / Blue / Green on pale glass!)
 *   - Hardware-accelerated FB_OP_RECT / FB_OP_LINE / FB_OP_GLYPH_RUN (SLOT_FONT = 2)
 *   - Built-in 3-Color Apps:
 *       * RUN:   3-Color Scientific Calculator (Blue input, Orange op, Green answer!)
 *       * GRAPH: Simultaneous 3-Color Multi-Function Plotter (Orange Y1, Blue Y2, Green Y3!)
 *       * STAT:  3-Color Bar & Scatter Chart Visualizer
 *       * PRGM:  Real ASCII Casio-BASIC (.CAT / .BAS) Interpreter for 3-color games!
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA      0u
#define SLOT_FONT         2u

#define FB_OP_RECT        0x02u
#define FB_OP_LINE        0x03u
#define FB_OP_GLYPH_RUN   0x0Fu
#define GLYPH_OPAQUE      0x01u
#define GLYPH_COLMAJ      0x02u

#define APU_W_TRIGGER     0x01u
#define APU_W_GATE        0x02u

/* Iconic Casio CFX-9850G 3-Color LCD palette indices */
#define LCD_BG            12u /* Pale warm-white LCD glass */
#define LCD_BLUE          13u /* Casio Blue */
#define LCD_ORANGE        14u /* Casio Orange */
#define LCD_GREEN         15u /* Casio Green */

#define LCD_X0            16
#define LCD_Y0            6
#define LCD_W             128
#define LCD_H             64

#define PROG_MAX_BYTES    4096
#define MAX_LINES         192
#define MAX_LABELS        40

/* Host -> VM input block (16 bytes inline per COPROC_CMD_VM_STEP):
 *   [0] cmd_flags: bit0=reset_os, bit1=boot_prgm, bit2=force_redraw
 *   [1] calc_model: 0=CFX-9850G, 1=9850GB+, 2=9950GB+
 *   [2] key_code: edge-triggered calculator key (0=none, 1..35)
 *   [3] p1_pad: active-low (bit0=D,1=L,2=R,3=U,4=A,5=B,6=X,7=Y)
 *   [4] p2_pad: active-low (bit0=D,1=L,2=R,3=U,4=A,5=B,6=ST,7=2P_ACTIVE)
 *   [5..15] reserved */
uint8_t  host_in[16];
uint8_t  host_status[16]; /* [0]=prgm_active, [1]=app_mode */

/* ASCII Casio-BASIC program buffer (AVR loads .CAT / .BAS directly here!) */
uint8_t  prog_src[PROG_MAX_BYTES];

/* Pre-indexed Casio-BASIC line & label tables */
uint16_t line_off[MAX_LINES];
uint16_t line_cnt;
uint16_t lbl_num[MAX_LABELS];
uint16_t lbl_line[MAX_LABELS];
uint16_t lbl_cnt;

/* Casio-BASIC runtime state */
int32_t  b_vars[26];     /* A..Z */
int32_t  b_arr[256];     /* M(0..255) array for snake/bricks/trails */
uint16_t b_pc;
uint8_t  b_active;
uint8_t  b_wait;
uint8_t  b_color;        /* Current Casio 3-color pen (LCD_BLUE/ORANGE/GREEN) */
uint16_t cur_p1_bits;    /* Active-high P1 pad bits (D=1,L=2,R=4,U=8,A=16,B=32,X=64,Y=128) */
uint16_t cur_p2_bits;    /* Active-high P2 pad bits (bit8=2P_ACTIVE) */

/* Built-in Casio CFX-9850G OS state */
uint8_t  app_mode;       /* 0=RUN, 1=GRAPH(3-color), 2=STAT(3-color) */
uint8_t  calc_model;
uint8_t  graph_set;      /* 0..2 */
int32_t  trace_x;        /* 0..127 */
fixed    c_acc;
fixed    c_op1;
fixed    c_ans;
uint8_t  c_op;           /* 0=none, 1=+, 2=-, 3=*, 4=/ */
uint8_t  c_has_in;
int32_t  ent_int;
int32_t  ent_frac;
int32_t  ent_fdiv;
uint8_t  ent_dot;
uint8_t  ent_neg;
uint8_t  os_dirty;
uint8_t  prev_key;
uint8_t  prev_p1;
uint32_t rng_st;
uint8_t  cmd_buf[48];
char     txt_tmp[28];

static const uint16_t sin_q16[65] = {
    0,1608,3216,4821,6424,8022,9616,11204,12785,14359,15924,17479,19024,20557,22078,23586,
    25080,26558,28020,29466,30893,32303,33692,35062,36410,37736,39040,40320,41576,42806,44011,45190,
    46341,47464,48559,49624,50660,51665,52639,53581,54491,55368,56212,57022,57798,58538,59244,59914,
    60547,61145,61705,62228,62714,63162,63572,63944,64277,64571,64827,65043,65220,65358,65457,65516,65535
};

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static uint32_t next_rng(void) {
    rng_st = rng_st * 1103515245u + 12345u;
    return (rng_st >> 16) & 0x7FFFu;
}

/* =========================================================================
 * Hardware-Accelerated 3-Color Drawing & APU Audio
 * ========================================================================= */
static void apu_beep(uint32_t freq_hz, uint16_t len_samples, uint8_t vol) {
    if (freq_hz < 80u) freq_hz = 80u;
    if (freq_hz > 4000u) freq_hz = 4000u;
    uint32_t pinc = freq_hz * 272973u;
    memset(cmd_buf, 0, 16);
    cmd_buf[0]  = APU_W_TRIGGER;
    cmd_buf[1]  = 0u;
    cmd_buf[2]  = 1u;
    cmd_buf[3]  = 128u;
    cmd_buf[6]  = vol;
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du;
    wr16(cmd_buf + 14, len_samples);
    __apu_write(cmd_buf, 16);
}

static void fb_rect(int x, int y, int w, int h, uint8_t col) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > LCD_W) w = LCD_W - x;
    if (y + h > LCD_H) h = LCD_H - y;
    if (w <= 0 || h <= 0) return;
    cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = col;
    wr16(cmd_buf + 2, (uint16_t)(LCD_X0 + x));
    wr16(cmd_buf + 4, (uint16_t)(LCD_Y0 + y));
    wr16(cmd_buf + 6, (uint16_t)w);
    wr16(cmd_buf + 8, (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static void fb_line(int x0, int y0, int x1, int y1, uint8_t col) {
    if (x0 < 0) x0 = 0; if (x0 >= LCD_W) x0 = LCD_W - 1;
    if (x1 < 0) x1 = 0; if (x1 >= LCD_W) x1 = LCD_W - 1;
    if (y0 < 0) y0 = 0; if (y0 >= LCD_H) y0 = LCD_H - 1;
    if (y1 < 0) y1 = 0; if (y1 >= LCD_H) y1 = LCD_H - 1;
    cmd_buf[0] = FB_OP_LINE; cmd_buf[1] = col;
    wr16(cmd_buf + 2, (uint16_t)(LCD_X0 + x0));
    wr16(cmd_buf + 4, (uint16_t)(LCD_Y0 + y0));
    wr16(cmd_buf + 6, (uint16_t)(LCD_X0 + x1));
    wr16(cmd_buf + 8, (uint16_t)(LCD_Y0 + y1));
    __fb_draw(cmd_buf, 10);
}

static void fb_str(int x, int y, const char *s, uint8_t fg, uint8_t bg, uint8_t opaque) {
    int n = (int)strlen(s);
    if (n <= 0) return;
    if (n > 21) n = 21;
    cmd_buf[0] = FB_OP_GLYPH_RUN; cmd_buf[1] = SLOT_FONT;
    cmd_buf[2] = fg; cmd_buf[3] = bg;
    cmd_buf[4] = 5u; cmd_buf[5] = 7u; cmd_buf[6] = 6u;
    cmd_buf[7] = 32u; cmd_buf[8] = 5u;
    cmd_buf[9] = (uint8_t)(GLYPH_COLMAJ | (opaque ? GLYPH_OPAQUE : 0u));
    wr16(cmd_buf + 10, (uint16_t)(LCD_X0 + x));
    wr16(cmd_buf + 12, (uint16_t)(LCD_Y0 + y));
    cmd_buf[14] = (uint8_t)n;
    for (int i = 0; i < n; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        cmd_buf[15 + i] = (uint8_t)c;
    }
    __fb_draw(cmd_buf, (unsigned)(15 + n));
}

static void fb_str_right(int rx, int y, const char *s, uint8_t fg) {
    int n = (int)strlen(s);
    int x = rx - n * 6;
    if (x < 1) x = 1;
    fb_str(x, y, s, fg, LCD_BG, 0u);
}

/* =========================================================================
 * Q16.16 Math & Formatting
 * ========================================================================= */
static fixed fx_sin_idx(int idx) {
    idx &= 255;
    int neg = 0;
    if (idx >= 128) { idx -= 128; neg = 1; }
    if (idx > 64)   idx = 128 - idx;
    fixed v = (fixed)sin_q16[idx];
    return neg ? -v : v;
}
static fixed fx_sin(fixed rad) { return fx_sin_idx((int)(__mulq(rad, 2670177) >> 16)); }
static fixed fx_cos(fixed rad) { return fx_sin_idx((int)(__mulq(rad, 2670177) >> 16) + 64); }
static fixed fx_sqrt(fixed x) {
    if (x <= 0) return 0;
    fixed g = (x > FIX_ONE) ? (x >> 1) : FIX_ONE;
    if (g < 256) g = 256;
    for (int i = 0; i < 10; i++) { if (!g) break; g = (g + __divq(x, g)) >> 1; }
    return g;
}

static void fmt_int(int32_t v, char *out) {
    int pos = 0;
    if (v < 0) { out[pos++] = '-'; v = -v; }
    char rev[12]; int n = 0;
    if (v == 0) rev[n++] = '0';
    else { while (v > 0 && n < 11) { rev[n++] = (char)('0' + (v % 10)); v /= 10; } }
    for (int i = n - 1; i >= 0; i--) out[pos++] = rev[i];
    out[pos] = 0;
}

static void fmt_fixed(fixed v, char *out) {
    int pos = 0;
    if (v < 0) { out[pos++] = '-'; v = -v; }
    int32_t ip = v >> 16;
    int32_t fp = ((v & 0xFFFF) * 1000) >> 16;
    char rev[10]; int n = 0;
    if (ip == 0) rev[n++] = '0';
    else { while (ip > 0 && n < 9) { rev[n++] = (char)('0' + (ip % 10)); ip /= 10; } }
    for (int i = n - 1; i >= 0; i--) out[pos++] = rev[i];
    if (fp > 0) {
        out[pos++] = '.';
        out[pos++] = (char)('0' + (fp / 100) % 10);
        out[pos++] = (char)('0' + (fp / 10) % 10);
        out[pos++] = (char)('0' + (fp % 10));
        while (pos > 0 && out[pos - 1] == '0') pos--;
        if (pos > 0 && out[pos - 1] == '.') pos--;
    }
    out[pos] = 0;
}

/* =========================================================================
 * Built-In Casio CFX-9850G 3-Color OS (RUN / 3-Color GRAPH / 3-Color STAT)
 * ========================================================================= */
static void casio_reset_os(void) {
    b_active = 0u;
    app_mode = 0u;
    graph_set = 0u;
    trace_x = 64;
    c_acc = 0; c_op1 = 0; c_ans = FIX(9850); c_op = 0u; c_has_in = 0u;
    ent_int = 0; ent_frac = 0; ent_fdiv = 1; ent_dot = 0u; ent_neg = 0u;
    os_dirty = 1u;
}

static fixed entry_val(void) {
    fixed v = (fixed)(ent_int << 16);
    if (ent_fdiv > 1) v += (fixed)((ent_frac << 16) / ent_fdiv);
    return ent_neg ? -v : v;
}

static void clear_entry(void) {
    ent_int = 0; ent_frac = 0; ent_fdiv = 1; ent_dot = 0u; ent_neg = 0u; c_has_in = 0u;
}

static void casio_eval(void) {
    fixed rhs = c_has_in ? entry_val() : c_ans;
    if (c_op == 1u)      c_ans = c_op1 + rhs;
    else if (c_op == 2u) c_ans = c_op1 - rhs;
    else if (c_op == 3u) c_ans = __mulq(c_op1, rhs);
    else if (c_op == 4u) c_ans = rhs ? __divq(c_op1, rhs) : 0;
    else if (c_has_in)   c_ans = rhs;
    c_op = 0u;
    clear_entry();
}

static void casio_handle_key(uint8_t k) {
    if (!k) return;
    apu_beep(880u, 280u, 110u);
    os_dirty = 1u;
    if (k == 30u) { app_mode = 0u; return; } /* F1: RUN */
    if (k == 31u) { app_mode = 1u; return; } /* F2: 3-COLOR GRAPH */
    if (k == 32u) { app_mode = 2u; return; } /* F3: 3-COLOR STAT */
    if (k == 33u) { graph_set = (uint8_t)((graph_set + 1u) % 3u); return; } /* F4: NEXT */
    if (k == 26u || k == 35u) { c_op = 0u; c_ans = 0; clear_entry(); return; } /* AC */

    if (k >= 1u && k <= 10u) {
        int d = (int)(k - 1u);
        c_has_in = 1u;
        if (!ent_dot) { if (ent_int < 3000) ent_int = ent_int * 10 + d; }
        else if (ent_fdiv < 1000) { ent_frac = ent_frac * 10 + d; ent_fdiv *= 10; }
        return;
    }
    if (k == 11u) { c_has_in = 1u; ent_dot = 1u; return; }
    if (k == 12u) { if (c_has_in) ent_neg ^= 1u; else c_ans = -c_ans; return; }
    if (k == 13u) { casio_eval(); return; } /* EXE */
    if (k == 14u) { /* DEL */
        if (ent_dot && ent_fdiv > 1) { ent_frac /= 10; ent_fdiv /= 10; }
        else if (ent_dot) ent_dot = 0u;
        else if (ent_int > 0) ent_int /= 10;
        else c_has_in = 0u;
        return;
    }
    if (k >= 15u && k <= 18u) {
        if (c_op && c_has_in) casio_eval();
        c_op1 = c_has_in ? entry_val() : c_ans;
        c_op = (uint8_t)(k - 14u);
        clear_entry();
        return;
    }
    fixed cur = c_has_in ? entry_val() : c_ans;
    if (k == 21u)      { c_ans = __mulq(cur, cur); clear_entry(); }
    else if (k == 22u) { c_ans = fx_sqrt(cur); clear_entry(); }
    else if (k == 23u) { c_ans = fx_sin(cur); clear_entry(); }
    else if (k == 24u) { c_ans = fx_cos(cur); clear_entry(); }
    else if (k == 25u) { c_ans = 205887; clear_entry(); }
}

static fixed graph_eval(uint8_t set, uint8_t curve, int px) {
    fixed x = (fixed)((px - 64) * 6434);
    if (set == 0u) {
        if (curve == 0u) return fx_sin(x);
        if (curve == 1u) return fx_cos(x);
        return fx_sin(x << 1) >> 1;
    } else if (set == 1u) {
        fixed xn = x >> 2;
        if (curve == 0u) return __mulq(xn, xn) - FIX_ONE;
        if (curve == 1u) return (xn >> 1);
        return -__mulq(xn, xn) + FIX_ONE;
    } else {
        if (curve == 0u) return (px == 64) ? FIX_ONE : __divq(fx_sin(x), x >> 1);
        if (curve == 1u) return (x < 0) ? (-x >> 2) : (x >> 2);
        return fx_cos(x << 1) >> 1;
    }
}

static void casio_draw_softbar(void) {
    const char *t[4] = { "RUN", "GRP", "STA", "NXT" };
    const uint8_t cols[4] = { LCD_BLUE, LCD_ORANGE, LCD_GREEN, LCD_BLUE };
    for (int i = 0; i < 4; i++) {
        int x0 = i * 32;
        fb_rect(x0, 56, 30, 8, cols[i]);
        fb_str(x0 + 6, 57, t[i], LCD_BG, cols[i], 0u);
    }
}

static void casio_draw_os(void) {
    fb_rect(0, 0, LCD_W, LCD_H, LCD_BG);
    /* Iconic 3-color Casio CFX header */
    if (calc_model == 0u)      fb_str(2, 1, "CFX-9850G", LCD_BLUE, LCD_BG, 0u);
    else if (calc_model == 1u) fb_str(2, 1, "9850GB+  ", LCD_BLUE, LCD_BG, 0u);
    else                       fb_str(2, 1, "9950GB+  ", LCD_BLUE, LCD_BG, 0u);
    fb_str(62, 1, "3-COLOR", LCD_ORANGE, LCD_BG, 0u);
    fb_str(108, 1, "RAD", LCD_GREEN, LCD_BG, 0u);
    fb_line(0, 9, 127, 9, LCD_BLUE);

    if (app_mode == 0u) {
        /* 3-Color RUN mode: Blue operand, Orange op, Green result! */
        if (c_op) {
            fmt_fixed(c_op1, txt_tmp);
            fb_str(4, 13, txt_tmp, LCD_BLUE, LCD_BG, 0u);
            const char *ops[5] = { "", "+", "-", "*", "/" };
            fb_str(4, 23, ops[c_op], LCD_ORANGE, LCD_BG, 0u);
        } else {
            fb_str(4, 13, "RUN-MAT 3-COLOR", LCD_BLUE, LCD_BG, 0u);
        }
        if (c_has_in) {
            fmt_fixed(entry_val(), txt_tmp);
            fb_str(16, 23, txt_tmp, LCD_BLUE, LCD_BG, 0u);
        }
        fb_str(4, 35, "ANS=", LCD_ORANGE, LCD_BG, 0u);
        fmt_fixed(c_ans, txt_tmp);
        fb_str_right(124, 35, txt_tmp, LCD_GREEN);
        fb_str(4, 46, "START:.CAT GAMES", LCD_ORANGE, LCD_BG, 0u);
    } else if (app_mode == 1u) {
        /* Simultaneous 3-Color Multi-Function Grapher (Orange Y1 + Blue Y2 + Green Y3!) */
        fb_line(0, 32, 127, 32, LCD_BLUE);
        fb_line(64, 11, 64, 54, LCD_BLUE);
        const uint8_t cc[3] = { LCD_ORANGE, LCD_BLUE, LCD_GREEN };
        for (uint8_t c = 0u; c < 3u; c++) {
            int px0 = 0, py0 = 32;
            for (int px = 0; px <= 126; px += 2) {
                fixed yv = graph_eval(graph_set, c, px);
                int sy = 32 - ((yv * 18) >> 16);
                if (sy < 11) sy = 11; if (sy > 54) sy = 54;
                if (px > 0) fb_line(px0, py0, px, sy, cc[c]);
                px0 = px; py0 = sy;
            }
        }
        fb_str(2, 11, "Y1", LCD_ORANGE, LCD_BG, 0u);
        fb_str(16, 11, "Y2", LCD_BLUE, LCD_BG, 0u);
        fb_str(30, 11, "Y3", LCD_GREEN, LCD_BG, 0u);
        fixed ty = graph_eval(graph_set, 0u, trace_x);
        int cy = 32 - ((ty * 18) >> 16);
        if (cy < 11) cy = 11; if (cy > 54) cy = 54;
        fb_line(trace_x - 2, cy, trace_x + 2, cy, LCD_ORANGE);
        fb_line(trace_x, cy - 2, trace_x, cy + 2, LCD_ORANGE);
    } else {
        /* 3-Color STAT Bar & Trend Chart */
        fb_str(4, 11, "STAT 3-COLOR BAR", LCD_GREEN, LCD_BG, 0u);
        fb_line(6, 52, 122, 52, LCD_BLUE);
        fb_line(6, 19, 6, 52, LCD_BLUE);
        static const uint8_t bars[9] = { 12, 24, 18, 30, 22, 28, 16, 26, 20 };
        const uint8_t cols[3] = { LCD_ORANGE, LCD_BLUE, LCD_GREEN };
        for (int i = 0; i < 9; i++) {
            int h = bars[(i + graph_set * 2) % 9];
            fb_rect(12 + i * 12, 52 - h, 8, h, cols[i % 3]);
        }
    }
    casio_draw_softbar();
    os_dirty = 0u;
}

/* =========================================================================
 * Real ASCII Casio-BASIC (.CAT / .BAS) Interpreter
 * ========================================================================= */
static int is_sp(char c) { return c == ' ' || c == '\t' || c == '\r'; }
static int is_dig(char c) { return c >= '0' && c <= '9'; }
static int is_up(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
static char upc(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }

static void skip_ws(const char **pp) { while (is_sp(**pp)) (*pp)++; }

static int match_kw(const char **pp, const char *kw) {
    skip_ws(pp);
    const char *p = *pp;
    while (*kw) {
        if (upc(*p) != *kw) return 0;
        p++; kw++;
    }
    if (is_up(*p) || is_dig(*p)) return 0;
    *pp = p;
    return 1;
}

static int32_t parse_expr(const char **pp);

static int32_t parse_atom(const char **pp) {
    skip_ws(pp);
    const char *p = *pp;
    if (*p == '-') { *pp = p + 1; return -parse_atom(pp); }
    if (*p == '(') {
        *pp = p + 1;
        int32_t v = parse_expr(pp);
        skip_ws(pp);
        if (**pp == ')') (*pp)++;
        return v;
    }
    if (is_dig(*p)) {
        int32_t v = 0;
        while (is_dig(*p)) { v = v * 10 + (*p - '0'); p++; }
        *pp = p;
        return v;
    }
    if (match_kw(pp, "KEY2")) return (int32_t)cur_p2_bits;
    if (match_kw(pp, "KEY"))  return (int32_t)cur_p1_bits;
    if (match_kw(pp, "RND")) {
        skip_ws(pp);
        if (**pp == '(') {
            (*pp)++;
            int32_t m = parse_expr(pp);
            skip_ws(pp); if (**pp == ')') (*pp)++;
            return (m > 0) ? (int32_t)(next_rng() % (uint32_t)m) : 0;
        }
        return (int32_t)(next_rng() & 255u);
    }
    if (match_kw(pp, "ABS")) {
        skip_ws(pp);
        if (**pp == '(') {
            (*pp)++;
            int32_t v = parse_expr(pp);
            skip_ws(pp); if (**pp == ')') (*pp)++;
            return (v < 0) ? -v : v;
        }
    }
    p = *pp;
    char c = upc(*p);
    if (c == 'M' && p[1] == '(') {
        *pp = p + 2;
        int32_t idx = parse_expr(pp);
        skip_ws(pp); if (**pp == ')') (*pp)++;
        return b_arr[idx & 255];
    }
    if (c >= 'A' && c <= 'Z') {
        *pp = p + 1;
        return b_vars[c - 'A'];
    }
    return 0;
}

static int32_t parse_mul(const char **pp) {
    int32_t v = parse_atom(pp);
    for (;;) {
        skip_ws(pp);
        char c = **pp;
        if (c == '*') { (*pp)++; v *= parse_atom(pp); }
        else if (c == '/') { (*pp)++; int32_t r = parse_atom(pp); v = r ? (v / r) : 0; }
        else if (c == '%') { (*pp)++; int32_t r = parse_atom(pp); v = r ? (v % r) : 0; }
        else if (c == '&' && (*pp)[1] != '&') { (*pp)++; v &= parse_atom(pp); }
        else if (c == '|' && (*pp)[1] != '|') { (*pp)++; v |= parse_atom(pp); }
        else break;
    }
    return v;
}

static int32_t parse_add(const char **pp) {
    int32_t v = parse_mul(pp);
    for (;;) {
        skip_ws(pp);
        char c = **pp;
        if (c == '+') { (*pp)++; v += parse_mul(pp); }
        else if (c == '-') { (*pp)++; v -= parse_mul(pp); }
        else break;
    }
    return v;
}

static int32_t parse_cmp(const char **pp) {
    int32_t a = parse_add(pp);
    skip_ws(pp);
    const char *p = *pp;
    if (p[0] == '=' && p[1] == '=') { *pp = p + 2; return (a == parse_add(pp)) ? 1 : 0; }
    if (p[0] == '!' && p[1] == '=') { *pp = p + 2; return (a != parse_add(pp)) ? 1 : 0; }
    if (p[0] == '<' && p[1] == '=') { *pp = p + 2; return (a <= parse_add(pp)) ? 1 : 0; }
    if (p[0] == '>' && p[1] == '=') { *pp = p + 2; return (a >= parse_add(pp)) ? 1 : 0; }
    if (p[0] == '<')                { *pp = p + 1; return (a <  parse_add(pp)) ? 1 : 0; }
    if (p[0] == '>')                { *pp = p + 1; return (a >  parse_add(pp)) ? 1 : 0; }
    return a;
}

static int32_t parse_expr(const char **pp) {
    int32_t a = parse_cmp(pp);
    for (;;) {
        skip_ws(pp);
        const char *p = *pp;
        if (p[0] == '&' && p[1] == '&') { *pp = p + 2; int32_t b = parse_cmp(pp); a = (a && b) ? 1 : 0; }
        else if (p[0] == '|' && p[1] == '|') { *pp = p + 2; int32_t b = parse_cmp(pp); a = (a || b) ? 1 : 0; }
        else break;
    }
    return a;
}

static void skip_comma(const char **pp) { skip_ws(pp); if (**pp == ',') (*pp)++; }

static void basic_index_program(void) {
    line_cnt = 0u; lbl_cnt = 0u;
    uint16_t i = 0u;
    while (i < PROG_MAX_BYTES - 1 && prog_src[i] != 0u && line_cnt < MAX_LINES) {
        uint16_t start = i;
        while (i < PROG_MAX_BYTES - 1 && prog_src[i] != 0u && prog_src[i] != '\n') i++;
        if (prog_src[i] == '\n') { prog_src[i] = 0u; i++; }
        line_off[line_cnt] = start;
        const char *p = (const char *)(prog_src + start);
        if (match_kw(&p, "LBL") && lbl_cnt < MAX_LABELS) {
            lbl_num[lbl_cnt] = (uint16_t)parse_expr(&p);
            lbl_line[lbl_cnt] = line_cnt;
            lbl_cnt++;
        }
        line_cnt++;
    }
}

static void basic_boot(void) {
    memset(b_vars, 0, sizeof(b_vars));
    memset(b_arr, 0, sizeof(b_arr));
    basic_index_program();
    b_pc = 0u;
    b_wait = 0u;
    b_color = LCD_BLUE;
    b_active = (line_cnt > 0u) ? 1u : 0u;
    fb_rect(0, 0, LCD_W, LCD_H, LCD_BG);
}

static void basic_exec_stmt(const char *p) {
    skip_ws(&p);
    char c0 = upc(*p);
    if (c0 == 0 || c0 == '\'' || c0 == '#') return;

    /* Fast first-char dispatch for optional Casio 3-color prefix */
    if (c0 == 'O' && match_kw(&p, "ORANGE"))     { b_color = LCD_ORANGE; skip_ws(&p); c0 = upc(*p); if (!c0) return; }
    else if (c0 == 'B' && match_kw(&p, "BLUE"))  { b_color = LCD_BLUE;   skip_ws(&p); c0 = upc(*p); if (!c0) return; }
    else if (c0 == 'G' && match_kw(&p, "GREEN")) { b_color = LCD_GREEN;  skip_ws(&p); c0 = upc(*p); if (!c0) return; }
    else if (c0 == 'W' && match_kw(&p, "WHITE")) { b_color = LCD_BG;     skip_ws(&p); c0 = upc(*p); if (!c0) return; }

    if (c0 == 'L' && match_kw(&p, "LBL")) return;
    if (c0 == 'C' && match_kw(&p, "CLS")) { fb_rect(0, 0, LCD_W, LCD_H, LCD_BG); return; }
    if (c0 == 'W' && match_kw(&p, "WAIT")) {
        int32_t w = parse_expr(&p);
        b_wait = (w > 0 && w < 255) ? (uint8_t)w : 1u;
        return;
    }
    if (c0 == 'B' && match_kw(&p, "BEEP")) {
        int32_t f = parse_expr(&p); skip_comma(&p);
        int32_t ms = parse_expr(&p);
        if (ms <= 0) ms = 40;
        apu_beep((uint32_t)f, (uint16_t)(ms * 15), 140u);
        return;
    }
    if (c0 == 'R' && match_kw(&p, "RECT")) {
        int32_t x = parse_expr(&p); skip_comma(&p);
        int32_t y = parse_expr(&p); skip_comma(&p);
        int32_t w = parse_expr(&p); skip_comma(&p);
        int32_t h = parse_expr(&p);
        fb_rect(x, y, w, h, b_color);
        return;
    }
    if ((c0 == 'L' && match_kw(&p, "LINE")) || (c0 == 'F' && match_kw(&p, "FLINE"))) {
        int32_t x0 = parse_expr(&p); skip_comma(&p);
        int32_t y0 = parse_expr(&p); skip_comma(&p);
        int32_t x1 = parse_expr(&p); skip_comma(&p);
        int32_t y1 = parse_expr(&p);
        fb_line(x0, y0, x1, y1, b_color);
        return;
    }
    if (c0 == 'P' && match_kw(&p, "PLOT")) {
        int32_t x = parse_expr(&p); skip_comma(&p);
        int32_t y = parse_expr(&p);
        fb_rect(x, y, 2, 2, b_color);
        return;
    }
    if (c0 == 'L' && match_kw(&p, "LOCATE")) {
        int32_t c = parse_expr(&p); skip_comma(&p);
        int32_t r = parse_expr(&p); skip_comma(&p);
        skip_ws(&p);
        int sx = (c - 1) * 6 + 1;
        int sy = (r - 1) * 8 + 1;
        if (*p == '"') {
            p++;
            int n = 0;
            while (*p && *p != '"' && n < 21) txt_tmp[n++] = *p++;
            txt_tmp[n] = 0;
            fb_str(sx, sy, txt_tmp, b_color, LCD_BG, 1u);
        } else {
            fmt_int(parse_expr(&p), txt_tmp);
            fb_str(sx, sy, txt_tmp, b_color, LCD_BG, 1u);
        }
        return;
    }
    if (c0 == 'G' && match_kw(&p, "GOTO")) {
        uint16_t tgt = (uint16_t)parse_expr(&p);
        for (uint16_t i = 0u; i < lbl_cnt; i++) {
            if (lbl_num[i] == tgt) { b_pc = lbl_line[i]; return; }
        }
        return;
    }
    if (c0 == 'I' && match_kw(&p, "IF")) {
        int32_t cond = parse_expr(&p);
        (void)match_kw(&p, "THEN");
        if (cond) basic_exec_stmt(p);
        return;
    }
    if (c0 == 'S' && match_kw(&p, "STOP")) { casio_reset_os(); return; }

    /* Assignment: M(idx)=expr  or  A=expr */
    if (c0 == 'L') (void)match_kw(&p, "LET");
    skip_ws(&p);
    char c = upc(*p);
    if (c == 'M' && p[1] == '(') {
        p += 2;
        int32_t idx = parse_expr(&p);
        skip_ws(&p); if (*p == ')') p++;
        skip_ws(&p); if (*p == '=') p++;
        b_arr[idx & 255] = parse_expr(&p);
    } else if (c >= 'A' && c <= 'Z') {
        p++;
        skip_ws(&p);
        if (*p == '=') {
            p++;
            b_vars[c - 'A'] = parse_expr(&p);
        }
    }
}

/* =========================================================================
 * Main 60 Hz VM Entry (Yields Once Per Frame)
 * ========================================================================= */
int main(void) {
    rng_st = 0x9850CAFEu;
    calc_model = 0u;
    prev_key = 0u; prev_p1 = 0xFFu;
    casio_reset_os();

    for (;;) {
        uint8_t flags = host_in[0];
        if (host_in[1] != calc_model) { calc_model = host_in[1]; os_dirty = 1u; }
        int force = (flags & 4u) ? 1 : 0;
        if (flags & 1u) { casio_reset_os(); force = 1; }
        if (flags & 2u) { basic_boot(); force = 1; }

        cur_p1_bits = (uint16_t)(~host_in[3] & 0xFFu);
        cur_p2_bits = (host_in[4] & 0x80u) ? 0u : (uint16_t)(0x100u | (~host_in[4] & 0x7Fu));

        if (b_active) {
            if (b_wait > 0u) {
                b_wait--;
            } else {
                for (int s = 0; s < 64 && b_active && b_wait == 0u; s++) {
                    if (b_pc >= line_cnt) { b_pc = 0u; break; }
                    const char *line = (const char *)(prog_src + line_off[b_pc]);
                    b_pc++;
                    basic_exec_stmt(line);
                }
            }
            if (!b_active) casio_draw_os();
        } else {
            uint8_t k = host_in[2];
            if (k != prev_key) { prev_key = k; if (k) casio_handle_key(k); }
            uint8_t p1 = host_in[3];
            if (app_mode == 1u) {
                if (!(p1 & 2u) && trace_x > 2)   { trace_x -= 2; os_dirty = 1u; }
                if (!(p1 & 4u) && trace_x < 125) { trace_x += 2; os_dirty = 1u; }
                if ((!(p1 & 16u)) && (prev_p1 & 16u)) { graph_set = (uint8_t)((graph_set + 1u) % 3u); os_dirty = 1u; }
            }
            prev_p1 = p1;
            if (os_dirty || force) casio_draw_os();
        }

        host_status[0] = b_active;
        host_status[1] = app_mode;
        __yield();
    }
    return 0;
}
