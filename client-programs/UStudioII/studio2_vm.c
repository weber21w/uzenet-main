/*
 * studio2_vm.c — RCA Studio II (1977) Complete COSMAC CDP1802 + CDP1861 Pixie VM
 *
 * Wave 1+2 Coprocessor Upgrade:
 *   - O(1) vmcc switch jump tables (LD_CODE16 + JMP_REG) for all 1802 opcodes
 *   - Native SYS_MEMOP memset() for RAM/VRAM clearing
 *   - Native COPROC_FB_OP_BITMAP_SCALE (0x23) 1bpp -> 4bpp 64x32 -> 160x192 scaler
 *     (eliminates 560 B strip_buf + nib_lut and ~120 lines of VM pixel expansion!)
 */
#include "vmcc.h"
typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;

#define SLOT_VM_DATA          1
#define FB_OP_BITMAP_SCALE    0x23
#define BMSCALE_FMT_1BPP      0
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

/* Host <-> VM Interface (piggybacked on COPROC_CMD_VM_STEP)
 *   host_in[0..1]: p1_keys (u16le, bits 0..9 = Studio II Left Keypad keys 0..9)
 *   host_in[2..3]: p2_keys (u16le, bits 0..9 = Studio II Right Keypad keys 0..9)
 *   host_in[4]:    b0..b1=pal_mode(0..3), b6=reset_cpu, b7=force_redraw */
uint8_t  host_in[8];

/* host_status[0..3]: frame_cnt (u32le)
 * host_status[4..9]: dirty_strips[6] (48 bits for 4-line FB strips 0..47)
 * host_status[10..11]: current R[P] (PC)
 * host_status[12]: q_audio (0/1) */
uint8_t  host_status[16];

/* RCA COSMAC CDP1802 CPU State */
uint16_t r[16];
uint8_t  d;
uint8_t  df;
uint8_t  p;
uint8_t  x;
uint8_t  t;
uint8_t  q;
uint8_t  ie;

/* Studio II Hardware State */
uint8_t  key_latch;
uint8_t  q_audio;
uint8_t  ef1_state;
uint8_t  pal_mode;
uint8_t  vm_inited;
uint32_t vram_dirty;
uint8_t  cpu_at_idl;
uint8_t  cpu_slices;
uint32_t frame_cnt;

/* 4 KiB RCA Studio II Address Space:
 *   $0000-$03FF: Clean-room COSMAC 1802 BIOS ROM
 *   $0400-$07FF: Cartridge ROM Bank 0
 *   $0800-$08FF: Studio II Work RAM (256 B)
 *   $0900-$09FF: CDP1861 Pixie 64x32 1bpp Video RAM (256 B)
 *   $0A00-$0FFF: Extended Cartridge ROM (1.5 KiB) */
uint8_t  st2_mem[4096];

