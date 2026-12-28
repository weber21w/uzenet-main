/*
 * UHP48 — HP-48G / 48GX / 48SX RPN Graphing Calculator + Real CHIP-8 / Super-CHIP VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Authentic 131x64 4-Shade Grayscale HP-48 LCD @ x=14..145, y=6..69
 *   - Hardware-accelerated FB_OP_RECT / FB_OP_LINE / FB_OP_GLYPH_RUN (SLOT_FONT = 2)
 *   - Mode 0: HP-48G / 48GX / 48SX Open RPN OS (4-level Q16.16 RPN stack, 2D Plotter, HEX/BIN)
 *   - Mode 1: 100% Real CHIP-8 & Super-CHIP (SCHIP 128x64) Binary Interpreter
 *             (00CN/00FB/00FC/00FD/00FE/00FF, DXY0 16x16, FX30 big font, FX75/85 RPL flags)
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
#define FB_OP_SPRITE      0x05u
#define FB_OP_GLYPH_RUN   0x0Fu
#define SPR_PACKED_4BPP   0x04u
#define GLYPH_OPAQUE      0x01u
#define GLYPH_COLMAJ      0x02u

#define APU_W_TRIGGER     0x01u
#define APU_W_GATE        0x02u

/* HP-48GX LCD 4-shade palette indices in UHP48_PAL_CALC */
#define LCD_C0            12u /* Pale sage-green LCD off */
#define LCD_C1            13u /* Light shade */
#define LCD_C2            14u /* Dark shade */
#define LCD_C3            15u /* Deep HP ink */

#define LCD_X0            14
#define LCD_Y0            6
#define LCD_W             132
#define LCD_H             64

/* Host -> VM input block (16 bytes, passed inline on every COPROC_CMD_VM_STEP!) */
uint8_t  host_in[16];
uint8_t  host_status[16]; /* [0]=ch8_active, [1]=ch8_hires, [2]=hp_submode */

/* 4 KiB CHIP-8 / Super-CHIP RAM (AVR loads .CH8/.SC8 directly to offset +0x200!) */
uint8_t  ch8_mem[4096];

/* 128x64 CHIP-8 / SCHIP 1bpp display buffer (16 B/row x 64 rows = 1024 B) */
uint8_t  ch8_fb[1024];

/* 8-row packed 4bpp strip composition buffer (8 rows x 64 B/row = 512 B for 128px CHIP-8) */
uint8_t  strip_buf[512];
uint32_t strip_hash[8];

/* CHIP-8 / Super-CHIP CPU state */
uint8_t  ch8_V[16];
uint16_t ch8_I;
uint16_t ch8_pc;
uint16_t ch8_stk[16];
uint8_t  ch8_sp;
uint8_t  ch8_dt;
uint8_t  ch8_st;
uint8_t  ch8_rpl[8];
uint8_t  ch8_hires;
uint8_t  ch8_active;
uint8_t  ch8_wait_key;
uint8_t  ch8_wait_reg;
uint16_t ch8_prev_keys;
uint8_t  ch8_dirty;

/* HP-48G / 48GX RPN OS state */
uint8_t  hp_submode;  /* 0=RPN STACK, 1=PLOT, 2=BASE HEX/BIN */
uint8_t  hp_model;
uint8_t  hp_plot_fn;  /* 0..4 */
int32_t  hp_trace_x;  /* 0..130 */
fixed    rpn_stk[8];  /* Q16.16 stack: [0]=level1 (X), [1]=level2 (Y), ... */
int32_t  ent_int;
int32_t  ent_frac;
int32_t  ent_fdiv;
uint8_t  ent_active;
uint8_t  ent_has_dot;
uint8_t  ent_neg;
uint8_t  hp_dirty;
uint8_t  prev_rpn_key;
uint8_t  prev_p1;
uint8_t  tone_active;
uint32_t rng_st;
uint8_t  cmd_buf[48];
char     num_tmp[24];

/* Standard CHIP-8 4x5 Hex Font (80 bytes @ ch8_mem[0x000..0x04F]) */
static const uint8_t ch8_font_4x5[80] = {
    0xF0,0x90,0x90,0x90,0xF0, 0x20,0x60,0x20,0x20,0x70,
    0xF0,0x10,0xF0,0x80,0xF0, 0xF0,0x10,0xF0,0x10,0xF0,
    0x90,0x90,0xF0,0x10,0x10, 0xF0,0x80,0xF0,0x10,0xF0,
    0xF0,0x80,0xF0,0x90,0xF0, 0xF0,0x10,0x20,0x40,0x40,
    0xF0,0x90,0xF0,0x90,0xF0, 0xF0,0x90,0xF0,0x10,0xF0,
    0xF0,0x90,0xF0,0x90,0x90, 0xE0,0x90,0xE0,0x90,0xE0,
    0xF0,0x80,0x80,0x80,0xF0, 0xE0,0x90,0x90,0x90,0xE0,
    0xF0,0x80,0xF0,0x80,0xF0, 0xF0,0x80,0xF0,0x80,0x80
};

