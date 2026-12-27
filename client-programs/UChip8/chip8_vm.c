/*
 * chip8_vm.c — Complete CHIP-8 (1977) + Super-CHIP 1.1 (1991) + XO-CHIP (2014) VM in vmcc
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware or WASM changes!):
 *   - 16 KiB RAM ($0000-$3FFF): supports classic 4K CHIP-8, Super-CHIP, and 16K XO-CHIP ROMs
 *   - Built-in 4x5 CHIP-8 hex font ($0000-$004F) + 8x10 Super-CHIP hires font ($0050-$00EF)
 *   - Full Classic CHIP-8 + Super-CHIP 1.1 (00CN/00FB/00FC/00FD/00FE/00FF, DXY0 16x16, FX30, FX75/85)
 *     + XO-CHIP (00DN scroll-up, 5XY2/5XY3, F000 NNNN, FN01 2-plane 4-color, F002/FX3A pattern audio!)
 *   - Dirty-row batched 128x128 display inside sleek 160x192 retro bezel (~4K-12K VM fuel/frame!)
 *   - 4 live-switchable 4-color palettes (Octo Vivid, Classic Green CRT, Amber Phosphor, Ice Neon)
 *   - Classic 440 Hz buzzer + XO-CHIP 128-bit pattern pitch synth -> Generic APU (PULSE + LFSR)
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
#define FB_OP_SPRITE   0x05

/* Generic APU opcodes */
#define APU_W_TRIGGER  0x01
#define APU_W_PITCH    0x03
#define APU_W_VOL_PAN  0x04
#define APU_W_PARAM    0x05
#define APU_SRC_PULSE  1
#define APU_SRC_LFSR   3
#define APU_GATE_ON    1
#define APU_P_DUTY     1
#define APU_P_LFSR_LO  4
#define APU_P_LFSR_W   6

/* Host <-> VM Interface (piggybacked on COPROC_CMD_VM_STEP!):
 *   host_in[0..1]: 16-bit bitmask of pressed CHIP-8 hex keys (bit k = hex key k, 0..F)
 *   host_in[2]:    palette_idx (0=Octo Vivid, 1=Green CRT, 2=Amber CRT, 3=Ice Neon)
 *   host_in[3]:    ctl_flags: b0=reset_vm, b1=force_redraw, b2..5=ips_preset (0=15, 1=25, 2=40, 3=60 op/f) */
uint8_t  host_in[8];

/* host_status[0..3]: frame_cnt, [4..5]: pc, [6]: hires|(plane<<1)|(st?8:0), [7]: pal_idx */
uint8_t  host_status[16];

/* Scratchbuffers at low offsets for fast FB_OP_SPRITE blits */
uint8_t  row_px[128];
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
uint8_t  rpl[8];
uint8_t  hires;         /* 0 = 64x32 classic, 1 = 128x64 SCHIP/XO-CHIP */
uint8_t  plane_mask;    /* XO-CHIP active plane bitmask (1, 2, or 3; default 1) */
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
uint8_t  has_xo_audio;  /* 1 once F002 is executed */
uint8_t  apu_init_mask;
uint8_t  last_snd_on;
uint8_t  last_snd_sig;

/* Dual-bitplane 128x64 framebuffer (16 bytes/row x 64 rows = 1024 B per plane) + dirty bitmask */
uint8_t  fb0[1024];
uint8_t  fb1[1024];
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

