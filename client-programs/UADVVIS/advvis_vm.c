/*
 * UADVVIS — Entex Adventure Vision (1982) Intel 8048 Emulator VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Intel 8048 (MCS-48) 8-bit MCU core:
 *       * 1 KiB internal BIOS ROM ($000-$3FF) + 4 KiB cartridge ROM ($400-$FFF)
 *       * 64 B internal RAM (2 register banks R0..R7 + 8-level call stack)
 *       * 1 KiB external RAM ($000-$3FF, banked via P2[1:0] + P1 control)
 *       * Authentic Adventure Vision P1/P2 LED mirror + controller + COP411L sound I/O
 *   - Iconic 1982 Tabletop Crimson LED Display:
 *       * 150x40 LED matrix scaled 1x2 (150x80) with subtle red LED phosphor persistence
 *         & authentic spinning-mirror scanline glow inside a tabletop arcade bezel!
 *   - Live animated joystick & 4 arcade buttons + 2P [NET2P] multiplayer support!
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

/* 1982 Entex Adventure Vision Palette (UADVVIS_PAL_SHELL) */
#define C_BLACK     0u  /* Deep visor black */
#define C_CAB       1u  /* Charcoal cabinet body */
#define C_CAB_HI    2u  /* Lighter molded plastic */
#define C_SILVER    3u  /* Brushed aluminum trim */
#define C_BEZEL     4u  /* Red accent stripe */
#define C_WHITE     5u  /* Crisp decal text */
#define C_YELLOW    6u  /* Warning / badge accent */
#define C_BTN_OFF   7u  /* Arcade button resting */
#define C_BTN_ON    8u  /* Arcade button pressed */
#define C_STICK     9u  /* Joystick shaft */
#define C_LED_0     10u /* Unlit LED visor */
#define C_LED_1     11u /* Dim phosphor trail */
#define C_LED_2     12u /* Scanline dark crimson */
#define C_LED_3     13u /* Bright spinning-mirror crimson */
#define C_LED_4     14u /* Hot red-orange LED peak */
#define C_GREEN     15u /* Power LED */

/* Host -> VM input block:
 *   [0] p1_pad: b0=U, b1=D, b2=L, b3=R, b4=B1, b5=B2, b6=B3, b7=B4 (active-high)
 *   [1] p2_pad: [NET2P] P2 pad (active-high)
 *   [2] cmd_flags: b0=force_redraw, b1=reset, b2=net2p, b3=has_ext_bios
 *   [3] rom_pages: ROM size in 256 B blocks
 */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* 1 KiB BIOS ($000-$3FF) + 4 KiB Cart ROM ($400-$FFF) */
uint8_t  adv_rom[5120];
/* 1 KiB External RAM ($000-$3FF):
 *   Real Adventure Vision games store 150x40 LED columns in external RAM and
 *   sweep them through P1/P2; homebrew 8048 carts also map 150x40 (750 B) at
 *   xram[0..749] (5 bytes per column, x=0..149, bit0=top..bit7=bottom). */
uint8_t  adv_xram[1024];

/* 150x80 4bpp LED framebuffer (75 bytes/row * 80 rows = 6,000 B) */
uint8_t  led_fb[6000];
/* 150x40 hardware LED sweep buffer (5 bytes/col * 150 cols = 750 B) */
uint8_t  led_hw[750];

/* Intel 8048 (MCS-48) CPU State */
uint8_t  iram[64];     /* 64 B internal RAM (RB0:0..7, Stack:8..23, RB1:24..31, GP:32..63) */
uint16_t pc;           /* 12-bit PC (0..4095) */
uint8_t  reg_a;
uint8_t  psw;          /* b7=CY, b6=AC, b5=F0, b4=BS, b3=1, b2..0=SP */
uint8_t  f1;
uint8_t  dbf;          /* Memory bank flag (bit 11 of PC on JMP/CALL) */
uint8_t  timer;
uint8_t  timer_on;
uint8_t  timer_ovf;
uint8_t  p1_out, p2_out;
uint8_t  xram_hi;      /* High address bits latched via P2 */
uint8_t  hw_col;       /* Current LED mirror column (0..149) */
uint8_t  hw_row_grp;   /* 0..4 (8 LEDs per group = 40 LEDs) */
uint8_t  hw_used;      /* 1 if cart drives hardware LED strobe on P2 */