/* Super-CHIP 8x10 Big Hex Font (100 bytes for 0..9 @ ch8_mem[0x050..0x0B3]) */
static const uint8_t ch8_font_8x10[100] = {
    0x3C,0x7E,0xE7,0xC3,0xC3,0xC3,0xC3,0xE7,0x7E,0x3C,
    0x18,0x38,0x58,0x18,0x18,0x18,0x18,0x18,0x18,0x3C,
    0x3E,0x7F,0xC3,0x06,0x0C,0x18,0x30,0x60,0xFF,0xFF,
    0x3C,0x7E,0xC3,0x03,0x0E,0x0E,0x03,0xC3,0x7E,0x3C,
    0x06,0x0E,0x1E,0x36,0x66,0xC6,0xFF,0xFF,0x06,0x06,
    0xFF,0xFF,0xC0,0xC0,0xFC,0xFE,0x03,0xC3,0x7E,0x3C,
    0x3E,0x7C,0xC0,0xC0,0xFC,0xFE,0xC3,0xC3,0x7E,0x3C,
    0xFF,0xFF,0x03,0x06,0x0C,0x18,0x30,0x60,0x60,0x60,
    0x3C,0x7E,0xC3,0xC3,0x7E,0x7E,0xC3,0xC3,0x7E,0x3C,
    0x3C,0x7E,0xC3,0xC3,0x7F,0x3F,0x03,0x03,0x3E,0x7C
};

/* Quarter-wave sine table (65 entries, 0..pi/2 -> 0..65535 Q16.16) */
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
static uint8_t next_rng(void) {
    rng_st = rng_st * 1103515245u + 12345u;
    return (uint8_t)((rng_st >> 16) & 0xFFu);
}

/* =========================================================================
 * Hardware-Accelerated Coprocessor Drawing & Audio Helpers
 * ========================================================================= */
static void apu_beep(uint32_t freq_hz, uint16_t len_samples, uint8_t vol) {
    uint32_t pinc = freq_hz * 272973u; /* (freq_hz * 2^32) / 15734 */
    memset(cmd_buf, 0, 16);
    cmd_buf[0]  = APU_W_TRIGGER;
    cmd_buf[1]  = 0u;    /* voice 0 */
    cmd_buf[2]  = 1u;    /* COPROC_APU_SRC_PULSE */
    cmd_buf[3]  = 128u;  /* 50% duty */
    cmd_buf[6]  = vol;
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du; /* GATE_ON | RST_PHASE | RST_ENV */
    wr16(cmd_buf + 14, len_samples);
    __apu_write(cmd_buf, 16);
}

static void apu_stop(void) {
    cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    __apu_write(cmd_buf, 4);
}

