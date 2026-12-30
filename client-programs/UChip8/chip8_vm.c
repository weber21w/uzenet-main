/*
 * chip8_vm.c — CHIP-8 (1977) + Super-CHIP 1.1 (1991) + XO-CHIP (2014) VM in vmcc
 *
 * Runs on generic UzeNet Coprocessor primitives (no firmware or WASM changes):
 *   - 16 KiB RAM ($0000-$3FFF): classic 4K CHIP-8, Super-CHIP, and 16K XO-CHIP ROMs
 *   - Built-in 4x5 CHIP-8 hex font ($0000-$004F) + 8x10 Super-CHIP hires font ($0050-$00EF)
 *   - CHIP-8 + Super-CHIP 1.1 (00CN/00FB/00FC/00FD/00FE/00FF, DXY0 16x16, FX30, FX75/85)
 *     + XO-CHIP (00DN scroll-up, 5XY2/5XY3, F000 NNNN, FN01 2-plane 4-color, F002/FX3A pattern audio)
 *   - One quirk set per mode (host_in[4], from the file extension; a CHIP-8 ROM that runs a
 *     SCHIP or XO-CHIP opcode is promoted to that mode, a SCHIP ROM that runs an XO-CHIP one too):
 *       CHIP-8  (COSMAC VIP): 8XY1/2/3 reset VF, 8XY6/E shift VY, FX55/65 advance I, BNNN+V0, DXYN clips
 *       SCHIP 1.1 (HP-48):    no VF reset, 8XY6/E shift VX, FX55/65 leave I, BXNN+VX, DXYN clips,
 *                             hires DXYN VF = rows that collided or were clipped, FX75/85 x<=7
 *       XO-CHIP (Octo):       no VF reset, 8XY6/E shift VY, FX55/65 advance I, BNNN+V0, DXYN wraps,
 *                             FX75/85 x<=15
 *     Not emulated: the VIP "display wait" (one DXYN per frame) and SCHIP 1.1's lowres half-scroll
 *     and 8x16 lowres DXY0.
 *   - Dirty-row 128x128 display (one FB_OP_BITMAP_SCALE 2bpp-planar blit) inside a 160x192 bezel
 *   - 4 live-switchable 4-color palettes (Octo Vivid, Classic Green CRT, Amber Phosphor, Ice Neon)
 *   - Classic 440 Hz buzzer + XO-CHIP 128-bit pattern pitch synth -> Generic APU (PULSE + LFSR)
 *
 * Fuel: one VM_STEP (65,535 steps) per frame. CLS, scrolls and the redraw are native memops /
 * one blit, and DXYN works a byte at a time, so a frame normally takes a few thousand steps
 * (see the README for measured numbers). The op loop also stops at OP_BUDGET estimated steps,
 * and if a frame still runs out of fuel the host resumes it (reset_pc=0) instead of restarting
 * main(), so no CHIP-8 op is ever cut in half.
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;

/* Arena slots (must match main.c!) */
#define SLOT_VM_CODE   0
#define SLOT_VM_DATA   1

/* Generic GPU opcodes */
#define FB_OP_CLEAR    0x01
#define FB_OP_RECT     0x02
#define FB_OP_BITMAP_SCALE 0x23
#define BMSCALE_FMT_2BPP_PLANAR 2
#define BMSCALE_FLAG_DIRTY_MASK 4

/* Generic APU opcodes */
#define APU_W_TRIGGER  0x01
#define APU_W_PITCH    0x03
#define APU_W_VOL_PAN  0x04
#define APU_W_PARAM    0x05
#define APU_SRC_PULSE  1
#define APU_SRC_LFSR   3
#define APU_GATE_ON    1
#define APU_P_DUTY     1
#define APU_P_LFSR_LO  7  /* COPROC_APU_P_LFSR_TAP_LO (4 is P_VOL) */
#define APU_P_LFSR_W   6

/* Modes / quirk sets */
#define MODE_CHIP8     0
#define MODE_SCHIP     1
#define MODE_XO        2

/* Estimated VM steps the CHIP-8 op loop may spend per frame (the rest of main() takes < 2K) */
#ifndef OP_BUDGET
#define OP_BUDGET      46000u /* + the largest op (~9.7K) + bezel/audio/blit (< 5K) < 65,535 */
#endif
/* Per-op step estimates, measured with the scratch harness (actual <= estimate) */
#define DXY_PLANE_COST 650u   /* per plane drawn, plus per sprite row */
#define DXY_ROW_COST   75u

/* Host <-> VM Interface (piggybacked on COPROC_CMD_VM_STEP!):
 *   host_in[0..1]: 16-bit bitmask of pressed CHIP-8 hex keys (bit k = hex key k, 0..F)
 *   host_in[2]:    palette_idx (0=Octo Vivid, 1=Green CRT, 2=Amber CRT, 3=Ice Neon)
 *   host_in[3]:    ctl_flags: b0=reset_vm, b1=force_redraw, b2..3=ips_preset (0=14, 1=24, 2=36, 3=52 op/f),
 *                  b4=take the mode from host_in[4] now (netplay adopts P1's mode before the first op)
 *   host_in[4]:    mode on reset (0=CHIP-8, 1=SCHIP 1.1, 2=XO-CHIP)
 *   host_in[5..6]: on reset, bytes the host wrote at $0200 (RAM above that is cleared here) */
uint8_t  host_in[8];

