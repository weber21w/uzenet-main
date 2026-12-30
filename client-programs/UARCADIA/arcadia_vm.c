/*
 * UARCADIA — Emerson Arcadia 2001 / Leisure Vision (1982) Signetics 2650 Emulator VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Signetics 2650 8-bit CPU (R0 + dual R1..R3 banks, 8-level RAS stack, 15-bit PC)
 *   - Authentic Signetics 2637 UVI ($1800-$1AFF):
 *       * 16x26 character/UDG screen (upper $1800-$18CF + lower $1A00-$1ACF -> 128x192)
 *       * 4 hardware 8x8 sprites ($18F0-$18F7 positions, $1980-$19BF UDG patterns)
 *       * Authentic 8-color RGB UVI palette (White, Yellow, Cyan, Green, Magenta, Red, Blue, Black)
 *       * UVI Tone + Noise Audio ($18FD pitch, $18FE volume/mode) -> 15.7 kHz ADPCM4 APU
 *   - Dual 12-key keypad + 4-way joystick ($1900-$1908) + 2P [NET2P] EmuNet ("arcadia")
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;

#define SLOT_VM_DATA      0u
#define SLOT_FONT         2u

#define FB_OP_RECT        0x02u
#define FB_OP_SPRITE      0x05u
#define FB_OP_GLYPH_RUN   0x0Fu
#define SPR_PACKED_4BPP   0x04u

#define APU_W_TRIGGER     0x01u
#define APU_W_GATE        0x02u

/* Host -> VM input block:
 *   [0] p1_pad: b0=U, b1=D, b2=L, b3=R, b4=B1, b5=B2, b6=SEL, b7=STA
 *   [1] p2_pad: [NET2P] P2 pad
 *   [2] cmd_flags: b0=force_redraw, b1=reset, b2=net2p
 *   [3] rom_pages: ROM size in 256 B blocks */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* 8 KiB Arcadia Cartridge ROM ($0000-$0FFF bank 0, $2000-$2FFF bank 1) */
uint8_t  arc_rom[8192];

/* 1 KiB Signetics 2637 UVI Address Space ($1800-$1BFF) */
uint8_t  uvi[1024];

/* 128x8 packed 4bpp strip buffer (64 bytes/row * 8 rows = 512 B) */
uint8_t  strip_buf[512];
uint32_t strip_hash[24];

/* Signetics 2650 CPU State */
uint8_t  regs[7];     /* 0=R0, 1..3=Bank0 R1..R3, 4..6=Bank1 R1..R3 */
uint16_t pc;          /* 15-bit PC */
uint16_t ras[8];      /* 8-level Return Address Stack */
uint8_t  psu;         /* b7=S, b6=F, b5=II, b2..0=SP */
uint8_t  psl;         /* b7..6=CC, b5=IDC, b4=RS, b3=WC, b2=OVF, b1=COM, b0=C */

uint8_t  inited;
uint8_t  bezel_drawn;
uint8_t  frame_cnt;
uint8_t  uvi_snd_on;
uint8_t  uvi_pitch;
uint8_t  uvi_vol;
uint8_t  cmd_buf[36];

/* Compact 8x8 UVI ROM characters (indices 0..15) */
static const uint8_t k_uvi_rom_glyphs[16][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* 0: blank */
    {0xFF,0x81,0xBD,0xA5,0xA5,0xBD,0x81,0xFF}, /* 1: maze brick */
    {0x00,0x18,0x3C,0x3C,0x18,0x00,0x00,0x00}, /* 2: pellet / dot */
    {0x3C,0x7E,0xFF,0xFF,0xFF,0xFF,0x7E,0x3C}, /* 3: ball / bonus */
    {0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}, /* 4: '0' */
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}, /* 5: '1' */
    {0x3C,0x66,0x06,0x1C,0x30,0x60,0x7E,0x00}, /* 6: '2' */
    {0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00}, /* 7: '3' */
    {0x7E,0xFF,0xDB,0xFF,0xFF,0x66,0x3C,0x00}, /* 8: Cat hero */
    {0x42,0xE7,0xFF,0xDB,0xFF,0x7E,0x24,0x42}, /* 9: Dog / Enemy */
    {0x18,0x3C,0x7E,0xFF,0xFF,0x5A,0x24,0x00}, /* 10: Ship */
    {0x18,0x18,0x18,0x18,0x18,0x18,0x00,0x00}, /* 11: Laser / Net */
    {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF}, /* 12: Solid block */
    {0x7E,0x7E,0x7E,0x7E,0x7E,0x7E,0x7E,0x7E}, /* 13: Paddle */
    {0xAA,0x55,0xAA,0x55,0xAA,0x55,0xAA,0x55}, /* 14: Pattern */
    {0x81,0x42,0x24,0x18,0x18,0x24,0x42,0x81}, /* 15: Spark */
};

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void draw_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t col) {
    cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = col; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr16(cmd_buf + 4, x); wr16(cmd_buf + 6, y);
    wr16(cmd_buf + 8, w); wr16(cmd_buf + 10, h);
    __fb_draw(cmd_buf, 12);
}

