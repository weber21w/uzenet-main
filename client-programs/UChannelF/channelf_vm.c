/*
 * channelf_vm.c — Fairchild Channel F (1976) Complete F8 (3850+3851) Emulator in vmcc
 *
 * Wave 1+2 Coprocessor Upgrade:
 *   - O(1) vmcc switch jump tables (LD_CODE16 + JMP_REG) for all F8 opcodes
 *   - Native SYS_MEMOP memset() for VRAM & Cart RAM clearing
 *   - Packed 2bpp 120x64 VRAM (1,920 B vs 8,192 B = saves 6,272 B ESP8266 Arena RAM!)
 *   - Native COPROC_FB_OP_BITMAP_SCALE (0x23) FMT_2BPP_CHUNKY per-palette-band 3:4 H x 3x V
 *     scaler (renders entire 8-color Channel F screen in 1..4 native C calls!)
 */
#include "vmcc.h"
typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;

#define SLOT_VM_DATA          1
#define FB_OP_BITMAP_SCALE    0x23
#define BMSCALE_FMT_2BPP      1
#define BMSCALE_FLAG_DIRTY    0x04

/* APU opcodes */
#define APU_W_TRIGGER 0x01
#define APU_W_PITCH   0x03
#define APU_W_VOL_PAN 0x04
#define APU_W_PARAM   0x05

#define APU_SRC_PULSE 1
#define APU_GATE_ON   1
#define APU_P_DUTY    2

uint8_t  cmd_buf[44];

/* Host <-> VM Interface (piggybacked directly on COPROC_CMD_VM_STEP!) */
/* host_in[0]: P1 Right JetStik (b0=R,b1=L,b2=D,b3=U,b4=CCW,b5=CW,b6=Pull,b7=Push)
 * host_in[1]: P2 Left  JetStik (same 8 bits)
 * host_in[2]: b0=TIME, b1=MODE, b2=HOLD, b3=START, b6=reset_cpu, b7=force_redraw
 * host_in[3]: reserved */
uint8_t  host_in[8];

/* host_status[0..3]: frame_cnt (u32le)
 * host_status[4..9]: dirty_strips[6] (48 bits for 4-line FB strips 0..47)
 * host_status[10..11]: pc0 (debug)
 * host_status[12]: tone_mode (0..3) */
uint8_t  host_status[16];

/* Fairchild F8 (3850) CPU State */
uint8_t  f8_a;
uint8_t  f8_w;    /* b0=S(1=pos), b1=C, b2=Z, b3=O, b4=ICB */
uint8_t  f8_isar; /* 6-bit octal scratchpad pointer */
uint16_t f8_pc0;
uint16_t f8_pc1;
uint16_t f8_dc0;
uint16_t f8_dc1;
uint8_t  f8_r[64];

/* Channel F Hardware State */
uint8_t  port_latch[8];
uint8_t  tone_mode;
uint8_t  vm_inited;
uint32_t frame_cnt;
uint32_t vram_dirty_lo;
uint32_t vram_dirty_hi;
uint8_t  row_p125[64]; /* Column 125 per-row palette bit */
uint8_t  row_p126[64]; /* Column 126 per-row palette bit */