static void mark_row_dirty(uint8_t y) {
    if (y < 32u) row_dirty[0] |= (1u << y);
    else if (y < 64u) row_dirty[1] |= (1u << (y - 32u));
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
static void c8_sync_audio(void) {
    uint8_t on = (uint8_t)(st > 0u);
    uint8_t sig = (uint8_t)(on | (has_xo_audio << 1) ^ (audio_pitch << 2) ^ audio_pat[0] ^ audio_pat[5]);
    if (on == last_snd_on && (!on || sig == last_snd_sig)) return;
    last_snd_on = on;
    last_snd_sig = sig;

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
        if (edges >= 22u) {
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
 * ========================================================================= */
static void c8_clear_planes(uint8_t mask) {
    uint16_t i;
    if (mask & 1u) { for (i = 0u; i < 1024u; i++) fb0[i] = 0u; }
    if (mask & 2u) { for (i = 0u; i < 1024u; i++) fb1[i] = 0u; }
    mark_all_dirty();
}

static void scroll_plane_down(uint8_t *fb, uint8_t n) {
    int y;
    for (y = 63; y >= (int)n; y--) {
        uint8_t *dst = &fb[y << 4];
        uint8_t *src = &fb[(y - (int)n) << 4];
        uint8_t x;
        for (x = 0u; x < 16u; x++) dst[x] = src[x];
    }
    for (y = 0; y < (int)n; y++) {
        uint8_t *dst = &fb[y << 4];
        uint8_t x;
        for (x = 0u; x < 16u; x++) dst[x] = 0u;
    }
}

static void scroll_plane_up(uint8_t *fb, uint8_t n) {
    int y;
    for (y = 0; y < 64 - (int)n; y++) {
        uint8_t *dst = &fb[y << 4];
        uint8_t *src = &fb[(y + (int)n) << 4];
        uint8_t x;
        for (x = 0u; x < 16u; x++) dst[x] = src[x];
    }
    for (y = 64 - (int)n; y < 64; y++) {
        uint8_t *dst = &fb[y << 4];
        uint8_t x;
        for (x = 0u; x < 16u; x++) dst[x] = 0u;
    }
}

static void scroll_plane_right4(uint8_t *fb) {
    uint8_t y;
    for (y = 0u; y < 64u; y++) {
        uint8_t *r = &fb[(uint16_t)y << 4];
        int x;
        for (x = 15; x >= 1; x--) r[x] = (uint8_t)((r[x] >> 4) | (r[x - 1] << 4));
        r[0] >>= 4;
    }
}

static void scroll_plane_left4(uint8_t *fb) {
    uint8_t y;
    for (y = 0u; y < 64u; y++) {
        uint8_t *r = &fb[(uint16_t)y << 4];
        uint8_t x;
        for (x = 0u; x < 15u; x++) r[x] = (uint8_t)((r[x] << 4) | (r[x + 1] >> 4));
        r[15] <<= 4;
    }
}

static uint8_t xor_sprite_plane(uint8_t *fb, uint8_t sx, uint8_t sy, uint16_t saddr, uint8_t n, uint8_t wide16) {
    uint8_t w = hires ? 128u : 64u;
    uint8_t h = hires ? 64u  : 32u;
    uint8_t x0 = (uint8_t)(sx & (w - 1u));
    uint8_t y0 = (uint8_t)(sy & (h - 1u));
    uint8_t hit = 0u;
    uint8_t row;
    for (row = 0u; row < n; row++) {
        uint8_t py = (uint8_t)(y0 + row);
        if (py >= h) break; /* Clip at bottom edge (standard CHIP-8/SCHIP quirk!) */
        uint16_t bits;
        uint8_t ncols;
        if (wide16) {
            uint16_t a = (uint16_t)((saddr + ((uint16_t)row << 1)) & 0x3FFFu);
            bits = (uint16_t)(((uint16_t)mem[a] << 8) | mem[(a + 1u) & 0x3FFFu]);
            ncols = 16u;
        } else {
            bits = (uint16_t)((uint16_t)mem[(saddr + row) & 0x3FFFu] << 8);
            ncols = 8u;
        }
        if (bits == 0u) continue;
        uint8_t *fbrow = &fb[(uint16_t)py << 4];
        uint8_t col;
        for (col = 0u; col < ncols; col++) {
            if ((bits & (uint16_t)(0x8000u >> col)) == 0u) continue;
            uint8_t px = (uint8_t)(x0 + col);
            if (px >= w) break;
            uint8_t bi = (uint8_t)(px >> 3);
            uint8_t bm = (uint8_t)(0x80u >> (px & 7u));
            if (fbrow[bi] & bm) hit = 1u;
            fbrow[bi] ^= bm;
        }
        mark_row_dirty(py);
    }
    return hit;
}

static void c8_draw_sprite(uint8_t sx, uint8_t sy, uint8_t n) {
    uint8_t wide16 = (uint8_t)(n == 0u);
    uint8_t rows = wide16 ? 16u : n;
    uint16_t stride = wide16 ? 32u : (uint16_t)rows;
    uint16_t addr = I_reg;
    uint8_t hit = 0u;
    if (plane_mask & 1u) {
        hit |= xor_sprite_plane(fb0, sx, sy, addr, rows, wide16);
        addr = (uint16_t)((addr + stride) & 0x3FFFu);
    }
    if (plane_mask & 2u) {
        hit |= xor_sprite_plane(fb1, sx, sy, addr, rows, wide16);
    }
    V[15] = hit;
}

/* =========================================================================
 * Complete CHIP-8 + Super-CHIP 1.1 + XO-CHIP Instruction Step
 * ========================================================================= */
static uint16_t fetch16(void) {
    uint16_t w = (uint16_t)(((uint16_t)mem[pc & 0x3FFFu] << 8) | mem[(pc + 1u) & 0x3FFFu]);
    pc = (uint16_t)((pc + 2u) & 0x3FFFu);
    return w;
}

static void skip_next(void) {
    /* XO-CHIP F000 NNNN is 4 bytes long; all other opcodes are 2 bytes! */
    uint16_t nxt = (uint16_t)(((uint16_t)mem[pc & 0x3FFFu] << 8) | mem[(pc + 1u) & 0x3FFFu]);
    pc = (uint16_t)((pc + ((nxt == 0xF000u) ? 4u : 2u)) & 0x3FFFu);
}

static void c8_step_one(uint16_t keys) {
    if (halted) return;
    if (wait_key_reg != 0xFFu) {
        uint16_t newly = (uint16_t)(keys & (uint16_t)~prev_keys);
        if (newly) {
            uint8_t k;
            for (k = 0u; k < 16u; k++) {
                if (newly & (uint16_t)(1u << k)) {
                    V[wait_key_reg] = k;
                    wait_key_reg = 0xFFu;
                    break;
                }
            }
        }
        return;
    }

    uint16_t op  = fetch16();
    uint8_t  hi  = (uint8_t)(op >> 12);
    uint8_t  x   = (uint8_t)((op >> 8) & 0x0Fu);
    uint8_t  y   = (uint8_t)((op >> 4) & 0x0Fu);
    uint8_t  n   = (uint8_t)(op & 0x0Fu);
    uint8_t  nn  = (uint8_t)(op & 0xFFu);
    uint16_t nnn = (uint16_t)(op & 0x0FFFu);

    switch (hi) {
        case 0x0u:
            if (op == 0x00E0u) {
                c8_clear_planes(plane_mask);
            } else if (op == 0x00EEu) {
                if (sp > 0u) pc = stack[--sp];
            } else if (y == 0xCu) {
                /* 00CN: Super-CHIP scroll down N lines */
                if (plane_mask & 1u) scroll_plane_down(fb0, n);
                if (plane_mask & 2u) scroll_plane_down(fb1, n);
                mark_all_dirty();
            } else if (y == 0xDu) {
                /* 00DN: XO-CHIP scroll up N lines */
                if (plane_mask & 1u) scroll_plane_up(fb0, n);
                if (plane_mask & 2u) scroll_plane_up(fb1, n);
                mark_all_dirty();
            } else if (op == 0x00FBu) {
                if (plane_mask & 1u) scroll_plane_right4(fb0);
                if (plane_mask & 2u) scroll_plane_right4(fb1);
                mark_all_dirty();
            } else if (op == 0x00FCu) {
                if (plane_mask & 1u) scroll_plane_left4(fb0);
                if (plane_mask & 2u) scroll_plane_left4(fb1);
                mark_all_dirty();
            } else if (op == 0x00FDu) {
                halted = 1u;
            } else if (op == 0x00FEu) {
                hires = 0u;
                c8_clear_planes(3u);
            } else if (op == 0x00FFu) {
                hires = 1u;
                c8_clear_planes(3u);
            }
            break;
        case 0x1u: pc = nnn; break;
        case 0x2u: if (sp < 16u) stack[sp++] = pc; pc = nnn; break;
        case 0x3u: if (V[x] == nn) skip_next(); break;
        case 0x4u: if (V[x] != nn) skip_next(); break;
        case 0x5u:
            if (n == 0u) {
                if (V[x] == V[y]) skip_next();
            } else if (n == 2u) {
                /* 5XY2: XO-CHIP save VX..VY to mem[I..] */
                int dir = (x <= y) ? 1 : -1;
                int r = (int)x; uint16_t o = 0u;
                for (;;) {
                    mem[(I_reg + o) & 0x3FFFu] = V[r]; o++;
                    if (r == (int)y) break; r += dir;
                }
            } else if (n == 3u) {
                /* 5XY3: XO-CHIP load VX..VY from mem[I..] */
                int dir = (x <= y) ? 1 : -1;
                int r = (int)x; uint16_t o = 0u;
                for (;;) {
                    V[r] = mem[(I_reg + o) & 0x3FFFu]; o++;
                    if (r == (int)y) break; r += dir;
                }
            }
            break;
        case 0x6u: V[x] = nn; break;
        case 0x7u: V[x] = (uint8_t)(V[x] + nn); break;
        case 0x8u:
            switch (n) {
                case 0x0u: V[x] = V[y]; break;
                case 0x1u: V[x] |= V[y]; break;
                case 0x2u: V[x] &= V[y]; break;
                case 0x3u: V[x] ^= V[y]; break;
                case 0x4u: { uint16_t s = (uint16_t)V[x] + (uint16_t)V[y]; V[x] = (uint8_t)s; V[15] = (s > 255u) ? 1u : 0u; break; }
                case 0x5u: { uint8_t f = (V[x] >= V[y]) ? 1u : 0u; V[x] = (uint8_t)(V[x] - V[y]); V[15] = f; break; }
                case 0x6u: { uint8_t f = (uint8_t)(V[x] & 1u); V[x] >>= 1; V[15] = f; break; }
                case 0x7u: { uint8_t f = (V[y] >= V[x]) ? 1u : 0u; V[x] = (uint8_t)(V[y] - V[x]); V[15] = f; break; }
                case 0xEu: { uint8_t f = (uint8_t)(V[x] >> 7); V[x] <<= 1; V[15] = f; break; }
                default: break;
            }
            break;
        case 0x9u: if (n == 0u && V[x] != V[y]) skip_next(); break;
        case 0xAu: I_reg = nnn; break;
        case 0xBu: pc = (uint16_t)((nnn + V[0]) & 0x3FFFu); break;
        case 0xCu: {
            uint32_t s = rng_state ? rng_state : 0xACE1u;
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            rng_state = s;
            V[x] = (uint8_t)((uint8_t)s & nn);
            break;
        }
        case 0xDu: c8_draw_sprite(V[x], V[y], n); break;
        case 0xEu:
            if (nn == 0x9Eu) {
                if (keys & (uint16_t)(1u << (V[x] & 15u))) skip_next();
            } else if (nn == 0xA1u) {
                if ((keys & (uint16_t)(1u << (V[x] & 15u))) == 0u) skip_next();
            }
            break;
        case 0xFu:
            if (op == 0xF000u) {
                /* F000 NNNN: XO-CHIP 16-bit I load */
                I_reg = (uint16_t)(fetch16() & 0x3FFFu);
            } else if (nn == 0x01u) {
                /* FN01: XO-CHIP select bitplane mask (0..3) */
                plane_mask = (uint8_t)(x & 3u);
            } else if (op == 0xF002u) {
                /* F002: XO-CHIP load 16-byte audio pattern from mem[I..I+15] */
                uint8_t k;
                for (k = 0u; k < 16u; k++) audio_pat[k] = mem[(I_reg + k) & 0x3FFFu];
                has_xo_audio = 1u;
                last_snd_sig ^= 0x55u;
            } else if (nn == 0x07u) { V[x] = dt; }
            else if (nn == 0x0Au)   { wait_key_reg = x; }
            else if (nn == 0x15u)   { dt = V[x]; }
            else if (nn == 0x18u)   { st = V[x]; }
            else if (nn == 0x1Eu)   { I_reg = (uint16_t)((I_reg + V[x]) & 0x3FFFu); }
            else if (nn == 0x29u)   { I_reg = (uint16_t)((V[x] & 15u) * 5u); }
            else if (nn == 0x30u)   { I_reg = (uint16_t)(0x0050u + (V[x] & 15u) * 10u); }
            else if (nn == 0x33u) {
                uint8_t v = V[x];
                mem[I_reg & 0x3FFFu] = (uint8_t)(v / 100u);
                mem[(I_reg + 1u) & 0x3FFFu] = (uint8_t)((v / 10u) % 10u);
                mem[(I_reg + 2u) & 0x3FFFu] = (uint8_t)(v % 10u);
            } else if (nn == 0x3Au) {
                /* FX3A: XO-CHIP set audio pitch */
                audio_pitch = V[x];
                has_xo_audio = 1u;
            } else if (nn == 0x55u) {
                uint8_t k;
                for (k = 0u; k <= x; k++) mem[(I_reg + k) & 0x3FFFu] = V[k];
                I_reg = (uint16_t)((I_reg + x + 1u) & 0x3FFFu);
            } else if (nn == 0x65u) {
                uint8_t k;
                for (k = 0u; k <= x; k++) V[k] = mem[(I_reg + k) & 0x3FFFu];
                I_reg = (uint16_t)((I_reg + x + 1u) & 0x3FFFu);
            } else if (nn == 0x75u) {
                uint8_t k;
                for (k = 0u; k <= (x & 7u); k++) rpl[k] = V[k];
            } else if (nn == 0x85u) {
                uint8_t k;
                for (k = 0u; k <= (x & 7u); k++) V[k] = rpl[k];
            }
            break;
        default: break;
    }
}

/* =========================================================================
 * Fast Dirty-Row Dual-Bitplane Renderer (128x128 centered @ x=16, y=24)
 * ========================================================================= */
static void render_dirty_rows(uint8_t pal) {
    uint8_t clut[4];
    clut[0] = pal_color(pal, 0u);
    clut[1] = pal_color(pal, 1u);
    clut[2] = pal_color(pal, 2u);
    clut[3] = pal_color(pal, 3u);
    uint8_t c0 = clut[0];
    uint16_t roff = (uint16_t)((uint32_t)&row_px[0]);
    uint8_t max_y = hires ? 64u : 32u;
    uint8_t y;

    for (y = 0u; y < max_y; y++) {
        uint32_t dm = (y < 32u) ? (row_dirty[0] & (1u << y)) : (row_dirty[1] & (1u << (y - 32u)));
        if (!dm) continue;
        if (y < 32u) row_dirty[0] &= ~(1u << y);
        else         row_dirty[1] &= ~(1u << (y - 32u));

        const uint8_t *r0 = &fb0[(uint16_t)y << 4];
        const uint8_t *r1 = &fb1[(uint16_t)y << 4];
        uint8_t *dp = row_px;

        if (!hires) {
            /* 64x32 classic mode: 8 bytes -> 128px wide (2x horizontal), blitted 4x tall! */
            uint8_t bx;
            for (bx = 0u; bx < 8u; bx++) {
                uint8_t b0 = r0[bx], b1 = r1[bx];
                if ((b0 | b1) == 0u) {
                    dp[0] = c0; dp[1] = c0; dp[2] = c0; dp[3] = c0;
                    dp[4] = c0; dp[5] = c0; dp[6] = c0; dp[7] = c0;
                    dp[8] = c0; dp[9] = c0; dp[10] = c0; dp[11] = c0;
                    dp[12] = c0; dp[13] = c0; dp[14] = c0; dp[15] = c0;
                } else {
                    uint8_t p;
                    p = clut[((b0 >> 7) & 1u) | ((b1 >> 6) & 2u)]; dp[0] = p; dp[1] = p;
                    p = clut[((b0 >> 6) & 1u) | ((b1 >> 5) & 2u)]; dp[2] = p; dp[3] = p;
                    p = clut[((b0 >> 5) & 1u) | ((b1 >> 4) & 2u)]; dp[4] = p; dp[5] = p;
                    p = clut[((b0 >> 4) & 1u) | ((b1 >> 3) & 2u)]; dp[6] = p; dp[7] = p;
                    p = clut[((b0 >> 3) & 1u) | ((b1 >> 2) & 2u)]; dp[8] = p; dp[9] = p;
                    p = clut[((b0 >> 2) & 1u) | ((b1 >> 1) & 2u)]; dp[10] = p; dp[11] = p;
                    p = clut[((b0 >> 1) & 1u) | (b1 & 2u)];        dp[12] = p; dp[13] = p;
                    p = clut[(b0 & 1u)        | ((b1 << 1) & 2u)]; dp[14] = p; dp[15] = p;
                }
                dp += 16u;
            }
            /* Batch 4 stacked 128x1 FB_OP_SPRITEs in ONE 64-byte __fb_draw call! */
            uint16_t sy = (uint16_t)(24u + ((uint16_t)y << 2));
            uint8_t k;
            uint8_t *cp = cmd_buf;
            for (k = 0u; k < 4u; k++) {
                cp[0] = FB_OP_SPRITE; cp[1] = SLOT_VM_DATA; cp[2] = 0u; cp[3] = 0u;
                wr16(&cp[4], 16u); wr16(&cp[6], (uint16_t)(sy + k));
                wr16(&cp[8], 128u); wr16(&cp[10], 1u);
                wr16(&cp[12], roff); wr16(&cp[14], 128u);
                cp += 16u;
            }
            __fb_draw(cmd_buf, 64);
        } else {
            /* 128x64 SCHIP / XO-CHIP hires: 16 bytes -> 128px wide, blitted 2x tall! */
            uint8_t bx;
            for (bx = 0u; bx < 16u; bx++) {
                uint8_t b0 = r0[bx], b1 = r1[bx];
                if ((b0 | b1) == 0u) {
                    dp[0] = c0; dp[1] = c0; dp[2] = c0; dp[3] = c0;
                    dp[4] = c0; dp[5] = c0; dp[6] = c0; dp[7] = c0;
                } else {
                    dp[0] = clut[((b0 >> 7) & 1u) | ((b1 >> 6) & 2u)];
                    dp[1] = clut[((b0 >> 6) & 1u) | ((b1 >> 5) & 2u)];
                    dp[2] = clut[((b0 >> 5) & 1u) | ((b1 >> 4) & 2u)];
                    dp[3] = clut[((b0 >> 4) & 1u) | ((b1 >> 3) & 2u)];
                    dp[4] = clut[((b0 >> 3) & 1u) | ((b1 >> 2) & 2u)];
                    dp[5] = clut[((b0 >> 2) & 1u) | ((b1 >> 1) & 2u)];
                    dp[6] = clut[((b0 >> 1) & 1u) | (b1 & 2u)];
                    dp[7] = clut[(b0 & 1u)        | ((b1 << 1) & 2u)];
                }
                dp += 8u;
            }
            /* Batch 2 stacked 128x1 FB_OP_SPRITEs in ONE 32-byte __fb_draw call! */
            uint16_t sy = (uint16_t)(24u + ((uint16_t)y << 1));
            uint8_t *cp = cmd_buf;
            cp[0] = FB_OP_SPRITE; cp[1] = SLOT_VM_DATA; cp[2] = 0u; cp[3] = 0u;
            wr16(&cp[4], 16u); wr16(&cp[6], sy);
            wr16(&cp[8], 128u); wr16(&cp[10], 1u);
            wr16(&cp[12], roff); wr16(&cp[14], 128u);
            cp += 16u;
            cp[0] = FB_OP_SPRITE; cp[1] = SLOT_VM_DATA; cp[2] = 0u; cp[3] = 0u;
            wr16(&cp[4], 16u); wr16(&cp[6], (uint16_t)(sy + 1u));
            wr16(&cp[8], 128u); wr16(&cp[10], 1u);
            wr16(&cp[12], roff); wr16(&cp[14], 128u);
            __fb_draw(cmd_buf, 32);
        }
    }
}

static void c8_reset(void) {
    uint16_t i;
    for (i = 0u; i < 16u; i++) { V[i] = 0u; stack[i] = 0u; audio_pat[i] = 0xAAu; }
    for (i = 0u; i < 8u; i++)  rpl[i] = 0u;
    I_reg = 0u; pc = 0x0200u; sp = 0u;
    dt = 0u; st = 0u;
    hires = 0u; plane_mask = 1u; halted = 0u; wait_key_reg = 0xFFu;
    audio_pitch = 64u; has_xo_audio = 0u;
    apu_init_mask = 0u; last_snd_on = 0xFFu; last_snd_sig = 0xFFu;
    frame_cnt = 0u;
    bezel_drawn = 0u;
    last_pal = (uint8_t)(host_in[2] & 3u);
    c8_clear_planes(3u);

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

    uint8_t pal = (uint8_t)(host_in[2] & 3u);
    if (!bezel_drawn || pal != last_pal || (host_in[3] & 2u)) {
        last_pal = pal;
        draw_bezel(pal);
        mark_all_dirty();
    }

    uint16_t keys = (uint16_t)host_in[0] | ((uint16_t)host_in[1] << 8);
    uint8_t spd = (uint8_t)((host_in[3] >> 2) & 3u);
    uint8_t ops = (spd == 0u) ? 14u : ((spd == 1u) ? 24u : ((spd == 2u) ? 36u : 52u));
    uint8_t i;
    for (i = 0u; i < ops; i++) {
        c8_step_one(keys);
    }
    prev_keys = keys;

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
    host_status[6] = (uint8_t)(hires | (plane_mask << 1) | (st ? 8u : 0u));
    host_status[7] = pal;
    return 0;
}
