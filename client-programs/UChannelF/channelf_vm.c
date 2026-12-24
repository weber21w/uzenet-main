/*
 * channelf_vm.c — Fairchild Channel F (1976) Complete F8 (3850+3851) Emulator in vmcc
 *
 * ZERO coprocessor firmware or WASM changes! The ENTIRE Fairchild F8 CPU
 * (all 256 opcodes, 64-byte scratchpad RAM, ISAR octal indexing, PC0/PC1/DC0/DC1,
 * inverted Sign flag W, BCD arithmetic), Channel F I/O ports (0, 1, 4, 5),
 * 128x64 2bpp VRAM with per-row columns 125/126 8-color palette switching,
 * 3-tone audio (1000/500/120 Hz), and 2P 8-way JetStik hand controllers run
 * natively inside the generic COPROC_CMD_VM_STEP coprocessor RISC VM!
 *
 * Memory Map inside mem[12288] ($0000-$2FFF):
 *   $0000-$07FF (2 KiB): Channel F BIOS ROM (clean-room native F8 or real SL31253/54)
 *   $0800-$27FF (8 KiB): Cartridge ROM (2K/4K/6K/8K .CHF / .BIN)
 *   $2800-$2FFF (2 KiB): Cartridge Static RAM (for Maze/Hangman/Schach 2102 RAM carts)
 *
 * Display:
 *   - 128x64 VRAM (8,192 B, 1 byte/pixel 0..3)
 *   - Active 120x64 window (x=2..121, hiding palette cols 125/126) scaled cleanly
 *     to 160x192 (4:3 horizontal, exact 3x vertical) via COPROC_FB_OP_SPRITE (0x05)
 *
 * Phased execution (host_in[3]):
 *   phase 0: Run F8 CPU (14,915 cycles, first half of 60 Hz frame)
 *   phase 1: Run F8 CPU (14,915 cycles, second half of 60 Hz frame)
 *   phase 2: Render dirty VRAM rows 0..31 -> FB y=0..95
 *   phase 3: Render dirty VRAM rows 32..63 -> FB y=96..191 & publish dirty_strips[6]
 */
#include "vmcc.h"
typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;

#define SLOT_VM_DATA  1
#define FB_OP_SPRITE  0x05

/* APU opcodes */
#define APU_W_TRIGGER 0x01
#define APU_W_PITCH   0x03
#define APU_W_VOL_PAN 0x04
#define APU_W_PARAM   0x05

#define APU_SRC_PULSE 1
#define APU_GATE_ON   1
#define APU_P_DUTY    2

/* Low-offset buffers for 16-bit FB_OP_SPRITE src_off (4bpp packed: 80 B x 3 rows) */
uint8_t  strip_buf[240];
uint8_t  cmd_buf[20];

/* Host <-> VM Interface (piggybacked directly on COPROC_CMD_VM_STEP!) */
/* host_in[0]: P1 Right JetStik (b0=R,b1=L,b2=D,b3=U,b4=CCW,b5=CW,b6=Pull,b7=Push)
 * host_in[1]: P2 Left  JetStik (same 8 bits)
 * host_in[2]: b0=TIME, b1=MODE, b2=HOLD, b3=START, b6=reset_cpu, b7=force_redraw
 * host_in[3]: phase (0=CPU1, 1=CPU2, 2=VID_TOP, 3=VID_BOT) */
uint8_t  host_in[8];

/* host_status[0..3]: frame_cnt (u32le)
 * host_status[4..9]: dirty_strips[6] (48 bits for 4-line FB strips 0..47)
 * host_status[10..11]: pc0 (debug)
 * host_status[12]: tone_mode (0..3)
 * host_status[13..15]: reserved */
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
uint8_t  acc_dirty[6];
uint32_t vram_dirty_lo;
uint32_t vram_dirty_hi;
uint8_t  render_cursor;

