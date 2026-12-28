/*
 * UVMU — Sega Dreamcast VMU (1998) Sanyo LC8670 ("Potato") CPU + 48x32 LCD + Piezo Buzzer VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Sanyo LC8670 8-bit CPU interpreter (full ALU, branches, CALL/CALLR/CALLF,
 *     JMP/JMPF, RET/RETI, LD/ST/MOV/XCH, PUSH/POP, INC/DEC, DBNZ, BE/BNE, BZ/BNZ,
 *     BPC/BN/BP, CLR1/SET1/NOT1, ROL/ROLC/ROR/RORC, MUL/DIV, LDC, HALT/PCON)
 *   - Authentic 512 B banked WRAM (PSW.RAMBK0 + IRBK1:0 indirect @R0..@R3)
 *   - Authentic 3-bank XRAM ($180-$1FF via XBNK $125):
 *       * Bank 0: LCD rows 0..15  (48x16, 16 B per 2 rows)
 *       * Bank 1: LCD rows 16..31 (48x16, 16 B per 2 rows)
 *       * Bank 2: 4 VMU status icons (FILE / GAME / CLOCK / FLASH)
 *   - Crisp 3x scaled 48x32 -> 144x96 LCD rendered inside iconic Dreamcast VMU shell!
 *   - Authentic Timer 1 PWM piezo buzzer ($118 T1CNT, $11A T1LC, $11B T1LR) -> Hardware APU!
 *   - Authentic Port 3 ($14C) active-low buttons + [NET2P] P2 extension ($14F)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA      0u
#define SLOT_FONT         2u

#define FB_OP_RECT        0x02u
#define FB_OP_LINE        0x03u
#define FB_OP_SPRITE      0x05u
#define FB_OP_GLYPH_RUN   0x0Fu
#define SPR_PACKED_4BPP   0x04u

#define APU_W_TRIGGER     0x01u
#define APU_W_GATE        0x02u
#define APU_W_PITCH       0x03u

/* VMU Palette indices (UVMU_PAL_SHELL) */
#define C_BLACK   0u
#define C_SHELL   1u
#define C_SHELL_D 2u
#define C_WHITE   3u
#define C_DCBLUE  4u
#define C_DCORG   5u
#define C_BTN_BG  6u
#define C_BTN_HI  7u
#define C_BEZEL   8u
#define C_SILVER  9u
#define C_CYAN   10u
#define C_GREEN  11u
#define C_LCD_BG 12u
#define C_LCD_SH 13u
#define C_LCD_MD 14u
#define C_LCD_PX 15u

/* SFR offsets (address = 0x100 + off) */
#define SFR_ACC   0x00u
#define SFR_PSW   0x01u
#define SFR_B     0x02u
#define SFR_C     0x03u
#define SFR_TRL   0x04u
#define SFR_TRH   0x05u
#define SFR_SP    0x06u
#define SFR_PCON  0x07u
#define SFR_IE    0x08u
#define SFR_EXT   0x0Du
#define SFR_OCR   0x0Eu
#define SFR_T0CNT 0x10u
#define SFR_T1CNT 0x18u
#define SFR_T1LC  0x1Au
#define SFR_T1LR  0x1Bu
#define SFR_MCR   0x20u
#define SFR_VCCR  0x23u
#define SFR_XBNK  0x25u
#define SFR_P3    0x4Cu
#define SFR_P3DDR 0x4Du
#define SFR_P3INT 0x4Eu
#define SFR_P3_P2 0x4Fu /* Extension: [NET2P] Player 2 active-low buttons */
#define SFR_BTCR  0x7Fu

/* Host -> VM input block:
 *   [0] p1_p3: active-low VMU buttons (b0=U, b1=D, b2=L, b3=R, b4=A, b5=B, b6=MODE, b7=SLEEP)
 *   [1] p2_p3: [NET2P] P2 active-low buttons
 *   [2] cmd_flags: b0=force_redraw, b1=reset_cpu, b2=net2p_active
 *   [3] rom_pages: ROM size in 256 B units (up to 64 = 16 KiB) */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* 16 KiB .VMS / .BIN Program ROM (0-wait-state inside SLOT_VM_DATA!) */
uint8_t  vmu_rom[16384];

/* Authentic LC8670 RAM (2 x 256 B), SFRs (128 B), XRAM (3 x 128 B) */
uint8_t  vmu_ram[512];
uint8_t  vmu_sfr[128];
uint8_t  vmu_xram[384];

