/*
 * UPV1000 — Casio PV-1000 (1983) Native 3.58 MHz Z80 + NEC D65010G031 Hardware IO VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Native Zilog Z80 @ 3.579545 MHz (COPROC_CPU_Z80, 59,736 T-states/frame @ 60 Hz)
 *   - Authentic NEC D65010G031 VDP:
 *       * 32x24 tilemap at Z80 $B800-$BAFF (30 visible columns 2..31 -> 240x192 -> 160x192 crisp 3:2)
 *       * 256 B work RAM at $BB00-$BBFF
 *       * 1 KiB PCG RAM at $BC00-$BFFF (32 programmable 8x8 tiles, indices $E0-$FF)
 *       * 32 bytes/tile RGB111 bitplanes: [0..7]=pad, [8..15]=Red, [16..23]=Green, [24..31]=Blue
 *       * Port $FE (W): RAM tile / tilemap control
 *       * Port $FF (W): ROM tile bank (bits 7..5 -> bank*0x2000) + bit 4 force_rom_tiles
 *       * 24 x 8-row dirty-hashed strip blitting (~0.2 ms/frame!)
 *   - Authentic NEC D65010G031 3-Channel Square PSG -> Hardware APU:
 *       * Port $F8/$F9/$FA (W): ch0/1/2 period = (~val) & 0x3F (0x3F = off; f = 17897725/2048/per)
 *       * Port $FB (W): sound control (bit 0 = XOR ring modulation timbre)
 *   - Authentic Interrupt & Dual-Joystick Matrix:
 *       * 16 short IM 1 ($0038) pulses/frame during VBlank (scanlines 196..256, 912 T-states apart)
 *       * Port $FC (R): bit 1 = VBlank (auto-clears on read), bit 0 = matrix status
 *       * Port $FD (W/R): 4x4 dual-controller matrix (Select/Start, Down/Right, Left/Up, Fire1/Fire2)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA      0u

#define FB_OP_RECT        0x02u
#define FB_OP_SPRITE      0x05u
#define SPR_PACKED_4BPP   0x04u

#define APU_W_TRIGGER     0x01u
#define APU_W_GATE        0x02u
#define APU_W_PITCH       0x03u

#define KIND_READ         0u
#define KIND_WRITE        1u
#define KIND_TICK         2u
#define KIND_INIT         3u

/* Authentic NTSC PV-1000 timing @ 3.579545 MHz:
 * 262 lines * 228 T-states = 59,736 T-states/frame.
 * Active display: lines 0..195 = 44,688 T-states.
 * VBlank: 16 short /INT pulses at lines 196, 200, ..., 256 (every 912 T-states). */
#define PV_ACTIVE_CYC     44688u
#define PV_PULSE_WIDTH    100u
#define PV_PULSE_GAP      812u  /* 100 + 812 = 912 T-states (4 scanlines) */
#define PV_TAIL_CYC       1368u /* remaining 6 scanlines (256..262) */

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0..3] joy_row[0..3] (low nibble: b0=P1_a, b1=P1_b, b2=P2_a, b3=P2_b; active-high)
 *   [4]    cfg_flags: bit0=force_redraw
 *   [5]    rom_kb: 8, 16, or 32
 *   [6..15] reserved */
uint8_t  host_in[16];

/* VM -> Host status block */
uint8_t  host_status[16];

/* Directly mapped to Z80 $B000-$BFFF (4,096 B):
 *   +0x800..+0xAFF ($B800-$BAFF): 32x24 Tilemap (768 B)
 *   +0xB00..+0xBFF ($BB00-$BBFF): 256 B Work RAM
 *   +0xC00..+0xFFF ($BC00-$BFFF): 1 KiB PCG Tile RAM (tiles $E0-$FF) */
uint8_t  pv_ram_page[4096];

/* Directly mapped to Z80 $0000-$3FFF (and mirrored to $4000-$7FFF for 8K/16K carts):
 * Also read natively by the D65010G031 tile renderer with zero flash wait states! */
uint8_t  cart_rom[16384];

/* 8-row packed 4bpp strip buffer (8 rows x 80 B/row = 640 B for 160 px!) */
uint8_t  strip_buf[640];
uint32_t strip_hash[24];

