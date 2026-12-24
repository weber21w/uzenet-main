/*
 * pv_io_vm.c — Casio PV-1000 (1983) NEC D65010G031 Hardware VM (vmcc)
 *
 * Zero PV-1000-specific firmware hardcoding — runs inside generic COPROC_IO_HOOK_VM
 * trapping Z80 I/O ports $F8-$FF (COPROC_CPU_Z80 @ 3.579545 MHz, 59,659 cyc/frame).
 *
 * Memory inside SLOT_VM_DATA (total ~42.5 KiB arena with code — zero flash writes!):
 *   - strip_buf[640]: 160x4 unpacked 4bpp strip blit buffer (low offset for FB_OP_SPRITE)
 *   - pv_rom[32768] : Cartridge ROM ($0000-$7FFF; 8K/16K carts mirrored to 32K)
 *   - pv_ram[4096]  : Internal 2 KiB RAM at +0x800..+0xFFF (mapped $8000-$BFFF):
 *                     $B800-$BAFF = 32x24 Tilemap VRAM (active window cols 2..29 = 224x192)
 *                     $BB00-$BBFF = Work RAM / Stack
 *                     $BC00-$BFFF = 32 Programmable Character Generator (PCG) tiles (0xE0..0xFF)
 *
 * I/O Ports ($F8-$FF):
 *   - $F8..$FA (W): 3x Square-wave PSG period (freq = 3579545 / (1024 * (63 - (v & 63))))
 *   - $FB      (W): Audio control (bit 0 = mute)
 *   - $FC    (R/W): Status / IRQ flag (b0=VBLANK/matrix IRQ; reading clears b0 & IRQ)
 *   - $FD    (R/W): 2-Player Joystick Matrix (b0=SEL/STR, b1=D/R, b2=L/U, b3=A/B)
 *   - $FE      (W): Tilemap / PCG RAM base selector
 *   - $FF      (W): ROM Tile Bank ((v & 0xE0) << 8), force_pattern (b4), border_col (b2..0)
 *
 * Video Rendering:
 *   - 6 bands x 8 strips (PV_BAND_CYC = 9943, 6*9943 = 59,658 cyc/frame @ 60 Hz)
 *   - 32-byte RGB111 8x8 tiles (+8=R, +16=G, +24=B) scaled 224->160 (7:5) x 192 (1:1)
 *   - Bijective strip hashing + COPROC_FB_OP_SPRITE (0x05) into 160x192 packed 4bpp FB
 */
#include "vmcc.h"
typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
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

/* IO_HOOK_VM mailbox ops */
#define KIND_READ     0
#define KIND_WRITE    1
#define KIND_TICK     2
#define KIND_INIT     3

#define PV_BAND_CYC   4972u   /* 59,659 / 12 bands = 4,972 Z80 cycles/band (4 strips/band) */

/* Low-offset buffers (kept near offset 0 for 16-bit FB_OP_SPRITE src_off) */
uint32_t io_mbox[8];
uint8_t  strip_buf[640];
uint8_t  cmd_buf[20];

/* Host <-> VM Interface */
/* host_in[0]: P1 active-high (b0=SEL, b1=STR, b2=D, b3=R, b4=L, b5=U, b6=A, b7=B)
 * host_in[1]: P2 active-high (same bit layout)
 * host_in[2]: b0 = force_redraw */
uint8_t  host_in[8];

/* host_status[0..3]: frame_cnt (u32le)
 * host_status[4..9]: dirty_strips[6] (48 bits for strips 0..47, y=0..191)
 * host_status[10]  : border_col (0..7)
 * host_status[11]  : rom_bank (0..7) */
uint8_t  host_status[16];

/* PV-1000 NEC D65010G031 Registers & State */
uint32_t frame_cnt;
uint8_t  cur_band;
uint8_t  irq_status;
uint8_t  irq_mask;
uint8_t  joy_matrix;
uint8_t  reg_fe;
uint8_t  reg_ff;
uint8_t  psg_reg[3];
uint8_t  psg_ctrl;
uint8_t  acc_dirty[6];

/* Precomputed 224 -> 160 (28 visible tiles cols 2..29) horizontal mapping */
uint8_t  tile_x0[28];
uint8_t  tile_x1[28];
uint8_t  x_bit[160];
uint16_t strip_hash[48];