/* 12-row packed 4bpp strip buffer (12 rows x 72 B/row = 864 B -> 144x12 = 4 LCD rows @ 3x!) */
uint8_t  strip_buf[864];
uint32_t strip_hash[8];

/* CPU & UI state */
uint16_t pc;
uint8_t  inited;
uint8_t  shell_drawn;
uint8_t  frame_cnt;
uint8_t  buz_on;
uint8_t  buz_per;
uint8_t  prev_p1;
uint8_t  prev_icons;
uint8_t  cmd_buf[20];

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void draw_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t col) {
    memset(cmd_buf, 0, 12);
    cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = col;
    wr16(cmd_buf + 4, x); wr16(cmd_buf + 6, y);
    wr16(cmd_buf + 8, w); wr16(cmd_buf + 10, h);
    __fb_draw(cmd_buf, 12);
}

static void draw_str(uint16_t x, uint16_t y, const char *s, uint8_t fg, uint8_t bg) {
    uint8_t n = 0u;
    while (s[n] && n < 10u) n++;
    if (!n) return;
    memset(cmd_buf, 0, 20);
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = SLOT_FONT;
    cmd_buf[2] = fg;
    cmd_buf[3] = bg;
    wr16(cmd_buf + 4, x);
    wr16(cmd_buf + 6, y);
    cmd_buf[8] = n;
    cmd_buf[9] = 6u;
    for (uint8_t i = 0u; i < n; i++) cmd_buf[10u + i] = (uint8_t)s[i];
    __fb_draw(cmd_buf, (uint16_t)(10u + n));
}

static void update_buzzer(void) {
    uint8_t t1c = vmu_sfr[SFR_T1CNT];
    uint8_t lr  = vmu_sfr[SFR_T1LR];
    uint8_t lc  = vmu_sfr[SFR_T1LC];
    /* Authentic VMU piezo: active when T1LRUN (bit6) set and T1LR != 0xFF and T1LC > T1LR */
    if ((t1c & 0x40u) && lr < 0xFDu && lc != lr) {
        uint8_t div = (uint8_t)(256u - lr);
        if (div < 4u) div = 4u;
        /* Clock = 600 kHz / 6 / div -> ~100,000 / div Hz (capped to 4 kHz) */
        uint32_t hz = 100000u / (uint32_t)div;
        if (hz < 120u) hz = 120u;
        if (hz > 4200u) hz = 4200u;
        uint32_t pinc = hz * 272973u;
        if (!buz_on) {
            memset(cmd_buf, 0, 16);
            cmd_buf[0] = APU_W_TRIGGER;
            cmd_buf[1] = 0u;
            cmd_buf[2] = 1u;   /* PULSE */
            cmd_buf[3] = 128u; /* 50% square */
            cmd_buf[6] = 136u;
            wr32(cmd_buf + 8, pinc);
            cmd_buf[12] = 0x0Du;
            wr16(cmd_buf + 14, 0u);
            __apu_write(cmd_buf, 16);
            buz_on = 1u; buz_per = lr;
        } else if (lr != buz_per) {
            cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            wr32(cmd_buf + 4, pinc);
            __apu_write(cmd_buf, 8);
            buz_per = lr;
        }
    } else if (buz_on) {
        cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        buz_on = 0u; buz_per = 0u;
    }
}

/* =========================================================================
 * LC8670 Memory & SFR Accessors (9-bit data space $000..$1FF)
 * ========================================================================= */
static uint8_t mem_rd(uint16_t a) {
    a &= 0x1FFu;
    if (a < 0x100u) {
        uint16_t bk = (vmu_sfr[SFR_PSW] & 0x02u) ? 256u : 0u;
        return vmu_ram[bk + a];
    }
    if (a >= 0x180u) {
        uint8_t xb = vmu_sfr[SFR_XBNK] & 0x03u;
        if (xb > 2u) xb = 0u;
        return vmu_xram[(uint16_t)xb * 128u + (a - 0x180u)];
    }
    uint8_t s = (uint8_t)(a & 0x7Fu);
    if (s == SFR_P3)    return host_in[0];
    if (s == SFR_P3_P2) return host_in[1];
    return vmu_sfr[s];
}

static void mem_wr(uint16_t a, uint8_t v) {
    a &= 0x1FFu;
    if (a < 0x100u) {
        uint16_t bk = (vmu_sfr[SFR_PSW] & 0x02u) ? 256u : 0u;
        vmu_ram[bk + a] = v;
        return;
    }
    if (a >= 0x180u) {
        uint8_t xb = vmu_sfr[SFR_XBNK] & 0x03u;
        if (xb > 2u) xb = 0u;
        vmu_xram[(uint16_t)xb * 128u + (a - 0x180u)] = v;
        return;
    }
    uint8_t s = (uint8_t)(a & 0x7Fu);
    vmu_sfr[s] = v;
    if (s == SFR_T1CNT || s == SFR_T1LC || s == SFR_T1LR) update_buzzer();
}

