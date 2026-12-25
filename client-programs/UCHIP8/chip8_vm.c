/*
 * chip8_vm.c — Complete CHIP-8 & Super-CHIP (SCHIP 1.1) Interpreter in vmcc
 *
 * ZERO coprocessor firmware or WASM changes! The entire CHIP-8 + Super-CHIP 1.1
 * virtual machine (all standard + SCHIP opcodes, 4 KiB RAM, 4x5 & 8x10 built-in fonts,
 * 16x 8-bit V registers, I, PC, 16-level stack, 60 Hz DT/ST timers, 8 RPL user flags,
 * deterministic PRNG for 2P lockstep netplay, 16-key hex keypad, 64x32 lo-res &
 * 128x64 hi-res displays, and 440 Hz ST buzzer) runs inside COPROC_CMD_VM_STEP!
 *
 * Display:
 *   - Lo-Res 64x32  -> 160x192 (exact 2.5x H x 6x V via 80-byte nib_lut[16][5])
 *   - Hi-Res 128x64 -> 160x192 (exact 1.25x H x 3x V via 4bpp packed sprite)
 *   - 4 switchable CRT themes (host_in[4] bits 0..1):
 *       0: COSMAC Amber Gold (Obsidian / Warm Amber)
 *       1: Classic B&W TV    (Black / Crisp White)
 *       2: P31 Green CRT     (Dark Green / Bright Phosphor Green)
 *       3: Octo Cyan         (Deep Navy / Bright Electric Cyan)
 */
#include "vmcc.h"
typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;

#define SLOT_VM_DATA       1
#define FB_OP_BITMAP_SCALE 0x23
#define BMSCALE_FMT_1BPP   0
#define BMSCALE_FLAG_DIRTY (1u << 2)

/* APU opcodes */
#define APU_W_TRIGGER 0x01
#define APU_W_PITCH   0x03
#define APU_W_VOL_PAN 0x04
#define APU_W_PARAM   0x05

#define APU_SRC_PULSE 1
#define APU_GATE_ON   1
#define APU_P_DUTY    2

/* Display-list & APU command staging buffer (44 B for COPROC_FB_OP_BITMAP_SCALE) */
uint8_t  cmd_buf[48];

/* Host <-> VM Interface (piggybacked on COPROC_CMD_VM_STEP)
 *   host_in[0..1]: keys16 (u16le, bits 0..15 = Hex Keypad 0..F = p1_keys | p2_keys)
 *   host_in[2..3]: prev/reserved
 *   host_in[4]:    b0..b1=pal_mode(0..3), b6=reset_vm, b7=force_redraw */
uint8_t  host_in[8];

/* host_status[0..3]: frame_cnt (u32le)
 * host_status[4..9]: dirty_strips[6] (48 bits for 4-line FB strips 0..47)
 * host_status[10..11]: pc (debug)
 * host_status[12]: st (sound timer) */
uint8_t  host_status[16];

/* CHIP-8 / SCHIP 1.1 Machine State */
uint8_t  v[16];
uint16_t reg_i;
uint16_t pc;
uint16_t stack[16];
uint8_t  sp;
uint8_t  dt;
uint8_t  st;
uint8_t  rpl[8];
uint8_t  hires;
uint8_t  halted;
uint8_t  wait_key_reg; /* 0xFF if not waiting for FX0A, else 0..15 */
uint16_t prev_keys;
uint16_t rng_state;

/* Video & Audio State */
uint8_t  sound_on;
uint8_t  pal_mode;
uint8_t  vm_inited;
uint8_t  render_cursor;
uint32_t frame_cnt;
uint32_t vram_dirty_lo;
uint32_t vram_dirty_hi;
uint8_t  acc_dirty[6];