/* Cartridge ROM ($0000-$3FFF, mirrored to $7FFF) & Internal 2 KiB RAM (+0x800..+0xFFF) */
uint8_t  pv_rom[16384];
uint8_t  pv_ram[4096];

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void sync_psg_ch(uint8_t ch) {
    uint8_t raw = psg_reg[ch];
    uint8_t p = (uint8_t)(raw & 0x3Fu);
    uint8_t muted = (uint8_t)((raw == 0u) || (p == 0x3Fu) || (psg_ctrl & 1u));
    uint32_t inc = 0u;
    uint8_t vol = 0u;
    if (!muted) {
        uint32_t div = (uint32_t)(63u - p);
        inc = 954234060u / div; /* (3579545 / 1024 / 15734) * 2^32 / (63 - p) */
        vol = 148u;
    }
    cmd_buf[0]  = APU_W_PARAM;
    cmd_buf[1]  = ch;
    cmd_buf[2]  = APU_P_DUTY;
    cmd_buf[3]  = 128u;
    cmd_buf[4]  = APU_W_VOL_PAN;
    cmd_buf[5]  = ch;
    cmd_buf[6]  = vol;
    cmd_buf[7]  = 0u;
    cmd_buf[8]  = APU_W_PITCH;
    cmd_buf[9]  = ch;
    cmd_buf[10] = 0u;
    cmd_buf[11] = 0u;
    wr32(&cmd_buf[12], inc);
    __apu_write(cmd_buf, 16);
}

static void apu_init_voices(void) {
    uint8_t ch;
    for (ch = 0u; ch < 3u; ch++) {
        cmd_buf[0]  = APU_W_TRIGGER;
        cmd_buf[1]  = ch;
        cmd_buf[2]  = APU_SRC_PULSE;
        cmd_buf[3]  = 128u;
        cmd_buf[4]  = 0u;
        cmd_buf[5]  = 0u;
        cmd_buf[6]  = 0u;
        cmd_buf[7]  = 0u;
        wr32(&cmd_buf[8], 0u);
        cmd_buf[12] = APU_GATE_ON;
        cmd_buf[13] = 15u;
        cmd_buf[14] = 0u;
        cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
    }
}

static void pv_init(uint32_t cyc) {
    uint16_t i;
    frame_cnt  = 0u;
    cur_band   = 0u;
    irq_status = 0u;
    irq_mask   = 0xFFu;
    joy_matrix = 0u;
    reg_fe     = 0xB8u; /* Default tilemap $B800, PCG RAM $BC00 */
    reg_ff     = 0x00u; /* Default ROM tile bank 0 ($0000), RAM PCG enabled */
    psg_reg[0] = 0x3Fu;
    psg_reg[1] = 0x3Fu;
    psg_reg[2] = 0x3Fu;
    psg_ctrl   = 0u;

    host_in[0] = 0u;
    host_in[1] = 0u;
    host_in[2] = 1u; /* force initial screen render */

    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
    for (i = 0u; i < 16u; i++) host_status[i] = 0u;
    for (i = 0u; i < 48u; i++) strip_hash[i] = 0xA55Au;

    /* Precompute exact 224 -> 160 (28 visible tiles) pixel spans */
    uint8_t c;
    for (c = 0u; c < 28u; c++) {
        tile_x0[c] = 160u;
        tile_x1[c] = 0u;
    }
    for (i = 0u; i < 160u; i++) {
        uint16_t px = (uint16_t)((i * 224u) / 160u);
        uint8_t tc = (uint8_t)(px >> 3);
        x_bit[i] = (uint8_t)(0x80u >> (px & 7u));
        if (tile_x0[tc] == 160u) tile_x0[tc] = (uint8_t)i;
        tile_x1[tc] = (uint8_t)(i + 1u);
    }

    apu_init_voices();
    io_mbox[4] = 0u;
    io_mbox[5] = cyc + PV_BAND_CYC;
}