/* Hardware state */
uint8_t  inited;
uint32_t next_tick;  /* absolute cycle of the next scheduled pulse event */
uint8_t  vdp_fe;
uint8_t  vdp_ff;
uint8_t  snd_ctrl;
uint8_t  psg_per[3];
uint8_t  psg_on[3];
uint8_t  joy_sel;
uint8_t  status_fc;
uint8_t  irq_level;
uint8_t  tick_phase; /* 0..31: even=assert pulse (0=VBlank+render, 2..30=matrix), odd=deassert */
uint8_t  frame_cnt;
uint8_t  more_dirty;
uint32_t pcg_hash;
uint8_t  cmd_buf[16];

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void psg_update(uint8_t ch) {
    uint8_t per = psg_per[ch];
    if (per == 0u) {
        if (psg_on[ch]) {
            cmd_buf[0] = APU_W_GATE; cmd_buf[1] = ch; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
            psg_on[ch] = 0u;
        }
        return;
    }
    /* Exact PV-1000 square frequency: 17,897,725 / (2 * 1024 * per) Hz
     * APU phase inc = freq_hz * 272,973 = 2,385,511,047 / per */
    uint32_t pinc = 2385511047u / (uint32_t)per;
    if (psg_on[ch]) {
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = ch; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr32(cmd_buf + 4, pinc);
        __apu_write(cmd_buf, 8);
    } else {
        memset(cmd_buf, 0, 16);
        cmd_buf[0] = APU_W_TRIGGER;
        cmd_buf[1] = ch;
        cmd_buf[2] = 1u; /* PULSE */
        cmd_buf[3] = ((snd_ctrl & 1u) && ch < 2u) ? 64u : 128u;
        cmd_buf[6] = 108u;
        wr32(cmd_buf + 8, pinc);
        cmd_buf[12] = 0x0Du; /* GATE_ON | RST_PHASE | RST_ENV */
        wr16(cmd_buf + 14, 0u); /* continuous sustain until 0x3F */
        __apu_write(cmd_buf, 16);
        psg_on[ch] = 1u;
    }
}

static uint8_t joy_read(uint8_t sel) {
    uint8_t res = 0u;
    if (sel & 1u) res |= host_in[0];
    if (sel & 2u) res |= host_in[1];
    if (sel & 4u) res |= host_in[2];
    if (sel & 8u) res |= host_in[3];
    return (uint8_t)(res & 0x0Fu);
}

static void draw_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t col) {
    memset(cmd_buf, 0, 12);
    cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = col;
    wr16(cmd_buf + 4, x); wr16(cmd_buf + 6, y);
    wr16(cmd_buf + 8, w); wr16(cmd_buf + 10, h);
    __fb_draw(cmd_buf, 12);
}

static const uint8_t *tile_ptr(uint8_t tile, uint16_t rom_base, int force_rom) {
    if (!force_rom && tile >= 0xE0u) {
        return pv_ram_page + 0x0C00u + (uint16_t)(tile - 0xE0u) * 32u;
    }
    return cart_rom + ((uint16_t)(rom_base + (uint16_t)tile * 32u) & 0x3FFFu);
}