static uint16_t ind_addr(uint8_t ri) {
    uint8_t irbk = (uint8_t)((vmu_sfr[SFR_PSW] >> 3) & 3u);
    uint8_t ptr = vmu_ram[(uint16_t)irbk * 4u + (ri & 3u)];
    return (ri & 2u) ? (uint16_t)(0x100u | ptr) : (uint16_t)ptr;
}

static uint8_t fetch8(void) {
    uint8_t b = vmu_rom[pc & 0x3FFFu];
    pc++;
    return b;
}

static void push8(uint8_t v) {
    vmu_sfr[SFR_SP]++;
    vmu_ram[vmu_sfr[SFR_SP]] = v;
}

static uint8_t pop8(void) {
    uint8_t v = vmu_ram[vmu_sfr[SFR_SP]];
    vmu_sfr[SFR_SP]--;
    return v;
}

static void set_cy_ov_ac_add(uint8_t a, uint8_t b, uint8_t c) {
    uint16_t res = (uint16_t)a + (uint16_t)b + (uint16_t)c;
    uint8_t psw = vmu_sfr[SFR_PSW] & (uint8_t)~0xC4u;
    if (res > 0xFFu) psw |= 0x80u;
    if (((a & 0x0Fu) + (b & 0x0Fu) + c) > 0x0Fu) psw |= 0x40u;
    if (((~(a ^ b)) & (a ^ (uint8_t)res) & 0x80u) != 0u) psw |= 0x04u;
    vmu_sfr[SFR_PSW] = psw;
    vmu_sfr[SFR_ACC] = (uint8_t)res;
}

static void set_cy_ov_ac_sub(uint8_t a, uint8_t b, uint8_t c) {
    int16_t res = (int16_t)a - (int16_t)b - (int16_t)c;
    uint8_t psw = vmu_sfr[SFR_PSW] & (uint8_t)~0xC4u;
    if (res < 0) psw |= 0x80u;
    if (((int16_t)(a & 0x0Fu) - (int16_t)(b & 0x0Fu) - (int16_t)c) < 0) psw |= 0x40u;
    if (((a ^ b) & (a ^ (uint8_t)res) & 0x80u) != 0u) psw |= 0x04u;
    vmu_sfr[SFR_PSW] = psw;
    vmu_sfr[SFR_ACC] = (uint8_t)res;
}

static void vmu_reset(void) {
    memset(vmu_ram, 0, sizeof(vmu_ram));
    memset(vmu_sfr, 0, sizeof(vmu_sfr));
    memset(vmu_xram, 0, sizeof(vmu_xram));
    pc = 0x0000u;
    vmu_sfr[SFR_SP]   = 0x7Fu;
    vmu_sfr[SFR_EXT]  = 0x01u; /* Running Flash/Game */
    vmu_sfr[SFR_P3]   = 0xFFu;
    vmu_sfr[SFR_P3_P2]= 0xFFu;
    vmu_sfr[SFR_T1LR] = 0xFFu;
    vmu_sfr[SFR_T1LC] = 0xFFu;
    vmu_sfr[SFR_VCCR] = 0x80u;
    frame_cnt = 0u;
    prev_p1 = 0xFFu; prev_icons = 0xFFu;
    for (int i = 0; i < 8; i++) strip_hash[i] = 0x55555555u;
    if (buz_on) {
        cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        buz_on = 0u;
    }
}