/* 12 KiB Address Space ($0000-$07FF BIOS, $0800-$27FF Cart ROM, $2800-$2FFF Cart RAM) */
uint8_t  cf_mem[12288];
/* Packed 2bpp MSB-first 120x64 visible VRAM (cols 2..121, 30 B/row = 1,920 B!) */
uint8_t  cf_vram[1920];

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void sync_audio(uint8_t mode) {
    if (mode == tone_mode) return;
    tone_mode = mode;
    uint32_t inc = 0u;
    uint8_t vol = 0u;
    if (mode == 1u) { inc = 272973658u; vol = 165u; }
    else if (mode == 2u) { inc = 136486829u; vol = 165u; }
    else if (mode == 3u) { inc = 32756839u;  vol = 165u; }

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

static void vram_set_px(uint8_t x, uint8_t y, uint8_t col) {
    col &= 3u;
    if (x == 125u) {
        row_p125[y] = col;
    } else if (x == 126u) {
        row_p126[y] = col;
    } else if (x >= 2u && x < 122u) {
        uint8_t vx = (uint8_t)(x - 2u);
        uint16_t idx = (uint16_t)((uint16_t)y * 30u + (uint16_t)(vx >> 2));
        uint8_t sh = (uint8_t)((3u - (vx & 3u)) << 1);
        cf_vram[idx] = (uint8_t)((cf_vram[idx] & ~(3u << sh)) | (col << sh));
    } else {
        return;
    }
    if (y < 32u) vram_dirty_lo |= ((uint32_t)1u << y);
    else         vram_dirty_hi |= ((uint32_t)1u << (y - 32u));
}

static void cf_reset(void) {
    f8_a    = 0u;
    f8_w    = 0u;
    f8_isar = 0u;
    f8_pc0  = 0x0000u;
    f8_pc1  = 0x0000u;
    f8_dc0  = 0x0000u;
    f8_dc1  = 0x0000u;
    memset(f8_r, 0, sizeof(f8_r));
    memset(port_latch, 0, sizeof(port_latch));
    memset(row_p125, 0, sizeof(row_p125));
    memset(row_p126, 0, sizeof(row_p126));
    memset(cf_vram, 0, sizeof(cf_vram));
    memset(cf_mem + 0x2800u, 0, 2048u);
    vram_dirty_lo = 0xFFFFFFFFu;
    vram_dirty_hi = 0xFFFFFFFFu;
    frame_cnt = 0u;
    tone_mode = 0xFFu;
    apu_init();
    sync_audio(0u);
    vm_inited = 1u;
}

static uint8_t mem_rd(uint16_t addr) {
    if (addr < 12288u) return cf_mem[addr];
    return 0xFFu;
}

static void mem_wr(uint16_t addr, uint8_t val) {
    if (addr >= 0x2800u && addr < 0x3000u) cf_mem[addr] = val;
}

static uint8_t f8_get_reg(uint8_t idx) {
    if (idx < 12u) return f8_r[idx];
    uint8_t a = (uint8_t)(f8_isar & 0x3Fu);
    uint8_t v = f8_r[a];
    if (idx == 13u) {
        f8_isar = (uint8_t)((f8_isar & 0x38u) | ((f8_isar + 1u) & 0x07u));
    } else if (idx == 14u) {
        f8_isar = (uint8_t)((f8_isar & 0x38u) | ((f8_isar - 1u) & 0x07u));
    }
    return v;
}

static void f8_set_reg(uint8_t idx, uint8_t v) {
    if (idx < 12u) { f8_r[idx] = v; return; }
    if (idx == 15u) return;
    uint8_t a = (uint8_t)(f8_isar & 0x3Fu);
    f8_r[a] = v;
    if (idx == 13u) {
        f8_isar = (uint8_t)((f8_isar & 0x38u) | ((f8_isar + 1u) & 0x07u));
    } else if (idx == 14u) {
        f8_isar = (uint8_t)((f8_isar & 0x38u) | ((f8_isar - 1u) & 0x07u));
    }
}

static void f8_set_sz(uint8_t v) {
    uint8_t w = (uint8_t)(f8_w & 0x10u);
    if (v == 0u) w |= 0x04u;
    if ((v & 0x80u) == 0u) w |= 0x01u;
    f8_w = w;
}

static uint8_t f8_add(uint8_t a, uint8_t b, uint8_t cin) {
    uint16_t sum = (uint16_t)a + (uint16_t)b + (uint16_t)cin;
    uint8_t r = (uint8_t)(sum & 0xFFu);
    uint8_t w = (uint8_t)(f8_w & 0x10u);
    if (r == 0u) w |= 0x04u;
    if ((r & 0x80u) == 0u) w |= 0x01u;
    if (sum > 0xFFu) w |= 0x02u;
    if (((~(uint8_t)(a ^ b)) & (uint8_t)(a ^ r) & 0x80u) != 0u) w |= 0x08u;
    f8_w = w;
    return r;
}

static uint8_t f8_add_bcd(uint8_t a, uint8_t b) {
    uint8_t lo = (uint8_t)((a & 0x0Fu) + (b & 0x0Fu));
    uint8_t c_lo = (lo > 9u) ? 1u : 0u;
    if (c_lo) lo = (uint8_t)(lo + 6u);
    uint8_t hi = (uint8_t)((a >> 4) + (b >> 4) + c_lo);
    uint8_t c_hi = (hi > 9u) ? 1u : 0u;
    if (c_hi) hi = (uint8_t)(hi + 6u);
    uint8_t r = (uint8_t)(((hi & 0x0Fu) << 4) | (lo & 0x0Fu));
    uint8_t w = (uint8_t)(f8_w & 0x10u);
    if (r == 0u) w |= 0x04u;
    if ((r & 0x80u) == 0u) w |= 0x01u;
    if (c_hi) w |= 0x02u;
    f8_w = w;
    return r;
}

static uint8_t cf_io_in(uint8_t port) {
    if (port == 0u) return (uint8_t)(host_in[2] & 0x0Fu);
    if (port == 1u) return ((port_latch[0] & 0x40u) == 0u) ? host_in[0] : 0u;
    if (port == 4u) return ((port_latch[0] & 0x40u) == 0u) ? host_in[1] : 0u;
    if (port == 5u) return port_latch[5];
    return 0xFFu;
}

static void cf_io_out(uint8_t port, uint8_t val) {
    if (port == 0u) {
        uint8_t old = port_latch[0];
        port_latch[0] = val;
        if (((val & 0x20u) != 0u) && ((old & 0x20u) == 0u)) {
            uint8_t col = (uint8_t)(((uint8_t)(~port_latch[1]) >> 6) & 0x03u);
            uint8_t x   = (uint8_t)((uint8_t)(~port_latch[4]) & 0x7Fu);
            uint8_t y   = (uint8_t)((uint8_t)(~port_latch[5]) & 0x3Fu);
            vram_set_px(x, y, col);
        }
    } else if (port == 1u) {
        port_latch[1] = val;
    } else if (port == 4u) {
        port_latch[4] = val;
    } else if (port == 5u) {
        port_latch[5] = val;
        sync_audio((uint8_t)((val >> 6) & 0x03u));
    }
}

static uint8_t fetch8(void) {
    uint8_t b = mem_rd(f8_pc0);
    f8_pc0 = (uint16_t)(f8_pc0 + 1u);
    return b;
}

static uint16_t fetch16(void) {
    uint8_t hi = fetch8();
    uint8_t lo = fetch8();
    return (uint16_t)(((uint16_t)hi << 8) | (uint16_t)lo);
}

/* Execute Fairchild F8 instructions using O(1) vmcc switch jump tables */
static void f8_run_cycles(uint16_t budget) {
    uint16_t ran = 0u;
    uint16_t ops = 0u;
    while (ran < budget && ops < 260u) {
        if (f8_pc0 < 0x0200u && cf_mem[0] == 0x1Au) {
            if (f8_pc0 == 0x008Fu) {
                f8_r[5] = 0u; f8_r[6] = 0u;
                f8_pc0 = f8_pc1;
                break;
            }
            if (f8_pc0 == 0x00D0u) {
                uint8_t col = (uint8_t)(((uint8_t)(~f8_r[3]) >> 6) & 0x03u);
                uint8_t packed = (uint8_t)(col | (col << 2) | (col << 4) | (col << 6));
                memset(cf_vram, packed, sizeof(cf_vram));
                memset(row_p125, (uint8_t)((f8_r[4] & 1u) ? 2u : 0u), 64u);
                memset(row_p126, (uint8_t)((f8_r[4] & 2u) ? 2u : 0u), 64u);
                vram_dirty_lo = 0xFFFFFFFFu;
                vram_dirty_hi = 0xFFFFFFFFu;
                f8_pc0 = f8_pc1;
                break;
            }
            if (f8_pc0 == 0x0150u) {
                uint8_t col = (uint8_t)(((uint8_t)(~f8_r[3]) >> 6) & 0x03u);
                uint8_t x0 = f8_r[1], y0 = f8_r[2], w = f8_r[4], h = f8_r[5];
                uint8_t dy, dx;
                for (dy = 0u; dy < h; dy++) {
                    uint8_t yy = (uint8_t)((y0 + dy) & 0x3Fu);
                    for (dx = 0u; dx < w; dx++) {
                        vram_set_px((uint8_t)((x0 + dx) & 0x7Fu), yy, col);
                    }
                }
                sync_audio((uint8_t)((f8_r[8] >> 6) & 0x03u));
                f8_pc0 = f8_pc1;
                ran = (uint16_t)(ran + 40u);
                ops = (uint16_t)(ops + 16u + (uint16_t)(((uint16_t)w * (uint16_t)h) >> 3));
                continue;
            }
        }
        uint8_t op = fetch8();
        uint8_t hi = (uint8_t)(op >> 4);
        uint8_t lo = (uint8_t)(op & 0x0Fu);
        ops++;

        switch (hi) {
        case 0x00:
            switch (lo) {
            case 0x00: f8_a = f8_r[12]; ran = (uint16_t)(ran + 4u); break;
            case 0x01: f8_a = f8_r[13]; ran = (uint16_t)(ran + 4u); break;
            case 0x02: f8_a = f8_r[14]; ran = (uint16_t)(ran + 4u); break;
            case 0x03: f8_a = f8_r[15]; ran = (uint16_t)(ran + 4u); break;
            case 0x04: f8_r[12] = f8_a; ran = (uint16_t)(ran + 4u); break;
            case 0x05: f8_r[13] = f8_a; ran = (uint16_t)(ran + 4u); break;
            case 0x06: f8_r[14] = f8_a; ran = (uint16_t)(ran + 4u); break;
            case 0x07: f8_r[15] = f8_a; ran = (uint16_t)(ran + 4u); break;
            case 0x08: f8_r[12] = (uint8_t)(f8_pc1 >> 8); f8_r[13] = (uint8_t)f8_pc1; ran = (uint16_t)(ran + 16u); break;
            case 0x09: f8_pc1 = (uint16_t)(((uint16_t)f8_r[12] << 8) | f8_r[13]); ran = (uint16_t)(ran + 16u); break;
            case 0x0A: f8_a = (uint8_t)(f8_isar & 0x3Fu); ran = (uint16_t)(ran + 4u); break;
            case 0x0B: f8_isar = (uint8_t)(f8_a & 0x3Fu); ran = (uint16_t)(ran + 4u); break;
            case 0x0C: f8_pc1 = f8_pc0; f8_pc0 = (uint16_t)(((uint16_t)f8_r[14] << 8) | f8_r[15]); ran = (uint16_t)(ran + 16u); break;
            case 0x0D: f8_pc0 = (uint16_t)(((uint16_t)f8_r[14] << 8) | f8_r[15]); ran = (uint16_t)(ran + 16u); break;
            case 0x0E: f8_r[14] = (uint8_t)(f8_dc0 >> 8); f8_r[15] = (uint8_t)f8_dc0; ran = (uint16_t)(ran + 16u); break;
            default:   f8_dc0 = (uint16_t)(((uint16_t)f8_r[14] << 8) | f8_r[15]); ran = (uint16_t)(ran + 16u); break;
            }
            break;
        case 0x01:
            switch (lo) {
            case 0x00: f8_dc0 = (uint16_t)(((uint16_t)f8_r[10] << 8) | f8_r[11]); ran = (uint16_t)(ran + 16u); break;
            case 0x01: f8_r[10] = (uint8_t)(f8_dc0 >> 8); f8_r[11] = (uint8_t)f8_dc0; ran = (uint16_t)(ran + 16u); break;
            case 0x02: f8_a = (uint8_t)(f8_a >> 1); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); break;
            case 0x03: f8_a = (uint8_t)(f8_a << 1); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); break;
            case 0x04: f8_a = (uint8_t)(f8_a >> 4); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); break;
            case 0x05: f8_a = (uint8_t)(f8_a << 4); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); break;
            case 0x06: f8_a = mem_rd(f8_dc0); f8_dc0++; ran = (uint16_t)(ran + 10u); break;
            case 0x07: mem_wr(f8_dc0, f8_a); f8_dc0++; ran = (uint16_t)(ran + 10u); break;
            case 0x08: f8_a = (uint8_t)(~f8_a); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); break;
            case 0x09: f8_a = f8_add(f8_a, (uint8_t)((f8_w >> 1) & 1u), 0u); ran = (uint16_t)(ran + 4u); break;
            case 0x0A: f8_w = (uint8_t)(f8_w & ~0x10u); ran = (uint16_t)(ran + 4u); break;
            case 0x0B: f8_w = (uint8_t)(f8_w | 0x10u);  ran = (uint16_t)(ran + 4u); break;
            case 0x0C: f8_pc0 = f8_pc1; ran = (uint16_t)(ran + 8u); break;
            case 0x0D: f8_w = (uint8_t)(f8_r[9] & 0x1Fu); ran = (uint16_t)(ran + 4u); break;
            case 0x0E: f8_r[9] = (uint8_t)(f8_w & 0x1Fu); ran = (uint16_t)(ran + 4u); break;
            default:   f8_a = f8_add(f8_a, 1u, 0u); ran = (uint16_t)(ran + 4u); break;
            }
            break;
        case 0x02:
            switch (lo) {
            case 0x00: f8_a = fetch8(); ran = (uint16_t)(ran + 10u); break;
            case 0x01: f8_a = (uint8_t)(f8_a & fetch8()); f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); break;
            case 0x02: f8_a = (uint8_t)(f8_a | fetch8()); f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); break;
            case 0x03: f8_a = (uint8_t)(f8_a ^ fetch8()); f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); break;
            case 0x04: f8_a = f8_add(f8_a, fetch8(), 0u); ran = (uint16_t)(ran + 10u); break;
            case 0x05: (void)f8_add(fetch8(), (uint8_t)(~f8_a), 1u); ran = (uint16_t)(ran + 10u); break;
            case 0x06: f8_a = cf_io_in(fetch8()); f8_set_sz(f8_a); ran = (uint16_t)(ran + 16u); break;
            case 0x07: cf_io_out(fetch8(), f8_a); ran = (uint16_t)(ran + 16u); break;
            case 0x08: { uint16_t t = fetch16(); f8_pc1 = f8_pc0; f8_pc0 = t; f8_a = (uint8_t)(t >> 8); ran = (uint16_t)(ran + 26u); break; }
            case 0x09: { uint16_t t = fetch16(); f8_pc0 = t; f8_a = (uint8_t)(t >> 8); ran = (uint16_t)(ran + 22u); break; }
            case 0x0A: f8_dc0 = fetch16(); ran = (uint16_t)(ran + 24u); break;
            case 0x0C: { uint16_t t = f8_dc0; f8_dc0 = f8_dc1; f8_dc1 = t; ran = (uint16_t)(ran + 8u); break; }
            default:   ran = (uint16_t)(ran + 4u); break;
            }
            break;
        case 0x03: {
            uint8_t v = f8_get_reg(lo);
            uint8_t prev_is = f8_isar;
            if (lo == 13u) f8_isar = (uint8_t)((f8_isar & 0x38u) | ((f8_isar - 1u) & 0x07u));
            else if (lo == 14u) f8_isar = (uint8_t)((f8_isar & 0x38u) | ((f8_isar + 1u) & 0x07u));
            v = f8_add(v, 0xFFu, 0u);
            if (lo < 12u) f8_r[lo] = v;
            else if (lo < 15u) f8_r[f8_isar & 0x3Fu] = v;
            f8_isar = prev_is;
            ran = (uint16_t)(ran + 6u);
            break;
        }
        case 0x04: f8_a = f8_get_reg(lo); ran = (uint16_t)(ran + 4u); break;
        case 0x05: f8_set_reg(lo, f8_a); ran = (uint16_t)(ran + 4u); break;
        case 0x06:
            if (lo < 8u) f8_isar = (uint8_t)((f8_isar & 0x07u) | (lo << 3));
            else         f8_isar = (uint8_t)((f8_isar & 0x38u) | (lo & 0x07u));
            ran = (uint16_t)(ran + 4u);
            break;
        case 0x07: f8_a = lo; ran = (uint16_t)(ran + 4u); break;
        case 0x08:
            if (lo < 8u) {
                uint16_t base = f8_pc0;
                uint8_t disp = fetch8();
                if ((f8_w & lo) != 0u) {
                    int16_t s = (disp & 0x80u) ? (int16_t)((int16_t)disp - 256) : (int16_t)disp;
                    f8_pc0 = (uint16_t)(base + (uint16_t)s);
                    ran = (uint16_t)(ran + 14u);
                } else {
                    ran = (uint16_t)(ran + 12u);
                }
            } else {
                switch (lo) {
                case 0x08: f8_a = f8_add(f8_a, mem_rd(f8_dc0), 0u); f8_dc0++; ran = (uint16_t)(ran + 10u); break;
                case 0x09: f8_a = f8_add_bcd(f8_a, mem_rd(f8_dc0)); f8_dc0++; ran = (uint16_t)(ran + 10u); break;
                case 0x0A: f8_a = (uint8_t)(f8_a & mem_rd(f8_dc0)); f8_dc0++; f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); break;
                case 0x0B: f8_a = (uint8_t)(f8_a | mem_rd(f8_dc0)); f8_dc0++; f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); break;
                case 0x0C: f8_a = (uint8_t)(f8_a ^ mem_rd(f8_dc0)); f8_dc0++; f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); break;
                case 0x0D: (void)f8_add(mem_rd(f8_dc0), (uint8_t)(~f8_a), 1u); f8_dc0++; ran = (uint16_t)(ran + 10u); break;
                case 0x0E: {
                    int16_t s = (f8_a & 0x80u) ? (int16_t)((int16_t)f8_a - 256) : (int16_t)f8_a;
                    f8_dc0 = (uint16_t)(f8_dc0 + (uint16_t)s);
                    ran = (uint16_t)(ran + 10u);
                    break;
                }
                default: {
                    uint16_t base = f8_pc0;
                    uint8_t disp = fetch8();
                    if ((f8_isar & 0x07u) != 7u) {
                        int16_t s = (disp & 0x80u) ? (int16_t)((int16_t)disp - 256) : (int16_t)disp;
                        f8_pc0 = (uint16_t)(base + (uint16_t)s);
                    }
                    ran = (uint16_t)(ran + 10u);
                    break;
                }
                }
            }
            break;
        case 0x09: {
            uint16_t base = f8_pc0;
            uint8_t disp = fetch8();
            if ((f8_w & lo) == 0u) {
                int16_t s = (disp & 0x80u) ? (int16_t)((int16_t)disp - 256) : (int16_t)disp;
                f8_pc0 = (uint16_t)(base + (uint16_t)s);
                ran = (uint16_t)(ran + 14u);
            } else {
                ran = (uint16_t)(ran + 12u);
            }
            break;
        }
        case 0x0A: f8_a = cf_io_in(lo); if (lo > 1u) f8_set_sz(f8_a); ran = (uint16_t)(ran + 8u); break;
        case 0x0B: cf_io_out(lo, f8_a); ran = (uint16_t)(ran + 8u); break;
        case 0x0C: f8_a = f8_add(f8_a, f8_get_reg(lo), 0u); ran = (uint16_t)(ran + 4u); break;
        case 0x0D: f8_a = f8_add_bcd(f8_a, f8_get_reg(lo)); ran = (uint16_t)(ran + 8u); break;
        case 0x0E: f8_a = (uint8_t)(f8_a ^ f8_get_reg(lo)); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); break;
        default:   f8_a = (uint8_t)(f8_a & f8_get_reg(lo)); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); break;
        }
    }
}