/* 4 KiB CHIP-8 RAM ($0050-$009F: 4x5 font, $00A0-$0103: 8x10 SCHIP font, $0200-$0FFF: Program) */
uint8_t  c8_mem[4096];
/* 128x64 1bpp VRAM (16 B/row x 64 rows = 1024 B; lo-res 64x32 uses first 8 B/row x 32 rows) */
uint8_t  c8_vram[1024];
/* Shadow copy of last-rendered VRAM to skip unchanged rows (e.g. stationary sprites) */
uint8_t  prev_vram[1024];
uint8_t  force_vram_all;

static void wr32(uint8_t *dst, uint32_t val) {
    dst[0] = (uint8_t)(val & 0xFFu);
    dst[1] = (uint8_t)((val >> 8) & 0xFFu);
    dst[2] = (uint8_t)((val >> 16) & 0xFFu);
    dst[3] = (uint8_t)((val >> 24) & 0xFFu);
}

static void sync_audio(uint8_t on) {
    if (on == sound_on) return;
    sound_on = on;
    /* Crisp 440 Hz CHIP-8 buzzer at 15,734 Hz synth rate:
     *   inc = round(440 / 15734 * 2^32) = 120,108,410 */
    uint32_t inc = on ? 120108410u : 0u;
    uint8_t  vol = on ? 165u : 0u;
    cmd_buf[0]  = APU_W_PARAM;   cmd_buf[1] = 0u; cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = 128u;
    cmd_buf[4]  = APU_W_VOL_PAN; cmd_buf[5] = 0u; cmd_buf[6] = vol;        cmd_buf[7] = 0u;
    cmd_buf[8]  = APU_W_PITCH;   cmd_buf[9] = 0u; cmd_buf[10] = 0u;        cmd_buf[11] = 0u;
    wr32(&cmd_buf[12], inc);
    __apu_write(cmd_buf, 16);
}

static void apu_init(void) {
    cmd_buf[0]  = APU_W_TRIGGER; cmd_buf[1] = 0u; cmd_buf[2] = APU_SRC_PULSE; cmd_buf[3] = 128u;
    cmd_buf[4]  = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
    wr32(&cmd_buf[8], 0u);
    cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
    __apu_write(cmd_buf, 16);
}

static void clear_vram(void) {
    memset(c8_vram, 0, sizeof(c8_vram));
    vram_dirty_lo = 0xFFFFFFFFu;
    vram_dirty_hi = hires ? 0xFFFFFFFFu : 0u;
    force_vram_all = 1u;
    render_cursor = 0u;
}

static void set_pal_mode(uint8_t mode) {
    pal_mode = (uint8_t)(mode & 3u);
    vram_dirty_lo = 0xFFFFFFFFu;
    vram_dirty_hi = hires ? 0xFFFFFFFFu : 0u;
    force_vram_all = 1u;
    render_cursor = 0u;
}

static void c8_reset(void) {
    memset(v, 0, sizeof(v));
    memset(stack, 0, sizeof(stack));
    memset(rpl, 0, sizeof(rpl));
    memset(acc_dirty, 0, sizeof(acc_dirty));
    reg_i = 0u;
    pc = 0x0200u;
    sp = 0u;
    dt = 0u;
    st = 0u;
    hires = 0u;
    halted = 0u;
    wait_key_reg = 0xFFu;
    prev_keys = 0u;
    rng_state = 0xACE1u; /* Deterministic initial seed for 2P lockstep! */
    frame_cnt = 0u;
    clear_vram();
    set_pal_mode((uint8_t)(host_in[4] & 3u));
    sound_on = 0xFFu;
    apu_init();
    sync_audio(0u);
    vm_inited = 1u;
}

static uint8_t next_rand(void) {
    uint16_t l = rng_state;
    uint16_t bit = (uint16_t)(((l >> 0) ^ (l >> 2) ^ (l >> 3) ^ (l >> 5)) & 1u);
    l = (uint16_t)((l >> 1) | (bit << 15));
    if (l == 0u) l = 0xACE1u;
    rng_state = l;
    return (uint8_t)(l & 0xFFu);
}

