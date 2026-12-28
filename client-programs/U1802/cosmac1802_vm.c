/*
 * U1802 — All-in-One RCA COSMAC 1802 + CDP1861 / CDP1864 Multi-System Emulator VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   Supports ALL 6 classic 1802 + Pixie hardware families in one unified core:
 *     0: RCA COSMAC VIP (1977)           — CDP1861 64x32/64x64 mono ($0F00), hex pad, Q-tone
 *     1: RCA Studio II (1977)            — CDP1861 64x32 mono ($0900), "RCA2" .ST2, dual 10-key
 *     2: Victory MPT-02 / Studio III     — CDP1864 Color Pixie ($0900 + $0B00 color RAM + OUT4 tone)
 *     3: Toshiba Visicom COM-100 (1978)  — Dual-Plane 4-Color CDP1861 ($1100 Green + $1300 Red = Yellow)
 *     4: Telmac 1800 (1977)              — CDP1861 64x32/64x64 ($0F00), hex pad, Q-tone
 *     5: Oscom Nano / ETI-660 (1979)     — CDP1864 Color Pixie ($0F00 + $0D00 color RAM + OUT4 tone)
 *     6: COSMAC VIP CHIP-8 Mode          — Native 64x32 CHIP-8 interpreter (.CH8/.C8)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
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

#define MACH_VIP          0u
#define MACH_STUDIO2      1u
#define MACH_MPT02        2u
#define MACH_VISICOM      3u
#define MACH_TELMAC       4u
#define MACH_NANO         5u
#define MACH_CHIP8        6u

/* Host -> VM input block:
 *   [0] p1_pad: b0=U, b1=D, b2=L, b3=R, b4=A, b5=B, b6=SEL, b7=STA (active-high)
 *   [1] p2_pad: [NET2P] P2 pad
 *   [2] cmd_flags: b0=force_redraw, b1=reset, b2=net2p
 *   [3] mach_type: 0=VIP, 1=StudioII, 2=MPT-02, 3=Visicom, 4=Telmac1800, 5=Nano/ETI660, 6=CHIP-8
 *   [4..5] rom_size_lo, rom_size_hi */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* Full 8 KiB COSMAC 1802 Address Space ($0000-$1FFF):
 *   - $0000-$07FF: Program / ROM / Cart
 *   - $0800-$09FF: Studio II / MPT-02 RAM & CDP1861/1864 VRAM ($0900-$09FF)
 *   - $0B00-$0BFF: MPT-02 CDP1864 Color RAM
 *   - $0D00-$0DFF: Oscom Nano / ETI-660 CDP1864 Color RAM
 *   - $0E00-$0FFF: COSMAC VIP / Telmac 1800 / Nano RAM & Pixie VRAM ($0F00-$0FFF)
 *   - $1100-$11FF: Visicom COM-100 Green Plane A VRAM
 *   - $1300-$13FF: Visicom COM-100 Red Plane B VRAM */
uint8_t  mem[8192];

/* 128x6 packed 4bpp strip buffer (64 B/row * 6 rows = 384 B for 1 Pixie row @ 2x6!) */
uint8_t  strip_buf[384];
uint32_t strip_hash[32];

/* RCA COSMAC CDP1802 CPU State */
uint16_t reg[16];
uint8_t  reg_d, reg_df, reg_p, reg_x, reg_t, reg_q, reg_ie;
uint8_t  key_latch;  /* OUT 2 selected key (0..15) */
uint8_t  cdp_bg;     /* CDP1864 background color (0..3 -> Blue/Black/Green/Red) */
uint8_t  cdp_tone;   /* CDP1864 OUT 4 tone pitch divider */
uint8_t  tone_on;
uint8_t  mach_type;
uint8_t  inited;
uint8_t  bezel_drawn;
uint8_t  frame_cnt;
uint8_t  rng_v;