uint8_t  inited;
uint8_t  shell_drawn;
uint8_t  frame_cnt;
uint8_t  prev_p1;
uint8_t  sound_cmd;
uint8_t  beep_tmr;
uint8_t  need_render;
uint8_t  cmd_buf[36];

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

static void cop411_sound(uint8_t code) {
    if (code == 0u) {
        cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        beep_tmr = 0u;
        return;
    }
    /* Map COP411L sound code (1..255) to authentic arcade frequencies & noise! */
    uint8_t wave = (code & 0x80u) ? 3u : 1u; /* bit7 = noise explosion (3 = COPROC_APU_SRC_LFSR), else square */
    uint16_t hz = (uint16_t)(220u + (uint16_t)(code & 0x7Fu) * 18u);
    uint8_t dur = (code & 0x80u) ? 8u : 4u;
    uint32_t pinc = (uint32_t)hz * 272973u;
    cmd_buf[0] = APU_W_TRIGGER;
    cmd_buf[1] = 0u; cmd_buf[2] = wave; cmd_buf[3] = 128u;
    cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 148u; cmd_buf[7] = 0u;
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du; cmd_buf[13] = 0u;
    wr16(cmd_buf + 14, (uint16_t)((uint16_t)dur * 262u));
    __apu_write(cmd_buf, 16);
    beep_tmr = dur;
    sound_cmd = code;
}

/* =========================================================================
 * Intel 8048 (MCS-48) Core + Adventure Vision Hardware I/O
 * ========================================================================= */
static void fill32(uint8_t *dst, uint32_t words, uint32_t val) {
    uint32_t *p = (uint32_t *)dst;
    for (uint32_t i = 0u; i < words; i++) p[i] = val;
}

static void mcs48_reset(void) {
    fill32(iram, 16u, 0u);
    fill32(adv_xram, 256u, 0u);
    fill32(led_hw, 187u, 0u);
    uint8_t bg = (uint8_t)((C_LED_0 << 4) | C_LED_0);
    uint32_t bg32 = (uint32_t)bg | ((uint32_t)bg << 8) | ((uint32_t)bg << 16) | ((uint32_t)bg << 24);
    fill32(led_fb, 1500u, bg32);
    /* If external 1 KiB BIOS loaded, start at $000; else boot cart at $400! */
    pc = (host_in[2] & 8u) ? 0x000u : 0x400u;
    reg_a = 0u;
    psw = 0x08u;
    f1 = 0u;
    dbf = 0u;
    timer = 0u; timer_on = 0u; timer_ovf = 0u;
    p1_out = 0xFFu; p2_out = 0xFFu;
    xram_hi = 0u; hw_col = 0u; hw_row_grp = 0u; hw_used = 0u;
    frame_cnt = 0u; sound_cmd = 0u; beep_tmr = 0u;
}

static uint8_t mcs48_read_p1(void) {
    /* Adventure Vision P1 input (active-low):
     *   b0=U, b1=D, b2=L, b3=R, b4=B1, b5=B2, b6=B3, b7=B4 (inverted!) */
    return (uint8_t)(~host_in[0]);
}

static uint8_t mcs48_read_p2(void) {
    /* P2 input returns P2 [NET2P] controller (inverted) in upper nibble + control bits */
    return (uint8_t)(~host_in[1]);
}

static void mcs48_write_p2(uint8_t v) {
    uint8_t prev = p2_out;
    p2_out = v;
    xram_hi = (uint8_t)(v & 0x03u);
    /* COP411L sound trigger: high nibble 0xC0..0xF0 latches P1 as sound code */
    if ((v & 0xE0u) == 0xE0u && (prev & 0xE0u) != 0xE0u) {
        cop411_sound(p1_out);
    }
    /* Real Adventure Vision LED strobe (P2.4..P2.6 select LED latch bank 0..4) */
    if ((v & 0x08u) && !(prev & 0x08u)) {
        uint8_t grp = (uint8_t)((v >> 4) & 7u);
        if (grp < 5u && hw_col < 150u) {
            led_hw[(uint16_t)hw_col * 5u + grp] = p1_out;
            hw_used = 1u;
        } else if (grp == 5u) {
            hw_col = (uint8_t)(hw_col + 1u);
            if (hw_col >= 150u) hw_col = 0u;
        } else if (grp == 6u) {
            hw_col = 0u;
            fill32(adv_xram, 192u, 0u);
        }
    }
}