static void mark_row_dirty(uint8_t y) {
    if (y < 32u) vram_dirty_lo |= ((uint32_t)1u << y);
    else         vram_dirty_hi |= ((uint32_t)1u << (y - 32u));
}

static void draw_sprite(uint8_t vx, uint8_t vy, uint8_t n) {
    uint8_t sw = hires ? 128u : 64u;
    uint8_t sh = hires ? 64u : 32u;
    uint8_t stride = hires ? 16u : 8u;
    uint8_t x0 = (uint8_t)(vx & (sw - 1u));
    uint8_t y0 = (uint8_t)(vy & (sh - 1u));
    uint8_t h = (n == 0u) ? 16u : n;
    uint8_t w16 = (uint8_t)(n == 0u && hires);
    uint8_t hit = 0u;
    uint8_t row;

    uint8_t bx = (uint8_t)(x0 >> 3);
    uint8_t shft = (uint8_t)(x0 & 7u);
    uint8_t rsh = (uint8_t)(8u - shft);
    for (row = 0u; row < h; row++) {
        uint8_t yy = (uint8_t)(y0 + row);
        if (yy >= sh) break; /* Clip at bottom edge (standard CHIP-8 / SCHIP) */
        uint16_t idx = (uint16_t)((uint16_t)yy * (uint16_t)stride + bx);
        if (w16) {
            uint8_t hi_b = c8_mem[(reg_i + (uint16_t)(row << 1)) & 0x0FFFu];
            uint8_t lo_b = c8_mem[(reg_i + (uint16_t)(row << 1) + 1u) & 0x0FFFu];
            if (hi_b || lo_b) {
                uint8_t b0 = (uint8_t)(hi_b >> shft);
                if (c8_vram[idx] & b0) hit = 1u;
                c8_vram[idx] ^= b0;
                if ((uint8_t)(bx + 1u) < stride) {
                    uint8_t b1 = shft ? (uint8_t)((hi_b << rsh) | (lo_b >> shft)) : lo_b;
                    if (c8_vram[idx + 1u] & b1) hit = 1u;
                    c8_vram[idx + 1u] ^= b1;
                    if (shft && (uint8_t)(bx + 2u) < stride) {
                        uint8_t b2 = (uint8_t)(lo_b << rsh);
                        if (c8_vram[idx + 2u] & b2) hit = 1u;
                        c8_vram[idx + 2u] ^= b2;
                    }
                }
                mark_row_dirty(yy);
            }
        } else {
            uint8_t bits = c8_mem[(reg_i + row) & 0x0FFFu];
            if (bits) {
                uint8_t b0 = (uint8_t)(bits >> shft);
                if (c8_vram[idx] & b0) hit = 1u;
                c8_vram[idx] ^= b0;
                if (shft && (uint8_t)(bx + 1u) < stride) {
                    uint8_t b1 = (uint8_t)(bits << rsh);
                    if (c8_vram[idx + 1u] & b1) hit = 1u;
                    c8_vram[idx + 1u] ^= b1;
                }
                mark_row_dirty(yy);
            }
        }
    }
    v[15] = hit;
}

static void scroll_down(uint8_t n) {
    if (n == 0u) return;
    uint8_t sh = hires ? 64u : 32u;
    uint8_t stride = hires ? 16u : 8u;
    int16_t y;
    for (y = (int16_t)(sh - 1u); y >= 0; y--) {
        uint8_t *dst = c8_vram + (uint16_t)y * (uint16_t)stride;
        uint8_t b;
        if (y >= (int16_t)n) {
            uint8_t *src = c8_vram + (uint16_t)(y - n) * (uint16_t)stride;
            for (b = 0u; b < stride; b++) dst[b] = src[b];
        } else {
            for (b = 0u; b < stride; b++) dst[b] = 0u;
        }
    }
    vram_dirty_lo = 0xFFFFFFFFu;
    vram_dirty_hi = hires ? 0xFFFFFFFFu : 0u;
}