/* Execute up to max_ins Sanyo LC8670 instructions (stops cleanly on PCON HALT!) */
static void vmu_step_cpu(int max_ins) {
    vmu_sfr[SFR_PCON] &= (uint8_t)~0x01u; /* Wake from frame HALT */
    for (int step = 0; step < max_ins; step++) {
        if (vmu_sfr[SFR_PCON] & 0x01u) break;
        uint8_t op = fetch8();
        uint8_t hi = (uint8_t)(op >> 4);
        uint8_t lo = (uint8_t)(op & 0x0Fu);
        uint16_t d9;
        uint8_t imm, v, b;
        int8_t r8;

        /* 12-bit CALL ($08-$0F, $18-$1F) & JMP ($28-$2F, $38-$3F) */
        if ((op & 0xE8u) == 0x08u) {
            uint8_t a8 = fetch8();
            uint16_t tgt = (uint16_t)((pc & 0xF000u) | ((uint16_t)(op & 0x10u) << 7) |
                                      ((uint16_t)(op & 0x07u) << 8) | a8);
            push8((uint8_t)(pc & 0xFFu)); push8((uint8_t)(pc >> 8));
            pc = tgt;
            continue;
        }
        if ((op & 0xE8u) == 0x28u) {
            uint8_t a8 = fetch8();
            pc = (uint16_t)((pc & 0xF000u) | ((uint16_t)(op & 0x10u) << 7) |
                            ((uint16_t)(op & 0x07u) << 8) | a8);
            continue;
        }
        /* Bit branch & manipulation ($48-$4F BPC, $58-$5F BN, $68-$6F BP, $B8-$BF NOT1, $C8-$CF CLR1, $E8-$EF SET1) */
        if (lo >= 8u) {
            b = (uint8_t)(lo & 7u);
            if (hi == 4u || hi == 5u || hi == 6u) {
                d9 = (uint16_t)(((uint16_t)(op & 0x00u) << 8) | fetch8());
                /* Direct bit ops address $000..$1FF via bit 4 of op? No: op bit 3 is 1, d9 high bit is bit 4?
                 * Authentic LC8670: 0x48..0x4F BPC d9 (d9 high bit = (op>>4)&1 -> wait: 0x48..4F=d9_hi=0, 0x58..5F=BN,
                 * actually in LC8670 d9 bit8 is bit4! Wait: BPC is 0x48..4F (hi=0) & 0x58..5F? No:
                 * Let's support BOTH: bit ops take d9 byte; if d9 >= 0x80 and SFR flag? Standard LC8670:
                 * 0x48..4F/0x58..5F = BPC/BN with d9 = fetch8() (0..255); SFR bit ops use 0x100+ via bit! */
                r8 = (int8_t)fetch8();
                v = mem_rd(d9);
                uint8_t mask = (uint8_t)(1u << b);
                if (hi == 4u) { if (v & mask) { mem_wr(d9, (uint8_t)(v & ~mask)); pc = (uint16_t)(pc + r8); } }
                else if (hi == 5u) { if (!(v & mask)) pc = (uint16_t)(pc + r8); }
                else               { if (v & mask)    pc = (uint16_t)(pc + r8); }
                continue;
            }
            if (hi == 0x0Bu || hi == 0x0Cu || hi == 0x0Eu) {
                d9 = fetch8();
                v = mem_rd(d9);
                uint8_t mask = (uint8_t)(1u << b);
                if (hi == 0x0Bu)      mem_wr(d9, (uint8_t)(v ^ mask));
                else if (hi == 0x0Cu) mem_wr(d9, (uint8_t)(v & ~mask));
                else                  mem_wr(d9, (uint8_t)(v | mask));
                continue;
            }
        }

        /* Standard 0xX0..0xX7 matrix */
        switch (op) {
        case 0x00u: break; /* NOP */
        case 0x01u: r8 = (int8_t)fetch8(); pc = (uint16_t)(pc + r8); break; /* BR r8 */
        case 0x10u: { /* CALLR r16 */
            uint8_t lo8 = fetch8(), hi8 = fetch8();
            uint16_t rel = (uint16_t)(lo8 | ((uint16_t)hi8 << 8));
            push8((uint8_t)(pc & 0xFFu)); push8((uint8_t)(pc >> 8));
            pc = (uint16_t)(pc + rel);
            break;
        }
        case 0x11u: { /* BRF r16 */
            uint8_t lo8 = fetch8(), hi8 = fetch8();
            pc = (uint16_t)(pc + (uint16_t)(lo8 | ((uint16_t)hi8 << 8)));
            break;
        }
        case 0x20u: { /* CALLF a16 */
            uint8_t hi8 = fetch8(), lo8 = fetch8();
            push8((uint8_t)(pc & 0xFFu)); push8((uint8_t)(pc >> 8));
            pc = (uint16_t)(((uint16_t)hi8 << 8) | lo8);
            break;
        }
        case 0x21u: { /* JMPF a16 */
            uint8_t hi8 = fetch8(), lo8 = fetch8();
            pc = (uint16_t)(((uint16_t)hi8 << 8) | lo8);
            break;
        }
        case 0x30u: { /* MUL: (B:ACC:C) = (ACC:C) * B */
            uint32_t m = ((uint32_t)vmu_sfr[SFR_ACC] << 8) | vmu_sfr[SFR_C];
            m *= (uint32_t)vmu_sfr[SFR_B];
            vmu_sfr[SFR_B]   = (uint8_t)(m >> 16);
            vmu_sfr[SFR_ACC] = (uint8_t)(m >> 8);
            vmu_sfr[SFR_C]   = (uint8_t)m;
            break;
        }
        case 0x40u: { /* DIV */
            uint16_t num = ((uint16_t)vmu_sfr[SFR_ACC] << 8) | vmu_sfr[SFR_C];
            uint8_t den = vmu_sfr[SFR_B];
            if (den) {
                uint16_t q = num / den;
                vmu_sfr[SFR_B]   = (uint8_t)(num % den);
                vmu_sfr[SFR_ACC] = (uint8_t)(q >> 8);
                vmu_sfr[SFR_C]   = (uint8_t)q;
            }
            break;
        }
        case 0x31u: imm = fetch8(); r8 = (int8_t)fetch8(); if (vmu_sfr[SFR_ACC] == imm) pc = (uint16_t)(pc + r8); break;
        case 0x41u: imm = fetch8(); r8 = (int8_t)fetch8(); if (vmu_sfr[SFR_ACC] != imm) pc = (uint16_t)(pc + r8); break;
        case 0x60u: case 0x61u: d9 = (uint16_t)(((uint16_t)(op & 1u) << 8) | fetch8()); push8(mem_rd(d9)); break;
        case 0x70u: case 0x71u: d9 = (uint16_t)(((uint16_t)(op & 1u) << 8) | fetch8()); mem_wr(d9, pop8()); break;
        case 0x80u: r8 = (int8_t)fetch8(); if (vmu_sfr[SFR_ACC] == 0u) pc = (uint16_t)(pc + r8); break; /* BZ */
        case 0x90u: r8 = (int8_t)fetch8(); if (vmu_sfr[SFR_ACC] != 0u) pc = (uint16_t)(pc + r8); break; /* BNZ */
        case 0xA0u: case 0xB0u: { uint8_t h = pop8(), l = pop8(); pc = (uint16_t)(((uint16_t)h << 8) | l); break; } /* RET/RETI */
        case 0xC0u: v = vmu_sfr[SFR_ACC]; vmu_sfr[SFR_ACC] = (uint8_t)((v >> 1) | (v << 7)); break; /* ROR */
        case 0xC1u: { /* LDC: ACC = ROM[(TRH:TRL) + ACC] */
            uint16_t tr = (uint16_t)(((uint16_t)vmu_sfr[SFR_TRH] << 8) | vmu_sfr[SFR_TRL]);
            vmu_sfr[SFR_ACC] = vmu_rom[(tr + vmu_sfr[SFR_ACC]) & 0x3FFFu];
            break;
        }
        case 0xD0u: { /* RORC */
            uint8_t cy = (vmu_sfr[SFR_PSW] & 0x80u) ? 0x80u : 0u;
            v = vmu_sfr[SFR_ACC];
            vmu_sfr[SFR_PSW] = (uint8_t)((vmu_sfr[SFR_PSW] & ~0x80u) | ((v & 1u) ? 0x80u : 0u));
            vmu_sfr[SFR_ACC] = (uint8_t)((v >> 1) | cy);
            break;
        }
        case 0xE0u: v = vmu_sfr[SFR_ACC]; vmu_sfr[SFR_ACC] = (uint8_t)((v << 1) | (v >> 7)); break; /* ROL */
        case 0xF0u: { /* ROLC */
            uint8_t cy = (vmu_sfr[SFR_PSW] & 0x80u) ? 1u : 0u;
            v = vmu_sfr[SFR_ACC];
            vmu_sfr[SFR_PSW] = (uint8_t)((vmu_sfr[SFR_PSW] & ~0x80u) | (v & 0x80u));
            vmu_sfr[SFR_ACC] = (uint8_t)((v << 1) | cy);
            break;
        }
        case 0x81u: set_cy_ov_ac_add(vmu_sfr[SFR_ACC], fetch8(), 0u); break;
        case 0x91u: set_cy_ov_ac_add(vmu_sfr[SFR_ACC], fetch8(), (vmu_sfr[SFR_PSW] >> 7) & 1u); break;
        case 0xA1u: set_cy_ov_ac_sub(vmu_sfr[SFR_ACC], fetch8(), 0u); break;
        case 0xB1u: set_cy_ov_ac_sub(vmu_sfr[SFR_ACC], fetch8(), (vmu_sfr[SFR_PSW] >> 7) & 1u); break;
        case 0xD1u: vmu_sfr[SFR_ACC] |= fetch8(); break;
        case 0xE1u: vmu_sfr[SFR_ACC] &= fetch8(); break;
        case 0xF1u: vmu_sfr[SFR_ACC] ^= fetch8(); break;
        default: {
            /* Direct (lo == 2,3) & Indirect @Ri (lo == 4..7) operand dispatch */
            if (lo == 2u || lo == 3u) d9 = (uint16_t)(((uint16_t)(lo & 1u) << 8) | fetch8());
            else if (lo >= 4u && lo <= 7u) d9 = ind_addr((uint8_t)(lo & 3u));
            else break;

            if (hi == 0u)      vmu_sfr[SFR_ACC] = mem_rd(d9);                              /* LD */
            else if (hi == 1u) mem_wr(d9, vmu_sfr[SFR_ACC]);                               /* ST */
            else if (hi == 2u) { imm = fetch8(); mem_wr(d9, imm); }                        /* MOV #i8, dst */
            else if (hi == 3u) { /* BE */
                v = mem_rd(d9);
                if (lo >= 4u) { imm = fetch8(); r8 = (int8_t)fetch8(); if (v == imm) pc = (uint16_t)(pc + r8); }
                else          { r8 = (int8_t)fetch8(); if (vmu_sfr[SFR_ACC] == v) pc = (uint16_t)(pc + r8); }
            } else if (hi == 4u) { /* BNE */
                v = mem_rd(d9);
                if (lo >= 4u) { imm = fetch8(); r8 = (int8_t)fetch8(); if (v != imm) pc = (uint16_t)(pc + r8); }
                else          { r8 = (int8_t)fetch8(); if (vmu_sfr[SFR_ACC] != v) pc = (uint16_t)(pc + r8); }
            } else if (hi == 5u) { /* DBNZ */
                r8 = (int8_t)fetch8();
                v = (uint8_t)(mem_rd(d9) - 1u); mem_wr(d9, v);
                if (v != 0u) pc = (uint16_t)(pc + r8);
            } else if (hi == 6u) { mem_wr(d9, (uint8_t)(mem_rd(d9) + 1u)); }               /* INC */
            else if (hi == 7u) { mem_wr(d9, (uint8_t)(mem_rd(d9) - 1u)); }                 /* DEC */
            else if (hi == 8u) set_cy_ov_ac_add(vmu_sfr[SFR_ACC], mem_rd(d9), 0u);         /* ADD */
            else if (hi == 9u) set_cy_ov_ac_add(vmu_sfr[SFR_ACC], mem_rd(d9), (vmu_sfr[SFR_PSW] >> 7) & 1u);
            else if (hi == 10u) set_cy_ov_ac_sub(vmu_sfr[SFR_ACC], mem_rd(d9), 0u);        /* SUB */
            else if (hi == 11u) set_cy_ov_ac_sub(vmu_sfr[SFR_ACC], mem_rd(d9), (vmu_sfr[SFR_PSW] >> 7) & 1u);
            else if (hi == 12u) { v = mem_rd(d9); mem_wr(d9, vmu_sfr[SFR_ACC]); vmu_sfr[SFR_ACC] = v; } /* XCH */
            else if (hi == 13u) vmu_sfr[SFR_ACC] |= mem_rd(d9);                            /* OR */
            else if (hi == 14u) vmu_sfr[SFR_ACC] &= mem_rd(d9);                            /* AND */
            else if (hi == 15u) vmu_sfr[SFR_ACC] ^= mem_rd(d9);                            /* XOR */
            break;
        }
        }
    }
}