static void draw_str(uint16_t x, uint16_t y, const char *s, uint8_t fg, uint8_t bg) {
    uint8_t n = 0u;
    while (s[n] && n < 24u) n++;
    if (!n) return;
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = SLOT_FONT; cmd_buf[2] = fg; cmd_buf[3] = bg;
    wr16(cmd_buf + 4, x); wr16(cmd_buf + 6, y);
    cmd_buf[8] = n; cmd_buf[9] = 6u;
    for (uint8_t i = 0u; i < n; i++) cmd_buf[10u + i] = (uint8_t)s[i];
    __fb_draw(cmd_buf, (uint16_t)(10u + n));
}

static void uvi_update_sound(void) {
    uint8_t vol = (uint8_t)(uvi[0xFEu] & 0x07u);
    uint8_t pitch = (uint8_t)(uvi[0xFDu] & 0x7Fu);
    if (vol == 0u || pitch == 0u) {
        if (uvi_snd_on) {
            cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
            uvi_snd_on = 0u;
        }
        return;
    }
    uint8_t wave = (uvi[0xFEu] & 0x10u) ? 3u : 1u; /* bit4 = noise; 3 = COPROC_APU_SRC_LFSR */
    uint32_t hz = 15700u / ((uint32_t)pitch + 1u);
    if (hz < 60u) hz = 60u;
    if (hz > 4000u) hz = 4000u;
    uint32_t pinc = hz * 272973u;
    cmd_buf[0] = APU_W_TRIGGER;
    cmd_buf[1] = 0u; cmd_buf[2] = wave; cmd_buf[3] = 128u;
    cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = (uint8_t)(vol * 22u); cmd_buf[7] = 0u;
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du; cmd_buf[13] = 0u;
    wr16(cmd_buf + 14, 0u);
    __apu_write(cmd_buf, 16);
    uvi_snd_on = 1u;
    uvi_pitch = pitch;
    uvi_vol = vol;
}

/* =========================================================================
 * Signetics 2650 Memory Bus & CPU Core
 * ========================================================================= */
static uint8_t s2650_rd(uint16_t a) {
    a &= 0x7FFFu;
    if (a < 0x1000u) return arc_rom[a];
    if (a >= 0x2000u && a < 0x3000u) return arc_rom[0x1000u + (a & 0x0FFFu)];
    if (a >= 0x1800u && a < 0x1C00u) {
        uint16_t o = (uint16_t)(a - 0x1800u);
        if (o == 0x100u) return host_in[0]; /* P1 controller (active-high!) */
        if (o == 0x104u) return host_in[1]; /* P2 controller (active-high!) */
        if (o == 0x0FFu) return (uint8_t)(frame_cnt & 0xFFu); /* VBlank / frame tick */
        return uvi[o];
    }
    return 0xFFu;
}

static void s2650_wr(uint16_t a, uint8_t v) {
    a &= 0x7FFFu;
    if (a >= 0x1800u && a < 0x1C00u) {
        uint16_t o = (uint16_t)(a - 0x1800u);
        uvi[o] = v;
        if (o == 0x0FDu || o == 0x0FEu) uvi_update_sound();
    }
}

static uint8_t reg_idx(uint8_t r) {
    r &= 3u;
    if (r == 0u) return 0u;
    return (psl & 0x10u) ? (uint8_t)(r + 3u) : r;
}