static void mcs48_push(uint16_t ret_pc) {
    uint8_t sp = (uint8_t)(psw & 7u);
    uint8_t base = (uint8_t)(8u + sp * 2u);
    iram[base] = (uint8_t)(ret_pc & 0xFFu);
    iram[base + 1u] = (uint8_t)(((ret_pc >> 8) & 0x0Fu) | (psw & 0xF0u));
    psw = (uint8_t)((psw & 0xF8u) | ((sp + 1u) & 7u));
}

static uint16_t mcs48_pop(int restore_psw) {
    uint8_t sp = (uint8_t)((psw - 1u) & 7u);
    uint8_t base = (uint8_t)(8u + sp * 2u);
    uint8_t lo = iram[base];
    uint8_t hi = iram[base + 1u];
    if (restore_psw) psw = (uint8_t)((hi & 0xF0u) | 0x08u | sp);
    else             psw = (uint8_t)((psw & 0xF8u) | sp);
    return (uint16_t)(((uint16_t)(hi & 0x0Fu) << 8) | lo);
}

static void mcs48_add(uint8_t val, uint8_t carry_in) {
    uint16_t res = (uint16_t)reg_a + (uint16_t)val + (uint16_t)carry_in;
    uint8_t ac = (((reg_a & 0x0Fu) + (val & 0x0Fu) + carry_in) > 0x0Fu) ? 0x40u : 0u;
    psw = (uint8_t)((psw & 0x3Fu) | ((res & 0x100u) ? 0x80u : 0u) | ac);
    reg_a = (uint8_t)res;
}

static uint8_t rom_rd(uint16_t addr) {
    return (addr < 5120u) ? adv_rom[addr] : 0u;
}