static uint8_t row_psel(uint8_t y) {
    return (uint8_t)(((row_p125[y] & 2u) >> 1) | (row_p126[y] & 2u));
}

/* Native COPROC_FB_OP_BITMAP_SCALE (0x23) per-palette-band 120x64 2bpp -> 160x192 4bpp! */
static void blit_vram_native(void) {
    uint8_t y = 0u;
    while (y < 64u) {
        uint8_t psel = row_psel(y);
        uint8_t y1 = (uint8_t)(y + 1u);
        while (y1 < 64u && row_psel(y1) == psel) y1++;

        uint8_t h = (uint8_t)(y1 - y);
        /* Build relative dirty bitmask [0..h-1] for this palette band */
        uint32_t dlo = 0u, dhi = 0u;
        uint8_t ry;
        for (ry = 0u; ry < h; ry++) {
            uint8_t sy = (uint8_t)(y + ry);
            uint8_t dirty = (sy < 32u) ? (uint8_t)((vram_dirty_lo >> sy) & 1u)
                                       : (uint8_t)((vram_dirty_hi >> (sy - 32u)) & 1u);
            if (dirty) {
                if (ry < 32u) dlo |= ((uint32_t)1u << ry);
                else          dhi |= ((uint32_t)1u << (ry - 32u));
            }
        }
        if (dlo != 0u || dhi != 0u) {
            uint16_t soff = (uint16_t)((uint32_t)(cf_vram + (uint16_t)y * 30u));
            memset(cmd_buf, 0, 44u);
            cmd_buf[0]  = FB_OP_BITMAP_SCALE;
            cmd_buf[1]  = SLOT_VM_DATA;
            cmd_buf[2]  = BMSCALE_FMT_2BPP;
            cmd_buf[3]  = BMSCALE_FLAG_DIRTY;
            cmd_buf[4]  = (uint8_t)(soff & 0xFFu);
            cmd_buf[5]  = (uint8_t)((soff >> 8) & 0xFFu);
            cmd_buf[6]  = 30u;  cmd_buf[7]  = 0u;
            cmd_buf[8]  = 120u; cmd_buf[9]  = 0u;
            cmd_buf[10] = h;    cmd_buf[11] = 0u;
            cmd_buf[12] = 0u;   cmd_buf[13] = 0u;
            cmd_buf[14] = (uint8_t)(y * 3u); cmd_buf[15] = 0u;
            cmd_buf[16] = 160u; cmd_buf[17] = 0u;
            cmd_buf[18] = (uint8_t)(h * 3u); cmd_buf[19] = 0u;
            wr32(&cmd_buf[20], dlo);
            wr32(&cmd_buf[24], dhi);
            if (psel == 0u) {
                cmd_buf[28] = 0u; cmd_buf[29] = 1u; cmd_buf[30] = 1u; cmd_buf[31] = 1u;
            } else {
                cmd_buf[28] = (psel == 1u) ? 5u : ((psel == 2u) ? 6u : 7u);
                cmd_buf[29] = 4u; cmd_buf[30] = 2u; cmd_buf[31] = 3u;
            }
            __fb_draw(cmd_buf, 44);
        }
        y = y1;
    }
    vram_dirty_lo = 0u;
    vram_dirty_hi = 0u;
}