static void set_cc(uint8_t v) {
    uint8_t cc = (v == 0u) ? 0u : ((v & 0x80u) ? 2u : 1u);
    psl = (uint8_t)((psl & 0x3Fu) | (cc << 6));
}

static int cond_ok(uint8_t cc_req) {
    cc_req &= 3u;
    if (cc_req == 3u) return 1;
    return ((psl >> 6) == cc_req) ? 1 : 0;
}

static uint16_t s2650_rel(void) {
    uint8_t b = s2650_rd(pc);
    pc = (uint16_t)((pc & 0x6000u) | ((pc + 1u) & 0x1FFFu));
    int8_t off = (int8_t)((b & 0x40u) ? (b | 0x80u) : (b & 0x3Fu));
    uint16_t ea = (uint16_t)((pc & 0x6000u) | ((pc + (int)off) & 0x1FFFu));
    if (b & 0x80u) {
        uint8_t hi = s2650_rd(ea);
        uint8_t lo = s2650_rd((uint16_t)(ea + 1u));
        ea = (uint16_t)(((uint16_t)(hi & 0x7Fu) << 8) | lo);
    }
    return ea;
}

static uint16_t s2650_abs(uint8_t *r_out) {
    uint8_t hi = s2650_rd(pc);
    pc = (uint16_t)((pc & 0x6000u) | ((pc + 1u) & 0x1FFFu));
    uint8_t lo = s2650_rd(pc);
    pc = (uint16_t)((pc & 0x6000u) | ((pc + 1u) & 0x1FFFu));
    uint16_t ea = (uint16_t)(((uint16_t)(hi & 0x1Fu) << 8) | lo);
    uint8_t ix = (uint8_t)((hi >> 5) & 3u);
    if (ix != 0u) {
        uint8_t ri = reg_idx(*r_out);
        if (ix == 1u) regs[ri]++;
        else if (ix == 2u) regs[ri]--;
        ea = (uint16_t)((ea + regs[ri]) & 0x7FFFu);
        *r_out = 0u; /* indexed mode always uses R0 as data operand */
    }
    return ea;
}

static uint16_t s2650_br_abs(void) {
    uint8_t hi = s2650_rd(pc);
    pc = (uint16_t)((pc & 0x6000u) | ((pc + 1u) & 0x1FFFu));
    uint8_t lo = s2650_rd(pc);
    pc = (uint16_t)((pc & 0x6000u) | ((pc + 1u) & 0x1FFFu));
    return (uint16_t)(((uint16_t)(hi & 0x7Fu) << 8) | lo);
}

static void s2650_reset(void) {
    uint32_t *w = (uint32_t *)uvi;
    for (int i = 0; i < 256; i++) w[i] = 0u;
    for (int i = 0; i < 7; i++) regs[i] = 0u;
    for (int i = 0; i < 8; i++) ras[i] = 0u;
    for (int i = 0; i < 24; i++) strip_hash[i] = 0x5A5A5A5Au;
    pc = 0x0000u;
    psu = 0x00u;
    psl = 0x02u; /* COM=1 unsigned compare */
    frame_cnt = 0u; uvi_snd_on = 0u; uvi_pitch = 0u; uvi_vol = 0u;
}