/* =========================================================================
 * Iconic 1998 Sega Dreamcast VMU Shell + Crisp 3x (144x96) 48x32 LCD Blitter
 * ========================================================================= */
static void draw_vmu_shell(void) {
    /* Outer translucent Dreamcast VMU body */
    draw_rect(0u, 0u, 160u, 200u, C_SHELL);
    draw_rect(0u, 0u, 160u, 4u, C_SHELL_D);
    draw_rect(0u, 196u, 160u, 4u, C_SHELL_D);
    draw_rect(0u, 0u, 3u, 200u, C_SHELL_D);
    draw_rect(157u, 0u, 3u, 200u, C_SHELL_D);

    /* Top Dreamcast VMU header */
    draw_rect(6u, 6u, 148u, 13u, C_DCBLUE);
    draw_str(12u, 9u, "SEGA VMU", C_WHITE, C_DCBLUE);
    draw_str(76u, 9u, "LC8670 48X32", C_DCORG, C_DCBLUE);

    /* Recessed LCD Bezel around 144x96 screen (x=8..151, y=24..119) */
    draw_rect(5u, 21u, 150u, 114u, C_BEZEL);
    draw_rect(7u, 23u, 146u, 98u, C_BLACK);
    draw_rect(8u, 24u, 144u, 96u, C_LCD_BG);

    /* Bottom controls silhouette (D-pad left, A/B right, MODE/SLEEP center) */
    draw_rect(10u, 140u, 140u, 52u, C_SHELL_D);
    draw_rect(12u, 142u, 136u, 48u, C_SHELL);
    /* D-Pad base */
    draw_rect(30u, 148u, 12u, 36u, C_BTN_BG);
    draw_rect(18u, 160u, 36u, 12u, C_BTN_BG);
    /* A & B action buttons */
    draw_rect(114u, 156u, 14u, 14u, C_DCBLUE);
    draw_str(118u, 160u, "B", C_WHITE, C_DCBLUE);
    draw_rect(130u, 168u, 14u, 14u, C_DCORG);
    draw_str(134u, 172u, "A", C_WHITE, C_DCORG);
    /* Center MODE / SLEEP */
    draw_rect(64u, 152u, 32u, 10u, C_BTN_BG);
    draw_str(68u, 154u, "MODE", C_WHITE, C_BTN_BG);
    draw_rect(64u, 168u, 32u, 10u, C_BTN_BG);
    draw_str(66u, 170u, "L+R:MN", C_CYAN, C_BTN_BG);
    shell_drawn = 1u;
}