static uint8_t read_joy_matrix(void) {
    uint8_t m = joy_matrix;
    uint8_t p1 = host_in[0];
    uint8_t p2 = host_in[1];
    uint8_t out = 0u;

    if (m & 0x01u) {
        if (p1 & 0x01u) out |= 0x01u; /* P1 Select */
        if (p1 & 0x02u) out |= 0x02u; /* P1 Start  */
        if (p2 & 0x01u) out |= 0x04u; /* P2 Select */
        if (p2 & 0x02u) out |= 0x08u; /* P2 Start  */
    }
    if (m & 0x02u) {
        if (p1 & 0x04u) out |= 0x01u; /* P1 Down   */
        if (p1 & 0x08u) out |= 0x02u; /* P1 Right  */
        if (p2 & 0x04u) out |= 0x04u; /* P2 Down   */
        if (p2 & 0x08u) out |= 0x08u; /* P2 Right  */
    }
    if (m & 0x04u) {
        if (p1 & 0x10u) out |= 0x01u; /* P1 Left   */
        if (p1 & 0x20u) out |= 0x02u; /* P1 Up     */
        if (p2 & 0x10u) out |= 0x04u; /* P2 Left   */
        if (p2 & 0x20u) out |= 0x08u; /* P2 Up     */
    }
    if (m & 0x08u) {
        if (p1 & 0x40u) out |= 0x01u; /* P1 Fire1 (A) */
        if (p1 & 0x80u) out |= 0x02u; /* P1 Fire2 (B) */
        if (p2 & 0x40u) out |= 0x04u; /* P2 Fire1 (A) */
        if (p2 & 0x80u) out |= 0x08u; /* P2 Fire2 (B) */
    }
    return out;
}

static void render_pv_band(uint32_t cyc) {
    uint8_t band = cur_band;
    uint8_t force = (uint8_t)(host_in[2] & 1u);
    uint8_t i;

    if (band == 0u) {
        for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
    }

    /* Decode $FE (tilemap/PCG base in 2K RAM window +0x800..+0xFFF) & $FF (ROM bank) */
    uint16_t tmap_base = (uint16_t)(0x0800u + (((uint16_t)reg_fe << 8) & 0x0400u));
    uint16_t pcg_base  = (uint16_t)(tmap_base ^ 0x0400u);
    uint16_t rom_base  = (uint16_t)(((uint16_t)(reg_ff & 0xE0u) << 8) & 0x3FFFu);
    uint8_t  all_rom   = (uint8_t)((reg_ff & 0x10u) != 0u);

    uint8_t s_start = (uint8_t)(band * 4u);
    uint8_t s_end   = (uint8_t)(s_start + 4u);
    uint8_t s;

    for (s = s_start; s < s_end; s++) {
        uint8_t tr = (uint8_t)(s >> 1);
        uint8_t sub_y0 = (uint8_t)((s & 1u) << 2);
        uint16_t row_off = (uint16_t)(tmap_base + ((uint16_t)tr << 5) + 2u);

        /* Fast bijective strip hash over 28 visible tiles (+ live PCG RAM bytes) */
        uint16_t h = (uint16_t)(0x2468u + ((uint16_t)reg_fe << 4) + reg_ff);
        uint8_t c;
        for (c = 0u; c < 28u; c++) {
            uint8_t code = pv_ram[row_off + c];
            h = (uint16_t)(h * 33u + (uint16_t)code);
            if (!all_rom && code >= 0xE0u) {
                uint16_t po = (uint16_t)(pcg_base + (((uint16_t)(code - 0xE0u)) << 5) + sub_y0);
                uint8_t k;
                for (k = 0u; k < 4u; k++) {
                    h = (uint16_t)(h * 33u + (uint16_t)pv_ram[po + 8u + k]);
                    h = (uint16_t)(h * 33u + (uint16_t)pv_ram[po + 16u + k]);
                    h = (uint16_t)(h * 33u + (uint16_t)pv_ram[po + 24u + k]);
                }
            }
        }
        if (!force && h == strip_hash[s]) continue;
        strip_hash[s] = h;

        /* Render 28 visible tiles x 4 rows into strip_buf[160*4] */
        uint8_t dy;
        for (dy = 0u; dy < 4u; dy++) {
            uint8_t ty = (uint8_t)(sub_y0 + dy);
            uint16_t dst_row = (uint16_t)dy * 160u;
            for (c = 0u; c < 28u; c++) {
                uint8_t code = pv_ram[row_off + c];
                uint8_t rb, gb, bb;
                if (!all_rom && code >= 0xE0u) {
                    uint16_t po = (uint16_t)(pcg_base + (((uint16_t)(code - 0xE0u)) << 5) + ty);
                    rb = pv_ram[po + 8u];
                    gb = pv_ram[po + 16u];
                    bb = pv_ram[po + 24u];
                } else {
                    uint16_t ro = (uint16_t)((rom_base + ((uint16_t)code << 5) + ty) & 0x3FFFu);
                    rb = pv_rom[ro + 8u];
                    gb = pv_rom[ro + 16u];
                    bb = pv_rom[ro + 24u];
                }
                uint8_t x  = tile_x0[c];
                uint8_t xe = tile_x1[c];
                while (x < xe) {
                    uint8_t m = x_bit[x];
                    uint8_t px = 0u;
                    if (rb & m) px |= 1u;
                    if (gb & m) px |= 2u;
                    if (bb & m) px |= 4u;
                    strip_buf[dst_row + x] = px;
                    x++;
                }
            }
        }

        /* Blit 160x4 opaque strip at FB y0 = s*4 */
        uint8_t y0 = (uint8_t)(s << 2);
        uint16_t soff = (uint16_t)((uint32_t)&strip_buf[0]);
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = 0u;
        cmd_buf[3]  = 0u;
        cmd_buf[4]  = 0u;   cmd_buf[5]  = 0u;
        cmd_buf[6]  = y0;   cmd_buf[7]  = 0u;
        cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
        cmd_buf[10] = 4u;   cmd_buf[11] = 0u;
        cmd_buf[12] = (uint8_t)(soff & 0xFFu);
        cmd_buf[13] = (uint8_t)((soff >> 8) & 0xFFu);
        cmd_buf[14] = 160u; cmd_buf[15] = 0u;
        __fb_draw(cmd_buf, 16);

        acc_dirty[s >> 3] |= (uint8_t)(1u << (s & 7u));
    }

    if (band == 11u) {
        cur_band = 0u;
        host_in[2] = (uint8_t)(host_in[2] & ~1u);
        frame_cnt++;

        /* Publish frame counter & dirty strip mask */
        host_status[0] = (uint8_t)(frame_cnt & 0xFFu);
        host_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
        host_status[2] = (uint8_t)((frame_cnt >> 16) & 0xFFu);
        host_status[3] = (uint8_t)((frame_cnt >> 24) & 0xFFu);
        for (i = 0u; i < 6u; i++) host_status[4u + i] = acc_dirty[i];
        host_status[10] = (uint8_t)(reg_ff & 0x07u);
        host_status[11] = (uint8_t)((reg_ff >> 5) & 0x07u);

        /* Assert VBLANK / Matrix IRQ ($0038 IM1) */
        irq_status |= 0x01u;
        io_mbox[4] = (irq_mask != 0u) ? 1u : 0u;
    } else {
        cur_band = (uint8_t)(band + 1u);
    }

    io_mbox[5] = cyc + PV_BAND_CYC;
}