static void scroll_horiz(uint8_t dir_left) {
    uint8_t sh = hires ? 64u : 32u;
    uint8_t stride = hires ? 16u : 8u;
    uint8_t y, b;
    for (y = 0u; y < sh; y++) {
        uint8_t *row = c8_vram + (uint16_t)y * (uint16_t)stride;
        if (dir_left) {
            for (b = 0u; b + 1u < stride; b++) {
                row[b] = (uint8_t)((row[b] << 4) | (row[b + 1u] >> 4));
            }
            row[stride - 1u] = (uint8_t)(row[stride - 1u] << 4);
        } else {
            for (b = (uint8_t)(stride - 1u); b > 0u; b--) {
                row[b] = (uint8_t)((row[b] >> 4) | (row[b - 1u] << 4));
            }
            row[0] = (uint8_t)(row[0] >> 4);
        }
    }
    vram_dirty_lo = 0xFFFFFFFFu;
    vram_dirty_hi = hires ? 0xFFFFFFFFu : 0u;
}

static void chip8_step(uint8_t max_ops, uint16_t keys) {
    if (halted) return;
    if (wait_key_reg != 0xFFu) {
        /* FX0A: wait for a newly pressed key (0..15) */
        uint16_t newly = (uint16_t)(keys & (uint16_t)~prev_keys);
        if (newly) {
            uint8_t k;
            for (k = 0u; k < 16u; k++) {
                if (newly & (uint16_t)(1u << k)) {
                    v[wait_key_reg] = k;
                    wait_key_reg = 0xFFu;
                    break;
                }
            }
        }
        return;
    }

    uint8_t ops;
    uint16_t cur_pc = (uint16_t)(pc & 0x0FFEu);
    for (ops = 0u; ops < max_ops; ops++) {
        uint8_t op_hi = c8_mem[cur_pc];
        uint8_t op_lo = c8_mem[cur_pc + 1u];
        cur_pc = (uint16_t)((cur_pc + 2u) & 0x0FFFu);

        uint8_t hi = (uint8_t)(op_hi >> 4);
        uint8_t x  = (uint8_t)(op_hi & 0x0Fu);

        switch (hi) {
            case 0x00:
                if (op_lo == 0xE0u) {
                    clear_vram();
                } else if (op_lo == 0xEEu) {
                    if (sp > 0u) { sp--; cur_pc = stack[sp]; }
                } else if ((op_lo & 0xF0u) == 0xC0u) {
                    scroll_down((uint8_t)(op_lo & 0x0Fu));
                } else if (op_lo == 0xFBu) {
                    scroll_horiz(0u);
                } else if (op_lo == 0xFCu) {
                    scroll_horiz(1u);
                } else if (op_lo == 0xFDu) {
                    halted = 1u; ops = max_ops;
                } else if (op_lo == 0xFEu) {
                    hires = 0u; clear_vram();
                } else if (op_lo == 0xFFu) {
                    hires = 1u; clear_vram();
                }
                break;
            case 0x01:
                cur_pc = (uint16_t)(((uint16_t)x << 8) | op_lo);
                break;
            case 0x02:
                if (sp < 16u) { stack[sp] = cur_pc; sp++; }
                cur_pc = (uint16_t)(((uint16_t)x << 8) | op_lo);
                break;
            case 0x03:
                if (v[x] == op_lo) cur_pc = (uint16_t)((cur_pc + 2u) & 0x0FFFu);
                break;
            case 0x04:
                if (v[x] != op_lo) cur_pc = (uint16_t)((cur_pc + 2u) & 0x0FFFu);
                break;
            case 0x05:
                if (v[x] == v[op_lo >> 4]) cur_pc = (uint16_t)((cur_pc + 2u) & 0x0FFFu);
                break;
            case 0x06:
                v[x] = op_lo;
                break;
            case 0x07:
                v[x] = (uint8_t)(v[x] + op_lo);
                break;
            case 0x08: {
                uint8_t y = (uint8_t)(op_lo >> 4);
                uint8_t n = (uint8_t)(op_lo & 0x0Fu);
                switch (n) {
                    case 0x00: v[x] = v[y]; break;
                    case 0x01: v[x] = (uint8_t)(v[x] | v[y]); break;
                    case 0x02: v[x] = (uint8_t)(v[x] & v[y]); break;
                    case 0x03: v[x] = (uint8_t)(v[x] ^ v[y]); break;
                    case 0x04: {
                        uint16_t s = (uint16_t)v[x] + (uint16_t)v[y];
                        v[x] = (uint8_t)s; v[15] = (uint8_t)(s > 0xFFu ? 1u : 0u);
                        break;
                    }
                    case 0x05: {
                        uint8_t nb = (uint8_t)(v[x] >= v[y] ? 1u : 0u);
                        v[x] = (uint8_t)(v[x] - v[y]); v[15] = nb;
                        break;
                    }
                    case 0x06: {
                        uint8_t lsb = (uint8_t)(v[x] & 1u);
                        v[x] = (uint8_t)(v[x] >> 1); v[15] = lsb;
                        break;
                    }
                    case 0x07: {
                        uint8_t nb = (uint8_t)(v[y] >= v[x] ? 1u : 0u);
                        v[x] = (uint8_t)(v[y] - v[x]); v[15] = nb;
                        break;
                    }
                    case 0x0E: {
                        uint8_t msb = (uint8_t)((v[x] >> 7) & 1u);
                        v[x] = (uint8_t)(v[x] << 1); v[15] = msb;
                        break;
                    }
                    default: break;
                }
                break;
            }
            case 0x09:
                if (v[x] != v[op_lo >> 4]) cur_pc = (uint16_t)((cur_pc + 2u) & 0x0FFFu);
                break;
            case 0x0A:
                reg_i = (uint16_t)(((uint16_t)x << 8) | op_lo);
                break;
            case 0x0B:
                cur_pc = (uint16_t)(((((uint16_t)x << 8) | op_lo) + (uint16_t)v[0]) & 0x0FFFu);
                break;
            case 0x0C:
                v[x] = (uint8_t)(next_rand() & op_lo);
                break;
            case 0x0D:
                draw_sprite(v[x], v[op_lo >> 4], (uint8_t)(op_lo & 0x0Fu));
                break;
            case 0x0E: {
                uint8_t k = (uint8_t)(v[x] & 0x0Fu);
                uint8_t pressed = (uint8_t)((keys >> k) & 1u);
                if (op_lo == 0x9Eu && pressed)  cur_pc = (uint16_t)((cur_pc + 2u) & 0x0FFFu);
                if (op_lo == 0xA1u && !pressed) cur_pc = (uint16_t)((cur_pc + 2u) & 0x0FFFu);
                break;
            }
            case 0x0F:
                if (op_lo == 0x07u) {
                    v[x] = dt;
                    if (dt > 0u && ops >= 4u) ops = max_ops; /* Yield DT-polling slice cleanly */
                } else if (op_lo == 0x15u) {
                    dt = v[x];
                } else if (op_lo == 0x18u) {
                    st = v[x];
                    sync_audio((uint8_t)(st > 0u));
                } else if (op_lo == 0x29u) {
                    reg_i = (uint16_t)(0x0050u + (uint16_t)(v[x] & 0x0Fu) * 5u);
                } else if (op_lo == 0x1Eu) {
                    reg_i = (uint16_t)((reg_i + (uint16_t)v[x]) & 0x0FFFu);
                } else if (op_lo == 0x0Au) {
                    wait_key_reg = x;
                    ops = max_ops;
                } else if (op_lo == 0x30u) {
                    reg_i = (uint16_t)(0x00A0u + (uint16_t)(v[x] & 0x0Fu) * 10u);
                } else if (op_lo == 0x33u) {
                    uint8_t val = v[x];
                    c8_mem[reg_i & 0x0FFFu] = (uint8_t)(val / 100u);
                    c8_mem[(reg_i + 1u) & 0x0FFFu] = (uint8_t)((val / 10u) % 10u);
                    c8_mem[(reg_i + 2u) & 0x0FFFu] = (uint8_t)(val % 10u);
                } else if (op_lo == 0x55u) {
                    uint8_t ri;
                    for (ri = 0u; ri <= x; ri++) c8_mem[(reg_i + ri) & 0x0FFFu] = v[ri];
                } else if (op_lo == 0x65u) {
                    uint8_t ri;
                    for (ri = 0u; ri <= x; ri++) v[ri] = c8_mem[(reg_i + ri) & 0x0FFFu];
                } else if (op_lo == 0x75u) {
                    uint8_t ri, lim = (x > 7u) ? 7u : x;
                    for (ri = 0u; ri <= lim; ri++) rpl[ri] = v[ri];
                } else if (op_lo == 0x85u) {
                    uint8_t ri, lim = (x > 7u) ? 7u : x;
                    for (ri = 0u; ri <= lim; ri++) v[ri] = rpl[ri];
                }
                break;
            default: break;
        }
    }
    pc = cur_pc;
}