/* host_status[0..3]: frame_cnt, [4..5]: pc, [6]: hires|(plane<<1)|(st?8:0)|(mode<<4), [7]: pal_idx */
uint8_t  host_status[16];

/* Scratch buffer for FB/APU command records */
uint32_t cmd_words[24];
#define cmd_buf ((uint8_t *)cmd_words)

/* CHIP-8 / Super-CHIP / XO-CHIP CPU State */
uint8_t  V[16];
uint16_t I_reg;
uint16_t pc;
uint16_t stack[16];
uint8_t  sp;
uint8_t  dt;
uint8_t  st;
uint8_t  rpl[16];
uint8_t  hires;         /* 0 = 64x32 classic, 1 = 128x64 SCHIP/XO-CHIP */
uint8_t  plane_mask;    /* XO-CHIP active plane bitmask (0..3; default 1) */
uint8_t  c8_mode;       /* MODE_* quirk set */
uint8_t  halted;
uint8_t  wait_key_reg;  /* 0xFF = not waiting, else 0..15 for FX0A */
uint16_t prev_keys;
uint8_t  vm_inited;
uint8_t  last_pal;
uint8_t  bezel_drawn;
uint32_t frame_cnt;
uint32_t rng_state;

/* XO-CHIP Audio Pattern Buffer (16 bytes = 128 bits) + Pitch ($FX3A) */
uint8_t  audio_pat[16];
uint8_t  audio_pitch;   /* Default 64 => 4000 Hz sample rate */
uint8_t  has_xo_audio;  /* 1 once F002 or FX3A is executed */
uint8_t  apu_init_mask;
uint8_t  last_snd_on;
uint8_t  snd_dirty;     /* pattern or pitch changed since the APU was last programmed */

/* Dual-bitplane 128x64 framebuffer, row-planar: row y = 32 B at y*32 (plane 0 in bytes 0..15,
 * plane 1 in bytes 16..31), the layout FB_OP_BITMAP_SCALE's 2BPP_PLANAR format reads.
 * Lowres uses rows 0..31 and bytes 0..7 of each plane half; the rest stays zero. */
uint32_t fbw[512];
#define fb ((uint8_t *)fbw)
uint8_t  plane1_used;   /* 0 while plane 1 (bytes 16..31 of each row) is known to be all zero */
uint32_t row_dirty[2];

/* 16 KiB Unified CHIP-8 / Super-CHIP / XO-CHIP RAM ($0000-$3FFF; fonts in $0000-$00EF, ROM @ $0200) */
uint8_t  mem[16384];

static void wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void mark_all_dirty(void) {
    row_dirty[0] = 0xFFFFFFFFu;
    row_dirty[1] = 0xFFFFFFFFu;
}