int main(void) {
    uint16_t addr = (uint16_t)(io_mbox[0] & 0xFFu);
    uint8_t  val  = (uint8_t)(io_mbox[1] & 0xFFu);
    uint32_t op   = io_mbox[2];
    uint32_t cyc  = io_mbox[3];

    if (op == KIND_INIT) {
        pv_init(cyc);
        return 0;
    }

    if (op == KIND_TICK) {
        render_pv_band(cyc);
        return 0;
    }

    if (op == KIND_READ) {
        uint8_t ret = 0xFFu;
        if (addr == 0xFCu) {
            ret = irq_status;
            irq_status = 0u;
            io_mbox[4] = 0u; /* Reading $FC clears pending IRQ */
        } else if (addr == 0xFDu) {
            ret = read_joy_matrix();
        }
        io_mbox[1] = (uint32_t)ret;
        return 0;
    }

    /* KIND_WRITE: Z80 OUT to $F8-$FF */
    if (addr == 0xF8u) {
        psg_reg[0] = val;
        sync_psg_ch(0u);
    } else if (addr == 0xF9u) {
        psg_reg[1] = val;
        sync_psg_ch(1u);
    } else if (addr == 0xFAu) {
        psg_reg[2] = val;
        sync_psg_ch(2u);
    } else if (addr == 0xFBu) {
        psg_ctrl = val;
        sync_psg_ch(0u);
        sync_psg_ch(1u);
        sync_psg_ch(2u);
    } else if (addr == 0xFCu) {
        irq_mask = val;
        if (val == 0u) {
            irq_status = 0u;
            io_mbox[4] = 0u;
        }
    } else if (addr == 0xFDu) {
        joy_matrix = val;
    } else if (addr == 0xFEu) {
        reg_fe = val;
    } else if (addr == 0xFFu) {
        reg_ff = val;
    }
    return 0;
}