static void wr32(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
    dst[2] = (uint8_t)((v >> 16) & 0xFFu);
    dst[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void sync_audio(uint8_t on) {
    if (on == q_audio) return;
    q_audio = on;
    uint32_t inc = on ? 163784195u : 0u;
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

static void st2_reset(void) {
    memset(r, 0, sizeof(r));
    d = 0u; df = 0u; p = 0u; x = 0u; t = 0u; q = 0u; ie = 1u;
    key_latch = 0u;
    ef1_state = 0u;
    frame_cnt = 0u;
    cpu_at_idl = 0u;
    cpu_slices = 0u;
    vram_dirty = 0xFFFFFFFFu;
    pal_mode = (uint8_t)(host_in[4] & 3u);
    /* Native SYS_MEMOP clear of 512 B Studio II RAM ($0800-$09FF) */
    memset(st2_mem + 0x0800u, 0, 512u);
    q_audio = 0xFFu;
    apu_init();
    sync_audio(0u);
    vm_inited = 1u;
}

static uint8_t mem_rd(uint16_t addr) {
    return st2_mem[addr & 0x0FFFu];
}

static void mem_wr(uint16_t addr, uint8_t val) {
    uint16_t a = (uint16_t)(addr & 0x0FFFu);
    if (a >= 0x0800u && a < 0x0A00u) {
        st2_mem[a] = val;
        if (a >= 0x0900u) {
            uint8_t y = (uint8_t)((a - 0x0900u) >> 3);
            vram_dirty |= ((uint32_t)1u << y);
        }
    }
}

static uint8_t fetch8(void) {
    uint16_t pc = r[p];
    uint8_t b = st2_mem[pc & 0x0FFFu];
    r[p] = (uint16_t)(pc + 1u);
    return b;
}

static uint16_t fetch16(void) {
    uint8_t hi = fetch8();
    uint8_t lo = fetch8();
    return (uint16_t)(((uint16_t)hi << 8) | (uint16_t)lo);
}

static uint8_t test_ef3(void) {
    if (key_latch >= 10u) return 0u;
    uint16_t k = (uint16_t)host_in[0] | ((uint16_t)host_in[1] << 8);
    return (uint8_t)((k >> key_latch) & 1u);
}

static uint8_t test_ef4(void) {
    if (key_latch >= 10u) return 0u;
    uint16_t k = (uint16_t)host_in[2] | ((uint16_t)host_in[3] << 8);
    return (uint8_t)((k >> key_latch) & 1u);
}

/* Execute COSMAC CDP1802 instructions using O(1) vmcc switch jump tables */
static void cdp1802_step(uint16_t max_ops) {
    uint16_t ops = 0u;
    ef1_state = 1u;
    while (ops < max_ops) {
        if (ops == 24u) ef1_state = 0u;
        /* Clean-room BIOS fast-paths ($0000 == 0x7A) */
        if (p == 6u && st2_mem[0] == 0x7Au) {
            uint16_t pc6 = r[6];
            if (pc6 == 0x0040u) {
                memset(st2_mem + 0x0900u, 0, 256u);
                vram_dirty = 0xFFFFFFFFu;
                p = 3u;
                ops = (uint16_t)(ops + 8u);
                continue;
            }
            if (pc6 == 0x0100u) {
                uint8_t x0 = (uint8_t)(r[8] & 0xFFu);
                uint8_t y0 = (uint8_t)(r[8] >> 8);
                uint8_t col = (uint8_t)(r[9] & 0xFFu);
                uint8_t rw = (uint8_t)(r[10] & 0xFFu);
                uint8_t rh = (uint8_t)(r[10] >> 8);
                uint8_t dy, dx;
                for (dy = 0u; dy < rh; dy++) {
                    uint8_t yy = (uint8_t)((y0 + dy) & 0x1Fu);
                    uint16_t row_off = (uint16_t)(0x0900u + ((uint16_t)yy << 3));
                    for (dx = 0u; dx < rw; dx++) {
                        uint8_t xx = (uint8_t)((x0 + dx) & 0x3Fu);
                        uint8_t mask = (uint8_t)(0x80u >> (xx & 7u));
                        uint16_t a = (uint16_t)(row_off | (uint16_t)(xx >> 3));
                        if (col) st2_mem[a] |= mask;
                        else     st2_mem[a] &= (uint8_t)~mask;
                    }
                    vram_dirty |= ((uint32_t)1u << yy);
                }
                p = 3u;
                ops = (uint16_t)(ops + 4u);
                continue;
            }
        }
        uint8_t op = fetch8();
        uint8_t i = (uint8_t)(op >> 4);
        uint8_t n = (uint8_t)(op & 0x0Fu);
        ops++;

        switch (i) {
        case 0x00:
            if (n == 0u) {
                cpu_at_idl = 1u;
                cpu_slices = 0u;
                return;
            }
            d = mem_rd(r[n]);
            break;
        case 0x01:
            r[n] = (uint16_t)(r[n] + 1u);
            break;
        case 0x02:
            r[n] = (uint16_t)(r[n] - 1u);
            break;
        case 0x03: {
            uint8_t imm = fetch8();
            uint8_t take = 0u;
            switch (n) {
            case 0x00: take = 1u; break;
            case 0x01: take = (uint8_t)(q != 0u); break;
            case 0x02: take = (uint8_t)(d == 0u); break;
            case 0x03: take = (uint8_t)(df != 0u); break;
            case 0x04: take = ef1_state; break;
            case 0x05: take = 0u; break;
            case 0x06: take = test_ef3(); break;
            case 0x07: take = test_ef4(); break;
            case 0x08: take = 0u; break;
            case 0x09: take = (uint8_t)(q == 0u); break;
            case 0x0A: take = (uint8_t)(d != 0u); break;
            case 0x0B: take = (uint8_t)(df == 0u); break;
            case 0x0C: take = (uint8_t)(ef1_state == 0u); break;
            case 0x0D: take = 1u; break;
            case 0x0E: take = (uint8_t)(test_ef3() == 0u); break;
            default:   take = (uint8_t)(test_ef4() == 0u); break;
            }
            if (take) r[p] = (uint16_t)((r[p] & 0xFF00u) | (uint16_t)imm);
            break;
        }
        case 0x04:
            d = mem_rd(r[n]);
            r[n] = (uint16_t)(r[n] + 1u);
            break;
        case 0x05:
            mem_wr(r[n], d);
            break;
        case 0x06:
            if (n == 0x00u) {
                r[x] = (uint16_t)(r[x] + 1u);
            } else if (n < 8u) {
                uint8_t val = mem_rd(r[x]);
                r[x] = (uint16_t)(r[x] + 1u);
                if (n == 2u) key_latch = (uint8_t)(val & 0x0Fu);
            } else if (n > 8u) {
                d = 0u;
                mem_wr(r[x], d);
            }
            break;
        case 0x07:
            switch (n) {
            case 0x00:
            case 0x01: {
                uint8_t m = mem_rd(r[x]);
                r[x] = (uint16_t)(r[x] + 1u);
                p = (uint8_t)(m & 0x0Fu);
                x = (uint8_t)(m >> 4);
                ie = (uint8_t)(n == 0x00u);
                break;
            }
            case 0x02: d = mem_rd(r[x]); r[x] = (uint16_t)(r[x] + 1u); break;
            case 0x03: mem_wr(r[x], d); r[x] = (uint16_t)(r[x] - 1u); break;
            case 0x04: { uint16_t s = (uint16_t)d + (uint16_t)mem_rd(r[x]) + (uint16_t)df; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x05: { uint16_t s = (uint16_t)mem_rd(r[x]) + (uint16_t)(uint8_t)(~d) + (uint16_t)df; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x06: { uint8_t c = (uint8_t)(d & 1u); d = (uint8_t)((d >> 1) | (df << 7)); df = c; break; }
            case 0x07: { uint16_t s = (uint16_t)d + (uint16_t)(uint8_t)(~mem_rd(r[x])) + (uint16_t)df; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x08: mem_wr(r[x], t); break;
            case 0x09: t = (uint8_t)((x << 4) | p); mem_wr(r[2], t); r[2] = (uint16_t)(r[2] - 1u); x = p; break;
            case 0x0A: q = 0u; sync_audio(0u); break;
            case 0x0B: q = 1u; sync_audio(1u); break;
            case 0x0C: { uint16_t s = (uint16_t)d + (uint16_t)fetch8() + (uint16_t)df; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x0D: { uint16_t s = (uint16_t)fetch8() + (uint16_t)(uint8_t)(~d) + (uint16_t)df; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x0E: { uint8_t c = (uint8_t)(d >> 7); d = (uint8_t)((d << 1) | df); df = c; break; }
            default:   { uint16_t s = (uint16_t)d + (uint16_t)(uint8_t)(~fetch8()) + (uint16_t)df; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            }
            break;
        case 0x08: d = (uint8_t)(r[n] & 0xFFu); break;
        case 0x09: d = (uint8_t)(r[n] >> 8); break;
        case 0x0A: r[n] = (uint16_t)((r[n] & 0xFF00u) | (uint16_t)d); break;
        case 0x0B: r[n] = (uint16_t)((r[n] & 0x00FFu) | ((uint16_t)d << 8)); break;
        case 0x0C:
            if (n == 0x04u) {
                /* NOP */
            } else if ((n & 4u) == 0u) {
                uint16_t tgt = fetch16();
                uint8_t take = 0u;
                if (n == 0x00u)      take = 1u;
                else if (n == 0x01u) take = (uint8_t)(q != 0u);
                else if (n == 0x02u) take = (uint8_t)(d == 0u);
                else if (n == 0x03u) take = (uint8_t)(df != 0u);
                else if (n == 0x08u) take = 0u; /* LSKP already skipped 2 bytes */
                else if (n == 0x09u) take = (uint8_t)(q == 0u);
                else if (n == 0x0Au) take = (uint8_t)(d != 0u);
                else                 take = (uint8_t)(df == 0u);
                if (take) r[p] = tgt;
            } else {
                uint8_t skip = 0u;
                if (n == 0x05u)      skip = (uint8_t)(q == 0u);
                else if (n == 0x06u) skip = (uint8_t)(d != 0u);
                else if (n == 0x07u) skip = (uint8_t)(df == 0u);
                else if (n == 0x0Cu) skip = (uint8_t)(ie != 0u);
                else if (n == 0x0Du) skip = (uint8_t)(q != 0u);
                else if (n == 0x0Eu) skip = (uint8_t)(d == 0u);
                else                 skip = (uint8_t)(df != 0u);
                if (skip) r[p] = (uint16_t)(r[p] + 2u);
            }
            break;
        case 0x0D: p = n; break;
        case 0x0E: x = n; break;
        default:
            switch (n) {
            case 0x00: d = mem_rd(r[x]); break;
            case 0x01: d = (uint8_t)(d | mem_rd(r[x])); break;
            case 0x02: d = (uint8_t)(d & mem_rd(r[x])); break;
            case 0x03: d = (uint8_t)(d ^ mem_rd(r[x])); break;
            case 0x04: { uint16_t s = (uint16_t)d + (uint16_t)mem_rd(r[x]); df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x05: { uint16_t s = (uint16_t)mem_rd(r[x]) + (uint16_t)(uint8_t)(~d) + 1u; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x06: df = (uint8_t)(d & 1u); d = (uint8_t)(d >> 1); break;
            case 0x07: { uint16_t s = (uint16_t)d + (uint16_t)(uint8_t)(~mem_rd(r[x])) + 1u; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x08: d = fetch8(); break;
            case 0x09: d = (uint8_t)(d | fetch8()); break;
            case 0x0A: d = (uint8_t)(d & fetch8()); break;
            case 0x0B: d = (uint8_t)(d ^ fetch8()); break;
            case 0x0C: { uint16_t s = (uint16_t)d + (uint16_t)fetch8(); df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x0D: { uint16_t s = (uint16_t)fetch8() + (uint16_t)(uint8_t)(~d) + 1u; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            case 0x0E: df = (uint8_t)(d >> 7); d = (uint8_t)(d << 1); break;
            default:   { uint16_t s = (uint16_t)d + (uint16_t)(uint8_t)(~fetch8()) + 1u; df = (uint8_t)(s >> 8); d = (uint8_t)s; break; }
            }
            break;
        }
    }
}

/* Native 1-call COPROC_FB_OP_BITMAP_SCALE (0x23, 44 B): 64x32 1bpp -> 160x192 4bpp */
static void blit_pixie_native(void) {
    uint8_t bg = (uint8_t)((pal_mode & 3u) << 1);
    uint8_t fg = (uint8_t)(bg + 1u);
    uint16_t soff = (uint16_t)((uint32_t)(st2_mem + 0x0900u));
    memset(cmd_buf, 0, 44u);
    cmd_buf[0]  = FB_OP_BITMAP_SCALE;
    cmd_buf[1]  = SLOT_VM_DATA;
    cmd_buf[2]  = BMSCALE_FMT_1BPP;
    cmd_buf[3]  = BMSCALE_FLAG_DIRTY;
    cmd_buf[4]  = (uint8_t)(soff & 0xFFu);
    cmd_buf[5]  = (uint8_t)((soff >> 8) & 0xFFu);
    cmd_buf[6]  = 8u;   cmd_buf[7]  = 0u;   /* src_stride = 8 B/row */
    cmd_buf[8]  = 64u;  cmd_buf[9]  = 0u;   /* src_w = 64 */
    cmd_buf[10] = 32u;  cmd_buf[11] = 0u;   /* src_h = 32 */
    cmd_buf[12] = 0u;   cmd_buf[13] = 0u;   /* dst_x = 0 */
    cmd_buf[14] = 0u;   cmd_buf[15] = 0u;   /* dst_y = 0 */
    cmd_buf[16] = 160u; cmd_buf[17] = 0u;   /* dst_w = 160 */
    cmd_buf[18] = 192u; cmd_buf[19] = 0u;   /* dst_h = 192 */
    wr32(&cmd_buf[20], vram_dirty);         /* dirty_lo (rows 0..31) */
    wr32(&cmd_buf[24], 0u);                 /* dirty_hi */
    cmd_buf[28] = bg;   cmd_buf[29] = fg;
    __fb_draw(cmd_buf, 44);
    vram_dirty = 0u;
}

int main(void) {
    uint8_t ctl = host_in[4];

    if (!vm_inited || ((ctl & 0x40u) != 0u)) {
        st2_reset();
        return 0;
    }

    uint8_t new_pal = (uint8_t)(ctl & 3u);
    if (new_pal != pal_mode) {
        pal_mode = new_pal;
        vram_dirty = 0xFFFFFFFFu;
        cpu_at_idl = 1u;
    }
    if ((ctl & 0x80u) != 0u) {
        vram_dirty = 0xFFFFFFFFu;
        cpu_at_idl = 1u;
    }

    /* Run COSMAC 1802 frame slice (DEFER_RSP gives full 13.2ms active video window!) */
    cpu_at_idl = 0u;
    cdp1802_step(220u);
    if (!cpu_at_idl) {
        cpu_slices++;
        if (cpu_slices >= 3u) { cpu_slices = 0u; cpu_at_idl = 1u; }
    }
    /* Commit Pixie 64x32 -> 160x192 in ONE native BITMAP_SCALE call when frame completes */
    uint8_t dirty_byte = 0u;
    if ((cpu_at_idl || ((ctl & 0x80u) != 0u)) && vram_dirty != 0u) {
        blit_pixie_native();
        dirty_byte = 0xFFu;
    }

    frame_cnt++;
    host_status[0] = (uint8_t)(frame_cnt & 0xFFu);
    host_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
    host_status[2] = (uint8_t)((frame_cnt >> 16) & 0xFFu);
    host_status[3] = (uint8_t)((frame_cnt >> 24) & 0xFFu);
    /* Native BITMAP_SCALE sets firmware fb_dirty_rows automatically; mirror in host_status */
    memset(host_status + 4u, dirty_byte, 6u);
    host_status[10] = (uint8_t)(r[p] & 0xFFu);
    host_status[11] = (uint8_t)(r[p] >> 8);
    host_status[12] = q;
    return 0;
}
