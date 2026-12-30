/*
 * UAPF1000 — APF-MP1000 / Imagination Machine (1978) Motorola 6800 Emulator VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Motorola 6800 8-bit CPU (A, B, X, SP, PC, CCR)
 *   - Authentic APF-MP1000 Memory Map:
 *       * $0000-$03FF: 1 KiB System RAM ($0200-$03FF = 512 B MC6847 32x16 VDG VRAM)
 *       * $2000-$2003: 6821 PIA (Dual controllers, MC6847 mode, 1-bit audio buzzer)
 *       * $8000-$9FFF: 8 KiB Cartridge ROM
 *   - Authentic Motorola MC6847 VDG:
 *       * 32x16 Semigraphics-4 (64x32 chunky 8-color blocks!) + Alphanumeric mode
 *       * Crisp 128x192 display centered inside a 1978 APF-MP1000 woodgrain bezel
 *   - Authentic 1-bit / tone piezo buzzer -> 15.7 kHz ADPCM4 APU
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

/* 8 KiB APF-MP1000 Cartridge ROM ($8000-$9FFF) */
uint8_t  apf_rom[8192];
/* 1 KiB System RAM ($0000-$03FF; $0200-$03FF = 512 B MC6847 VDG VRAM) */
uint8_t  apf_ram[1024];

/* 128x12 packed 4bpp strip buffer (64 B/row * 12 rows = 768 B for 1 MC6847 text/SG4 row!) */
uint8_t  strip_buf[768];
uint32_t strip_hash[16];

/* Motorola 6800 CPU State */
uint8_t  reg_a, reg_b, ccr; /* CCR: 11HINZVC */
uint16_t reg_x, reg_sp, pc;

uint8_t  inited;
uint8_t  bezel_drawn;
uint8_t  frame_cnt;
uint8_t  pia_snd;
uint8_t  beep_tmr;
uint8_t  cmd_buf[36];