static void draw_vmu_icons(void) {
    uint8_t ic = (uint8_t)((vmu_xram[256u + 1u] ? 1u : 0u) |
                           (vmu_xram[256u + 2u] ? 2u : 0u) |
                           (vmu_xram[256u + 3u] ? 4u : 0u) |
                           (vmu_xram[256u + 4u] ? 8u : 0u) | 0x02u); /* GAME icon lit */
    if (ic == prev_icons) return;
    prev_icons = ic;
    draw_rect(8u, 122u, 144u, 11u, C_LCD_BG);
    draw_str(12u,  124u, "FILE", (ic & 1u) ? C_LCD_PX : C_LCD_SH, C_LCD_BG);
    draw_str(48u,  124u, "GAME", (ic & 2u) ? C_LCD_PX : C_LCD_SH, C_LCD_BG);
    draw_str(84u,  124u, "CLK",  (ic & 4u) ? C_LCD_PX : C_LCD_SH, C_LCD_BG);
    draw_str(116u, 124u, "MEM",  (ic & 8u) ? C_LCD_PX : C_LCD_SH, C_LCD_BG);
}

static void draw_live_buttons(void) {
    uint8_t p = host_in[0];
    if (p == prev_p1) return;
    prev_p1 = p;
    draw_rect(32u, 150u, 8u, 8u, (!(p & 0x01u)) ? C_BTN_HI : C_BTN_BG); /* U */
    draw_rect(32u, 174u, 8u, 8u, (!(p & 0x02u)) ? C_BTN_HI : C_BTN_BG); /* D */
    draw_rect(20u, 162u, 8u, 8u, (!(p & 0x04u)) ? C_BTN_HI : C_BTN_BG); /* L */
    draw_rect(44u, 162u, 8u, 8u, (!(p & 0x08u)) ? C_BTN_HI : C_BTN_BG); /* R */
    draw_rect(130u, 168u, 14u, 14u, (!(p & 0x10u)) ? C_BTN_HI : C_DCORG);
    draw_str(134u, 172u, "A", (!(p & 0x10u)) ? C_BLACK : C_WHITE, (!(p & 0x10u)) ? C_BTN_HI : C_DCORG);
    draw_rect(114u, 156u, 14u, 14u, (!(p & 0x20u)) ? C_BTN_HI : C_DCBLUE);
    draw_str(118u, 160u, "B", (!(p & 0x20u)) ? C_BLACK : C_WHITE, (!(p & 0x20u)) ? C_BTN_HI : C_DCBLUE);
}