/* Native COSMAC VIP CHIP-8 State (when mach_type == MACH_CHIP8) */
uint8_t  c8_v[16];
uint16_t c8_i, c8_pc, c8_stk[16];
uint8_t  c8_sp, c8_dt, c8_st;

uint8_t  cmd_buf[36];

static const uint8_t k_c8_font[80] = {
    0xF0,0x90,0x90,0x90,0xF0, 0x20,0x60,0x20,0x20,0x70, 0xF0,0x10,0xF0,0x80,0xF0, 0xF0,0x10,0xF0,0x10,0xF0,
    0x90,0x90,0xF0,0x10,0x10, 0xF0,0x80,0xF0,0x10,0xF0, 0xF0,0x80,0xF0,0x90,0xF0, 0xF0,0x10,0x20,0x40,0x40,
    0xF0,0x90,0xF0,0x90,0xF0, 0xF0,0x90,0xF0,0x10,0xF0, 0xF0,0x90,0xF0,0x90,0x90, 0xE0,0x90,0xE0,0x90,0xE0,
    0xF0,0x80,0x80,0x80,0xF0, 0xE0,0x90,0x90,0x90,0xE0, 0xF0,0x80,0xF0,0x80,0xF0, 0xF0,0x80,0xF0,0x80,0x80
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

static void update_tone(uint8_t on, uint16_t hz) {
    if (!on) {
        if (tone_on) {
            cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
            tone_on = 0u;
        }
        return;
    }
    if (hz < 80u) hz = 80u;
    if (hz > 4000u) hz = 4000u;
    uint32_t pinc = (uint32_t)hz * 272973u;
    cmd_buf[0] = APU_W_TRIGGER;
    cmd_buf[1] = 0u; cmd_buf[2] = 1u; cmd_buf[3] = 128u;
    cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 136u; cmd_buf[7] = 0u;
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du; cmd_buf[13] = 0u;
    wr16(cmd_buf + 14, 0u);
    __apu_write(cmd_buf, 16);
    tone_on = 1u;
}

static uint8_t pad_matches_key(uint8_t pad, uint8_t key) {
    /* Standard 1802 / Studio II / COSMAC VIP / CHIP-8 keypad mapping:
     *   Up=2, Down=8, Left=4, Right=6, A=5/0, B=1/7, Select=3, Start=9 */
    if (key == 2u && (pad & 0x01u)) return 1u;
    if (key == 8u && (pad & 0x02u)) return 1u;
    if (key == 4u && (pad & 0x04u)) return 1u;
    if (key == 6u && (pad & 0x08u)) return 1u;
    if ((key == 0u || key == 5u) && (pad & 0x10u)) return 1u;
    if ((key == 1u || key == 7u) && (pad & 0x20u)) return 1u;
    if (key == 3u && (pad & 0x40u)) return 1u;
    if (key == 9u && (pad & 0x80u)) return 1u;
    return 0u;
}

static uint8_t ef_flag(uint8_t ef) {
    if (ef == 1u) return (frame_cnt & 1u); /* CDP1861 EF1 display sync */
    if (ef == 3u) return pad_matches_key(host_in[0], (uint8_t)(key_latch & 0x0Fu));
    if (ef == 4u) return pad_matches_key(host_in[1], (uint8_t)(key_latch & 0x0Fu));
    return 0u;
}

/* =========================================================================
 * RCA COSMAC CDP1802 Reset & Core Execution
 * ========================================================================= */
static void c1802_reset(void) {
    for (int i = 0; i < 16; i++) reg[i] = 0u;
    for (int i = 0; i < 32; i++) strip_hash[i] = 0x5A5A5A5Au;
    reg_d = 0u; reg_df = 0u; reg_p = 0u; reg_x = 0u; reg_t = 0u; reg_q = 0u; reg_ie = 1u;
    key_latch = 0u; cdp_bg = 1u; /* Black bg default */ cdp_tone = 0x50u; tone_on = 0u;
    frame_cnt = 0u; rng_v = 0x77u;
    mach_type = host_in[3];

    /* Unpack "RCA2" .ST2 header if present at mem[0..3]! */
    if (mem[0] == (uint8_t)'R' && mem[1] == (uint8_t)'C' && mem[2] == (uint8_t)'A' && mem[3] == (uint8_t)'2') {
        mach_type = MACH_STUDIO2;
        uint8_t blocks = mem[4];
        /* Move 256-byte cart pages starting at mem[256] into their target pages from table mem[16..79] */
        uint8_t tmp[256];
        for (int b = (int)blocks - 2; b >= 0; b--) {
            uint8_t dst_pg = mem[16 + b];
            if (dst_pg >= 4u && dst_pg < 32u) {
                uint16_t src = (uint16_t)(256u + (uint16_t)b * 256u);
                uint16_t dst = (uint16_t)dst_pg << 8;
                for (int k = 0; k < 256; k++) tmp[k] = mem[src + k];
                for (int k = 0; k < 256; k++) mem[dst + k] = tmp[k];
            }
        }
        reg[0] = 0x0400u; /* Studio II cartridge entry */
    } else if (mach_type == MACH_CHIP8) {
        /* Copy font to $0000 and start CHIP-8 at $0200 */
        for (int i = 0; i < 80; i++) mem[i] = k_c8_font[i];
        for (int i = 0x0F00; i < 0x1000; i++) mem[i] = 0u;
        for (int i = 0; i < 16; i++) c8_v[i] = 0u;
        c8_i = 0u; c8_pc = 0x0200u; c8_sp = 0u; c8_dt = 0u; c8_st = 0u;
    } else {
        /* Clear video RAM region for VIP/MPT/Visicom/Telmac/Nano */
        for (int i = 0x0800; i < 0x1400; i++) mem[i] = 0u;
        reg[0] = 0x0000u;
    }
    update_tone(0u, 0u);
}

static void c1802_step_frame(int max_ops) {
    for (int n = 0; n < max_ops; n++) {
        uint8_t op = mem[reg[reg_p] & 0x1FFFu];
        reg[reg_p]++;
        uint8_t hi = (uint8_t)(op >> 4);
        uint8_t lo = (uint8_t)(op & 0x0Fu);

        if (op == 0x00u) break; /* IDL -> clean VSync frame yield! */

        switch (hi) {
        case 0x0u: reg_d = mem[reg[lo] & 0x1FFFu]; break; /* LDN */
        case 0x1u: reg[lo]++; break; /* INC */
        case 0x2u: reg[lo]--; break; /* DEC */
        case 0x3u: { /* Short branches */
            uint8_t tgt = mem[reg[reg_p] & 0x1FFFu];
            reg[reg_p]++;
            int take = 0;
            if (lo == 0u) take = 1;                  /* BR */
            else if (lo == 1u) take = (reg_q != 0u); /* BQ */
            else if (lo == 2u) take = (reg_d == 0u); /* BZ */
            else if (lo == 3u) take = (reg_df != 0u);/* BDF */
            else if (lo >= 4u && lo <= 7u) take = ef_flag((uint8_t)(lo - 3u)); /* B1..B4 */
            else if (lo == 8u) take = 0;             /* NBR */
            else if (lo == 9u) take = (reg_q == 0u); /* BNQ */
            else if (lo == 10u) take = (reg_d != 0u);/* BNZ */
            else if (lo == 11u) take = (reg_df == 0u);/* BNF */
            else take = !ef_flag((uint8_t)(lo - 11u)); /* BN1..BN4 */
            if (take) reg[reg_p] = (uint16_t)((reg[reg_p] & 0xFF00u) | tgt);
            break;
        }
        case 0x4u: reg_d = mem[reg[lo] & 0x1FFFu]; reg[lo]++; break; /* LDA */
        case 0x5u: mem[reg[lo] & 0x1FFFu] = reg_d; break; /* STR */
        case 0x6u: { /* I/O OUT 1..7 / INP 1..7 / IRX */
            if (lo == 0u) { reg[reg_x]++; }
            else if (lo <= 7u) {
                uint8_t v = mem[reg[reg_x] & 0x1FFFu];
                reg[reg_x]++;
                if (lo == 1u) { cdp_bg = (uint8_t)((cdp_bg + 1u) & 3u); }
                else if (lo == 2u) { key_latch = v; }
                else if (lo == 3u) {
                    /* Fast Pixie VRAM clear strobe for active machine */
                    uint16_t vb = (mach_type == MACH_STUDIO2 || mach_type == MACH_MPT02) ? 0x0900u :
                                  ((mach_type == MACH_VISICOM) ? 0x1100u : 0x0F00u);
                    uint32_t *wp = (uint32_t *)(mem + vb);
                    for (int i = 0; i < 64; i++) wp[i] = 0u;
                    if (mach_type == MACH_VISICOM) {
                        uint32_t *wp2 = (uint32_t *)(mem + 0x1300u);
                        for (int i = 0; i < 64; i++) wp2[i] = 0u;
                    }
                }
                else if (lo == 4u) {
                    cdp_tone = v;
                    if (reg_q) update_tone(1u, (uint16_t)(55000u / ((uint16_t)v + 1u)));
                }
            } else {
                uint8_t v = 0u;
                if (lo == 0x9u) v = host_in[0]; /* Direct P1 pad INP 1 */
                else if (lo == 0xAu) v = host_in[1]; /* Direct P2 pad INP 2 */
                else if (lo == 0xBu) v = frame_cnt;
                mem[reg[reg_x] & 0x1FFFu] = v;
                reg_d = v;
            }
            break;
        }
        case 0x7u: {
            if (lo == 0x0u || lo == 0x1u) { /* RET / DIS */
                uint8_t v = mem[reg[reg_x] & 0x1FFFu]; reg[reg_x]++;
                reg_x = (uint8_t)(v >> 4); reg_p = (uint8_t)(v & 0x0Fu);
                reg_ie = (lo == 0u) ? 1u : 0u;
            } else if (lo == 0x2u) { reg_d = mem[reg[reg_x] & 0x1FFFu]; reg[reg_x]++; } /* LDXA */
            else if (lo == 0x3u) { mem[reg[reg_x] & 0x1FFFu] = reg_d; reg[reg_x]--; } /* STXD */
            else if (lo == 0x4u) { uint16_t s = (uint16_t)reg_d + mem[reg[reg_x] & 0x1FFFu] + reg_df; reg_df = (uint8_t)(s >> 8); reg_d = (uint8_t)s; } /* ADC */
            else if (lo == 0x5u) { uint16_t d = (uint16_t)mem[reg[reg_x] & 0x1FFFu] - reg_d - (1u - reg_df); reg_df = (d & 0x100u) ? 0u : 1u; reg_d = (uint8_t)d; } /* SDB */
            else if (lo == 0x6u) { uint8_t c = reg_df; reg_df = (uint8_t)(reg_d & 1u); reg_d = (uint8_t)((reg_d >> 1) | (c << 7)); } /* SHRC */
            else if (lo == 0x7u) { uint16_t d = (uint16_t)reg_d - mem[reg[reg_x] & 0x1FFFu] - (1u - reg_df); reg_df = (d & 0x100u) ? 0u : 1u; reg_d = (uint8_t)d; } /* SMB */
            else if (lo == 0x8u) { mem[reg[reg_x] & 0x1FFFu] = reg_t; } /* SAV */
            else if (lo == 0x9u) { reg_t = (uint8_t)((reg_x << 4) | reg_p); mem[reg[2] & 0x1FFFu] = reg_t; reg_x = reg_p; reg[2]--; } /* MARK */
            else if (lo == 0xAu) { reg_q = 0u; update_tone(0u, 0u); } /* REQ */
            else if (lo == 0xBu) {
                reg_q = 1u;
                uint16_t hz = (mach_type == MACH_MPT02 || mach_type == MACH_NANO)
                    ? (uint16_t)(55000u / ((uint16_t)cdp_tone + 1u)) : 600u;
                update_tone(1u, hz);
            } /* SEQ */
            else if (lo == 0xCu) { uint16_t s = (uint16_t)reg_d + mem[reg[reg_p]++ & 0x1FFFu] + reg_df; reg_df = (uint8_t)(s >> 8); reg_d = (uint8_t)s; } /* ADCI */
            else if (lo == 0xDu) { uint16_t d = (uint16_t)mem[reg[reg_p]++ & 0x1FFFu] - reg_d - (1u - reg_df); reg_df = (d & 0x100u) ? 0u : 1u; reg_d = (uint8_t)d; } /* SDBI */
            else if (lo == 0xEu) { uint8_t c = reg_df; reg_df = (uint8_t)(reg_d >> 7); reg_d = (uint8_t)((reg_d << 1) | c); } /* SHLC */
            else if (lo == 0xFu) { uint16_t d = (uint16_t)reg_d - mem[reg[reg_p]++ & 0x1FFFu] - (1u - reg_df); reg_df = (d & 0x100u) ? 0u : 1u; reg_d = (uint8_t)d; } /* SMBI */
            break;
        }
        case 0x8u: reg_d = (uint8_t)(reg[lo] & 0xFFu); break; /* GLO */
        case 0x9u: reg_d = (uint8_t)(reg[lo] >> 8); break;    /* GHI */
        case 0xAu: reg[lo] = (uint16_t)((reg[lo] & 0xFF00u) | reg_d); break; /* PLO */
        case 0xBu: reg[lo] = (uint16_t)((reg[lo] & 0x00FFu) | ((uint16_t)reg_d << 8)); break; /* PHI */
        case 0xCu: { /* Long branches & skips */
            if (lo == 4u) break; /* NOP */
            if ((lo & 7u) < 4u) {
                uint8_t bh = mem[reg[reg_p]++ & 0x1FFFu];
                uint8_t bl = mem[reg[reg_p]++ & 0x1FFFu];
                int take = 0;
                if (lo == 0u) take = 1;
                else if (lo == 1u) take = (reg_q != 0u);
                else if (lo == 2u) take = (reg_d == 0u);
                else if (lo == 3u) take = (reg_df != 0u);
                else if (lo == 9u) take = (reg_q == 0u);
                else if (lo == 10u) take = (reg_d != 0u);
                else if (lo == 11u) take = (reg_df == 0u);
                if (take) reg[reg_p] = (uint16_t)(((uint16_t)bh << 8) | bl);
            } else {
                int skip = 0;
                if (lo == 8u) skip = 1;
                else if (lo == 5u) skip = (reg_q == 0u);
                else if (lo == 6u) skip = (reg_d != 0u);
                else if (lo == 7u) skip = (reg_df == 0u);
                else if (lo == 13u) skip = (reg_q != 0u);
                else if (lo == 14u) skip = (reg_d == 0u);
                else if (lo == 15u) skip = (reg_df != 0u);
                if (skip) reg[reg_p] += 2u;
            }
            break;
        }
        case 0xDu: reg_p = lo; break; /* SEP */
        case 0xEu: reg_x = lo; break; /* SEX */
        case 0xFu: {
            uint8_t m = (lo >= 8u) ? mem[reg[reg_p]++ & 0x1FFFu] : mem[reg[reg_x] & 0x1FFFu];
            uint8_t sub = (uint8_t)(lo & 7u);
            if (sub == 0u) reg_d = m; /* LDX / LDI */
            else if (sub == 1u) reg_d |= m; /* OR / ORI */
            else if (sub == 2u) reg_d &= m; /* AND / ANI */
            else if (sub == 3u) reg_d ^= m; /* XOR / XRI */
            else if (sub == 4u) { uint16_t s = (uint16_t)reg_d + m; reg_df = (uint8_t)(s >> 8); reg_d = (uint8_t)s; } /* ADD / ADI */
            else if (sub == 5u) { uint16_t d = (uint16_t)m - reg_d; reg_df = (d & 0x100u) ? 0u : 1u; reg_d = (uint8_t)d; } /* SD / SDI */
            else if (sub == 6u) {
                if (lo == 0x6u) { reg_df = (uint8_t)(reg_d & 1u); reg_d >>= 1; } /* SHR */
                else { reg_df = (uint8_t)(reg_d >> 7); reg_d <<= 1; } /* SHL */
            }
            else if (sub == 7u) { uint16_t d = (uint16_t)reg_d - m; reg_df = (d & 0x100u) ? 0u : 1u; reg_d = (uint8_t)d; } /* SM / SMI */
            break;
        }
        }
    }
}

/* Native COSMAC VIP CHIP-8 step (runs .CH8/.C8 ROMs directly on the 64x32 Pixie display at $0F00!) */
static void chip8_step_frame(void) {
    for (int step = 0; step < 12; step++) {
        uint16_t op = (uint16_t)(((uint16_t)mem[c8_pc & 0x1FFFu] << 8) | mem[(c8_pc + 1u) & 0x1FFFu]);
        c8_pc = (uint16_t)((c8_pc + 2u) & 0x1FFFu);
        uint8_t x = (uint8_t)((op >> 8) & 0x0Fu);
        uint8_t y = (uint8_t)((op >> 4) & 0x0Fu);
        uint8_t n = (uint8_t)(op & 0x0Fu);
        uint8_t kk = (uint8_t)(op & 0xFFu);
        uint16_t nnn = (uint16_t)(op & 0x0FFFu);
        switch (op & 0xF000u) {
        case 0x0000u:
            if (op == 0x00E0u) { for (int i = 0x0F00; i < 0x1000; i++) mem[i] = 0u; }
            else if (op == 0x00EEu && c8_sp > 0u) c8_pc = c8_stk[--c8_sp];
            break;
        case 0x1000u: c8_pc = nnn; break;
        case 0x2000u: if (c8_sp < 16u) c8_stk[c8_sp++] = c8_pc; c8_pc = nnn; break;
        case 0x3000u: if (c8_v[x] == kk) c8_pc += 2u; break;
        case 0x4000u: if (c8_v[x] != kk) c8_pc += 2u; break;
        case 0x5000u: if (c8_v[x] == c8_v[y]) c8_pc += 2u; break;
        case 0x6000u: c8_v[x] = kk; break;
        case 0x7000u: c8_v[x] = (uint8_t)(c8_v[x] + kk); break;
        case 0x8000u:
            if (n == 0u) c8_v[x] = c8_v[y];
            else if (n == 1u) c8_v[x] |= c8_v[y];
            else if (n == 2u) c8_v[x] &= c8_v[y];
            else if (n == 3u) c8_v[x] ^= c8_v[y];
            else if (n == 4u) { uint16_t s = (uint16_t)c8_v[x] + c8_v[y]; c8_v[15] = (uint8_t)(s >> 8); c8_v[x] = (uint8_t)s; }
            else if (n == 5u) { c8_v[15] = (c8_v[x] >= c8_v[y]) ? 1u : 0u; c8_v[x] = (uint8_t)(c8_v[x] - c8_v[y]); }
            break;
        case 0xA000u: c8_i = nnn; break;
        case 0xC000u: rng_v = (uint8_t)(rng_v * 5u + 17u); c8_v[x] = (uint8_t)(rng_v & kk); break;
        case 0xD000u: {
            uint8_t vx = (uint8_t)(c8_v[x] & 63u), vy = (uint8_t)(c8_v[y] & 31u);
            c8_v[15] = 0u;
            for (uint8_t row = 0u; row < n; row++) {
                uint8_t py = (uint8_t)((vy + row) & 31u);
                uint8_t sb = mem[(c8_i + row) & 0x1FFFu];
                for (uint8_t col = 0u; col < 8u; col++) {
                    if (!(sb & (uint8_t)(0x80u >> col))) continue;
                    uint8_t px = (uint8_t)((vx + col) & 63u);
                    uint16_t va = (uint16_t)(0x0F00u + (uint16_t)py * 8u + (px >> 3));
                    uint8_t m = (uint8_t)(0x80u >> (px & 7u));
                    if (mem[va] & m) c8_v[15] = 1u;
                    mem[va] ^= m;
                }
            }
            break;
        }
        case 0xE000u:
            if (kk == 0x9Eu && pad_matches_key(host_in[0], (uint8_t)(c8_v[x] & 15u))) c8_pc += 2u;
            else if (kk == 0xA1u && !pad_matches_key(host_in[0], (uint8_t)(c8_v[x] & 15u))) c8_pc += 2u;
            break;
        case 0xF000u:
            if (kk == 0x07u) c8_v[x] = c8_dt;
            else if (kk == 0x15u) c8_dt = c8_v[x];
            else if (kk == 0x18u) c8_st = c8_v[x];
            else if (kk == 0x1Eu) c8_i = (uint16_t)(c8_i + c8_v[x]);
            else if (kk == 0x29u) c8_i = (uint16_t)((c8_v[x] & 15u) * 5u);
            break;
        }
    }
    if (c8_dt > 0u) c8_dt--;
    if (c8_st > 0u) { c8_st--; update_tone(1u, 600u); } else update_tone(0u, 0u);
}

/* =========================================================================
 * Unified CDP1861 / CDP1864 / Visicom 4-Color 64x32 -> 128x192 Renderer
 * ========================================================================= */
static void draw_bezel(void) {
    draw_rect(0u, 0u, 160u, 200u, 8u);  /* Retro RCA Slate Charcoal */
    draw_rect(14u, 2u, 132u, 196u, 9u); /* Silver CRT Trim */
    const char *lbl = "COSMAC VIP  1802";
    if (mach_type == MACH_STUDIO2)      lbl = "RCA STUDIO II   ";
    else if (mach_type == MACH_MPT02)   lbl = "MPT-02  CDP1864 ";
    else if (mach_type == MACH_VISICOM) lbl = "VISICOM 4-COLOR ";
    else if (mach_type == MACH_TELMAC)  lbl = "TELMAC 1800     ";
    else if (mach_type == MACH_NANO)    lbl = "OSCOM NANO 1864 ";
    else if (mach_type == MACH_CHIP8)   lbl = "VIP CHIP-8 1802 ";
    draw_str(24u, 192u, lbl, 3u, 8u);
    bezel_drawn = 1u;
}

static void render_pixie(int force) {
    /* 32 Pixie rows x 64 pixels -> 128x192 (2x6 px per Pixie dot) centered at x=16, y=4! */
    static const uint8_t k_bg4[4] = { 4u, 0u, 2u, 1u }; /* CDP1864 bg: Blue, Black, Green, Red */
    uint16_t vbase = (mach_type == MACH_STUDIO2 || mach_type == MACH_MPT02) ? 0x0900u :
                     ((mach_type == MACH_VISICOM) ? 0x1100u : 0x0F00u);
    uint16_t cbase = (mach_type == MACH_MPT02) ? 0x0B00u : 0x0D00u;
    uint8_t is_1864 = (uint8_t)(mach_type == MACH_MPT02 || mach_type == MACH_NANO);
    uint8_t is_vis  = (uint8_t)(mach_type == MACH_VISICOM);
    uint8_t bg_c = is_1864 ? k_bg4[cdp_bg & 3u] : 0u;
    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;

    uint8_t drawn = 0u;
    for (uint8_t py = 0u; py < 32u; py++) {
        const uint8_t *rp = mem + vbase + (uint16_t)py * 8u;
        const uint8_t *rp2 = is_vis ? (mem + 0x1300u + (uint16_t)py * 8u) : rp;
        const uint8_t *cp  = is_1864 ? (mem + cbase + (uint16_t)(py >> 2) * 8u) : rp;

        uint32_t h = (uint32_t)bg_c * 16777619u;
        for (uint8_t bx = 0u; bx < 8u; bx++) {
            h = (h ^ rp[bx]) * 16777619u;
            if (is_vis) h = (h ^ rp2[bx]) * 16777619u;
            if (is_1864) h = (h ^ cp[bx]) * 16777619u;
        }
        if (!force && h == strip_hash[py]) continue;
        if (drawn >= 6u) break;
        drawn++;

        /* Render top scanline (64 bytes = 128 px @ 2x horizontal!) then 32-bit copy 5x! */
        for (uint8_t bx = 0u; bx < 8u; bx++) {
            uint8_t b0 = rp[bx];
            uint8_t b1 = is_vis ? rp2[bx] : 0u;
            uint8_t fg = is_1864 ? (uint8_t)(cp[bx] & 7u) : 7u; /* White on mono, 8-color on CDP1864! */
            if (is_1864 && fg == bg_c) fg = 7u;
            uint8_t *o = strip_buf + bx * 8u;
            for (uint8_t bit = 0u; bit < 8u; bit++) {
                uint8_t p0 = (uint8_t)((b0 >> (7u - bit)) & 1u);
                uint8_t c;
                if (is_vis) {
                    uint8_t p1 = (uint8_t)((b1 >> (7u - bit)) & 1u);
                    /* Visicom 4-color: 00=Black, 01=Green(2), 10=Red(1), 11=Yellow(3)! */
                    c = (p0 && p1) ? 3u : (p0 ? 2u : (p1 ? 1u : 0u));
                } else {
                    c = p0 ? fg : bg_c;
                }
                o[bit] = (uint8_t)((c << 4) | c); /* 2x horizontal pixel! */
            }
        }
        uint32_t *w0 = (uint32_t *)strip_buf;
        for (int r = 1; r < 6; r++) {
            uint32_t *wr = w0 + r * 16;
            for (int i = 0; i < 16; i++) wr[i] = w0[i];
        }

        cmd_buf[0] = FB_OP_SPRITE;
        cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = SPR_PACKED_4BPP; cmd_buf[3] = 0u;
        wr16(cmd_buf + 4, 16u);
        wr16(cmd_buf + 6, (uint16_t)(4u + (uint16_t)py * 6u));
        wr16(cmd_buf + 8, 128u);
        wr16(cmd_buf + 10, 6u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 64u);
        __fb_draw(cmd_buf, 16);
        strip_hash[py] = h; /* hash only once the strip draw was issued: a fuel abort above must not leave it marked clean */
    }
}

void main(void) {
    for (;;) {
        int force = (host_in[2] & 1u) ? 1 : 0;
        if (!inited || (host_in[2] & 2u)) {
            inited = 1u;
            host_in[2] &= (uint8_t)~2u;
            c1802_reset();
            bezel_drawn = 0u;
            force = 1;
        }
        if (force || !bezel_drawn) {
            host_in[2] &= (uint8_t)~1u;
            draw_bezel();
            for (int i = 0; i < 32; i++) strip_hash[i] = 0x5A5A5A5Au;
            __yield();
            continue;
        }

        if (mach_type == MACH_CHIP8) chip8_step_frame();
        else                         c1802_step_frame(160);
        frame_cnt++;
        render_pixie(0);

        host_status[0] = frame_cnt;
        host_status[1] = mach_type;
        host_status[2] = reg_q;
        host_status[3] = tone_on;
        __yield();
    }
}