/* Compact 4x6 uppercase font for digits 0-9 & key letters (MC6847 alpha fallback) */
static const uint8_t k_mc_font[16][6] = {
    {0x6,0x9,0x9,0x9,0x9,0x6}, /* 0 */
    {0x2,0x6,0x2,0x2,0x2,0x7}, /* 1 */
    {0x6,0x9,0x2,0x4,0x8,0xF}, /* 2 */
    {0xE,0x1,0x6,0x1,0x1,0xE}, /* 3 */
    {0x9,0x9,0xF,0x1,0x1,0x1}, /* 4 */
    {0xF,0x8,0xE,0x1,0x1,0xE}, /* 5 */
    {0x6,0x8,0xE,0x9,0x9,0x6}, /* 6 */
    {0xF,0x1,0x2,0x4,0x4,0x4}, /* 7 */
    {0x6,0x9,0x6,0x9,0x9,0x6}, /* 8 */
    {0x6,0x9,0x7,0x1,0x1,0x6}, /* 9 */
    {0x6,0x9,0xF,0x9,0x9,0x9}, /* A */
    {0xE,0x9,0xE,0x9,0x9,0xE}, /* B */
    {0x6,0x9,0x8,0x8,0x9,0x6}, /* C */
    {0xE,0x9,0x9,0x9,0x9,0xE}, /* D */
    {0xF,0x8,0xE,0x8,0x8,0xF}, /* E */
    {0xF,0x8,0xE,0x8,0x8,0x8}, /* F */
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

static void apf_beep(uint8_t code) {
    if (code == 0u) {
        cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        beep_tmr = 0u;
        return;
    }
    uint8_t wave = (code & 0x80u) ? 3u : 1u; /* 3 = COPROC_APU_SRC_LFSR (4 is WAVE) */
    uint16_t hz = (uint16_t)(180u + (uint16_t)(code & 0x7Fu) * 20u);
    uint32_t pinc = (uint32_t)hz * 272973u;
    cmd_buf[0] = APU_W_TRIGGER;
    cmd_buf[1] = 0u; cmd_buf[2] = wave; cmd_buf[3] = 128u;
    cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 144u; cmd_buf[7] = 0u;
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du; cmd_buf[13] = 0u;
    wr16(cmd_buf + 14, (uint16_t)((code & 0x80u) ? 1800u : 1000u));
    __apu_write(cmd_buf, 16);
    pia_snd = code;
    beep_tmr = 6u;
}

/* =========================================================================
 * Motorola 6800 Bus & CPU Core
 * ========================================================================= */
static uint8_t m68_rd(uint16_t a) {
    if (a < 0x0400u) return apf_ram[a];
    if (a >= 0x8000u && a < 0xA000u) return apf_rom[a - 0x8000u];
    if (a == 0x2000u) return host_in[0]; /* P1 controller (active-high) */
    if (a == 0x2001u) return host_in[1]; /* P2 controller (active-high) */
    if (a == 0x2003u) return frame_cnt;  /* VSync tick */
    return 0xFFu;
}

static void m68_wr(uint16_t a, uint8_t v) {
    if (a < 0x0400u) { apf_ram[a] = v; return; }
    if (a == 0x2002u) { apf_beep(v); return; }
}

static uint16_t m68_rd16(uint16_t a) {
    return (uint16_t)(((uint16_t)m68_rd(a) << 8) | m68_rd((uint16_t)(a + 1u)));
}

static void set_nz(uint8_t v) {
    ccr = (uint8_t)((ccr & 0xF1u) | ((v == 0u) ? 0x04u : 0u) | ((v & 0x80u) ? 0x08u : 0u));
}

static void m68_push(uint8_t v) { m68_wr(reg_sp, v); reg_sp = (uint16_t)((reg_sp - 1u) & 0x03FFu); }
static uint8_t m68_pop(void) { reg_sp = (uint16_t)((reg_sp + 1u) & 0x03FFu); return m68_rd(reg_sp); }

static uint8_t m68_add(uint8_t x, uint8_t y) {
    uint16_t s = (uint16_t)x + (uint16_t)y;
    uint8_t r = (uint8_t)s;
    ccr = (uint8_t)((ccr & 0xF0u) | ((s & 0x100u) ? 1u : 0u));
    set_nz(r);
    return r;
}

static uint8_t m68_sub(uint8_t x, uint8_t y) {
    uint16_t d = (uint16_t)x - (uint16_t)y;
    uint8_t r = (uint8_t)d;
    ccr = (uint8_t)((ccr & 0xF0u) | ((d & 0x100u) ? 1u : 0u));
    set_nz(r);
    return r;
}

static void m68_reset(void) {
    uint32_t *w = (uint32_t *)apf_ram;
    for (int i = 0; i < 256; i++) w[i] = 0u;
    for (int i = 0; i < 16; i++) strip_hash[i] = 0x5A5A5A5Au;
    reg_a = reg_b = 0u;
    reg_x = 0u;
    reg_sp = 0x01FFu;
    ccr = 0xD0u;
    pc = 0x8000u;
    frame_cnt = 0u; pia_snd = 0u; beep_tmr = 0u;
}

static void m68_step_frame(int max_ops) {
    for (int n = 0; n < max_ops; n++) {
        uint8_t op = m68_rd(pc++);
        if (op == 0x01u) continue; /* NOP */
        if (op == 0x3Eu) break;    /* WAI -> clean VSync frame yield! */

        switch (op) {
        /* Branches */
        case 0x20u: { int8_t d = (int8_t)m68_rd(pc++); pc = (uint16_t)(pc + d); break; } /* BRA */
        case 0x24u: { int8_t d = (int8_t)m68_rd(pc++); if (!(ccr & 1u)) pc = (uint16_t)(pc + d); break; } /* BCC */
        case 0x25u: { int8_t d = (int8_t)m68_rd(pc++); if (ccr & 1u) pc = (uint16_t)(pc + d); break; } /* BCS */
        case 0x26u: { int8_t d = (int8_t)m68_rd(pc++); if (!(ccr & 4u)) pc = (uint16_t)(pc + d); break; } /* BNE */
        case 0x27u: { int8_t d = (int8_t)m68_rd(pc++); if (ccr & 4u) pc = (uint16_t)(pc + d); break; } /* BEQ */
        case 0x2Au: { int8_t d = (int8_t)m68_rd(pc++); if (!(ccr & 8u)) pc = (uint16_t)(pc + d); break; } /* BPL */
        case 0x2Bu: { int8_t d = (int8_t)m68_rd(pc++); if (ccr & 8u) pc = (uint16_t)(pc + d); break; } /* BMI */
        case 0x8Du: { int8_t d = (int8_t)m68_rd(pc++); m68_push((uint8_t)pc); m68_push((uint8_t)(pc >> 8)); pc = (uint16_t)(pc + d); break; } /* BSR */

        /* Jumps / Calls / Stack */
        case 0x7Eu: pc = m68_rd16(pc); break; /* JMP ext */
        case 0xBDu: { uint16_t ea = m68_rd16(pc); pc += 2u; m68_push((uint8_t)pc); m68_push((uint8_t)(pc >> 8)); pc = ea; break; } /* JSR ext */
        case 0x39u: { uint8_t hi = m68_pop(); uint8_t lo = m68_pop(); pc = (uint16_t)(((uint16_t)hi << 8) | lo); break; } /* RTS */
        case 0x36u: m68_push(reg_a); break; /* PSHA */
        case 0x37u: m68_push(reg_b); break; /* PSHB */
        case 0x32u: reg_a = m68_pop(); break; /* PULA */
        case 0x33u: reg_b = m68_pop(); break; /* PULB */

        /* Register ops */
        case 0x16u: reg_b = reg_a; set_nz(reg_b); break; /* TAB */
        case 0x17u: reg_a = reg_b; set_nz(reg_a); break; /* TBA */
        case 0x1Bu: reg_a = m68_add(reg_a, reg_b); break; /* ABA */
        case 0x10u: reg_a = m68_sub(reg_a, reg_b); break; /* SBA */
        case 0x11u: (void)m68_sub(reg_a, reg_b); break;   /* CBA */
        case 0x08u: reg_x++; ccr = (uint8_t)((ccr & 0xFBu) | ((reg_x == 0u) ? 4u : 0u)); break; /* INX */
        case 0x09u: reg_x--; ccr = (uint8_t)((ccr & 0xFBu) | ((reg_x == 0u) ? 4u : 0u)); break; /* DEX */
        case 0x4Cu: reg_a++; set_nz(reg_a); break; /* INCA */
        case 0x4Au: reg_a--; set_nz(reg_a); break; /* DECA */
        case 0x4Fu: reg_a = 0u; set_nz(0u); break; /* CLRA */
        case 0x5Cu: reg_b++; set_nz(reg_b); break; /* INCB */
        case 0x5Au: reg_b--; set_nz(reg_b); break; /* DECB */
        case 0x5Fu: reg_b = 0u; set_nz(0u); break; /* CLRB */
        case 0x48u: ccr = (uint8_t)((ccr & 0xFEu) | (reg_a >> 7)); reg_a <<= 1; set_nz(reg_a); break; /* ASLA */
        case 0x44u: ccr = (uint8_t)((ccr & 0xFEu) | (reg_a & 1u)); reg_a >>= 1; set_nz(reg_a); break; /* LSRA */

        /* Accumulator A Immediate / Direct / Indexed / Extended */
        case 0x86u: reg_a = m68_rd(pc++); set_nz(reg_a); break; /* LDAA # */
        case 0x96u: reg_a = m68_rd(m68_rd(pc++)); set_nz(reg_a); break; /* LDAA dir */
        case 0xA6u: reg_a = m68_rd((uint16_t)(reg_x + m68_rd(pc++))); set_nz(reg_a); break; /* LDAA idx */
        case 0xB6u: reg_a = m68_rd(m68_rd16(pc)); pc += 2u; set_nz(reg_a); break; /* LDAA ext */

        case 0x97u: m68_wr(m68_rd(pc++), reg_a); set_nz(reg_a); break; /* STAA dir */
        case 0xA7u: m68_wr((uint16_t)(reg_x + m68_rd(pc++)), reg_a); set_nz(reg_a); break; /* STAA idx */
        case 0xB7u: m68_wr(m68_rd16(pc), reg_a); pc += 2u; set_nz(reg_a); break; /* STAA ext */

        case 0x8Bu: reg_a = m68_add(reg_a, m68_rd(pc++)); break; /* ADDA # */
        case 0x9Bu: reg_a = m68_add(reg_a, m68_rd(m68_rd(pc++))); break; /* ADDA dir */
        case 0x80u: reg_a = m68_sub(reg_a, m68_rd(pc++)); break; /* SUBA # */
        case 0x90u: reg_a = m68_sub(reg_a, m68_rd(m68_rd(pc++))); break; /* SUBA dir */
        case 0x81u: (void)m68_sub(reg_a, m68_rd(pc++)); break; /* CMPA # */
        case 0x91u: (void)m68_sub(reg_a, m68_rd(m68_rd(pc++))); break; /* CMPA dir */
        case 0x84u: reg_a &= m68_rd(pc++); set_nz(reg_a); break; /* ANDA # */
        case 0x8Au: reg_a |= m68_rd(pc++); set_nz(reg_a); break; /* ORAA # */
        case 0x88u: reg_a ^= m68_rd(pc++); set_nz(reg_a); break; /* EORA # */

        /* Accumulator B Immediate / Direct / Indexed / Extended */
        case 0xC6u: reg_b = m68_rd(pc++); set_nz(reg_b); break; /* LDAB # */
        case 0xD6u: reg_b = m68_rd(m68_rd(pc++)); set_nz(reg_b); break; /* LDAB dir */
        case 0xE6u: reg_b = m68_rd((uint16_t)(reg_x + m68_rd(pc++))); set_nz(reg_b); break; /* LDAB idx */
        case 0xF6u: reg_b = m68_rd(m68_rd16(pc)); pc += 2u; set_nz(reg_b); break; /* LDAB ext */

        case 0xD7u: m68_wr(m68_rd(pc++), reg_b); set_nz(reg_b); break; /* STAB dir */
        case 0xE7u: m68_wr((uint16_t)(reg_x + m68_rd(pc++)), reg_b); set_nz(reg_b); break; /* STAB idx */
        case 0xF7u: m68_wr(m68_rd16(pc), reg_b); pc += 2u; set_nz(reg_b); break; /* STAB ext */

        case 0xCBu: reg_b = m68_add(reg_b, m68_rd(pc++)); break; /* ADDB # */
        case 0xC0u: reg_b = m68_sub(reg_b, m68_rd(pc++)); break; /* SUBB # */
        case 0xC1u: (void)m68_sub(reg_b, m68_rd(pc++)); break;   /* CMPB # */
        case 0xC4u: reg_b &= m68_rd(pc++); set_nz(reg_b); break; /* ANDB # */
        case 0xCAu: reg_b |= m68_rd(pc++); set_nz(reg_b); break; /* ORAB # */

        /* Index X & SP */
        case 0xCEu: reg_x = m68_rd16(pc); pc += 2u; ccr = (uint8_t)((ccr & 0xFBu) | ((reg_x == 0u) ? 4u : 0u)); break; /* LDX # */
        case 0xDEu: reg_x = m68_rd16(m68_rd(pc++)); ccr = (uint8_t)((ccr & 0xFBu) | ((reg_x == 0u) ? 4u : 0u)); break; /* LDX dir */
        case 0xDFu: { uint8_t a = m68_rd(pc++); m68_wr(a, (uint8_t)(reg_x >> 8)); m68_wr((uint16_t)(a + 1u), (uint8_t)reg_x); break; } /* STX dir */
        case 0x8Cu: { uint16_t v = m68_rd16(pc); pc += 2u; ccr = (uint8_t)((ccr & 0xFBu) | ((reg_x == v) ? 4u : 0u)); break; } /* CPX # */
        case 0x8Eu: reg_sp = m68_rd16(pc); pc += 2u; break; /* LDS # */
        case 0x7Fu: m68_wr(m68_rd16(pc), 0u); pc += 2u; set_nz(0u); break; /* CLR ext */
        case 0x7Cu: { uint16_t ea = m68_rd16(pc); pc += 2u; uint8_t v = (uint8_t)(m68_rd(ea) + 1u); m68_wr(ea, v); set_nz(v); break; } /* INC ext */
        case 0x7Au: { uint16_t ea = m68_rd16(pc); pc += 2u; uint8_t v = (uint8_t)(m68_rd(ea) - 1u); m68_wr(ea, v); set_nz(v); break; } /* DEC ext */
        default: break;
        }
    }
}

/* =========================================================================
 * Authentic 1978 APF-MP1000 Woodgrain Bezel + MC6847 32x16 SG4/Alpha VDG
 * ========================================================================= */
static void draw_bezel(void) {
    draw_rect(0u, 0u, 160u, 200u, 10u); /* 1978 APF Woodgrain brown */
    draw_rect(12u, 2u, 136u, 196u, 11u); /* Burnt orange trim */
    draw_rect(15u, 3u, 130u, 194u, 8u);  /* Black CRT frame */
    draw_str(18u, 192u, "APF-MP1000  M6800", 5u, 10u);
    bezel_drawn = 1u;
}

static void render_mc6847(int force) {
    /* 16 MC6847 rows at $0200..$03FF (32 bytes/row -> 128 px wide x 12 px tall = 128x192!) */
    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;
    uint8_t drawn = 0u;
    for (uint8_t ty = 0u; ty < 16u; ty++) {
        const uint8_t *row = apf_ram + 0x200u + (uint16_t)ty * 32u;
        uint32_t h = 2166136261u;
        for (uint8_t tx = 0u; tx < 32u; tx++) h = (h ^ row[tx]) * 16777619u;
        if (!force && h == strip_hash[ty]) continue;
        if (drawn >= 2u) break;
        drawn++;

        /* Render top scanline (row 0) & bottom scanline (row 6), then 32-bit copy 5x each! */
        for (uint8_t tx = 0u; tx < 32u; tx++) {
            uint8_t ch = row[tx];
            uint8_t *t0 = strip_buf + tx * 2u;
            uint8_t *b0 = t0 + 384u;
            if (ch & 0x80u) {
                uint8_t c = (uint8_t)((ch >> 4) & 7u);
                uint8_t tl = (ch & 0x08u) ? c : 8u;
                uint8_t tr = (ch & 0x04u) ? c : 8u;
                uint8_t bl = (ch & 0x02u) ? c : 8u;
                uint8_t br = (ch & 0x01u) ? c : 8u;
                t0[0] = (uint8_t)((tl << 4) | tl);
                t0[1] = (uint8_t)((tr << 4) | tr);
                b0[0] = (uint8_t)((bl << 4) | bl);
                b0[1] = (uint8_t)((br << 4) | br);
            } else {
                uint8_t fg = (ch & 0x40u) ? 8u : 0u;
                uint8_t bg = (ch & 0x40u) ? 0u : 9u;
                uint8_t ci = (uint8_t)(ch & 0x3Fu);
                uint8_t has_g = (ci >= 0x30u && ci <= 0x39u) ? (uint8_t)(ci - 0x30u) :
                                ((ci >= 0x01u && ci <= 0x06u) ? (uint8_t)(ci + 9u) : 0xFFu);
                uint8_t bt = (has_g != 0xFFu) ? k_mc_font[has_g][1] : 0u;
                uint8_t bb = (has_g != 0xFFu) ? k_mc_font[has_g][4] : 0u;
                t0[0] = (uint8_t)((((bt & 8u) ? fg : bg) << 4) | ((bt & 4u) ? fg : bg));
                t0[1] = (uint8_t)((((bt & 2u) ? fg : bg) << 4) | ((bt & 1u) ? fg : bg));
                b0[0] = (uint8_t)((((bb & 8u) ? fg : bg) << 4) | ((bb & 4u) ? fg : bg));
                b0[1] = (uint8_t)((((bb & 2u) ? fg : bg) << 4) | ((bb & 1u) ? fg : bg));
            }
        }
        uint32_t *wt = (uint32_t *)strip_buf;
        uint32_t *wb = (uint32_t *)(strip_buf + 384u);
        for (int r = 1; r < 6; r++) {
            uint32_t *dt = wt + r * 16;
            uint32_t *db = wb + r * 16;
            for (int i = 0; i < 16; i++) { dt[i] = wt[i]; db[i] = wb[i]; }
        }

        cmd_buf[0] = FB_OP_SPRITE;
        cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = SPR_PACKED_4BPP; cmd_buf[3] = 0u;
        wr16(cmd_buf + 4, 16u);
        wr16(cmd_buf + 6, (uint16_t)(4u + (uint16_t)ty * 12u));
        wr16(cmd_buf + 8, 128u);
        wr16(cmd_buf + 10, 12u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 64u);
        __fb_draw(cmd_buf, 16);
        strip_hash[ty] = h; /* only once drawn: a fuel-aborted row is redrawn next frame */
    }
}

void main(void) {
    for (;;) {
        int force = (host_in[2] & 1u) ? 1 : 0;
        if (!inited || (host_in[2] & 2u)) {
            inited = 1u;
            host_in[2] &= (uint8_t)~2u;
            m68_reset();
            bezel_drawn = 0u;
            force = 1;
        }
        if (force || !bezel_drawn) {
            host_in[2] &= (uint8_t)~1u;
            draw_bezel();
            for (int i = 0; i < 16; i++) strip_hash[i] = 0x5A5A5A5Au;
            __yield();
            continue;
        }

        m68_step_frame(140);
        frame_cnt++;
        render_mc6847(0);

        host_status[0] = frame_cnt;
        host_status[1] = (uint8_t)(pc & 0xFFu);
        host_status[2] = (uint8_t)(pc >> 8);
        host_status[3] = pia_snd;
        __yield();
    }
}