static void draw_rect(int x, int y, int w, int h, uint8_t col) {
    cmd_buf[0] = FB_OP_RECT;
    cmd_buf[1] = col;
    wr16(&cmd_buf[2], (uint16_t)x);
    wr16(&cmd_buf[4], (uint16_t)y);
    wr16(&cmd_buf[6], (uint16_t)w);
    wr16(&cmd_buf[8], (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static uint8_t pal_color(uint8_t pal, uint8_t ci) {
    /* 4 selectable 4-color palettes using our 16-color Octo/CRT master palette! */
    if (pal == 0u) {
        /* 0: Octo Vivid XO-CHIP (Midnight Indigo, Gold, Crimson, Electric Cyan) */
        return (ci == 0u) ? 1u : ((ci == 1u) ? 9u : ((ci == 2u) ? 10u : 11u));
    } else if (pal == 1u) {
        /* 1: Classic Green CRT (Dark Green, Bright CRT Green, Mid Green, White) */
        return (ci == 0u) ? 2u : ((ci == 1u) ? 7u : ((ci == 2u) ? 6u : 15u));
    } else if (pal == 2u) {
        /* 2: Amber Phosphor (Dark Amber, Bright Gold, Warm Amber, Lemon Yellow) */
        return (ci == 0u) ? 3u : ((ci == 1u) ? 9u : ((ci == 2u) ? 8u : 14u));
    }
    /* 3: Ice Neon Arcade (Black, Electric Cyan, Neon Purple, White) */
    return (ci == 0u) ? 0u : ((ci == 1u) ? 11u : ((ci == 2u) ? 13u : 15u));
}

static void draw_bezel(uint8_t pal) {
    /* Sleek COSMAC VIP / Octo retro bezel framing the centered 128x128 display (x=16..143, y=24..151) */
    cmd_buf[0] = FB_OP_CLEAR;
    cmd_buf[1] = 0u;
    __fb_draw(cmd_buf, 2);

    /* Outer brushed steel bezel frame */
    draw_rect(10, 18, 140, 140, 4);
    draw_rect(12, 20, 136, 2, 5);
    draw_rect(12, 154, 136, 2, 5);
    draw_rect(12, 20, 2, 136, 5);
    draw_rect(146, 20, 2, 136, 5);

    /* Top accent bar + mode indicator pills */
    draw_rect(12, 6, 136, 4, pal_color(pal, 1u));
    draw_rect(12, 11, 68, 2, pal_color(pal, 3u));
    draw_rect(80, 11, 68, 2, pal_color(pal, 2u));

    /* Bottom 4-color live palette swatch pills (y=166..178) */
    uint8_t ci;
    for (ci = 0u; ci < 4u; ci++) {
        int sx = 24 + (int)ci * 30;
        draw_rect(sx - 1, 165, 24, 14, 5);
        draw_rect(sx, 166, 22, 12, pal_color(pal, ci));
    }
    bezel_drawn = 1u;
}

/* =========================================================================
 * Classic CHIP-8 Buzzer + XO-CHIP 128-Bit Pattern Pitch Synth -> Generic APU
 * ========================================================================= */
/* Smallest period (1..128 bits, a power of two) the 128-bit pattern repeats with */
static uint8_t pattern_period(void) {
    uint8_t pb = 8u, i;
    /* whole-byte periods: 8, 16, 32, 64 bits */
    while (pb < 128u) {
        uint8_t nb = (uint8_t)(pb >> 3), ok = 1u;
        for (i = nb; i < 16u; i++) {
            if (audio_pat[i] != audio_pat[i - nb]) { ok = 0u; break; }
        }
        if (ok) break;
        pb = (uint8_t)(pb << 1);
    }
    if (pb == 8u) {
        /* the pattern is one repeated byte: 1, 2 or 4 bits if the byte repeats inside itself */
        uint8_t v = audio_pat[0];
        if (v == 0u || v == 0xFFu) return 1u;
        if ((uint8_t)((v << 2) | (v >> 6)) == v) return 2u;
        if ((uint8_t)((v << 4) | (v >> 4)) == v) return 4u;
    }
    return pb;
}

static void c8_sync_audio(void) {
    uint8_t on = (uint8_t)(st > 0u);
    if (on == last_snd_on && (!on || !snd_dirty)) return;
    last_snd_on = on;
    snd_dirty = 0u;

    if (!on) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        cmd_buf[4] = APU_W_VOL_PAN; cmd_buf[5] = 1u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        __apu_write(cmd_buf, 8);
        return;
    }

    uint32_t hz = 440u;
    uint8_t is_noise = 0u;
    uint8_t duty = 128u;

    if (has_xo_audio) {
        /* Count 0->1 transitions & duty across 128-bit XO-CHIP audio_pat[16] */
        uint8_t edges = 0u;
        uint8_t ones  = 0u;
        uint8_t prev  = (uint8_t)(audio_pat[15] & 1u);
        uint8_t i;
        for (i = 0u; i < 16u; i++) {
            uint8_t b = audio_pat[i];
            uint8_t bit;
            for (bit = 0u; bit < 8u; bit++) {
                uint8_t cur = (uint8_t)((b >> (7u - bit)) & 1u);
                if (cur) ones++;
                if (cur && !prev) edges++;
                prev = cur;
            }
        }
        if (edges == 0u) edges = 1u;
        /* A periodic pattern (e.g. the default 0xAA square) is a tone at rate*edges/128 with its
         * duty; only a busy pattern that never repeats inside 128 bits is played as noise. */
        if (edges >= 22u && pattern_period() == 128u) {
            is_noise = 1u;
        }
        /* Approximate 4000 * 2^((pitch-64)/48) cleanly in integer math */
        uint32_t rate = 4000u;
        int dp = (int)audio_pitch - 64;
        while (dp >= 48) { rate <<= 1; dp -= 48; }
        while (dp <= -48) { rate >>= 1; dp += 48; }
        /* Linear 2^(dp/48) interpolation over [-47..+47] */
        if (dp > 0) rate = rate + ((rate * (uint32_t)dp) / 48u);
        else if (dp < 0) rate = rate - ((rate * (uint32_t)(-dp)) / 96u);
        hz = (rate * (uint32_t)edges) >> 7;
        duty = (uint8_t)(ones << 1);
        if (duty < 24u || duty > 232u) duty = 128u;
    }
    if (hz < 55u) hz = 55u;
    if (hz > 4800u) hz = 4800u;
    uint32_t pinc = hz * 272974u;

    if (is_noise) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        if ((apu_init_mask & 2u) == 0u) {
            apu_init_mask |= 2u;
            cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 1u; cmd_buf[2] = APU_SRC_LFSR; cmd_buf[3] = 128u;
            cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
            wr32(&cmd_buf[8], pinc);
            cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
            __apu_write(cmd_buf, 16);
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 1u; cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09u;
            cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = 1u; cmd_buf[6] = APU_P_LFSR_W;  cmd_buf[7] = 17u;
            __apu_write(cmd_buf, 8);
        }
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 1u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr32(&cmd_buf[4], pinc);
        cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 1u; cmd_buf[10] = 180u; cmd_buf[11] = 0u;
        __apu_write(cmd_buf, 12);
    } else {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 1u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        if ((apu_init_mask & 1u) == 0u) {
            apu_init_mask |= 1u;
            cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 0u; cmd_buf[2] = APU_SRC_PULSE; cmd_buf[3] = 128u;
            cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
            wr32(&cmd_buf[8], pinc);
            cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
            __apu_write(cmd_buf, 16);
        }
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 0u; cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = duty;
        __apu_write(cmd_buf, 4);
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr32(&cmd_buf[4], pinc);
        cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 0u; cmd_buf[10] = 190u; cmd_buf[11] = 0u;
        __apu_write(cmd_buf, 12);
    }
}

/* =========================================================================
 * Dual-Bitplane Display Ops (CLS, Scroll Down/Up/Left/Right, XOR Sprite!)
 * All of them stay inside the visible 64x32 / 128x64 area, so lowres never
 * keeps pixels in the hidden rows 32..63 or columns 64..127.
 * ========================================================================= */
/* Hot paths use 32-bit locals: vmcc masks every uint8_t/uint16_t local after each write. */
#define MEMCPY(d, s, n) __memop(0, (d), (s), (n))
#define MEMSET0(d, n)   __memop(1, (d), 0, (n))

static void c8_clear_planes(unsigned mask) {
    mask &= 3u;
    /* plane 1 still blank (every CHIP-8 / SCHIP ROM): clearing plane 0 alone is one memset too */
    if (mask == 1u && !plane1_used) mask = 3u;
    if (mask == 3u) {
        MEMSET0(fb, 2048u);
        plane1_used = 0u;
    } else if (mask) {
        uint8_t *r = &fb[(mask & 2u) ? 16u : 0u];
        uint8_t *e = r + (hires ? 2048u : 1024u);
        while (r < e) { MEMSET0(r, 16u); r += 32; }
        if (mask & 2u) plane1_used = 0u;
    }
    mark_all_dirty();
}

/* Scroll the selected planes down (dir=0, 00CN) or up (dir=1, 00DN) by n rows */
static void scroll_vert(unsigned n, unsigned dir) {
    unsigned h = hires ? 64u : 32u;
    unsigned mask = plane_mask & 3u;
    if (n == 0u || mask == 0u) return;
    if (n > h) n = h;
    if (mask == 1u && !plane1_used) mask = 3u; /* plane 1 is all zero: move whole rows */
    unsigned keep = (h - n) << 5;
    unsigned gap  = n << 5;
    if (mask == 3u) {
        if (dir == 0u) { MEMCPY(&fb[gap], &fb[0], keep); MEMSET0(&fb[0], gap); }
        else           { MEMCPY(&fb[0], &fb[gap], keep); MEMSET0(&fb[keep], gap); }
    } else {
        uint8_t *base = &fb[(mask & 2u) ? 16u : 0u];
        uint8_t *d, *e;
        if (dir == 0u) {
            d = base + ((h - 1u) << 5);
            e = base + gap;
            while (d >= e) { MEMCPY(d, d - gap, 16u); d -= 32; }
            while (d >= base) { MEMSET0(d, 16u); d -= 32; }
        } else {
            d = base;
            e = base + keep;
            while (d < e) { MEMCPY(d, d + gap, 16u); d += 32; }
            e = base + (h << 5);
            while (d < e) { MEMSET0(d, 16u); d += 32; }
        }
    }
    mark_all_dirty();
}

/* Scroll the selected planes 4 pixels right (dir=0, 00FB) or left (dir=1, 00FC).
 * Works on little-endian words: byte k of a row is bits 8k..8k+7 of its word. */
static void scroll_horiz4(unsigned dir) {
    unsigned h = hires ? 64u : 32u;
    unsigned p;
    for (p = 0u; p < 2u; p++) {
        if ((plane_mask & (1u << p)) == 0u) continue;
        if (p == 1u && !plane1_used) continue;
        uint32_t *r = &fbw[p << 2];
        uint32_t *e = r + (h << 3);
        uint32_t w0, w1, w2, w3;
        if (hires) {
            if (dir == 0u) {
                for (; r < e; r += 8) {
                    w0 = r[0]; w1 = r[1]; w2 = r[2]; w3 = r[3];
                    r[0] = ((w0 >> 4) & 0x0F0F0F0Fu) | ((w0 << 12) & 0xF0F0F000u);
                    r[1] = ((w1 >> 4) & 0x0F0F0F0Fu) | ((w1 << 12) & 0xF0F0F000u) | ((w0 >> 20) & 0xF0u);
                    r[2] = ((w2 >> 4) & 0x0F0F0F0Fu) | ((w2 << 12) & 0xF0F0F000u) | ((w1 >> 20) & 0xF0u);
                    r[3] = ((w3 >> 4) & 0x0F0F0F0Fu) | ((w3 << 12) & 0xF0F0F000u) | ((w2 >> 20) & 0xF0u);
                }
            } else {
                for (; r < e; r += 8) {
                    w0 = r[0]; w1 = r[1]; w2 = r[2]; w3 = r[3];
                    r[0] = ((w0 << 4) & 0xF0F0F0F0u) | ((w0 >> 12) & 0x000F0F0Fu) | ((w1 << 20) & 0x0F000000u);
                    r[1] = ((w1 << 4) & 0xF0F0F0F0u) | ((w1 >> 12) & 0x000F0F0Fu) | ((w2 << 20) & 0x0F000000u);
                    r[2] = ((w2 << 4) & 0xF0F0F0F0u) | ((w2 >> 12) & 0x000F0F0Fu) | ((w3 << 20) & 0x0F000000u);
                    r[3] = ((w3 << 4) & 0xF0F0F0F0u) | ((w3 >> 12) & 0x000F0F0Fu);
                }
            }
        } else {
            if (dir == 0u) {
                for (; r < e; r += 8) {
                    w0 = r[0]; w1 = r[1];
                    r[0] = ((w0 >> 4) & 0x0F0F0F0Fu) | ((w0 << 12) & 0xF0F0F000u);
                    r[1] = ((w1 >> 4) & 0x0F0F0F0Fu) | ((w1 << 12) & 0xF0F0F000u) | ((w0 >> 20) & 0xF0u);
                }
            } else {
                for (; r < e; r += 8) {
                    w0 = r[0]; w1 = r[1];
                    r[0] = ((w0 << 4) & 0xF0F0F0F0u) | ((w0 >> 12) & 0x000F0F0Fu) | ((w1 << 20) & 0x0F000000u);
                    r[1] = ((w1 << 4) & 0xF0F0F0F0u) | ((w1 >> 12) & 0x000F0F0Fu);
                }
            }
        }
    }
    mark_all_dirty();
}

static void mark_rows(unsigned y, unsigned cnt) {
    unsigned e = y + cnt;  /* rows [y, e), e <= 64 */
    uint32_t lo = 0u, hi = 0u;
    if (cnt == 0u) return;
    if (y < 32u) {
        lo = (e >= 32u) ? 0xFFFFFFFFu : ((1u << e) - 1u);
        lo &= ~((1u << y) - 1u);
        if (e > 32u) hi = (e >= 64u) ? 0xFFFFFFFFu : ((1u << (e - 32u)) - 1u);
    } else {
        hi = (e >= 64u) ? 0xFFFFFFFFu : ((1u << (e - 32u)) - 1u);
        hi &= ~((1u << (y - 32u)) - 1u);
    }
    row_dirty[0] |= lo;
    row_dirty[1] |= hi;
}

/* Row-loop parameters shared by the two XOR loops (vmcc keeps only 4 locals in registers) */
unsigned spr_sh;        /* x & 7 */
unsigned spr_rsh;       /* 8 - (x & 7) */
int      spr_d1;        /* offset from byte b0 to the 2nd byte (+1, or wrapped), 0 = clipped */
int      spr_d2;        /* offset from byte b0 to the 3rd byte, 0 = clipped */
uint8_t  spr_tmp[32];   /* sprite bytes when I+len wraps past $3FFF */

/* 8-pixel rows: XOR cnt rows of s[] into r (byte b0 of the first row); returns rows that collided */
static unsigned xor_rows8(uint8_t *r, const uint8_t *s, unsigned cnt) {
    const uint8_t *se = s + cnt;
    unsigned hits = 0u;
    for (; s < se; s++, r += 32) {
        unsigned v = *s, m, c;
        if (v == 0u) continue;
        m = v >> spr_sh;
        c = r[0] & m; r[0] ^= m;
        if (spr_d1) {
            m = (v << spr_rsh) & 0xFFu;
            c |= r[spr_d1] & m; r[spr_d1] ^= m;
        }
        if (c) hits++;
    }
    return hits;
}

/* 16-pixel rows (DXY0): 2 bytes per row */
static unsigned xor_rows16(uint8_t *r, const uint8_t *s, unsigned cnt) {
    const uint8_t *se = s + (cnt << 1);
    unsigned hits = 0u;
    for (; s < se; s += 2, r += 32) {
        unsigned v = ((unsigned)s[0] << 8) | s[1], m, c;
        if (v == 0u) continue;
        v = (v << 8) >> spr_sh;            /* 24-bit window: bytes b0, b1, b2 */
        m = v >> 16;
        c = r[0] & m; r[0] ^= m;
        if (spr_d1) { m = (v >> 8) & 0xFFu; c |= r[spr_d1] & m; r[spr_d1] ^= m; }
        if (spr_d2) { m = v & 0xFFu;        c |= r[spr_d2] & m; r[spr_d2] ^= m; }
        if (c) hits++;
    }
    return hits;
}

/* XOR one plane of a sprite. Returns the rows that collided, plus (SCHIP hires) the rows
 * clipped off the bottom. CHIP-8/SCHIP clip at the right and bottom edges; XO-CHIP wraps. */
static unsigned xor_sprite_plane(unsigned po, unsigned sx, unsigned sy, unsigned saddr, unsigned n, unsigned wide16) {
    unsigned w  = hires ? 128u : 64u;
    unsigned h  = hires ? 64u  : 32u;
    unsigned wb = w >> 3;
    unsigned wrap = (c8_mode == MODE_XO);
    unsigned x0 = sx & (w - 1u);
    unsigned py = sy & (h - 1u);
    unsigned b0 = x0 >> 3, b;
    unsigned bpr = wide16 ? 2u : 1u;
    unsigned vis = h - py, hits;
    const uint8_t *src;
    if (vis > n) vis = n;

    spr_sh = x0 & 7u;
    spr_rsh = 8u - spr_sh;
    spr_d1 = 0; spr_d2 = 0;
    if (wide16 || spr_sh) {
        b = b0 + 1u;
        if (b < wb) spr_d1 = 1; else if (wrap) spr_d1 = (int)(b - wb) - (int)b0;
    }
    if (wide16 && spr_sh) {
        b = b0 + 2u;
        if (b < wb) spr_d2 = 2; else if (wrap) spr_d2 = (int)(b - wb) - (int)b0;
    }

    saddr &= 0x3FFFu;
    if (saddr + n * bpr > 0x4000u) {
        unsigned k;
        for (k = 0u; k < n * bpr; k++) spr_tmp[k] = mem[(saddr + k) & 0x3FFFu];
        src = spr_tmp;
    } else {
        src = &mem[saddr];
    }

    uint8_t *r = &fb[(py << 5) + po + b0];
    hits = wide16 ? xor_rows16(r, src, vis) : xor_rows8(r, src, vis);
    mark_rows(py, vis);
    if (vis < n) {
        if (wrap) {
            /* rows past the bottom continue at the top */
            r = &fb[po + b0];
            src += vis * bpr;
            hits += wide16 ? xor_rows16(r, src, n - vis) : xor_rows8(r, src, n - vis);
            mark_rows(0u, n - vis);
        } else if (c8_mode == MODE_SCHIP && hires) {
            hits += n - vis;
        }
    }
    if (po) plane1_used = 1u;
    return hits;
}

/* Returns an estimate of the VM steps it took */
static unsigned c8_draw_sprite(unsigned sx, unsigned sy, unsigned n) {
    unsigned wide16 = (n == 0u);
    unsigned rows = wide16 ? 16u : n;
    unsigned addr = I_reg;
    unsigned hit = 0u;
    unsigned cost = 160u;
    if (plane_mask & 1u) {
        hit += xor_sprite_plane(0u, sx, sy, addr, rows, wide16);
        addr += wide16 ? 32u : rows;
        cost += DXY_PLANE_COST + rows * DXY_ROW_COST;
    }
    if (plane_mask & 2u) {
        hit += xor_sprite_plane(16u, sx, sy, addr, rows, wide16);
        cost += DXY_PLANE_COST + rows * DXY_ROW_COST;
    }
    if (!(c8_mode == MODE_SCHIP && hires) && hit) hit = 1u;
    V[15] = (uint8_t)hit;
    return cost;
}

/* =========================================================================
 * CHIP-8 + Super-CHIP 1.1 + XO-CHIP Instruction Step
 * ========================================================================= */
static unsigned fetch16(void) {
    unsigned p = pc;
    unsigned w = ((unsigned)mem[p & 0x3FFFu] << 8) | mem[(p + 1u) & 0x3FFFu];
    pc = (uint16_t)((p + 2u) & 0x3FFFu);
    return w;
}

static void skip_next(void) {
    /* XO-CHIP F000 NNNN is 4 bytes long; all other opcodes are 2 bytes! */
    unsigned p = pc;
    unsigned nx = (mem[p & 0x3FFFu] == 0xF0u && mem[(p + 1u) & 0x3FFFu] == 0x00u) ? 4u : 2u;
    pc = (uint16_t)((p + nx) & 0x3FFFu);
}

/* A SCHIP / XO-CHIP opcode switches a lower mode up to that quirk set */
static void promote(unsigned m) { if (c8_mode < m) c8_mode = (uint8_t)m; }

/* Execute one op; returns an estimate of the VM steps it took */
static unsigned c8_step_one(unsigned keys) {
    if (halted) return 60u;
    if (wait_key_reg != 0xFFu) {
        unsigned newly = keys & ~(unsigned)prev_keys & 0xFFFFu;
        if (newly) {
            unsigned k;
            for (k = 0u; k < 16u; k++) {
                if (newly & (1u << k)) {
                    V[wait_key_reg] = k;
                    wait_key_reg = 0xFFu;
                    break;
                }
            }
        }
        return 200u;
    }

    unsigned op  = fetch16();
    unsigned hi  = op >> 12;
    unsigned x   = (op >> 8) & 0x0Fu;
    unsigned y   = (op >> 4) & 0x0Fu;
    unsigned n   = op & 0x0Fu;
    unsigned nn  = op & 0xFFu;
    unsigned nnn = op & 0x0FFFu;
    unsigned cost = 160u;

    switch (hi) {
        case 0x0u:
            if (op == 0x00E0u) {
                c8_clear_planes(plane_mask);
                cost = 1600u;
            } else if (op == 0x00EEu) {
                if (sp > 0u) pc = stack[--sp];
            } else if ((op & 0xFFF0u) == 0x00C0u) {
                /* 00CN: Super-CHIP scroll down N lines */
                promote(MODE_SCHIP);
                scroll_vert(n, 0u);
                cost = 1800u;
            } else if ((op & 0xFFF0u) == 0x00D0u) {
                /* 00DN: XO-CHIP scroll up N lines */
                promote(MODE_XO);
                scroll_vert(n, 1u);
                cost = 1800u;
            } else if (op == 0x00FBu || op == 0x00FCu) {
                promote(MODE_SCHIP);
                scroll_horiz4(op == 0x00FCu);
                cost = 9500u;
            } else if (op == 0x00FDu) {
                promote(MODE_SCHIP);
                halted = 1u;
            } else if (op == 0x00FEu || op == 0x00FFu) {
                promote(MODE_SCHIP);
                hires = (op == 0x00FFu) ? 1u : 0u;
                c8_clear_planes(3u);
                cost = 300u;
            }
            break;
        case 0x1u: pc = nnn; break;
        case 0x2u: if (sp < 16u) stack[sp++] = pc; pc = nnn; break;
        case 0x3u: if (V[x] == nn) skip_next(); break;
        case 0x4u: if (V[x] != nn) skip_next(); break;
        case 0x5u:
            if (n == 0u) {
                if (V[x] == V[y]) skip_next();
            } else if (n == 2u || n == 3u) {
                /* 5XY2 / 5XY3: XO-CHIP save / load VX..VY at mem[I..] (I unchanged) */
                int dir = (x <= y) ? 1 : -1;
                int r = (int)x; unsigned o = 0u;
                promote(MODE_XO);
                for (;;) {
                    if (n == 2u) mem[(I_reg + o) & 0x3FFFu] = V[r];
                    else         V[r] = mem[(I_reg + o) & 0x3FFFu];
                    o++;
                    if (r == (int)y) break; r += dir;
                }
                cost = 500u;
            }
            break;
        case 0x6u: V[x] = nn; break;
        case 0x7u: V[x] = (uint8_t)(V[x] + nn); break;
        case 0x8u:
            switch (n) {
                case 0x0u: V[x] = V[y]; break;
                case 0x1u: V[x] |= V[y]; if (c8_mode == MODE_CHIP8) V[15] = 0u; break;
                case 0x2u: V[x] &= V[y]; if (c8_mode == MODE_CHIP8) V[15] = 0u; break;
                case 0x3u: V[x] ^= V[y]; if (c8_mode == MODE_CHIP8) V[15] = 0u; break;
                case 0x4u: { unsigned s = (unsigned)V[x] + V[y]; V[x] = (uint8_t)s; V[15] = (uint8_t)(s >> 8); break; }
                case 0x5u: { unsigned a = V[x], b = V[y]; V[x] = (uint8_t)(a - b); V[15] = (a >= b) ? 1u : 0u; break; }
                case 0x6u: { unsigned v = (c8_mode == MODE_SCHIP) ? V[x] : V[y];
                             V[x] = (uint8_t)(v >> 1); V[15] = (uint8_t)(v & 1u); break; }
                case 0x7u: { unsigned a = V[x], b = V[y]; V[x] = (uint8_t)(b - a); V[15] = (b >= a) ? 1u : 0u; break; }
                case 0xEu: { unsigned v = (c8_mode == MODE_SCHIP) ? V[x] : V[y];
                             V[x] = (uint8_t)(v << 1); V[15] = (uint8_t)(v >> 7); break; }
                default: break;
            }
            break;
        case 0x9u: if (n == 0u && V[x] != V[y]) skip_next(); break;
        case 0xAu: I_reg = nnn; break;
        case 0xBu: /* BNNN: NNN+V0; SCHIP 1.1 BXNN: XNN+VX */
            pc = (uint16_t)((nnn + V[(c8_mode == MODE_SCHIP) ? x : 0u]) & 0x3FFFu);
            break;
        case 0xCu: {
            uint32_t s = rng_state ? rng_state : 0xACE1u;  /* xorshift32 */
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            rng_state = s;
            V[x] = (uint8_t)((uint8_t)s & nn);
            break;
        }
        case 0xDu: cost = c8_draw_sprite(V[x], V[y], n); break;
        case 0xEu:
            if (nn == 0x9Eu) {
                if (keys & (1u << (V[x] & 15u))) skip_next();
            } else if (nn == 0xA1u) {
                if ((keys & (1u << (V[x] & 15u))) == 0u) skip_next();
            }
            break;
        case 0xFu:
            if (op == 0xF000u) {
                /* F000 NNNN: XO-CHIP 16-bit I load */
                promote(MODE_XO);
                I_reg = (uint16_t)(fetch16() & 0x3FFFu);
            } else if (nn == 0x01u) {
                /* FN01: XO-CHIP select bitplane mask (0..3) */
                promote(MODE_XO);
                plane_mask = (uint8_t)(x & 3u);
            } else if (op == 0xF002u) {
                /* F002: XO-CHIP load 16-byte audio pattern from mem[I..I+15] */
                unsigned k;
                promote(MODE_XO);
                for (k = 0u; k < 16u; k++) audio_pat[k] = mem[(I_reg + k) & 0x3FFFu];
                has_xo_audio = 1u;
                snd_dirty = 1u;
                cost = 500u;
            } else if (nn == 0x07u) { V[x] = dt; }
            else if (nn == 0x0Au)   { wait_key_reg = x; }
            else if (nn == 0x15u)   { dt = V[x]; }
            else if (nn == 0x18u)   { st = V[x]; }
            else if (nn == 0x1Eu)   { I_reg = (uint16_t)((I_reg + V[x]) & 0x3FFFu); }
            else if (nn == 0x29u)   { I_reg = (uint16_t)((V[x] & 15u) * 5u); }
            else if (nn == 0x30u)   { promote(MODE_SCHIP); I_reg = (uint16_t)(0x0050u + (V[x] & 15u) * 10u); }
            else if (nn == 0x33u) {
                unsigned v = V[x];
                mem[I_reg & 0x3FFFu] = (uint8_t)(v / 100u);
                mem[(I_reg + 1u) & 0x3FFFu] = (uint8_t)((v / 10u) % 10u);
                mem[(I_reg + 2u) & 0x3FFFu] = (uint8_t)(v % 10u);
            } else if (nn == 0x3Au) {
                /* FX3A: XO-CHIP set audio pitch */
                promote(MODE_XO);
                audio_pitch = V[x];
                has_xo_audio = 1u;
                snd_dirty = 1u;
            } else if (nn == 0x55u || nn == 0x65u) {
                /* FX55 / FX65: VIP and XO-CHIP advance I by X+1; SCHIP 1.1 leaves I alone */
                unsigned k, a = I_reg;
                for (k = 0u; k <= x; k++) {
                    if (nn == 0x55u) mem[(a + k) & 0x3FFFu] = V[k];
                    else             V[k] = mem[(a + k) & 0x3FFFu];
                }
                if (c8_mode != MODE_SCHIP) I_reg = (uint16_t)((a + x + 1u) & 0x3FFFu);
                cost = 150u + x * 30u;
            } else if (nn == 0x75u || nn == 0x85u) {
                /* FX75 / FX85: SCHIP 1.1 has 8 RPL flags (X<=7), XO-CHIP 16 */
                unsigned k, lim;
                promote(MODE_SCHIP);
                lim = (c8_mode == MODE_XO || x < 8u) ? x : 7u;
                for (k = 0u; k <= lim; k++) {
                    if (nn == 0x75u) rpl[k] = V[k];
                    else             V[k] = rpl[k];
                }
                cost = 150u + x * 30u;
            }
            break;
        default: break;
    }
    return cost;
}

/* =========================================================================
 * Dirty-row renderer: one 2bpp-planar FB_OP_BITMAP_SCALE blit of the dirty
 * source rows into the 128x128 window at (16,24); 64x32 is scaled 2x4, 128x64 1x2.
 * ========================================================================= */
static void render_dirty_rows(uint8_t pal) {
    if ((row_dirty[0] | row_dirty[1]) == 0u) return;
    uint8_t *c = cmd_buf;
    uint8_t k;
    c[0] = FB_OP_BITMAP_SCALE; c[1] = SLOT_VM_DATA;
    c[2] = BMSCALE_FMT_2BPP_PLANAR; c[3] = BMSCALE_FLAG_DIRTY_MASK;
    wr16(&c[4], (uint16_t)((uint32_t)&fbw[0]));
    wr16(&c[6], 32u);
    wr16(&c[8], hires ? 128u : 64u);
    wr16(&c[10], hires ? 64u : 32u);
    wr16(&c[12], 16u); wr16(&c[14], 24u);
    wr16(&c[16], 128u); wr16(&c[18], 128u);
    wr32(&c[20], row_dirty[0]);
    wr32(&c[24], row_dirty[1]);
    for (k = 0u; k < 16u; k++) c[28u + k] = (k < 4u) ? pal_color(pal, k) : 0u;
    __fb_draw(c, 44);
    row_dirty[0] = 0u;
    row_dirty[1] = 0u;
}

static void c8_reset(void) {
    uint16_t i;
    for (i = 0u; i < 16u; i++) { V[i] = 0u; stack[i] = 0u; audio_pat[i] = 0xAAu; rpl[i] = 0u; }
    I_reg = 0u; pc = 0x0200u; sp = 0u;
    dt = 0u; st = 0u;
    hires = 0u; plane_mask = 1u; halted = 0u; wait_key_reg = 0xFFu;
    c8_mode = (uint8_t)((host_in[4] <= MODE_XO) ? host_in[4] : MODE_CHIP8);
    audio_pitch = 64u; has_xo_audio = 0u;
    apu_init_mask = 0u; last_snd_on = 0xFFu; snd_dirty = 1u;
    frame_cnt = 0u;
    prev_keys = 0u;
    bezel_drawn = 0u;
    last_pal = (uint8_t)(host_in[2] & 3u);
    c8_clear_planes(3u);

    /* RAM above what the host just wrote at $0200 must not keep the previous ROM's bytes */
    i = (uint16_t)host_in[5] | ((uint16_t)host_in[6] << 8);
    if (i < 0x3E00u) memset(&mem[0x0200u + i], 0, (unsigned)(0x3E00u - i));

    cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    cmd_buf[4] = APU_W_VOL_PAN; cmd_buf[5] = 1u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
    __apu_write(cmd_buf, 8);
    vm_inited = 1u;
}

int main(void) {
    if (!vm_inited || (host_in[3] & 1u)) {
        c8_reset();
        return 0;
    }
    if (host_in[3] & 0x10u) c8_mode = (uint8_t)((host_in[4] <= MODE_XO) ? host_in[4] : MODE_CHIP8);

    uint8_t pal = (uint8_t)(host_in[2] & 3u);
    if (!bezel_drawn || pal != last_pal || (host_in[3] & 2u)) {
        last_pal = pal;
        draw_bezel(pal);
        mark_all_dirty();
    }

    unsigned keys = (unsigned)host_in[0] | ((unsigned)host_in[1] << 8);
    unsigned spd = (host_in[3] >> 2) & 3u;
    unsigned ops = (spd == 0u) ? 14u : ((spd == 1u) ? 24u : ((spd == 2u) ? 36u : 52u));
    unsigned i, spent = 0u;
    /* stop early once the estimated cost nears the fuel cap (the rest of the frame needs < 3K) */
    for (i = 0u; i < ops && spent < OP_BUDGET; i++) spent += c8_step_one(keys);
    prev_keys = (uint16_t)keys;

    if (dt > 0u) dt--;
    if (st > 0u) st--;
    c8_sync_audio();

    render_dirty_rows(pal);

    frame_cnt++;
    host_status[0] = (uint8_t)(frame_cnt & 0xFFu);
    host_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
    host_status[2] = (uint8_t)((frame_cnt >> 16) & 0xFFu);
    host_status[3] = (uint8_t)((frame_cnt >> 24) & 0xFFu);
    host_status[4] = (uint8_t)(pc & 0xFFu);
    host_status[5] = (uint8_t)(pc >> 8);
    host_status[6] = (uint8_t)(hires | (plane_mask << 1) | (st ? 8u : 0u) | (c8_mode << 4));
    host_status[7] = pal;
    host_status[8] = (uint8_t)i;  /* ops run this frame (fewer than the preset when OP_BUDGET hit) */
    return 0;
}