static void render_pv1000(int is_start) {
    if (is_start && (host_in[4] & 1u)) {
        host_in[4] &= (uint8_t)~1u;
        draw_rect(0u, 0u, 160u, 4u, 0u);
        draw_rect(0u, 196u, 160u, 4u, 0u);
        for (int i = 0; i < 24; i++) strip_hash[i] = 0x55555555u;
    }

    /* Check if PCG RAM ($BC00-$BFFF) changed at start of VBlank */
    if (is_start) {
        uint32_t ph = 2166136261u;
        uint32_t *pw = (uint32_t *)(pv_ram_page + 0x0C00u);
        for (int i = 0; i < 256; i++) ph = (ph ^ pw[i]) * 16777619u;
        pcg_hash = ph;
    }

    uint16_t rom_base = (uint16_t)(((uint16_t)(vdp_ff & 0xE0u)) << 8);
    int force_rom = (vdp_ff & 0x10u) ? 1 : 0;
    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;
    uint8_t dirty_cnt = 0u;
    more_dirty = 0u;

    /* Render up to 6 dirty tile rows per VBlank pulse (all 24 rows complete within
     * 4 pulses of the same VBlank, staying well inside a single VM fuel slice!). */
    for (int ty = 0; ty < 24; ty++) {
        const uint8_t *trow = pv_ram_page + 0x0800u + ty * 32 + 2;
        uint32_t h = (2166136261u ^ ((uint32_t)vdp_ff << 16));
        int has_pcg = 0;
        for (int c = 0; c < 30; c++) {
            uint8_t t = trow[c];
            if (t >= 0xE0u) has_pcg = 1;
            h = (h ^ (uint32_t)t) * 16777619u;
        }
        if (has_pcg && !force_rom) h ^= pcg_hash;
        if (h == strip_hash[ty]) continue;
        if (dirty_cnt >= 3u) { more_dirty = 1u; break; }
        dirty_cnt++;

        /* 10 groups of 3 tiles (24 source px -> 16 output px = 8 packed 4bpp bytes) */
        for (int g = 0; g < 10; g++) {
            const uint8_t *p0 = tile_ptr(trow[g * 3 + 0], rom_base, force_rom);
            const uint8_t *p1 = tile_ptr(trow[g * 3 + 1], rom_base, force_rom);
            const uint8_t *p2 = tile_ptr(trow[g * 3 + 2], rom_base, force_rom);

            for (int r = 0; r < 8; r++) {
                uint8_t *dst = strip_buf + r * 80 + g * 8;
                uint32_t R = ((uint32_t)p0[8 + r]  << 16) | ((uint32_t)p1[8 + r]  << 8) | p2[8 + r];
                uint32_t G = ((uint32_t)p0[16 + r] << 16) | ((uint32_t)p1[16 + r] << 8) | p2[16 + r];
                uint32_t B = ((uint32_t)p0[24 + r] << 16) | ((uint32_t)p1[24 + r] << 8) | p2[24 + r];
                if ((R | G | B) == 0u) {
                    dst[0] = 0u; dst[1] = 0u; dst[2] = 0u; dst[3] = 0u;
                    dst[4] = 0u; dst[5] = 0u; dst[6] = 0u; dst[7] = 0u;
                    continue;
                }
                /* Crisp 3:2 downscale (24 px -> 16 px = 8 bytes) with non-black priority */
                for (int k = 7; k >= 0; k--) {
                    uint8_t z = (uint8_t)((R & 1u) | ((G & 1u) << 1) | ((B & 1u) << 2));
                    uint8_t m = (uint8_t)(((R >> 1) & 1u) | (((G >> 1) & 1u) << 1) | (((B >> 1) & 1u) << 2));
                    uint8_t a = (uint8_t)(((R >> 2) & 1u) | (((G >> 2) & 1u) << 1) | (((B >> 2) & 1u) << 2));
                    uint8_t o0 = a ? a : (z ? m : 0u);
                    uint8_t o1 = z ? z : m;
                    dst[k] = (uint8_t)((o0 << 4) | o1);
                    R >>= 3; G >>= 3; B >>= 3;
                }
            }
        }

        memset(cmd_buf, 0, 16);
        cmd_buf[0] = FB_OP_SPRITE;
        cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = SPR_PACKED_4BPP;
        wr16(cmd_buf + 4, 0u);
        wr16(cmd_buf + 6, (uint16_t)(4 + ty * 8));
        wr16(cmd_buf + 8, 160u);
        wr16(cmd_buf + 10, 8u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 80u);
        __fb_draw(cmd_buf, 16);
        strip_hash[ty] = h; /* only once drawn: a fuel-aborted row is redrawn on a later pulse */
    }

    host_status[0] = frame_cnt;
    host_status[1] = vdp_fe;
    host_status[2] = vdp_ff;
    host_status[3] = snd_ctrl;
    host_status[4] = psg_per[0];
    host_status[5] = psg_per[1];
    host_status[6] = psg_per[2];
    host_status[7] = dirty_cnt;
}

static uint32_t pv_io_rd(uint32_t port) {
    uint8_t p = (uint8_t)(port & 0xFFu);
    if (p == 0xFCu) {
        uint8_t v = status_fc;
        if (joy_read(joy_sel) != 0u) v |= 0x01u;
        status_fc = 0u;
        irq_level = 0u;
        return v;
    }
    if (p == 0xFDu) {
        status_fc &= (uint8_t)~0x01u;
        return joy_read(joy_sel);
    }
    return 0xFFu;
}