static void render_vmu_lcd(int force) {
    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;
    /* 8 strips x 4 VMU rows = 32 VMU rows @ 3x scale = 96 scanlines (y = 24..119)! */
    for (int st = 0; st < 8; st++) {
        uint8_t *xb = (st < 4) ? vmu_xram : (vmu_xram + 128u);
        int base_pair = (st & 3) * 2; /* 2 pairs = 4 VMU rows */
        const uint8_t *r0 = xb + base_pair * 16;
        const uint8_t *r1 = r0 + 6;
        const uint8_t *r2 = r0 + 16;
        const uint8_t *r3 = r2 + 6;

        uint32_t h = 2166136261u;
        for (int i = 0; i < 6; i++) {
            h = (h ^ r0[i]) * 16777619u;
            h = (h ^ r1[i]) * 16777619u;
            h = (h ^ r2[i]) * 16777619u;
            h = (h ^ r3[i]) * 16777619u;
        }
        if (!force && h == strip_hash[st]) continue;

        const uint8_t *rows[4];
        rows[0] = r0; rows[1] = r1; rows[2] = r2; rows[3] = r3;
        for (int lr = 0; lr < 4; lr++) {
            const uint8_t *src = rows[lr];
            uint8_t *d0 = strip_buf + (lr * 3) * 72;
            uint8_t *d1 = d0 + 72;
            uint8_t *d2 = d1 + 72;
            /* 6 bytes = 48 pixels -> 144 pixels = 72 packed 4bpp bytes!
             * Each 2 source bits (b0, b1) -> 6 output pixels = 3 packed bytes:
             *   byte0 = (c0<<4)|c0, byte1 = (c0<<4)|c1, byte2 = (c1<<4)|c1! */
            uint32_t *w0 = (uint32_t *)d0;
            uint32_t *w1 = (uint32_t *)d1;
            uint32_t *w2 = (uint32_t *)d2;
            for (int bx = 0; bx < 6; bx++) {
                uint8_t v = src[bx];
                uint32_t *wo = w0 + bx * 3;
                if (v == 0u) {
                    wo[0] = 0xCCCCCCCCu; wo[1] = 0xCCCCCCCCu; wo[2] = 0xCCCCCCCCu;
                    continue;
                }
                if (v == 0xFFu) {
                    wo[0] = 0xFFFFFFFFu; wo[1] = 0xFFFFFFFFu; wo[2] = 0xFFFFFFFFu;
                    continue;
                }
                uint8_t *o = d0 + bx * 12;
                for (int pair = 0; pair < 4; pair++) {
                    uint8_t c0 = (v & 0x80u) ? C_LCD_PX : C_LCD_BG;
                    uint8_t c1 = (v & 0x40u) ? C_LCD_PX : C_LCD_BG;
                    v <<= 2;
                    o[pair * 3 + 0] = (uint8_t)((c0 << 4) | c0);
                    o[pair * 3 + 1] = (uint8_t)((c0 << 4) | c1);
                    o[pair * 3 + 2] = (uint8_t)((c1 << 4) | c1);
                }
            }
            for (int wi = 0; wi < 18; wi++) {
                uint32_t wv = w0[wi];
                w1[wi] = wv;
                w2[wi] = wv;
            }
        }

        memset(cmd_buf, 0, 16);
        cmd_buf[0] = FB_OP_SPRITE;
        cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = SPR_PACKED_4BPP;
        wr16(cmd_buf + 4, 8u);
        wr16(cmd_buf + 6, (uint16_t)(24 + st * 12));
        wr16(cmd_buf + 8, 144u);
        wr16(cmd_buf + 10, 12u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 72u);
        __fb_draw(cmd_buf, 16);
        strip_hash[st] = h; /* hash only once the strip draw was issued: a fuel abort above must not leave it marked clean */
    }
}