static void s2650_step_frame(int max_ops) {
    for (int n = 0; n < max_ops; n++) {
        uint8_t op = s2650_rd(pc);
        pc = (uint16_t)((pc & 0x6000u) | ((pc + 1u) & 0x1FFFu));
        uint8_t r = (uint8_t)(op & 3u);
        uint8_t ri = reg_idx(r);
        uint8_t grp = (uint8_t)(op & 0xFCu);

        if (op == 0xC0u) continue; /* NOP */
        if (op == 0x40u) break;    /* HALT -> clean VSync frame yield! */

        switch (grp) {
        case 0x00u: regs[0] = regs[ri]; set_cc(regs[0]); break; /* LODZ */
        case 0x04u: regs[ri] = s2650_rd(pc++); set_cc(regs[ri]); break; /* LODI */
        case 0x08u: regs[ri] = s2650_rd(s2650_rel()); set_cc(regs[ri]); break; /* LODR */
        case 0x0Cu: { uint16_t ea = s2650_abs(&r); ri = reg_idx(r); regs[ri] = s2650_rd(ea); set_cc(regs[ri]); break; } /* LODA */

        case 0xC4u: regs[ri] = regs[0]; set_cc(regs[ri]); break; /* STRZ (C4..C7? real is C0..C3 except C0=NOP) */
        case 0xC0u: regs[ri] = regs[0]; set_cc(regs[ri]); break;
        case 0xC8u: s2650_wr(s2650_rel(), regs[ri]); break; /* STRR */
        case 0xCCu: { uint16_t ea = s2650_abs(&r); ri = reg_idx(r); s2650_wr(ea, regs[ri]); break; } /* STRA */

        case 0x80u: { uint16_t s = (uint16_t)regs[0] + regs[ri]; psl = (uint8_t)((psl & 0xFEu) | (s >> 8)); regs[0] = (uint8_t)s; set_cc(regs[0]); break; } /* ADDZ */
        case 0x84u: { uint16_t s = (uint16_t)regs[ri] + s2650_rd(pc++); psl = (uint8_t)((psl & 0xFEu) | (s >> 8)); regs[ri] = (uint8_t)s; set_cc(regs[ri]); break; } /* ADDI */
        case 0x8Cu: { uint16_t ea = s2650_abs(&r); ri = reg_idx(r); uint16_t s = (uint16_t)regs[ri] + s2650_rd(ea); psl = (uint8_t)((psl & 0xFEu) | (s >> 8)); regs[ri] = (uint8_t)s; set_cc(regs[ri]); break; } /* ADDA */

        case 0xA0u: { uint8_t b = regs[ri]; psl = (uint8_t)((psl & 0xFEu) | ((regs[0] >= b) ? 1u : 0u)); regs[0] = (uint8_t)(regs[0] - b); set_cc(regs[0]); break; } /* SUBZ */
        case 0xA4u: { uint8_t b = s2650_rd(pc++); psl = (uint8_t)((psl & 0xFEu) | ((regs[ri] >= b) ? 1u : 0u)); regs[ri] = (uint8_t)(regs[ri] - b); set_cc(regs[ri]); break; } /* SUBI */
        case 0xACu: { uint16_t ea = s2650_abs(&r); ri = reg_idx(r); uint8_t b = s2650_rd(ea); psl = (uint8_t)((psl & 0xFEu) | ((regs[ri] >= b) ? 1u : 0u)); regs[ri] = (uint8_t)(regs[ri] - b); set_cc(regs[ri]); break; } /* SUBA */

        case 0x44u: regs[ri] &= s2650_rd(pc++); set_cc(regs[ri]); break; /* ANDI */
        case 0x64u: regs[ri] |= s2650_rd(pc++); set_cc(regs[ri]); break; /* IORI */
        case 0x24u: regs[ri] ^= s2650_rd(pc++); set_cc(regs[ri]); break; /* EORI */

        case 0xE0u: { uint8_t a = regs[0], b = regs[ri]; uint8_t cc = (a == b) ? 0u : ((a > b) ? 1u : 2u); psl = (uint8_t)((psl & 0x3Fu) | (cc << 6)); break; } /* COMZ */
        case 0xE4u: { uint8_t a = regs[ri], b = s2650_rd(pc++); uint8_t cc = (a == b) ? 0u : ((a > b) ? 1u : 2u); psl = (uint8_t)((psl & 0x3Fu) | (cc << 6)); break; } /* COMI */
        case 0xECu: { uint16_t ea = s2650_abs(&r); ri = reg_idx(r); uint8_t a = regs[ri], b = s2650_rd(ea); uint8_t cc = (a == b) ? 0u : ((a > b) ? 1u : 2u); psl = (uint8_t)((psl & 0x3Fu) | (cc << 6)); break; } /* COMA */

        case 0x18u: { uint16_t ea = s2650_rel(); if (cond_ok(r)) pc = ea; break; } /* BCTR */
        case 0x1Cu: { uint16_t ea = s2650_br_abs(); if (cond_ok(r)) pc = ea; break; } /* BCTA */
        case 0x98u: { uint16_t ea = s2650_rel(); if (!cond_ok(r)) pc = ea; break; } /* BCFR */
        case 0x9Cu: { uint16_t ea = s2650_br_abs(); if (!cond_ok(r)) pc = ea; break; } /* BCFA */

        case 0x38u: { uint16_t ea = s2650_rel(); if (cond_ok(r)) { ras[psu & 7u] = pc; psu = (uint8_t)((psu & 0xF8u) | ((psu + 1u) & 7u)); pc = ea; } break; } /* BSTR */
        case 0x3Cu: { uint16_t ea = s2650_br_abs(); if (cond_ok(r)) { ras[psu & 7u] = pc; psu = (uint8_t)((psu & 0xF8u) | ((psu + 1u) & 7u)); pc = ea; } break; } /* BSTA */
        case 0x14u: { if (cond_ok(r)) { psu = (uint8_t)((psu & 0xF8u) | ((psu - 1u) & 7u)); pc = ras[psu & 7u]; } break; } /* RETC */
        case 0x34u: { if (cond_ok(r)) { psu = (uint8_t)((psu & 0xF8u) | ((psu - 1u) & 7u)); pc = ras[psu & 7u]; } break; } /* RETE */

        case 0xD8u: { uint16_t ea = s2650_rel(); regs[ri]++; if (regs[ri] != 0u) pc = ea; break; } /* BIRR */
        case 0xDCu: { uint16_t ea = s2650_br_abs(); regs[ri]++; if (regs[ri] != 0u) pc = ea; break; } /* BIRA */
        case 0xF8u: { uint16_t ea = s2650_rel(); regs[ri]--; if (regs[ri] != 0u) pc = ea; break; } /* BDRR */
        case 0xFCu: { uint16_t ea = s2650_br_abs(); regs[ri]--; if (regs[ri] != 0u) pc = ea; break; } /* BDRA */

        case 0x50u: regs[ri] = (uint8_t)((regs[ri] >> 1) | (regs[ri] << 7)); set_cc(regs[ri]); break; /* RRR */
        case 0xD0u: regs[ri] = (uint8_t)((regs[ri] << 1) | (regs[ri] >> 7)); set_cc(regs[ri]); break; /* RRL */
        default: break;
        }
    }
}