static void fb_rect(int x, int y, int w, int h, uint8_t col) {
    cmd_buf[0] = FB_OP_RECT;
    cmd_buf[1] = col;
    wr16(cmd_buf + 2, (uint16_t)(LCD_X0 + x));
    wr16(cmd_buf + 4, (uint16_t)(LCD_Y0 + y));
    wr16(cmd_buf + 6, (uint16_t)w);
    wr16(cmd_buf + 8, (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static void fb_line(int x0, int y0, int x1, int y1, uint8_t col) {
    cmd_buf[0] = FB_OP_LINE;
    cmd_buf[1] = col;
    wr16(cmd_buf + 2, (uint16_t)(LCD_X0 + x0));
    wr16(cmd_buf + 4, (uint16_t)(LCD_Y0 + y0));
    wr16(cmd_buf + 6, (uint16_t)(LCD_X0 + x1));
    wr16(cmd_buf + 8, (uint16_t)(LCD_Y0 + y1));
    __fb_draw(cmd_buf, 10);
}

static void fb_str(int x, int y, const char *s, uint8_t fg, uint8_t bg, uint8_t opaque) {
    int n = (int)strlen(s);
    if (n <= 0) return;
    if (n > 24) n = 24;
    cmd_buf[0]  = FB_OP_GLYPH_RUN;
    cmd_buf[1]  = SLOT_FONT;
    cmd_buf[2]  = fg;
    cmd_buf[3]  = bg;
    cmd_buf[4]  = 5u;
    cmd_buf[5]  = 7u;
    cmd_buf[6]  = 6u;
    cmd_buf[7]  = 32u;
    cmd_buf[8]  = 5u;
    cmd_buf[9]  = (uint8_t)(GLYPH_COLMAJ | (opaque ? GLYPH_OPAQUE : 0u));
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
    fb_str(x, y, s, fg, LCD_C0, 0u);
}

/* =========================================================================
 * Q16.16 Fixed-Point Math (SIN / COS / SQRT / Formatting)
 * ========================================================================= */
static fixed fx_sin_idx(int idx) {
    idx &= 255;
    int neg = 0;
    if (idx >= 128) { idx -= 128; neg = 1; }
    if (idx > 64)   idx = 128 - idx;
    fixed v = (fixed)sin_q16[idx];
    return neg ? -v : v;
}

static fixed fx_sin(fixed rad) {
    int idx = (int)(__mulq(rad, 2670177) >> 16);
    return fx_sin_idx(idx);
}

static fixed fx_cos(fixed rad) {
    int idx = (int)(__mulq(rad, 2670177) >> 16) + 64;
    return fx_sin_idx(idx);
}

static fixed fx_sqrt(fixed x) {
    if (x <= 0) return 0;
    fixed g = (x > FIX_ONE) ? (x >> 1) : FIX_ONE;
    if (g < 256) g = 256;
    for (int i = 0; i < 10; i++) {
        if (g == 0) break;
        g = (g + __divq(x, g)) >> 1;
    }
    return g;
}

static void fmt_fixed(fixed v, char *out) {
    int pos = 0;
    if (v < 0) { out[pos++] = '-'; v = -v; }
    int32_t ip = v >> 16;
    int32_t fp = ((v & 0xFFFF) * 10000) >> 16;
    char tmp[12];
    int n = 0;
    if (ip == 0) tmp[n++] = '0';
    else { while (ip > 0 && n < 10) { tmp[n++] = (char)('0' + (ip % 10)); ip /= 10; } }
    for (int i = n - 1; i >= 0; i--) out[pos++] = tmp[i];
    if (fp > 0) {
        out[pos++] = '.';
        out[pos++] = (char)('0' + (fp / 1000) % 10);
        out[pos++] = (char)('0' + (fp / 100) % 10);
        out[pos++] = (char)('0' + (fp / 10) % 10);
        out[pos++] = (char)('0' + (fp % 10));
        while (pos > 0 && out[pos - 1] == '0') pos--;
        if (pos > 0 && out[pos - 1] == '.') pos--;
    }
    out[pos] = 0;
}

static void fmt_hex(int32_t v, char *out) {
    static const char hx[16] = "0123456789ABCDEF";
    out[0] = '#';
    uint32_t u = (uint32_t)v;
    int pos = 1, started = 0;
    for (int s = 28; s >= 0; s -= 4) {
        uint8_t d = (uint8_t)((u >> s) & 0xFu);
        if (d || started || s == 0) { out[pos++] = hx[d]; started = 1; }
    }
    out[pos++] = 'h'; out[pos] = 0;
}

/* =========================================================================
 * HP-48G / 48GX / 48SX RPN Stack + Plotter + Base-N UI
 * ========================================================================= */
static void rpn_push(fixed v) {
    for (int i = 7; i > 0; i--) rpn_stk[i] = rpn_stk[i - 1];
    rpn_stk[0] = v;
}

static fixed rpn_pop(void) {
    fixed v = rpn_stk[0];
    for (int i = 0; i < 7; i++) rpn_stk[i] = rpn_stk[i + 1];
    rpn_stk[7] = 0;
    return v;
}

static void rpn_commit_entry(void) {
    if (!ent_active) return;
    fixed val = (fixed)(ent_int << 16);
    if (ent_fdiv > 1) val += (fixed)((ent_frac << 16) / ent_fdiv);
    if (ent_neg) val = -val;
    rpn_push(val);
    ent_active = 0u; ent_int = 0; ent_frac = 0; ent_fdiv = 1; ent_has_dot = 0u; ent_neg = 0u;
}

static void hp_reset_rpn(void) {
    ch8_active = 0u;
    hp_submode = 0u;
    hp_plot_fn = 0u;
    hp_trace_x = 65;
    memset(rpn_stk, 0, sizeof(rpn_stk));
    rpn_stk[1] = 205887; /* PI (3.14159) */
    rpn_stk[0] = FIX(48);
    ent_active = 0u; ent_int = 0; ent_frac = 0; ent_fdiv = 1; ent_has_dot = 0u; ent_neg = 0u;
    hp_dirty = 1u;
    apu_stop();
    tone_active = 0u;
}

static void hp_handle_key(uint8_t k) {
    if (k == 0u) return;
    apu_beep(920u, 320u, 110u);
    hp_dirty = 1u;

    if (k == 30u) { hp_submode = 0u; return; }
    if (k == 31u) { hp_submode = 1u; return; }
    if (k == 32u) { hp_submode = 2u; return; }
    if (k == 34u && hp_submode == 1u) { hp_plot_fn = (uint8_t)((hp_plot_fn + 1u) % 5u); return; }
    if (k == 26u || k == 35u) {
        if (ent_active) { ent_active = 0u; ent_int = 0; ent_frac = 0; ent_fdiv = 1; ent_has_dot = 0u; ent_neg = 0u; }
        else memset(rpn_stk, 0, sizeof(rpn_stk));
        return;
    }

    if (k >= 1u && k <= 10u) {
        int d = (int)(k - 1u);
        if (!ent_active) { ent_active = 1u; ent_int = 0; ent_frac = 0; ent_fdiv = 1; ent_has_dot = 0u; ent_neg = 0u; }
        if (!ent_has_dot) {
            if (ent_int < 3000) ent_int = ent_int * 10 + d;
        } else if (ent_fdiv < 10000) {
            ent_frac = ent_frac * 10 + d;
            ent_fdiv *= 10;
        }
        return;
    }
    if (k == 11u) {
        if (!ent_active) { ent_active = 1u; ent_int = 0; ent_frac = 0; ent_fdiv = 1; ent_has_dot = 0u; ent_neg = 0u; }
        ent_has_dot = 1u;
        return;
    }
    if (k == 12u) { if (ent_active) ent_neg ^= 1u; else rpn_stk[0] = -rpn_stk[0]; return; }
    if (k == 13u) { if (ent_active) rpn_commit_entry(); else rpn_push(rpn_stk[0]); return; }
    if (k == 14u) {
        if (ent_active) {
            if (ent_has_dot && ent_fdiv > 1) { ent_frac /= 10; ent_fdiv /= 10; }
            else if (ent_has_dot) ent_has_dot = 0u;
            else if (ent_int > 0) ent_int /= 10;
            else ent_active = 0u;
        } else {
            (void)rpn_pop();
        }
        return;
    }

    rpn_commit_entry();
    if (k == 15u) { fixed b = rpn_pop(); fixed a = rpn_pop(); rpn_push(a + b); }
    else if (k == 16u) { fixed b = rpn_pop(); fixed a = rpn_pop(); rpn_push(a - b); }
    else if (k == 17u) { fixed b = rpn_pop(); fixed a = rpn_pop(); rpn_push(__mulq(a, b)); }
    else if (k == 18u) { fixed b = rpn_pop(); fixed a = rpn_pop(); rpn_push(b ? __divq(a, b) : 0); }
    else if (k == 19u) { fixed t = rpn_stk[0]; rpn_stk[0] = rpn_stk[1]; rpn_stk[1] = t; }
    else if (k == 20u) { rpn_stk[0] = rpn_stk[0] ? __divq(FIX_ONE, rpn_stk[0]) : 0; }
    else if (k == 21u) { rpn_stk[0] = __mulq(rpn_stk[0], rpn_stk[0]); }
    else if (k == 22u) { rpn_stk[0] = fx_sqrt(rpn_stk[0]); }
    else if (k == 23u) { rpn_stk[0] = fx_sin(rpn_stk[0]); }
    else if (k == 24u) { rpn_stk[0] = fx_cos(rpn_stk[0]); }
    else if (k == 25u) { rpn_push(205887); }
}

static void hp_draw_softkeys(const char *t0, const char *t1, const char *t2,
                             const char *t3, const char *t4, const char *t5) {
    const char *tabs[6];
    tabs[0] = t0; tabs[1] = t1; tabs[2] = t2; tabs[3] = t3; tabs[4] = t4; tabs[5] = t5;
    for (int i = 0; i < 6; i++) {
        int x0 = i * 22;
        fb_rect(x0, 56, 20, 8, LCD_C3);
        fb_str(x0 + 1, 57, tabs[i], LCD_C0, LCD_C3, 0u);
    }
}

static fixed plot_eval(uint8_t fn, int px) {
    fixed x = (fixed)((px - 65) * 6335);
    if (fn == 0u) return fx_sin(x);
    if (fn == 1u) return fx_cos(x);
    if (fn == 2u) return __mulq(x >> 2, x >> 2) - FIX_ONE;
    if (fn == 3u) { if (px == 65) return FIX_ONE; return __divq(fx_sin(x), x >> 1); }
    return (x < 0) ? (-x >> 2) : (x >> 2);
}

static void hp_draw_ui(void) {
    fb_rect(0, 0, LCD_W, LCD_H, LCD_C0);
    if (hp_model == 0u)      fb_str(2, 1, "{HOME} HP-48GX", LCD_C3, LCD_C0, 0u);
    else if (hp_model == 1u) fb_str(2, 1, "{HOME} HP-48G ", LCD_C3, LCD_C0, 0u);
    else                     fb_str(2, 1, "{HOME} HP-48SX", LCD_C3, LCD_C0, 0u);
    fb_str(104, 1, hp_submode == 2u ? "HEX" : "RAD", LCD_C2, LCD_C0, 0u);
    fb_line(0, 9, 130, 9, LCD_C3);

    if (hp_submode == 0u || hp_submode == 2u) {
        for (int lvl = 4; lvl >= 1; lvl--) {
            int y = 11 + (4 - lvl) * 9;
            char lb[3]; lb[0] = (char)('0' + lvl); lb[1] = ':'; lb[2] = 0;
            fb_str(2, y, lb, LCD_C2, LCD_C0, 0u);
            if (hp_submode == 2u) fmt_hex(rpn_stk[lvl - 1] >> 16, num_tmp);
            else                  fmt_fixed(rpn_stk[lvl - 1], num_tmp);
            fb_str_right(129, y, num_tmp, (lvl == 1) ? LCD_C3 : LCD_C2);
        }
        fb_line(0, 46, 130, 46, LCD_C1);
        if (ent_active) {
            int pos = 0;
            if (ent_neg) num_tmp[pos++] = '-';
            int32_t t = ent_int;
            char rev[10]; int n = 0;
            if (t == 0) rev[n++] = '0';
            else { while (t > 0) { rev[n++] = (char)('0' + (t % 10)); t /= 10; } }
            for (int i = n - 1; i >= 0; i--) num_tmp[pos++] = rev[i];
            if (ent_has_dot) {
                num_tmp[pos++] = '.';
                int32_t d = ent_fdiv / 10;
                while (d > 0) { num_tmp[pos++] = (char)('0' + ((ent_frac / d) % 10)); d /= 10; }
            }
            num_tmp[pos++] = '_'; num_tmp[pos] = 0;
            fb_str(2, 48, num_tmp, LCD_C3, LCD_C0, 0u);
        } else {
            fb_str(2, 48, "START:CH8/GAMES", LCD_C1, LCD_C0, 0u);
        }
        hp_draw_softkeys("RPN", "PLT", "HEX", "SIN", "SQR", "CLR");
    } else {
        const char *fnames[5] = { "Y=SIN(X)", "Y=COS(X)", "Y=X^2-1", "Y=SINC(X)", "Y=|X|" };
        fb_str(2, 11, fnames[hp_plot_fn], LCD_C3, LCD_C0, 0u);
        fb_line(0, 34, 130, 34, LCD_C1);
        fb_line(65, 19, 65, 54, LCD_C1);
        int prev_x = 0, prev_y = 34;
        for (int px = 0; px <= 130; px += 2) {
            fixed yv = plot_eval(hp_plot_fn, px);
            int sy = 34 - ((yv * 15) >> 16);
            if (sy < 19) sy = 19; if (sy > 54) sy = 54;
            if (px > 0) fb_line(prev_x, prev_y, px, sy, LCD_C3);
            prev_x = px; prev_y = sy;
        }
        fixed ty = plot_eval(hp_plot_fn, hp_trace_x);
        int cy = 34 - ((ty * 15) >> 16);
        if (cy < 19) cy = 19; if (cy > 54) cy = 54;
        fb_line(hp_trace_x - 2, cy, hp_trace_x + 2, cy, LCD_C2);
        fb_line(hp_trace_x, cy - 2, hp_trace_x, cy + 2, LCD_C2);
        fmt_fixed(ty, num_tmp);
        fb_str_right(129, 11, num_tmp, LCD_C2);
        hp_draw_softkeys("RPN", "PLT", "HEX", "F(X)", "NXT", "CLR");
    }
    hp_dirty = 0u;
}

/* =========================================================================
 * 100% Real CHIP-8 & Super-CHIP (SCHIP 128x64) Binary CPU Core
 * ========================================================================= */
static void ch8_init_fonts(void) {
    memcpy(ch8_mem, ch8_font_4x5, 80);
    memcpy(ch8_mem + 0x50, ch8_font_8x10, 100);
}

static void ch8_boot(void) {
    ch8_init_fonts();
    memset(ch8_V, 0, sizeof(ch8_V));
    memset(ch8_stk, 0, sizeof(ch8_stk));
    memset(ch8_fb, 0, sizeof(ch8_fb));
    for (int i = 0; i < 8; i++) strip_hash[i] = 0x55555555u;
    ch8_I = 0u; ch8_pc = 0x200u; ch8_sp = 0u;
    ch8_dt = 0u; ch8_st = 0u; ch8_hires = 0u; ch8_wait_key = 0u;
    ch8_active = 1u; ch8_dirty = 1u;
    fb_rect(0, 0, LCD_W, LCD_H, LCD_C0);
    apu_stop(); tone_active = 0u;
}

static void ch8_scroll_down(int n) {
    if (n <= 0 || n >= 64) return;
    for (int y = 63; y >= n; y--) memcpy(ch8_fb + y * 16, ch8_fb + (y - n) * 16, 16);
    memset(ch8_fb, 0, (unsigned)(n * 16));
}
static void ch8_scroll_right(void) {
    for (int y = 0; y < 64; y++) {
        uint8_t *row = ch8_fb + y * 16;
        for (int bx = 15; bx > 0; bx--) row[bx] = (uint8_t)((row[bx] >> 4) | (row[bx - 1] << 4));
        row[0] >>= 4;
    }
}
static void ch8_scroll_left(void) {
    for (int y = 0; y < 64; y++) {
        uint8_t *row = ch8_fb + y * 16;
        for (int bx = 0; bx < 15; bx++) row[bx] = (uint8_t)((row[bx] << 4) | (row[bx + 1] >> 4));
        row[15] <<= 4;
    }
}

static uint8_t ch8_xor_px(int x, int y) {
    if (ch8_hires) {
        if (x < 0 || x >= 128 || y < 0 || y >= 64) return 0u;
        int idx = y * 16 + (x >> 3);
        uint8_t m = (uint8_t)(0x80u >> (x & 7));
        uint8_t hit = (ch8_fb[idx] & m) ? 1u : 0u;
        ch8_fb[idx] ^= m;
        return hit;
    } else {
        if (x < 0 || x >= 64 || y < 0 || y >= 32) return 0u;
        int sx = x * 2, sy = y * 2;
        int i0 = sy * 16 + (sx >> 3);
        int i1 = (sy + 1) * 16 + (sx >> 3);
        uint8_t m = (uint8_t)(0xC0u >> (sx & 6));
        uint8_t hit = (ch8_fb[i0] & m) ? 1u : 0u;
        ch8_fb[i0] ^= m; ch8_fb[i1] ^= m;
        return hit;
    }
}

static void ch8_step_one(uint16_t keys) {
    if (ch8_wait_key) {
        uint16_t newly = (uint16_t)(keys & (uint16_t)~ch8_prev_keys);
        for (uint8_t k = 0u; k < 16u; k++) {
            if (newly & (uint16_t)(1u << k)) { ch8_V[ch8_wait_reg] = k; ch8_wait_key = 0u; break; }
        }
        return;
    }

    uint16_t op = (uint16_t)(((uint16_t)ch8_mem[ch8_pc & 0xFFFu] << 8) | ch8_mem[(ch8_pc + 1u) & 0xFFFu]);
    ch8_pc = (uint16_t)((ch8_pc + 2u) & 0xFFFu);
    uint8_t hi = (uint8_t)(op >> 12);
    uint8_t x  = (uint8_t)((op >> 8) & 0xFu);
    uint8_t y  = (uint8_t)((op >> 4) & 0xFu);
    uint8_t n  = (uint8_t)(op & 0xFu);
    uint8_t nn = (uint8_t)(op & 0xFFu);
    uint16_t nnn = (uint16_t)(op & 0xFFFu);

    if (hi == 0u) {
        if ((op & 0xFFF0u) == 0x00C0u) { ch8_scroll_down(n); ch8_dirty = 1u; }
        else if (op == 0x00E0u) { memset(ch8_fb, 0, sizeof(ch8_fb)); ch8_dirty = 1u; }
        else if (op == 0x00EEu) { if (ch8_sp > 0u) ch8_pc = ch8_stk[--ch8_sp]; }
        else if (op == 0x00FBu) { ch8_scroll_right(); ch8_dirty = 1u; }
        else if (op == 0x00FCu) { ch8_scroll_left();  ch8_dirty = 1u; }
        else if (op == 0x00FDu) { hp_reset_rpn(); }
        else if (op == 0x00FEu) { ch8_hires = 0u; memset(ch8_fb, 0, sizeof(ch8_fb)); ch8_dirty = 1u; }
        else if (op == 0x00FFu) { ch8_hires = 1u; memset(ch8_fb, 0, sizeof(ch8_fb)); ch8_dirty = 1u; }
    } else if (hi == 1u) { ch8_pc = nnn; }
    else if (hi == 2u) { if (ch8_sp < 16u) ch8_stk[ch8_sp++] = ch8_pc; ch8_pc = nnn; }
    else if (hi == 3u) { if (ch8_V[x] == nn) ch8_pc = (uint16_t)((ch8_pc + 2u) & 0xFFFu); }
    else if (hi == 4u) { if (ch8_V[x] != nn) ch8_pc = (uint16_t)((ch8_pc + 2u) & 0xFFFu); }
    else if (hi == 5u) { if (ch8_V[x] == ch8_V[y]) ch8_pc = (uint16_t)((ch8_pc + 2u) & 0xFFFu); }
    else if (hi == 6u) { ch8_V[x] = nn; }
    else if (hi == 7u) { ch8_V[x] = (uint8_t)(ch8_V[x] + nn); }
    else if (hi == 8u) {
        if (n == 0u) ch8_V[x] = ch8_V[y];
        else if (n == 1u) ch8_V[x] |= ch8_V[y];
        else if (n == 2u) ch8_V[x] &= ch8_V[y];
        else if (n == 3u) ch8_V[x] ^= ch8_V[y];
        else if (n == 4u) { uint16_t s = (uint16_t)ch8_V[x] + ch8_V[y]; ch8_V[x] = (uint8_t)s; ch8_V[15] = (s > 255u) ? 1u : 0u; }
        else if (n == 5u) { uint8_t f = (ch8_V[x] >= ch8_V[y]) ? 1u : 0u; ch8_V[x] = (uint8_t)(ch8_V[x] - ch8_V[y]); ch8_V[15] = f; }
        else if (n == 6u) { uint8_t f = ch8_V[x] & 1u; ch8_V[x] >>= 1; ch8_V[15] = f; }
        else if (n == 7u) { uint8_t f = (ch8_V[y] >= ch8_V[x]) ? 1u : 0u; ch8_V[x] = (uint8_t)(ch8_V[y] - ch8_V[x]); ch8_V[15] = f; }
        else if (n == 0xEu) { uint8_t f = (ch8_V[x] >> 7) & 1u; ch8_V[x] <<= 1; ch8_V[15] = f; }
    } else if (hi == 9u) { if (ch8_V[x] != ch8_V[y]) ch8_pc = (uint16_t)((ch8_pc + 2u) & 0xFFFu); }
    else if (hi == 0xAu) { ch8_I = nnn; }
    else if (hi == 0xBu) { ch8_pc = (uint16_t)((nnn + ch8_V[0]) & 0xFFFu); }
    else if (hi == 0xCu) { ch8_V[x] = (uint8_t)(next_rng() & nn); }
    else if (hi == 0xDu) {
        int mw = ch8_hires ? 128 : 64, mh = ch8_hires ? 64 : 32;
        int sx = (int)(ch8_V[x] % mw), sy = (int)(ch8_V[y] % mh);
        ch8_V[15] = 0u;
        if (n == 0u && ch8_hires) {
            for (int r = 0; r < 16; r++) {
                uint16_t row = (uint16_t)(((uint16_t)ch8_mem[(ch8_I + r * 2) & 0xFFFu] << 8)
                                          | ch8_mem[(ch8_I + r * 2 + 1) & 0xFFFu]);
                for (int c = 0; c < 16; c++)
                    if (row & (uint16_t)(0x8000u >> c))
                        if (ch8_xor_px(sx + c, sy + r)) ch8_V[15] = 1u;
            }
        } else {
            int h = (n == 0u) ? 16 : (int)n;
            for (int r = 0; r < h; r++) {
                uint8_t b = ch8_mem[(ch8_I + r) & 0xFFFu];
                for (int c = 0; c < 8; c++)
                    if (b & (uint8_t)(0x80u >> c))
                        if (ch8_xor_px(sx + c, sy + r)) ch8_V[15] = 1u;
            }
        }
        ch8_dirty = 1u;
    } else if (hi == 0xEu) {
        uint8_t k = ch8_V[x] & 0xFu;
        uint8_t down = (keys & (uint16_t)(1u << k)) ? 1u : 0u;
        if (nn == 0x9Eu && down)  ch8_pc = (uint16_t)((ch8_pc + 2u) & 0xFFFu);
        if (nn == 0xA1u && !down) ch8_pc = (uint16_t)((ch8_pc + 2u) & 0xFFFu);
    } else if (hi == 0xFu) {
        if (nn == 0x07u) ch8_V[x] = ch8_dt;
        else if (nn == 0x0Au) { ch8_wait_key = 1u; ch8_wait_reg = x; }
        else if (nn == 0x15u) ch8_dt = ch8_V[x];
        else if (nn == 0x18u) ch8_st = ch8_V[x];
        else if (nn == 0x1Eu) ch8_I = (uint16_t)((ch8_I + ch8_V[x]) & 0xFFFu);
        else if (nn == 0x29u) ch8_I = (uint16_t)((ch8_V[x] & 0xFu) * 5u);
        else if (nn == 0x30u) ch8_I = (uint16_t)(0x50u + (ch8_V[x] % 10u) * 10u);
        else if (nn == 0x33u) {
            uint8_t v = ch8_V[x];
            ch8_mem[(ch8_I + 0u) & 0xFFFu] = (uint8_t)(v / 100u);
            ch8_mem[(ch8_I + 1u) & 0xFFFu] = (uint8_t)((v / 10u) % 10u);
            ch8_mem[(ch8_I + 2u) & 0xFFFu] = (uint8_t)(v % 10u);
        } else if (nn == 0x55u) {
            for (uint8_t i = 0u; i <= x; i++) ch8_mem[(ch8_I + i) & 0xFFFu] = ch8_V[i];
        } else if (nn == 0x65u) {
            for (uint8_t i = 0u; i <= x; i++) ch8_V[i] = ch8_mem[(ch8_I + i) & 0xFFFu];
        } else if (nn == 0x75u) {
            for (uint8_t i = 0u; i <= (x & 7u); i++) ch8_rpl[i] = ch8_V[i];
        } else if (nn == 0x85u) {
            for (uint8_t i = 0u; i <= (x & 7u); i++) ch8_V[i] = ch8_rpl[i];
        }
    }
}

/* 4-entry 2-bit -> packed 4bpp byte lookup (00->0xCC, 01->0xCF, 10->0xFC, 11->0xFF) */
static const uint8_t ch8_pair_lut[4] = { 0xCCu, 0xCFu, 0xFCu, 0xFFu };

static void ch8_present(int force) {
    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;
    for (int s = 0; s < 8; s++) {
        int y0 = s * 8;
        uint32_t h = 2166136261u;
        uint32_t *w = (uint32_t *)(ch8_fb + y0 * 16);
        for (int i = 0; i < 32; i++) h = (h ^ w[i]) * 16777619u;
        if (!force && h == strip_hash[s]) continue;

        for (int r = 0; r < 8; r++) {
            uint8_t *src = ch8_fb + (y0 + r) * 16;
            uint8_t *dst = strip_buf + r * 64;
            for (int bx = 0; bx < 16; bx++) {
                uint8_t b = src[bx];
                if (b == 0u) {
                    dst[0] = 0xCCu; dst[1] = 0xCCu; dst[2] = 0xCCu; dst[3] = 0xCCu;
                } else {
                    dst[0] = ch8_pair_lut[(b >> 6) & 3u];
                    dst[1] = ch8_pair_lut[(b >> 4) & 3u];
                    dst[2] = ch8_pair_lut[(b >> 2) & 3u];
                    dst[3] = ch8_pair_lut[b & 3u];
                }
                dst += 4;
            }
        }
        memset(cmd_buf, 0, 16);
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = SPR_PACKED_4BPP;
        wr16(cmd_buf + 4, (uint16_t)(LCD_X0 + 2));
        wr16(cmd_buf + 6, (uint16_t)(LCD_Y0 + y0));
        wr16(cmd_buf + 8, 128u);
        wr16(cmd_buf + 10, 8u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 64u);
        __fb_draw(cmd_buf, 16);
        strip_hash[s] = h; /* hash only once the strip draw was issued: a fuel abort above must not leave it marked clean */
    }
    ch8_dirty = 0u;
}

/* =========================================================================
 * Main 60 Hz VM Entry (Yields Once Per Frame)
 * ========================================================================= */
int main(void) {
    rng_st = 0x48475831u;
    hp_model = 0u;
    prev_rpn_key = 0u;
    prev_p1 = 0xFFu;
    ch8_prev_keys = 0u;
    ch8_init_fonts();
    hp_reset_rpn();

    for (;;) {
        uint8_t flags = host_in[0];
        if (host_in[1] != hp_model) { hp_model = host_in[1]; hp_dirty = 1u; }
        int force = (flags & 4u) ? 1 : 0;
        if (flags & 1u) { hp_reset_rpn(); force = 1; }
        if (flags & 2u) { ch8_boot(); force = 1; }

        if (ch8_active) {
            uint16_t keys = (uint16_t)host_in[2] | ((uint16_t)host_in[3] << 8);
            int ips = host_in[7] ? (int)host_in[7] : 20;
            for (int i = 0; i < ips && ch8_active; i++) ch8_step_one(keys);
            ch8_prev_keys = keys;

            if (ch8_dt > 0u) ch8_dt--;
            if (ch8_st > 0u) {
                ch8_st--;
                if (!tone_active) { apu_beep(520u, 0u, 150u); tone_active = 1u; }
            } else if (tone_active) {
                apu_stop(); tone_active = 0u;
            }
            if (ch8_active && (ch8_dirty || force)) ch8_present(force);
            else if (!ch8_active) hp_draw_ui();
        } else {
            uint8_t rk = host_in[4];
            if (rk != prev_rpn_key) {
                prev_rpn_key = rk;
                if (rk) hp_handle_key(rk);
            }
            uint8_t p1 = host_in[5];
            if (hp_submode == 1u) {
                if (!(p1 & 2u) && hp_trace_x > 2)   { hp_trace_x -= 2; hp_dirty = 1u; }
                if (!(p1 & 4u) && hp_trace_x < 128) { hp_trace_x += 2; hp_dirty = 1u; }
                if ((!(p1 & 16u)) && (prev_p1 & 16u)) { hp_plot_fn = (uint8_t)((hp_plot_fn + 1u) % 5u); hp_dirty = 1u; }
            }
            prev_p1 = p1;
            if (hp_dirty || force) hp_draw_ui();
        }

        host_status[0] = ch8_active;
        host_status[1] = ch8_hires;
        host_status[2] = hp_submode;
        __yield();
    }
    return 0;
}