int main(void) {
    uint8_t force = (uint8_t)((host_in[2] & 0x80u) != 0u);

    if (!vm_inited || ((host_in[2] & 0x40u) != 0u)) {
        cf_reset();
        return 0;
    }

    if (force) {
        vram_dirty_lo = 0xFFFFFFFFu;
        vram_dirty_hi = 0xFFFFFFFFu;
    }

    /* Full F8 frame slice + native 1..4-call BITMAP_SCALE commit during DEFER_RSP active video! */
    f8_run_cycles(12000u);
    uint8_t dirty_byte = 0u;
    if (vram_dirty_lo != 0u || vram_dirty_hi != 0u) {
        blit_vram_native();
        dirty_byte = 0xFFu;
    }

    frame_cnt++;
    host_status[0] = (uint8_t)(frame_cnt & 0xFFu);
    host_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
    host_status[2] = (uint8_t)((frame_cnt >> 16) & 0xFFu);
    host_status[3] = (uint8_t)((frame_cnt >> 24) & 0xFFu);
    memset(host_status + 4u, dirty_byte, 6u);
    host_status[10] = (uint8_t)(f8_pc0 & 0xFFu);
    host_status[11] = (uint8_t)(f8_pc0 >> 8);
    host_status[12] = tone_mode;
    return 0;
}