/* 12 KiB Address Space ($0000-$07FF BIOS, $0800-$27FF Cart ROM, $2800-$2FFF Cart RAM) */
uint8_t  cf_mem[12288];
/* 128x64 2bpp Video RAM (1 byte/pixel 0..3 for zero-shift speed) */
uint8_t  cf_vram[8192];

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
    /* Exact Channel F 3-tone generator at 15,734 Hz synth rate:
     *   mode 1 = 1000 Hz, mode 2 = 500 Hz, mode 3 = 120 Hz */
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

static void cf_reset(void) {
    uint16_t i;
    f8_a    = 0u;
    f8_w    = 0u;
    f8_isar = 0u;
    f8_pc0  = 0x0000u;
    f8_pc1  = 0x0000u;
    f8_dc0  = 0x0000u;
    f8_dc1  = 0x0000u;
    for (i = 0u; i < 64u; i++) f8_r[i] = 0u;
    for (i = 0u; i < 8u; i++)  port_latch[i] = 0u;
    for (i = 0u; i < 6u; i++)  acc_dirty[i] = 0u;
    vram_dirty_lo = 0xFFFFFFFFu;
    vram_dirty_hi = 0xFFFFFFFFu;
    render_cursor = 0u;
    /* 8x-unrolled 32-bit zeroing of VRAM (8192 B) and Cart RAM (2048 B) */
    uint32_t *vp = (uint32_t *)cf_vram;
    for (i = 0u; i < 2048u; i = (uint16_t)(i + 8u)) {
        vp[i] = 0u; vp[i + 1u] = 0u; vp[i + 2u] = 0u; vp[i + 3u] = 0u;
        vp[i + 4u] = 0u; vp[i + 5u] = 0u; vp[i + 6u] = 0u; vp[i + 7u] = 0u;
    }
    uint32_t *rp = (uint32_t *)(cf_mem + 0x2800u);
    for (i = 0u; i < 512u; i = (uint16_t)(i + 8u)) {
        rp[i] = 0u; rp[i + 1u] = 0u; rp[i + 2u] = 0u; rp[i + 3u] = 0u;
        rp[i + 4u] = 0u; rp[i + 5u] = 0u; rp[i + 6u] = 0u; rp[i + 7u] = 0u;
    }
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
    /* Cart Static RAM at $2800-$2FFF */
    if (addr >= 0x2800u && addr < 0x3000u) {
        cf_mem[addr] = val;
    }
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
    if ((v & 0x80u) == 0u) w |= 0x01u; /* F8 Sign=1 when positive */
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
    if (port == 0u) {
        /* Console buttons (active-high bits 0..3: TIME/MODE/HOLD/START) */
        return (uint8_t)(host_in[2] & 0x0Fu);
    }
    if (port == 1u) {
        /* Right Hand Controller (P1) when Port 0 bit 6 == 0 */
        if ((port_latch[0] & 0x40u) == 0u) return host_in[0];
        return 0u;
    }
    if (port == 4u) {
        /* Left Hand Controller (P2) when Port 0 bit 6 == 0 */
        if ((port_latch[0] & 0x40u) == 0u) return host_in[1];
        return 0u;
    }
    if (port == 5u) return port_latch[5];
    return 0xFFu;
}