static void wr16(uint8_t *dst, uint16_t val) {
    dst[0] = (uint8_t)(val & 0xFFu);
    dst[1] = (uint8_t)((val >> 8) & 0xFFu);
}

/* Native C scaled 1bpp -> 4bpp blit via COPROC_FB_OP_BITMAP_SCALE (0x23)!
 * Diffs c8_vram vs prev_vram to compute exact dirty_lo/dirty_hi mask, then renders
 * ALL changed rows (up to full 64x32 or 128x64 -> 160x192) in ONE single C call! */
static void render_c8_native(void) {
    uint32_t dlo = 0u, dhi = 0u;
    uint8_t total_rows = hires ? 64u : 32u;
    uint8_t y;

    if (force_vram_all) {
        dlo = 0xFFFFFFFFu;
        dhi = hires ? 0xFFFFFFFFu : 0u;
        memcpy(prev_vram, c8_vram, hires ? 1024u : 256u);
        for (y = 0u; y < 6u; y++) acc_dirty[y] = 0xFFu;
        force_vram_all = 0u;
    } else if (vram_dirty_lo || vram_dirty_hi) {
        for (y = 0u; y < total_rows; y++) {
            uint32_t bit = (y < 32u) ? ((uint32_t)1u << y) : ((uint32_t)1u << (y - 32u));
            if (y < 32u) { if ((vram_dirty_lo & bit) == 0u) continue; }
            else         { if ((vram_dirty_hi & bit) == 0u) continue; }
            if (!hires) {
                uint32_t *cv = (uint32_t *)(c8_vram + ((uint16_t)y << 3));
                uint32_t *pv = (uint32_t *)(prev_vram + ((uint16_t)y << 3));
                if (cv[0] == pv[0] && cv[1] == pv[1]) continue;
                pv[0] = cv[0]; pv[1] = cv[1];
                dlo |= bit;
                uint8_t y0 = (uint8_t)(y * 6u);
                uint8_t sa = (uint8_t)(y0 >> 2);
                uint8_t sb = (uint8_t)((y0 + 3u) >> 2);
                uint8_t sc = (uint8_t)((y0 + 5u) >> 2);
                acc_dirty[sa >> 3] |= (uint8_t)(1u << (sa & 7u));
                acc_dirty[sb >> 3] |= (uint8_t)(1u << (sb & 7u));
                acc_dirty[sc >> 3] |= (uint8_t)(1u << (sc & 7u));
            } else {
                uint32_t *cv = (uint32_t *)(c8_vram + ((uint16_t)y << 4));
                uint32_t *pv = (uint32_t *)(prev_vram + ((uint16_t)y << 4));
                if (cv[0] == pv[0] && cv[1] == pv[1] && cv[2] == pv[2] && cv[3] == pv[3]) continue;
                pv[0] = cv[0]; pv[1] = cv[1]; pv[2] = cv[2]; pv[3] = cv[3];
                if (y < 32u) dlo |= bit; else dhi |= bit;
                uint8_t y0 = (uint8_t)(y * 3u);
                uint8_t sa = (uint8_t)(y0 >> 2);
                uint8_t sb = (uint8_t)((y0 + 2u) >> 2);
                acc_dirty[sa >> 3] |= (uint8_t)(1u << (sa & 7u));
                acc_dirty[sb >> 3] |= (uint8_t)(1u << (sb & 7u));
            }
        }
    }
    vram_dirty_lo = 0u;
    vram_dirty_hi = 0u;
    if (dlo == 0u && dhi == 0u) return;

    uint8_t bg = (uint8_t)(pal_mode << 1);
    uint8_t fg = (uint8_t)(bg + 1u);
    memset(cmd_buf, 0, 44u);
    cmd_buf[0] = FB_OP_BITMAP_SCALE;
    cmd_buf[1] = SLOT_VM_DATA;
    cmd_buf[2] = BMSCALE_FMT_1BPP;
    cmd_buf[3] = BMSCALE_FLAG_DIRTY;
    wr16(&cmd_buf[4],  (uint16_t)((uint32_t)&c8_vram[0]));
    wr16(&cmd_buf[6],  hires ? 16u : 8u);
    wr16(&cmd_buf[8],  hires ? 128u : 64u);
    wr16(&cmd_buf[10], hires ? 64u : 32u);
    wr16(&cmd_buf[12], 0u);   /* dst_x */
    wr16(&cmd_buf[14], 0u);   /* dst_y */
    wr16(&cmd_buf[16], 160u); /* dst_w */
    wr16(&cmd_buf[18], 192u); /* dst_h */
    wr32(&cmd_buf[20], dlo);
    wr32(&cmd_buf[24], dhi);
    cmd_buf[28] = bg;
    cmd_buf[29] = fg;
    __fb_draw(cmd_buf, 44);
}