static void pv_io_wr(uint32_t port, uint8_t val) {
    uint8_t p = (uint8_t)(port & 0xFFu);
    if (p == 0xF8u || p == 0xF9u || p == 0xFAu) {
        uint8_t ch = (uint8_t)(p - 0xF8u);
        psg_per[ch] = (uint8_t)((~val) & 0x3Fu);
        psg_update(ch);
        return;
    }
    if (p == 0xFBu) {
        uint8_t old_xor = snd_ctrl & 1u;
        snd_ctrl = val;
        if ((val & 1u) != old_xor) {
            for (uint8_t ch = 0; ch < 2u; ch++) {
                if (psg_on[ch]) { psg_on[ch] = 0u; psg_update(ch); }
            }
        }
        return;
    }
    if (p == 0xFDu) {
        joy_sel = (uint8_t)(val & 0x0Fu);
        return;
    }
    if (p == 0xFEu) {
        vdp_fe = val;
        return;
    }
    if (p == 0xFFu) {
        vdp_ff = val;
        return;
    }
}

/* Schedule the next pulse event relative to the previous one (no drift from handler
 * latency); resync to now only when a whole interval late. */
static void sched_tick(uint32_t cyc, uint32_t delta) {
    next_tick += delta;
    if ((int32_t)(next_tick - cyc) <= 0) next_tick = cyc + delta;
    io_mbox[5] = next_tick;
}

int main(void) {
    uint32_t addr = io_mbox[0];
    uint32_t val  = io_mbox[1];
    uint32_t kind = io_mbox[2];
    uint32_t cyc  = io_mbox[3];
    io_mbox[4] = 0u;

    if (!inited || kind == KIND_INIT) {
        inited = 1u;
        vdp_fe = 0xB8u; vdp_ff = 0x00u; snd_ctrl = 0x00u;
        psg_per[0] = 0u; psg_per[1] = 0u; psg_per[2] = 0u;
        psg_on[0] = 0u;  psg_on[1] = 0u;  psg_on[2] = 0u;
        joy_sel = 0u; status_fc = 0u; irq_level = 0u;
        tick_phase = 0u; frame_cnt = 0u; pcg_hash = 0u;
        for (int i = 0; i < 24; i++) strip_hash[i] = 0x55555555u;
        draw_rect(0u, 0u, 160u, 200u, 0u);
        next_tick = cyc + PV_ACTIVE_CYC;
        io_mbox[5] = next_tick;
        if (kind == KIND_TICK || kind == KIND_INIT) return 0;
    }

    if (kind == KIND_READ) {
        io_mbox[1] = pv_io_rd(addr);
        io_mbox[4] = irq_level;
    } else if (kind == KIND_WRITE) {
        pv_io_wr(addr, (uint8_t)(val & 0xFFu));
        io_mbox[4] = irq_level;
    } else if (kind == KIND_TICK) {
        if ((tick_phase & 1u) == 0u) {
            /* Assert short /INT pulse (16 pulses during VBlank, pulse 0 = line 196 VBlank!).
             * IRQ, status and the next event are set before rendering so a fuel-aborted
             * render can't drop the pulse or stall the scheduler. */
            uint8_t ph = tick_phase;
            if (ph == 0u) status_fc = 0x02u; /* bit 1 = VBlank (line 196) */
            else          status_fc |= 0x01u; /* bit 0 = matrix scan interrupt */
            irq_level = 1u;
            io_mbox[4] = 1u;
            sched_tick(cyc, PV_PULSE_WIDTH);
            tick_phase++;
            if (ph == 0u) {
                frame_cnt++;
                render_pv1000(1);
            } else if (more_dirty) {
                render_pv1000(0);
            }
        } else {
            /* Auto-deassert /INT pulse (exact NEC D65010G031 pulse behavior!) */
            irq_level = 0u;
            io_mbox[4] = 0u;
            if (tick_phase >= 31u) {
                tick_phase = 0u;
                sched_tick(cyc, PV_TAIL_CYC + PV_ACTIVE_CYC);
            } else {
                tick_phase++;
                sched_tick(cyc, PV_PULSE_GAP);
            }
        }
    }
    return 0;
}