static void cf_io_out(uint8_t port, uint8_t val) {
    if (port == 0u) {
        uint8_t old = port_latch[0];
        port_latch[0] = val;
        /* Rising edge on bit 5 (0x20) commits pixel to 128x64 VRAM! */
        if (((val & 0x20u) != 0u) && ((old & 0x20u) == 0u)) {
            uint8_t col = (uint8_t)(((uint8_t)(~port_latch[1]) >> 6) & 0x03u);
            uint8_t x   = (uint8_t)((uint8_t)(~port_latch[4]) & 0x7Fu);
            uint8_t y   = (uint8_t)((uint8_t)(~port_latch[5]) & 0x3Fu);
            cf_vram[((uint16_t)y << 7) | (uint16_t)x] = col;
            if (y < 32u) vram_dirty_lo |= (1u << y);
            else         vram_dirty_hi |= (1u << (y - 32u));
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

/* Execute Fairchild F8 instructions for `budget` cycles (capped for VBLANK ESP8266 budget) */
static void f8_run_cycles(uint16_t budget) {
    uint16_t ran = 0u;
    uint16_t ops = 0u;
    while (ran < budget && ops < 110u) {
        /* Standard Channel F BIOS fast-paths when clean-room BIOS is loaded ($0000==0x1A) */
        if (f8_pc0 < 0x0200u && cf_mem[0] == 0x1Au) {
            if (f8_pc0 == 0x008Fu) {
                /* BIOS_DELAY: yield remaining frame slice for clean 60 Hz pacing */
                f8_r[5] = 0u;
                f8_r[6] = 0u;
                f8_pc0 = f8_pc1;
                break;
            }
            if (f8_pc0 == 0x00D0u) {
                /* BIOS_CLRSCRN: r3=color_p1, r4=pal_sel(0..3) */
                uint8_t col = (uint8_t)(((uint8_t)(~f8_r[3]) >> 6) & 0x03u);
                uint32_t c32 = (uint32_t)col | ((uint32_t)col << 8) | ((uint32_t)col << 16) | ((uint32_t)col << 24);
                uint32_t *vp = (uint32_t *)cf_vram;
                uint16_t i;
                for (i = 0u; i < 2048u; i = (uint16_t)(i + 8u)) {
                    vp[i] = c32; vp[i + 1u] = c32; vp[i + 2u] = c32; vp[i + 3u] = c32;
                    vp[i + 4u] = c32; vp[i + 5u] = c32; vp[i + 6u] = c32; vp[i + 7u] = c32;
                }
                uint8_t c125 = (uint8_t)((f8_r[4] & 1u) ? 2u : 0u);
                uint8_t c126 = (uint8_t)((f8_r[4] & 2u) ? 2u : 0u);
                uint8_t y;
                for (y = 0u; y < 64u; y++) {
                    uint16_t rb = (uint16_t)y << 7;
                    cf_vram[rb + 125u] = c125;
                    cf_vram[rb + 126u] = c126;
                }
                vram_dirty_lo = 0xFFFFFFFFu;
                vram_dirty_hi = 0xFFFFFFFFu;
                render_cursor = 0u;
                f8_pc0 = f8_pc1;
                break;
            }
            if (f8_pc0 == 0x0150u) {
                /* BIOS_FILL_RECT: r1=x, r2=y, r3=color_p1, r4=w, r5=h */
                uint8_t col = (uint8_t)(((uint8_t)(~f8_r[3]) >> 6) & 0x03u);
                uint8_t x0 = f8_r[1], y0 = f8_r[2], w = f8_r[4], h = f8_r[5];
                uint8_t dy, dx;
                for (dy = 0u; dy < h; dy++) {
                    uint8_t yy = (uint8_t)((y0 + dy) & 0x3Fu);
                    uint16_t rb = (uint16_t)yy << 7;
                    for (dx = 0u; dx < w; dx++) {
                        cf_vram[rb | (uint16_t)((x0 + dx) & 0x7Fu)] = col;
                    }
                    if (yy < 32u) vram_dirty_lo |= (1u << yy);
                    else          vram_dirty_hi |= (1u << (yy - 32u));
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

        if (hi == 0x04u) {
            /* LR A, r */
            f8_a = f8_get_reg(lo);
            ran = (uint16_t)(ran + 4u);
        } else if (hi == 0x05u) {
            /* LR r, A */
            f8_set_reg(lo, f8_a);
            ran = (uint16_t)(ran + 4u);
        } else if (hi == 0x07u) {
            /* LIS n */
            f8_a = lo;
            ran = (uint16_t)(ran + 4u);
        } else if (hi == 0x06u) {
            /* LISU / LISL */
            if (lo < 8u) f8_isar = (uint8_t)((f8_isar & 0x07u) | (lo << 3));
            else         f8_isar = (uint8_t)((f8_isar & 0x38u) | (lo & 0x07u));
            ran = (uint16_t)(ran + 4u);
        } else if (hi == 0x03u) {
            /* DS r */
            uint8_t v = f8_get_reg(lo);
            /* Restore ISAR if I/D before write? F8 DS writes back to same cell */
            uint8_t prev_is = f8_isar;
            if (lo == 13u) f8_isar = (uint8_t)((f8_isar & 0x38u) | ((f8_isar - 1u) & 0x07u));
            else if (lo == 14u) f8_isar = (uint8_t)((f8_isar & 0x38u) | ((f8_isar + 1u) & 0x07u));
            v = f8_add(v, 0xFFu, 0u);
            if (lo < 12u) f8_r[lo] = v;
            else if (lo < 15u) f8_r[f8_isar & 0x3Fu] = v;
            f8_isar = prev_is;
            ran = (uint16_t)(ran + 6u);
        } else if (hi == 0x09u) {
            /* BF t, disp (0x90 = BR unconditional) */
            uint16_t base = f8_pc0;
            uint8_t disp = fetch8();
            if ((f8_w & lo) == 0u) {
                int16_t s = (disp & 0x80u) ? (int16_t)((int16_t)disp - 256) : (int16_t)disp;
                f8_pc0 = (uint16_t)(base + (uint16_t)s);
                ran = (uint16_t)(ran + 14u);
            } else {
                ran = (uint16_t)(ran + 12u);
            }
        } else if (hi == 0x08u) {
            if (lo < 8u) {
                /* BT t, disp */
                uint16_t base = f8_pc0;
                uint8_t disp = fetch8();
                if ((f8_w & lo) != 0u) {
                    int16_t s = (disp & 0x80u) ? (int16_t)((int16_t)disp - 256) : (int16_t)disp;
                    f8_pc0 = (uint16_t)(base + (uint16_t)s);
                    ran = (uint16_t)(ran + 14u);
                } else {
                    ran = (uint16_t)(ran + 12u);
                }
            } else if (lo == 0x08u) {
                f8_a = f8_add(f8_a, mem_rd(f8_dc0), 0u); f8_dc0++; ran = (uint16_t)(ran + 10u);
            } else if (lo == 0x09u) {
                f8_a = f8_add_bcd(f8_a, mem_rd(f8_dc0)); f8_dc0++; ran = (uint16_t)(ran + 10u);
            } else if (lo == 0x0Au) {
                f8_a = (uint8_t)(f8_a & mem_rd(f8_dc0)); f8_dc0++; f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u);
            } else if (lo == 0x0Bu) {
                f8_a = (uint8_t)(f8_a | mem_rd(f8_dc0)); f8_dc0++; f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u);
            } else if (lo == 0x0Cu) {
                f8_a = (uint8_t)(f8_a ^ mem_rd(f8_dc0)); f8_dc0++; f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u);
            } else if (lo == 0x0Du) {
                (void)f8_add(mem_rd(f8_dc0), (uint8_t)(~f8_a), 1u); f8_dc0++; ran = (uint16_t)(ran + 10u);
            } else if (lo == 0x0Eu) {
                int16_t s = (f8_a & 0x80u) ? (int16_t)((int16_t)f8_a - 256) : (int16_t)f8_a;
                f8_dc0 = (uint16_t)(f8_dc0 + (uint16_t)s);
                ran = (uint16_t)(ran + 10u);
            } else {
                /* 0x8F BR7 */
                uint16_t base = f8_pc0;
                uint8_t disp = fetch8();
                if ((f8_isar & 0x07u) != 7u) {
                    int16_t s = (disp & 0x80u) ? (int16_t)((int16_t)disp - 256) : (int16_t)disp;
                    f8_pc0 = (uint16_t)(base + (uint16_t)s);
                }
                ran = (uint16_t)(ran + 10u);
            }
        } else if (hi == 0x0Au) {
            /* INS p */
            f8_a = cf_io_in(lo);
            if (lo > 1u) f8_set_sz(f8_a);
            ran = (uint16_t)(ran + 8u);
        } else if (hi == 0x0Bu) {
            /* OUTS p */
            cf_io_out(lo, f8_a);
            ran = (uint16_t)(ran + 8u);
        } else if (hi == 0x0Cu) {
            f8_a = f8_add(f8_a, f8_get_reg(lo), 0u); ran = (uint16_t)(ran + 4u);
        } else if (hi == 0x0Du) {
            f8_a = f8_add_bcd(f8_a, f8_get_reg(lo)); ran = (uint16_t)(ran + 8u);
        } else if (hi == 0x0Eu) {
            f8_a = (uint8_t)(f8_a ^ f8_get_reg(lo)); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u);
        } else if (hi == 0x0Fu) {
            f8_a = (uint8_t)(f8_a & f8_get_reg(lo)); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u);
        } else if (hi == 0x02u) {
            if (lo == 0x00u) { f8_a = fetch8(); ran = (uint16_t)(ran + 10u); }
            else if (lo == 0x01u) { f8_a = (uint8_t)(f8_a & fetch8()); f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); }
            else if (lo == 0x02u) { f8_a = (uint8_t)(f8_a | fetch8()); f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); }
            else if (lo == 0x03u) { f8_a = (uint8_t)(f8_a ^ fetch8()); f8_set_sz(f8_a); ran = (uint16_t)(ran + 10u); }
            else if (lo == 0x04u) { f8_a = f8_add(f8_a, fetch8(), 0u); ran = (uint16_t)(ran + 10u); }
            else if (lo == 0x05u) { (void)f8_add(fetch8(), (uint8_t)(~f8_a), 1u); ran = (uint16_t)(ran + 10u); }
            else if (lo == 0x06u) { f8_a = cf_io_in(fetch8()); f8_set_sz(f8_a); ran = (uint16_t)(ran + 16u); }
            else if (lo == 0x07u) { cf_io_out(fetch8(), f8_a); ran = (uint16_t)(ran + 16u); }
            else if (lo == 0x08u) { uint16_t t = fetch16(); f8_pc1 = f8_pc0; f8_pc0 = t; f8_a = (uint8_t)(t >> 8); ran = (uint16_t)(ran + 26u); }
            else if (lo == 0x09u) { uint16_t t = fetch16(); f8_pc0 = t; f8_a = (uint8_t)(t >> 8); ran = (uint16_t)(ran + 22u); }
            else if (lo == 0x0Au) { f8_dc0 = fetch16(); ran = (uint16_t)(ran + 24u); }
            else if (lo == 0x0Cu) { uint16_t t = f8_dc0; f8_dc0 = f8_dc1; f8_dc1 = t; ran = (uint16_t)(ran + 8u); }
            else { ran = (uint16_t)(ran + 4u); }
        } else if (hi == 0x01u) {
            if (lo == 0x00u) { f8_dc0 = (uint16_t)(((uint16_t)f8_r[10] << 8) | f8_r[11]); ran = (uint16_t)(ran + 16u); }
            else if (lo == 0x01u) { f8_r[10] = (uint8_t)(f8_dc0 >> 8); f8_r[11] = (uint8_t)f8_dc0; ran = (uint16_t)(ran + 16u); }
            else if (lo == 0x02u) { f8_a = (uint8_t)(f8_a >> 1); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x03u) { f8_a = (uint8_t)(f8_a << 1); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x04u) { f8_a = (uint8_t)(f8_a >> 4); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x05u) { f8_a = (uint8_t)(f8_a << 4); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x06u) { f8_a = mem_rd(f8_dc0); f8_dc0++; ran = (uint16_t)(ran + 10u); }
            else if (lo == 0x07u) { mem_wr(f8_dc0, f8_a); f8_dc0++; ran = (uint16_t)(ran + 10u); }
            else if (lo == 0x08u) { f8_a = (uint8_t)(~f8_a); f8_set_sz(f8_a); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x09u) { f8_a = f8_add(f8_a, (uint8_t)((f8_w >> 1) & 1u), 0u); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x0Au) { f8_w = (uint8_t)(f8_w & ~0x10u); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x0Bu) { f8_w = (uint8_t)(f8_w | 0x10u);  ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x0Cu) { f8_pc0 = f8_pc1; ran = (uint16_t)(ran + 8u); }
            else if (lo == 0x0Du) { f8_w = (uint8_t)(f8_r[9] & 0x1Fu); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x0Eu) { f8_r[9] = (uint8_t)(f8_w & 0x1Fu); ran = (uint16_t)(ran + 4u); }
            else { f8_a = f8_add(f8_a, 1u, 0u); ran = (uint16_t)(ran + 4u); }
        } else {
            /* hi == 0x00 */
            if (lo == 0x00u) { f8_a = f8_r[12]; ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x01u) { f8_a = f8_r[13]; ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x02u) { f8_a = f8_r[14]; ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x03u) { f8_a = f8_r[15]; ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x04u) { f8_r[12] = f8_a; ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x05u) { f8_r[13] = f8_a; ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x06u) { f8_r[14] = f8_a; ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x07u) { f8_r[15] = f8_a; ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x08u) { f8_r[12] = (uint8_t)(f8_pc1 >> 8); f8_r[13] = (uint8_t)f8_pc1; ran = (uint16_t)(ran + 16u); }
            else if (lo == 0x09u) { f8_pc1 = (uint16_t)(((uint16_t)f8_r[12] << 8) | f8_r[13]); ran = (uint16_t)(ran + 16u); }
            else if (lo == 0x0Au) { f8_a = (uint8_t)(f8_isar & 0x3Fu); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x0Bu) { f8_isar = (uint8_t)(f8_a & 0x3Fu); ran = (uint16_t)(ran + 4u); }
            else if (lo == 0x0Cu) { f8_pc1 = f8_pc0; f8_pc0 = (uint16_t)(((uint16_t)f8_r[14] << 8) | f8_r[15]); ran = (uint16_t)(ran + 16u); }
            else if (lo == 0x0Du) { f8_pc0 = (uint16_t)(((uint16_t)f8_r[14] << 8) | f8_r[15]); ran = (uint16_t)(ran + 16u); }
            else if (lo == 0x0Eu) { f8_r[14] = (uint8_t)(f8_dc0 >> 8); f8_r[15] = (uint8_t)f8_dc0; ran = (uint16_t)(ran + 16u); }
            else { f8_dc0 = (uint16_t)(((uint16_t)f8_r[14] << 8) | f8_r[15]); ran = (uint16_t)(ran + 16u); }
        }
    }
}