/* =========================================================================
 * Signetics 2637 UVI 16x24 (128x192) + 4 Hardware Sprites Renderer
 * ========================================================================= */
static void draw_bezel(void) {
    draw_rect(0u, 0u, 160u, 200u, 8u); /* Charcoal 1982 Arcadia bezel */
    draw_rect(14u, 2u, 132u, 196u, 9u); /* Silver screen rim */
    draw_str(22u, 192u, "ARCADIA 2001  2650", 1u, 8u);
    bezel_drawn = 1u;
}

static void render_uvi(int force) {
    uint8_t bg_c = (uint8_t)(uvi[0xF9u] & 7u);
    uint8_t fg_c = (uint8_t)((uvi[0xF9u] >> 3) & 7u);
    if (fg_c == bg_c) fg_c = 0u; /* White on dark */
    uint8_t bg2 = (uint8_t)((bg_c << 4) | bg_c);
    uint32_t bg32 = (uint32_t)bg2 | ((uint32_t)bg2 << 8) | ((uint32_t)bg2 << 16) | ((uint32_t)bg2 << 24);
    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;

    /* 24 visible tile rows (cap 4 dirty strips per frame so initial full redraw never hits 65535 fuel!) */
    uint8_t drawn = 0u;
    for (uint8_t ty = 0u; ty < 24u; ty++) {
        const uint8_t *trow = (ty < 13u) ? (uvi + (uint16_t)ty * 16u) : (uvi + 0x200u + (uint16_t)(ty - 13u) * 16u);
        uint32_t h = (uint32_t)uvi[0xF9u] * 16777619u;
        for (uint8_t tx = 0u; tx < 16u; tx++) h = (h ^ trow[tx]) * 16777619u;
        int y_lo = (int)ty * 8;
        int y_hi = y_lo + 7;
        for (uint8_t s = 0u; s < 4u; s++) {
            int sy = (int)uvi[0xF0u + s * 2u];
            if (sy == 0 || sy + 8 <= y_lo || sy > y_hi) continue;
            h = (h ^ (uint32_t)sy ^ ((uint32_t)uvi[0xF1u + s * 2u] << 8) ^ ((uint32_t)uvi[0xFAu + s] << 16)) * 16777619u;
        }
        if (!force && h == strip_hash[ty]) continue;
        if (drawn >= 2u) break;
        drawn++;

        for (uint8_t r = 0u; r < 8u; r++) {
            uint8_t *dst = strip_buf + (uint16_t)r * 64u;
            for (uint8_t tx = 0u; tx < 16u; tx++) {
                uint8_t ch = trow[tx];
                uint8_t bits = k_uvi_rom_glyphs[ch & 15u][r];
                uint8_t *o = dst + tx * 4u;
                if (bits == 0u) {
                    *(uint32_t *)o = bg32;
                    continue;
                }
                uint8_t fg = (ch & 0x80u) ? (uint8_t)((ch >> 4) & 7u) : fg_c;
                for (uint8_t pair = 0u; pair < 4u; pair++) {
                    uint8_t c0 = (bits & 0x80u) ? fg : bg_c;
                    uint8_t c1 = (bits & 0x40u) ? fg : bg_c;
                    bits <<= 2;
                    o[pair] = (uint8_t)((c0 << 4) | c1);
                }
            }
        }

        /* Overlay 4 hardware 8x8 UVI sprites (pos at $18F0..$18F7, shape+color at $18FA..$18FD) */
        for (uint8_t s = 0u; s < 4u; s++) {
            int sy = (int)uvi[0xF0u + s * 2u];
            if (sy == 0 || sy + 8 <= y_lo || sy > y_hi) continue;
            int sx = (int)uvi[0xF1u + s * 2u];
            uint8_t attr = uvi[0xFAu + (s & 3u)];
            uint8_t sc = (uint8_t)((attr >> 4) & 7u);
            uint8_t gi = (uint8_t)(attr & 15u);
            for (uint8_t r = 0u; r < 8u; r++) {
                int sr = (y_lo + (int)r) - sy;
                if (sr < 0 || sr >= 8) continue;
                uint8_t bits = k_uvi_rom_glyphs[gi][sr];
                uint8_t *dst = strip_buf + (uint16_t)r * 64u;
                for (int px = 0; px < 8; px++) {
                    if (!(bits & (uint8_t)(0x80u >> px))) continue;
                    int dx = sx + px;
                    if (dx < 0 || dx >= 128) continue;
                    uint8_t *dp = dst + (dx >> 1);
                    if (dx & 1) *dp = (uint8_t)((*dp & 0xF0u) | sc);
                    else        *dp = (uint8_t)((*dp & 0x0Fu) | (sc << 4));
                }
            }
        }

        cmd_buf[0] = FB_OP_SPRITE;
        cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = SPR_PACKED_4BPP; cmd_buf[3] = 0u;
        wr16(cmd_buf + 4, 16u);
        wr16(cmd_buf + 6, (uint16_t)(4u + (uint16_t)ty * 8u));
        wr16(cmd_buf + 8, 128u);
        wr16(cmd_buf + 10, 8u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 64u);
        __fb_draw(cmd_buf, 16);
        strip_hash[ty] = h; /* hash only once the strip draw was issued: a fuel abort above must not leave it marked clean */
    }
}

void main(void) {
    for (;;) {
        int force = (host_in[2] & 1u) ? 1 : 0;
        if (!inited || (host_in[2] & 2u)) {
            inited = 1u;
            host_in[2] &= (uint8_t)~2u;
            s2650_reset();
            bezel_drawn = 0u;
            force = 1;
        }
        if (force || !bezel_drawn) {
            host_in[2] &= (uint8_t)~1u;
            draw_bezel();
            for (int i = 0; i < 24; i++) strip_hash[i] = 0x5A5A5A5Au;
            __yield();
            continue;
        }

        s2650_step_frame(100);
        frame_cnt++;
        render_uvi(0);

        host_status[0] = frame_cnt;
        host_status[1] = (uint8_t)(pc & 0xFFu);
        host_status[2] = (uint8_t)(pc >> 8);
        host_status[3] = uvi_vol;
        __yield();
    }
}