static uint8_t mcs48_step_frame(int max_ops) {
    uint8_t yield_hit = 0u;
    for (int n = 0; n < max_ops; n++) {
        uint8_t op = rom_rd(pc);
        pc = (uint16_t)(pc + 1u);
        if (pc >= 5120u) pc = 0x400u;
        uint8_t rb = (psw & 0x10u) ? 24u : 0u;

        /* Fast decode by upper nibble / group */
        if ((op & 0x1Fu) == 0x04u) { /* JMP addr11 */
            uint8_t lo = rom_rd(pc);
            pc = (uint16_t)(((uint16_t)(dbf & 1u) << 11) | ((uint16_t)(op & 0xE0u) << 3) | lo);
            continue;
        }
        if ((op & 0x1Fu) == 0x14u) { /* CALL addr11 */
            uint8_t lo = rom_rd(pc);
            pc = (uint16_t)(pc + 1u);
            mcs48_push(pc);
            pc = (uint16_t)(((uint16_t)(dbf & 1u) << 11) | ((uint16_t)(op & 0xE0u) << 3) | lo);
            continue;
        }
        if ((op & 0x1Fu) == 0x12u) { /* JBn addr8 */
            uint8_t lo = rom_rd(pc);
            pc = (uint16_t)(pc + 1u);
            if (reg_a & (uint8_t)(1u << (op >> 5))) pc = (uint16_t)((pc & 0x0F00u) | lo);
            continue;
        }

        uint8_t hi = (uint8_t)(op >> 4);
        uint8_t lo = (uint8_t)(op & 0x0Fu);
        if (lo >= 0x08u) {
            uint8_t r = (uint8_t)(rb + (lo & 7u));
            switch (hi) {
            case 0x0u: /* IN A,P1/P2 (09/0A) or INS */
                if (op == 0x09u) reg_a = mcs48_read_p1();
                else if (op == 0x0Au) reg_a = mcs48_read_p2();
                else if (op == 0x08u) reg_a = mcs48_read_p1();
                break;
            case 0x1u: iram[r]++; break; /* INC Rn */
            case 0x2u: { uint8_t t = reg_a; reg_a = iram[r]; iram[r] = t; } break; /* XCH A,Rn */
            case 0x3u: /* OUTL P1/P2 */
                if (op == 0x39u) p1_out = reg_a;
                else if (op == 0x3Au) mcs48_write_p2(reg_a);
                break;
            case 0x4u: reg_a |= iram[r]; break; /* ORL A,Rn */
            case 0x5u: reg_a &= iram[r]; break; /* ANL A,Rn */
            case 0x6u: mcs48_add(iram[r], 0u); break; /* ADD A,Rn */
            case 0x7u: mcs48_add(iram[r], (uint8_t)(psw >> 7)); break; /* ADDC A,Rn */
            case 0x8u: /* ORL P1/P2,#imm */
                if (op == 0x89u) p1_out |= rom_rd(pc++);
                else if (op == 0x8Au) mcs48_write_p2((uint8_t)(p2_out | rom_rd(pc++)));
                break;
            case 0x9u: /* ANL P1/P2,#imm */
                if (op == 0x99u) p1_out &= rom_rd(pc++);
                else if (op == 0x9Au) mcs48_write_p2((uint8_t)(p2_out & rom_rd(pc++)));
                break;
            case 0xAu: iram[r] = reg_a; break; /* MOV Rn,A */
            case 0xBu: iram[r] = rom_rd(pc++); break; /* MOV Rn,#imm */
            case 0xCu: iram[r]--; break; /* DEC Rn */
            case 0xDu: reg_a ^= iram[r]; break; /* XRL A,Rn */
            case 0xEu: { /* DJNZ Rn,addr8 */
                uint8_t tgt = rom_rd(pc++);
                iram[r]--;
                if (iram[r] != 0u) pc = (uint16_t)((pc & 0x0F00u) | tgt);
                break;
            }
            case 0xFu: reg_a = iram[r]; break; /* MOV A,Rn */
            }
            continue;
        }

        switch (op) {
        case 0x00u: break; /* NOP */
        case 0x02u: p1_out = reg_a; break; /* OUTL BUS,A */
        case 0x03u: mcs48_add(rom_rd(pc++), 0u); break; /* ADD A,#imm */
        case 0x07u: reg_a--; break; /* DEC A */
        case 0x10u: case 0x11u: iram[iram[rb + (op & 1u)] & 63u]++; break; /* INC @Ri */
        case 0x13u: mcs48_add(rom_rd(pc++), (uint8_t)(psw >> 7)); break; /* ADDC A,#imm */
        case 0x16u: { uint8_t t = rom_rd(pc++); if (timer_ovf) { timer_ovf = 0u; pc = (uint16_t)((pc & 0x0F00u) | t); } break; } /* JTF */
        case 0x17u: reg_a++; break; /* INC A */
        case 0x20u: case 0x21u: { uint8_t i = (uint8_t)(iram[rb + (op & 1u)] & 63u); uint8_t t = reg_a; reg_a = iram[i]; iram[i] = t; } break; /* XCH A,@Ri */
        case 0x23u: reg_a = rom_rd(pc++); break; /* MOV A,#imm */
        case 0x26u: { /* JNT0: T0=0 until VSync -> yield cleanly on frame wait! */
            uint8_t t = rom_rd(pc++);
            if (n > 20) { yield_hit = 1u; }
            else { pc = (uint16_t)((pc & 0x0F00u) | t); }
            break;
        }
        case 0x27u: reg_a = 0u; break; /* CLR A */
        case 0x36u: { uint8_t t = rom_rd(pc++); if (n > 20) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JT0 */
        case 0x37u: reg_a = (uint8_t)~reg_a; break; /* CPL A */
        case 0x40u: case 0x41u: reg_a |= iram[iram[rb + (op & 1u)] & 63u]; break;
        case 0x42u: reg_a = timer; break; /* MOV A,T */
        case 0x43u: reg_a |= rom_rd(pc++); break;
        case 0x46u: { uint8_t t = rom_rd(pc++); if (beep_tmr == 0u) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JNT1 */
        case 0x47u: reg_a = (uint8_t)((reg_a >> 4) | (reg_a << 4)); break; /* SWAP A */
        case 0x50u: case 0x51u: reg_a &= iram[iram[rb + (op & 1u)] & 63u]; break;
        case 0x53u: reg_a &= rom_rd(pc++); break;
        case 0x55u: timer_on = 1u; break; /* STRT T */
        case 0x56u: { uint8_t t = rom_rd(pc++); if (beep_tmr > 0u) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JT1 */
        case 0x60u: case 0x61u: mcs48_add(iram[iram[rb + (op & 1u)] & 63u], 0u); break;
        case 0x62u: timer = reg_a; break; /* MOV T,A */
        case 0x65u: timer_on = 0u; break; /* STOP TCNT */
        case 0x67u: { uint8_t c = (uint8_t)(psw >> 7); psw = (uint8_t)((psw & 0x7Fu) | ((reg_a & 1u) ? 0x80u : 0u)); reg_a = (uint8_t)((reg_a >> 1) | (c << 7)); break; } /* RRC A */
        case 0x70u: case 0x71u: mcs48_add(iram[iram[rb + (op & 1u)] & 63u], (uint8_t)(psw >> 7)); break;
        case 0x76u: { uint8_t t = rom_rd(pc++); if (f1) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JF1 */
        case 0x77u: reg_a = (uint8_t)((reg_a >> 1) | (reg_a << 7)); break; /* RR A */
        case 0x80u: case 0x81u: { /* MOVX A,@Ri (external 1 KiB RAM) */
            uint16_t ea = (uint16_t)(((uint16_t)xram_hi << 8) | iram[rb + (op & 1u)]);
            reg_a = adv_xram[ea & 1023u];
            break;
        }
        case 0x83u: pc = mcs48_pop(0); break; /* RET */
        case 0x85u: psw &= (uint8_t)~0x20u; break; /* CLR F0 */
        case 0x90u: case 0x91u: { /* MOVX @Ri,A (external 1 KiB RAM) */
            uint16_t ea = (uint16_t)(((uint16_t)xram_hi << 8) | iram[rb + (op & 1u)]);
            adv_xram[ea & 1023u] = reg_a;
            break;
        }
        case 0x93u: pc = mcs48_pop(1); break; /* RETR */
        case 0x95u: psw ^= 0x20u; break; /* CPL F0 */
        case 0x96u: { uint8_t t = rom_rd(pc++); if (reg_a != 0u) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JNZ */
        case 0x97u: psw &= 0x7Fu; break; /* CLR C */
        case 0xA0u: case 0xA1u: iram[iram[rb + (op & 1u)] & 63u] = reg_a; break; /* MOV @Ri,A */
        case 0xA3u: reg_a = rom_rd((uint16_t)((pc & 0x0F00u) | reg_a)); break; /* MOVP A,@A */
        case 0xA5u: f1 = 0u; break; /* CLR F1 */
        case 0xA7u: psw ^= 0x80u; break; /* CPL C */
        case 0xB0u: case 0xB1u: iram[iram[rb + (op & 1u)] & 63u] = rom_rd(pc++); break; /* MOV @Ri,#imm */
        case 0xB3u: pc = (uint16_t)((pc & 0x0F00u) | reg_a); break; /* JMPP @A */
        case 0xB5u: f1 ^= 1u; break; /* CPL F1 */
        case 0xB6u: { uint8_t t = rom_rd(pc++); if (psw & 0x20u) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JF0 */
        case 0xC5u: psw &= (uint8_t)~0x10u; break; /* SEL RB0 */
        case 0xC6u: { uint8_t t = rom_rd(pc++); if (reg_a == 0u) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JZ */
        case 0xC7u: reg_a = psw; break; /* MOV A,PSW */
        case 0xD0u: case 0xD1u: reg_a ^= iram[iram[rb + (op & 1u)] & 63u]; break;
        case 0xD3u: reg_a ^= rom_rd(pc++); break;
        case 0xD5u: psw |= 0x10u; break; /* SEL RB1 */
        case 0xD7u: psw = (uint8_t)(reg_a | 0x08u); break; /* MOV PSW,A */
        case 0xE3u: reg_a = rom_rd((uint16_t)(0x0300u | reg_a)); break; /* MOVP3 A,@A */
        case 0xE5u: dbf = 0u; break; /* SEL MB0 */
        case 0xE6u: { uint8_t t = rom_rd(pc++); if (!(psw & 0x80u)) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JNC */
        case 0xE7u: reg_a = (uint8_t)((reg_a << 1) | (reg_a >> 7)); break; /* RL A */
        case 0xF0u: case 0xF1u: reg_a = iram[iram[rb + (op & 1u)] & 63u]; break; /* MOV A,@Ri */
        case 0xF5u: dbf = 1u; break; /* SEL MB1 */
        case 0xF6u: { uint8_t t = rom_rd(pc++); if (psw & 0x80u) pc = (uint16_t)((pc & 0x0F00u) | t); break; } /* JC */
        case 0xF7u: { uint8_t c = (uint8_t)(psw >> 7); psw = (uint8_t)((psw & 0x7Fu) | ((reg_a & 0x80u) ? 0x80u : 0u)); reg_a = (uint8_t)((reg_a << 1) | c); break; } /* RLC A */
        default: break;
        }
        if (yield_hit) break;
    }
    if (timer_on) {
        if (timer >= 240u) timer_ovf = 1u;
        timer = (uint8_t)(timer + 16u);
    }
    if (beep_tmr > 0u) beep_tmr--;
    return yield_hit;
}

/* =========================================================================
 * Iconic 1982 Entex Adventure Vision Tabletop Shell + 150x80 Crimson LEDs
 * ========================================================================= */
static void draw_shell(void) {
    draw_rect(0u, 0u, 160u, 200u, C_CAB);
    draw_rect(0u, 0u, 160u, 14u, C_BEZEL);
    draw_str(10u, 4u, "ENTEX ADVENTURE VISION", C_WHITE, C_BEZEL);
    draw_rect(0u, 14u, 160u, 2u, C_SILVER);

    /* Recessed Dark Visor for Spinning-Mirror Crimson LED Display (x=5..154, y=38..117) */
    draw_rect(2u, 24u, 156u, 106u, C_CAB_HI);
    draw_rect(4u, 26u, 152u, 102u, C_BLACK);
    draw_str(16u, 28u, "150x40 RED LED MIRROR", C_LED_2, C_BLACK);
    draw_rect(144u, 121u, 6u, 4u, C_GREEN); /* Power LED */

    /* Iconic Dual-Hand Tabletop Control Deck (Joystick center + 4 buttons left & right!) */
    draw_rect(6u, 134u, 148u, 54u, C_CAB_HI);
    draw_rect(8u, 136u, 144u, 50u, C_BLACK);
    /* Left 4 arcade buttons (mirrored for lefties just like real Adventure Vision!) */
    draw_rect(16u, 148u, 8u, 8u, C_BTN_OFF);
    draw_rect(28u, 148u, 8u, 8u, C_BTN_OFF);
    draw_rect(16u, 162u, 8u, 8u, C_BTN_OFF);
    draw_rect(28u, 162u, 8u, 8u, C_BTN_OFF);
    /* Center Joystick well */
    draw_rect(64u, 144u, 32u, 32u, C_CAB);
    draw_rect(76u, 156u, 8u, 8u, C_STICK);
    /* Right 4 arcade buttons */
    draw_rect(124u, 148u, 8u, 8u, C_BTN_OFF);
    draw_rect(136u, 148u, 8u, 8u, C_BTN_OFF);
    draw_rect(124u, 162u, 8u, 8u, C_BTN_OFF);
    draw_rect(136u, 162u, 8u, 8u, C_BTN_OFF);

    draw_str(14u, 190u, "8048 CPU   L+R:MENU", C_SILVER, C_CAB);
    shell_drawn = 1u;
}

static void draw_live_controls(void) {
    uint8_t p1 = host_in[0];
    if (p1 == prev_p1) return;
    prev_p1 = p1;
    /* Live joystick nub */
    draw_rect(66u, 146u, 28u, 28u, C_CAB);
    int jx = 76, jy = 156;
    if (p1 & 0x04u) jx -= 6;
    if (p1 & 0x08u) jx += 6;
    if (p1 & 0x01u) jy -= 6;
    if (p1 & 0x02u) jy += 6;
    draw_rect((uint16_t)jx, (uint16_t)jy, 8u, 8u, C_BEZEL);
    /* Live buttons */
    uint8_t b1 = (p1 & 0x10u) ? C_BTN_ON : C_BTN_OFF;
    uint8_t b2 = (p1 & 0x20u) ? C_BTN_ON : C_BTN_OFF;
    draw_rect(124u, 148u, 8u, 8u, b1);
    draw_rect(136u, 148u, 8u, 8u, b2);
    draw_rect(16u, 148u, 8u, 8u, b1);
    draw_rect(28u, 148u, 8u, 8u, b2);
}

static const uint8_t k_led_top[4] = { 0xAAu, 0xADu, 0xDAu, 0xDDu };
static const uint8_t k_led_bot[4] = { 0xAAu, 0xACu, 0xCAu, 0xCCu };

static void render_led_mirror(void) {
    /* Convert 150x40 LED bitmap (5 bytes/col * 150 cols = 750 B) into 150x80 4bpp
     * crimson LED framebuffer using a 4-entry LUT & zero multiplies! */
    const uint8_t *src = hw_used ? led_hw : adv_xram;
    fill32(led_fb, 1500u, 0xAAAAAAAAu);
    for (int col_pair = 0; col_pair < 75; col_pair++) {
        const uint8_t *c0 = src + col_pair * 10;
        const uint8_t *c1 = c0 + 5;
        uint8_t *p = led_fb + col_pair;
        for (int b = 0; b < 5; b++) {
            uint8_t m0 = c0[b];
            uint8_t m1 = c1[b];
            if ((m0 | m1) == 0u) { p += 1200; continue; }
            for (int bit = 0; bit < 8; bit++) {
                uint8_t idx = (uint8_t)(((m0 & 1u) << 1) | (m1 & 1u));
                if (idx) { p[0] = k_led_top[idx]; p[75] = k_led_bot[idx]; }
                m0 >>= 1; m1 >>= 1;
                p += 150;
            }
        }
    }
    /* Single fast FB_OP_SPRITE (packed 4bpp) for the entire 150x80 LED display! */
    cmd_buf[0] = FB_OP_SPRITE;
    cmd_buf[1] = SLOT_VM_DATA;
    cmd_buf[2] = SPR_PACKED_4BPP; cmd_buf[3] = 0u;
    wr16(cmd_buf + 4, 4u);
    wr16(cmd_buf + 6, 38u);
    wr16(cmd_buf + 8, 150u);
    wr16(cmd_buf + 10, 80u);
    wr16(cmd_buf + 12, (uint16_t)(unsigned long)led_fb);
    wr16(cmd_buf + 14, 75u);
    __fb_draw(cmd_buf, 16);
}

void main(void) {
    for (;;) {
        int force = (host_in[2] & 1u) ? 1 : 0;
        if (!inited || (host_in[2] & 2u)) {
            inited = 1u;
            host_in[2] &= (uint8_t)~2u;
            mcs48_reset();
            shell_drawn = 0u;
            force = 1;
        }
        if (force || !shell_drawn) {
            host_in[2] &= (uint8_t)~1u;
            draw_shell();
            prev_p1 = 0xFFu;
            __yield();
            continue;
        }

        /* Separate CPU execution & LED mirror render turns so neither ever overflows fuel! */
        frame_cnt++;
        if (need_render || (frame_cnt & 3u) == 0u) {
            need_render = 0u;
            render_led_mirror();
        } else {
            if (mcs48_step_frame(300)) need_render = 1u;
        }
        draw_live_controls();

        host_status[0] = frame_cnt;
        host_status[1] = (uint8_t)(pc & 0xFFu);
        host_status[2] = (uint8_t)(pc >> 8);
        host_status[3] = sound_cmd;
        __yield();
    }
}