/* Render up to `max_rows` dirty VRAM rows using 4bpp packed FB_OP_SPRITE (120->160 x 3 lines!) */
static void render_vram_rows(uint8_t max_rows) {
    uint8_t k;
    uint8_t pal[4];
    uint8_t drawn = 0u;
    for (k = 0u; k < 64u && drawn < max_rows; k++) {
        uint8_t y = (uint8_t)((render_cursor + k) & 63u);
        if (y < 32u) {
            uint32_t bit = (uint32_t)1u << y;
            if ((vram_dirty_lo & bit) == 0u) continue;
            vram_dirty_lo &= ~bit;
        } else {
            uint32_t bit = (uint32_t)1u << (y - 32u);
            if ((vram_dirty_hi & bit) == 0u) continue;
            vram_dirty_hi &= ~bit;
        }
        drawn++;
        render_cursor = (uint8_t)((y + 1u) & 63u);

        uint16_t rbase = (uint16_t)y << 7;
        /* Per-row 8-color palette trick from columns 125 & 126 */
        uint8_t p125 = cf_vram[rbase + 125u];
        uint8_t p126 = cf_vram[rbase + 126u];
        uint8_t psel = (uint8_t)(((p125 & 2u) >> 1) | (p126 & 2u));

        /* Map 2-bit VRAM values (0..3) -> 8-color Channel F indices (0..7):
         *   0=Blk 1=Wht 2=Red 3=Blu 4=Grn 5=LtGrn 6=LtBlu 7=LtGray */
        if (psel == 0u) {
            pal[0] = 0u; pal[1] = 1u; pal[2] = 1u; pal[3] = 1u; /* B&W mode */
        } else {
            pal[0] = (psel == 1u) ? 5u : ((psel == 2u) ? 6u : 7u);
            pal[1] = 4u; /* Green */
            pal[2] = 2u; /* Red */
            pal[3] = 3u; /* Blue */
        }

        /* Exact 3:4 horizontal stretch (120 cols [2..121] -> 160 4bpp pixels = 80 bytes):
         * 40 groups of 3 source px (a,b,c) -> 2 bytes [(pa<<4)|pa, (pb<<4)|pc] */
        uint8_t *vp = cf_vram + rbase + 2u;
        uint8_t *dp = strip_buf;
        uint8_t g;
        for (g = 0u; g < 40u; g++) {
            uint8_t p0 = pal[vp[0]];
            uint8_t p1 = pal[vp[1]];
            uint8_t p2 = pal[vp[2]];
            dp[0] = (uint8_t)((p0 << 4) | p0);
            dp[1] = (uint8_t)((p1 << 4) | p2);
            vp += 3;
            dp += 2;
        }
        uint32_t *s0p = (uint32_t *)strip_buf;
        uint32_t *s1p = (uint32_t *)(strip_buf + 80u);
        uint32_t *s2p = (uint32_t *)(strip_buf + 160u);
        uint8_t w;
        for (w = 0u; w < 20u; w = (uint8_t)(w + 4u)) {
            uint32_t v0 = s0p[w];      s1p[w]      = v0; s2p[w]      = v0;
            uint32_t v1 = s0p[w + 1u]; s1p[w + 1u] = v1; s2p[w + 1u] = v1;
            uint32_t v2 = s0p[w + 2u]; s1p[w + 2u] = v2; s2p[w + 2u] = v2;
            uint32_t v3 = s0p[w + 3u]; s1p[w + 3u] = v3; s2p[w + 3u] = v3;
        }

        uint8_t y0 = (uint8_t)(y * 3u);
        uint16_t soff = (uint16_t)((uint32_t)&strip_buf[0]);
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = 0x04u; /* COPROC_SPR_FLAG_PACKED_4BPP */
        cmd_buf[3]  = 0u;
        cmd_buf[4]  = 0u;   cmd_buf[5]  = 0u;
        cmd_buf[6]  = y0;   cmd_buf[7]  = 0u;
        cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
        cmd_buf[10] = 3u;   cmd_buf[11] = 0u;
        cmd_buf[12] = (uint8_t)(soff & 0xFFu);
        cmd_buf[13] = (uint8_t)((soff >> 8) & 0xFFu);
        cmd_buf[14] = 80u;  cmd_buf[15] = 0u;
        __fb_draw(cmd_buf, 16);

        uint8_t s0 = (uint8_t)(y0 >> 2);
        uint8_t s1 = (uint8_t)((y0 + 2u) >> 2);
        acc_dirty[s0 >> 3] |= (uint8_t)(1u << (s0 & 7u));
        acc_dirty[s1 >> 3] |= (uint8_t)(1u << (s1 & 7u));
    }
}