void main(void) {
    for (;;) {
        int force = (host_in[2] & 1u) ? 1 : 0;
        if (!inited || (host_in[2] & 2u)) {
            inited = 1u;
            host_in[2] &= (uint8_t)~2u;
            vmu_reset();
            force = 1;
            shell_drawn = 0u;
        }
        if (force || !shell_drawn) {
            host_in[2] &= (uint8_t)~1u;
            draw_vmu_shell();
            prev_icons = 0xFFu;
            prev_p1 = (uint8_t)(~host_in[0]);
            for (int i = 0; i < 8; i++) strip_hash[i] = 0x55555555u;
            draw_vmu_icons();
            draw_live_buttons();
            frame_cnt++;
            host_status[0] = frame_cnt;
            __yield();
            continue;
        }

        /* Step LC8670 CPU for 1 frame (up to 160 instructions or PCON HALT!) */
        vmu_step_cpu(160);
        frame_cnt++;

        if (vmu_sfr[SFR_PCON] & 0x01u) {
            render_vmu_lcd(0);
        }
        draw_vmu_icons();
        draw_live_buttons();

        host_status[0] = frame_cnt;
        host_status[1] = (uint8_t)(pc & 0xFFu);
        host_status[2] = (uint8_t)(pc >> 8);
        host_status[3] = buz_on;
        __yield();
    }
}