int main(void) {
    uint8_t ctl = host_in[4];
    if (!vm_inited || ((ctl & 0x40u) != 0u)) {
        c8_reset();
        return 0;
    }

    uint8_t i;
    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;

    if ((uint8_t)(ctl & 3u) != pal_mode) {
        set_pal_mode((uint8_t)(ctl & 3u));
    }
    if ((ctl & 0x80u) != 0u) {
        vram_dirty_lo = 0xFFFFFFFFu;
        vram_dirty_hi = hires ? 0xFFFFFFFFu : 0u;
        force_vram_all = 1u;
        render_cursor = 0u;
    }

    /* 60 Hz DT & ST timers */
    if (dt > 0u) dt--;
    if (st > 0u) {
        st--;
        if (st == 0u) sync_audio(0u);
    }

    uint16_t keys = (uint16_t)host_in[0] | ((uint16_t)host_in[1] << 8);
    chip8_step(80u, keys);
    prev_keys = keys;
    render_c8_native();

    frame_cnt++;
    host_status[0] = (uint8_t)(frame_cnt & 0xFFu);
    host_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
    host_status[2] = (uint8_t)((frame_cnt >> 16) & 0xFFu);
    host_status[3] = (uint8_t)((frame_cnt >> 24) & 0xFFu);
    for (i = 0u; i < 6u; i++) host_status[4u + i] = acc_dirty[i];
    host_status[10] = (uint8_t)(pc & 0xFFu);
    host_status[11] = (uint8_t)(pc >> 8);
    host_status[12] = st;
    return 0;
}