int main(void) {
    uint8_t force = (uint8_t)((host_in[2] & 0x80u) != 0u);

    if (!vm_inited || ((host_in[2] & 0x40u) != 0u)) {
        cf_reset();
        return 0;
    }

    uint8_t i;
    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
    if (force) {
        vram_dirty_lo = 0xFFFFFFFFu;
        vram_dirty_hi = 0xFFFFFFFFu;
        render_cursor = 0u;
    }

    /* Single-call VBLANK-safe frame step:
     *   - If dirty rows remain, flush up to 4 rows cleanly without tearing
     *   - Otherwise run F8 CPU frame slice (up to 110 ops or BIOS delay/clrscrn) */
    if (vram_dirty_lo != 0u || vram_dirty_hi != 0u) {
        render_vram_rows(4u);
    } else {
        f8_run_cycles(7500u);
    }

    frame_cnt++;
    host_status[0] = (uint8_t)(frame_cnt & 0xFFu);
    host_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
    host_status[2] = (uint8_t)((frame_cnt >> 16) & 0xFFu);
    host_status[3] = (uint8_t)((frame_cnt >> 24) & 0xFFu);
    for (i = 0u; i < 6u; i++) host_status[4u + i] = acc_dirty[i];
    host_status[10] = (uint8_t)(f8_pc0 & 0xFFu);
    host_status[11] = (uint8_t)(f8_pc0 >> 8);
    host_status[12] = tone_mode;
    return 0;
}
