/*
 * studio2_vm.c — RCA Studio II (1977) Complete COSMAC CDP1802 + CDP1861 Pixie VM
 *
 * ZERO coprocessor firmware or WASM changes! The ENTIRE RCA COSMAC CDP1802
 * microprocessor (all 256 opcodes, 16x16-bit R[0..15], D/DF/P/X/T/Q/IE, EF1..EF4),
 * RCA Studio II 4 KiB memory map ($0000-$03FF BIOS, $0400-$07FF & $0A00-$0FFF Cart ROM,
 * $0800-$08FF Work RAM, $0900-$09FF 64x32 CDP1861 Pixie 1bpp VRAM), OUT 2 dual 10-key
 * keypad scanner (EF3/EF4), and Q-pin 600 Hz piezo buzzer run inside COPROC_CMD_VM_STEP!
 *
 * Display:
 *   - 64x32 1bpp Pixie VRAM ($0900-$09FF, 256 bytes) stretched exact 2.5x horizontally
 *     (4 Pixie px -> 10 Uzebox px via 80-byte nib_lut[16][5]) and exact 6x vertically
 *     -> 160x192 via COPROC_FB_OP_SPRITE (PACKED_4BPP).
 *   - 4 switchable CRT phosphor themes (host_in[4] bits 0..1):
 *       0: Authentic 1977 Studio II B&W TV (Black / Crisp White)
 *       1: P31 Green Phosphor CRT (Dark Green / Bright Green)
 *       2: Warm Amber CRT (Dark Amber / Bright Amber)
 *       3: Studio III / Victory Cobalt (Deep Blue / Gold)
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

/* Low-offset buffers for 16-bit FB_OP_SPRITE src_off (4bpp packed: 80 B x 6 rows) */
uint8_t  strip_buf[480];
uint8_t  cmd_buf[20];
uint8_t  nib_lut[80]; /* 16 x 5 packed 4bpp bytes for fast 4px -> 10px expansion */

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
uint8_t  render_cursor;
uint8_t  cpu_at_idl;
uint8_t  cpu_slices;
uint32_t frame_cnt;
uint32_t vram_dirty;
uint8_t  acc_dirty[6];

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
    /* Authentic RCA Studio II ~600 Hz piezo tone at 15,734 Hz synth rate:
     *   inc = round(600 / 15734 * 2^32) = 163,784,195 */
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

static void rebuild_nib_lut(uint8_t mode) {
    pal_mode = (uint8_t)(mode & 3u);
    /* Palette index pairs (bg, fg) matching UStudioII videoMode2600.c:
     *   0: B&W CRT (0=Black, 1=White)
     *   1: P31 Green Phosphor (2=DarkGreen, 3=BrightGreen)
     *   2: Amber Phosphor (4=DarkAmber, 5=BrightAmber)
     *   3: Studio III Cobalt (6=DeepBlue, 7=Gold) */
    uint8_t bg = (uint8_t)(pal_mode << 1);
    uint8_t fg = (uint8_t)(bg + 1u);
    uint8_t n;
    for (n = 0u; n < 16u; n++) {
        uint8_t c3 = (n & 8u) ? fg : bg;
        uint8_t c2 = (n & 4u) ? fg : bg;
        uint8_t c1 = (n & 2u) ? fg : bg;
        uint8_t c0 = (n & 1u) ? fg : bg;
        uint8_t *o = nib_lut + (uint16_t)n * 5u;
        o[0] = (uint8_t)((c3 << 4) | c3);
        o[1] = (uint8_t)((c3 << 4) | c2);
        o[2] = (uint8_t)((c2 << 4) | c1);
        o[3] = (uint8_t)((c1 << 4) | c1);
        o[4] = (uint8_t)((c0 << 4) | c0);
    }
    vram_dirty = 0xFFFFFFFFu;
    render_cursor = 0u;
    cpu_at_idl = 1u;
}

static void st2_reset(void) {
    uint16_t i;
    for (i = 0u; i < 16u; i++) r[i] = 0u;
    d = 0u; df = 0u; p = 0u; x = 0u; t = 0u; q = 0u; ie = 1u;
    key_latch = 0u;
    ef1_state = 0u;
    frame_cnt = 0u;
    render_cursor = 0u;
    cpu_at_idl = 0u;
    cpu_slices = 0u;
    vram_dirty = 0xFFFFFFFFu;
    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
    /* Clear 512 B Studio II RAM ($0800-$09FF, including 64x32 Pixie VRAM) */
    uint32_t *rp = (uint32_t *)(st2_mem + 0x0800u);
    for (i = 0u; i < 128u; i = (uint16_t)(i + 4u)) {
        rp[i] = 0u; rp[i + 1u] = 0u; rp[i + 2u] = 0u; rp[i + 3u] = 0u;
    }
    rebuild_nib_lut((uint8_t)(host_in[4] & 3u));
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

/* Execute COSMAC CDP1802 instructions (up to max_ops, yielding cleanly on IDL 0x00!) */
static void cdp1802_step(uint16_t max_ops) {
    uint16_t ops = 0u;
    /* Toggle EF1 at start of frame slice so CDP1861 VBLANK polling loops sync at 60 Hz */
    ef1_state = 1u;
    while (ops < max_ops) {
        if (ops == 24u) ef1_state = 0u;
        /* Clean-room BIOS fast-paths for bulk VRAM clear/rect when our BIOS is loaded ($0000==0x7A) */
        if (p == 6u && st2_mem[0] == 0x7Au) {
            uint16_t pc6 = r[6];
            if (pc6 == 0x0040u) {
                uint32_t *vp = (uint32_t *)(st2_mem + 0x0900u);
                uint8_t k;
                for (k = 0u; k < 64u; k = (uint8_t)(k + 4u)) {
                    vp[k] = 0u; vp[k + 1u] = 0u; vp[k + 2u] = 0u; vp[k + 3u] = 0u;
                }
                vram_dirty = 0xFFFFFFFFu;
                render_cursor = 0u;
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

        if (i == 0x00u) {
            if (n == 0u) {
                /* IDL: game finished drawing complete frame -> ready to commit Pixie rows! */
                cpu_at_idl = 1u;
                cpu_slices = 0u;
                break;
            }
            d = mem_rd(r[n]);
        } else if (i == 0x01u) {
            r[n] = (uint16_t)(r[n] + 1u);
        } else if (i == 0x02u) {
            r[n] = (uint16_t)(r[n] - 1u);
        } else if (i == 0x03u) {
            /* Short branches */
            uint8_t imm = fetch8();
            uint8_t take = 0u;
            if (n == 0x00u)      take = 1u;
            else if (n == 0x01u) take = (uint8_t)(q != 0u);
            else if (n == 0x02u) take = (uint8_t)(d == 0u);
            else if (n == 0x03u) take = (uint8_t)(df != 0u);
            else if (n == 0x04u) take = ef1_state;
            else if (n == 0x05u) take = 0u; /* EF2 */
            else if (n == 0x06u) take = test_ef3();
            else if (n == 0x07u) take = test_ef4();
            else if (n == 0x08u) take = 0u; /* NBR/SKP */
            else if (n == 0x09u) take = (uint8_t)(q == 0u);
            else if (n == 0x0Au) take = (uint8_t)(d != 0u);
            else if (n == 0x0Bu) take = (uint8_t)(df == 0u);
            else if (n == 0x0Cu) take = (uint8_t)(ef1_state == 0u);
            else if (n == 0x0Du) take = 1u; /* BN2 */
            else if (n == 0x0Eu) take = (uint8_t)(test_ef3() == 0u);
            else                 take = (uint8_t)(test_ef4() == 0u);
            if (take) {
                r[p] = (uint16_t)((r[p] & 0xFF00u) | (uint16_t)imm);
            }
        } else if (i == 0x04u) {
            d = mem_rd(r[n]);
            r[n] = (uint16_t)(r[n] + 1u);
        } else if (i == 0x05u) {
            mem_wr(r[n], d);
        } else if (i == 0x06u) {
            if (n == 0x00u) {
                r[x] = (uint16_t)(r[x] + 1u);
            } else if (n < 8u) {
                /* OUT 1..7 */
                uint8_t val = mem_rd(r[x]);
                r[x] = (uint16_t)(r[x] + 1u);
                if (n == 2u) {
                    key_latch = (uint8_t)(val & 0x0Fu);
                }
            } else if (n > 8u) {
                /* INP 1..7 */
                d = 0u;
                mem_wr(r[x], d);
            }
        } else if (i == 0x07u) {
            if (n == 0x00u || n == 0x01u) {
                uint8_t m = mem_rd(r[x]);
                r[x] = (uint16_t)(r[x] + 1u);
                p = (uint8_t)(m & 0x0Fu);
                x = (uint8_t)(m >> 4);
                ie = (uint8_t)(n == 0x00u);
            } else if (n == 0x02u) {
                d = mem_rd(r[x]); r[x] = (uint16_t)(r[x] + 1u);
            } else if (n == 0x03u) {
                mem_wr(r[x], d); r[x] = (uint16_t)(r[x] - 1u);
            } else if (n == 0x04u) {
                uint16_t s = (uint16_t)d + (uint16_t)mem_rd(r[x]) + (uint16_t)df;
                df = (uint8_t)(s >> 8); d = (uint8_t)s;
            } else if (n == 0x05u) {
                uint16_t s = (uint16_t)mem_rd(r[x]) + (uint16_t)(uint8_t)(~d) + (uint16_t)df;
                df = (uint8_t)(s >> 8); d = (uint8_t)s;
            } else if (n == 0x06u) {
                uint8_t c = (uint8_t)(d & 1u);
                d = (uint8_t)((d >> 1) | (df << 7)); df = c;
            } else if (n == 0x07u) {
                uint16_t s = (uint16_t)d + (uint16_t)(uint8_t)(~mem_rd(r[x])) + (uint16_t)df;
                df = (uint8_t)(s >> 8); d = (uint8_t)s;
            } else if (n == 0x08u) {
                mem_wr(r[x], t);
            } else if (n == 0x09u) {
                t = (uint8_t)((x << 4) | p);
                mem_wr(r[2], t); r[2] = (uint16_t)(r[2] - 1u);
                x = p;
            } else if (n == 0x0Au) {
                q = 0u; sync_audio(0u);
            } else if (n == 0x0Bu) {
                q = 1u; sync_audio(1u);
            } else if (n == 0x0Cu) {
                uint16_t s = (uint16_t)d + (uint16_t)fetch8() + (uint16_t)df;
                df = (uint8_t)(s >> 8); d = (uint8_t)s;
            } else if (n == 0x0Du) {
                uint16_t s = (uint16_t)fetch8() + (uint16_t)(uint8_t)(~d) + (uint16_t)df;
                df = (uint8_t)(s >> 8); d = (uint8_t)s;
            } else if (n == 0x0Eu) {
                uint8_t c = (uint8_t)(d >> 7);
                d = (uint8_t)((d << 1) | df); df = c;
            } else {
                uint16_t s = (uint16_t)d + (uint16_t)(uint8_t)(~fetch8()) + (uint16_t)df;
                df = (uint8_t)(s >> 8); d = (uint8_t)s;
            }
        } else if (i == 0x08u) {
            d = (uint8_t)(r[n] & 0xFFu);
        } else if (i == 0x09u) {
            d = (uint8_t)(r[n] >> 8);
        } else if (i == 0x0Au) {
            r[n] = (uint16_t)((r[n] & 0xFF00u) | (uint16_t)d);
        } else if (i == 0x0Bu) {
            r[n] = (uint16_t)((r[n] & 0x00FFu) | ((uint16_t)d << 8));
        } else if (i == 0x0Cu) {
            /* Long branches & long skips */
            if (n == 0x04u) {
                /* NOP */
            } else if ((n & 4u) == 0u) {
                /* Long branch: C0..C3, C8..CB */
                uint16_t tgt = fetch16();
                uint8_t take = 0u;
                if (n == 0x00u)      take = 1u;
                else if (n == 0x01u) take = (uint8_t)(q != 0u);
                else if (n == 0x02u) take = (uint8_t)(d == 0u);
                else if (n == 0x03u) take = (uint8_t)(df != 0u);
                else if (n == 0x08u) take = 0u; /* NLBR -> LSKP handled below! */
                else if (n == 0x09u) take = (uint8_t)(q == 0u);
                else if (n == 0x0Au) take = (uint8_t)(d != 0u);
                else                 take = (uint8_t)(df == 0u);
                if (n == 0x08u) {
                    /* LSKP: already skipped 2 bytes via fetch16()! */
                } else if (take) {
                    r[p] = tgt;
                }
            } else {
                /* Conditional long skips: C5..C7, CC..CF */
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
        } else if (i == 0x0Du) {
            p = n;
        } else if (i == 0x0Eu) {
            x = n;
        } else {
            /* i == 0x0F: ALU memory / immediate */
            if (n == 0x00u)      d = mem_rd(r[x]);
            else if (n == 0x01u) d = (uint8_t)(d | mem_rd(r[x]));
            else if (n == 0x02u) d = (uint8_t)(d & mem_rd(r[x]));
            else if (n == 0x03u) d = (uint8_t)(d ^ mem_rd(r[x]));
            else if (n == 0x04u) { uint16_t s = (uint16_t)d + (uint16_t)mem_rd(r[x]); df = (uint8_t)(s >> 8); d = (uint8_t)s; }
            else if (n == 0x05u) { uint16_t s = (uint16_t)mem_rd(r[x]) + (uint16_t)(uint8_t)(~d) + 1u; df = (uint8_t)(s >> 8); d = (uint8_t)s; }
            else if (n == 0x06u) { df = (uint8_t)(d & 1u); d = (uint8_t)(d >> 1); }
            else if (n == 0x07u) { uint16_t s = (uint16_t)d + (uint16_t)(uint8_t)(~mem_rd(r[x])) + 1u; df = (uint8_t)(s >> 8); d = (uint8_t)s; }
            else if (n == 0x08u) d = fetch8();
            else if (n == 0x09u) d = (uint8_t)(d | fetch8());
            else if (n == 0x0Au) d = (uint8_t)(d & fetch8());
            else if (n == 0x0Bu) d = (uint8_t)(d ^ fetch8());
            else if (n == 0x0Cu) { uint16_t s = (uint16_t)d + (uint16_t)fetch8(); df = (uint8_t)(s >> 8); d = (uint8_t)s; }
            else if (n == 0x0Du) { uint16_t s = (uint16_t)fetch8() + (uint16_t)(uint8_t)(~d) + 1u; df = (uint8_t)(s >> 8); d = (uint8_t)s; }
            else if (n == 0x0Eu) { df = (uint8_t)(d >> 7); d = (uint8_t)(d << 1); }
            else                 { uint16_t s = (uint16_t)d + (uint16_t)(uint8_t)(~fetch8()) + 1u; df = (uint8_t)(s >> 8); d = (uint8_t)s; }
        }
    }
}

/* Render up to `max_rows` dirty Pixie 64x32 rows -> 160x192 (exact 2.5x H x 6x V) */
static void render_pixie_rows(uint8_t max_rows) {
    uint8_t k, drawn = 0u;
    for (k = 0u; k < 32u && drawn < max_rows; k++) {
        uint8_t y = (uint8_t)((render_cursor + k) & 31u);
        uint32_t bit = (uint32_t)1u << y;
        if ((vram_dirty & bit) == 0u) continue;
        vram_dirty &= ~bit;
        drawn++;
        render_cursor = (uint8_t)((y + 1u) & 31u);

        /* Expand 8 VRAM bytes (64 pixels) -> 80 packed 4bpp bytes via nib_lut[16][5] */
        uint8_t *vp = st2_mem + 0x0900u + ((uint16_t)y << 3);
        uint8_t *dp = strip_buf;
        uint8_t bi;
        for (bi = 0u; bi < 8u; bi++) {
            uint8_t b = vp[bi];
            uint8_t *lhi = nib_lut + (uint16_t)(b >> 4) * 5u;
            uint8_t *llo = nib_lut + (uint16_t)(b & 0x0Fu) * 5u;
            dp[0] = lhi[0]; dp[1] = lhi[1]; dp[2] = lhi[2]; dp[3] = lhi[3]; dp[4] = lhi[4];
            dp[5] = llo[0]; dp[6] = llo[1]; dp[7] = llo[2]; dp[8] = llo[3]; dp[9] = llo[4];
            dp += 10;
        }
        /* Replicate 80-byte scanline 6x vertically using 32-bit word copies */
        uint32_t *s0 = (uint32_t *)strip_buf;
        uint32_t *s1 = (uint32_t *)(strip_buf + 80u);
        uint32_t *s2 = (uint32_t *)(strip_buf + 160u);
        uint32_t *s3 = (uint32_t *)(strip_buf + 240u);
        uint32_t *s4 = (uint32_t *)(strip_buf + 320u);
        uint32_t *s5 = (uint32_t *)(strip_buf + 400u);
        uint8_t w;
        for (w = 0u; w < 20u; w = (uint8_t)(w + 4u)) {
            uint32_t v0 = s0[w];      s1[w] = v0;      s2[w] = v0;      s3[w] = v0;      s4[w] = v0;      s5[w] = v0;
            uint32_t v1 = s0[w + 1u]; s1[w + 1u] = v1; s2[w + 1u] = v1; s3[w + 1u] = v1; s4[w + 1u] = v1; s5[w + 1u] = v1;
            uint32_t v2 = s0[w + 2u]; s1[w + 2u] = v2; s2[w + 2u] = v2; s3[w + 2u] = v2; s4[w + 2u] = v2; s5[w + 2u] = v2;
            uint32_t v3 = s0[w + 3u]; s1[w + 3u] = v3; s2[w + 3u] = v3; s3[w + 3u] = v3; s4[w + 3u] = v3; s5[w + 3u] = v3;
        }

        uint8_t y0 = (uint8_t)(y * 6u);
        uint16_t soff = (uint16_t)((uint32_t)&strip_buf[0]);
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = 0x04u; /* COPROC_SPR_FLAG_PACKED_4BPP */
        cmd_buf[3]  = 0u;
        cmd_buf[4]  = 0u;   cmd_buf[5]  = 0u;
        cmd_buf[6]  = y0;   cmd_buf[7]  = 0u;
        cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
        cmd_buf[10] = 6u;   cmd_buf[11] = 0u;
        cmd_buf[12] = (uint8_t)(soff & 0xFFu);
        cmd_buf[13] = (uint8_t)((soff >> 8) & 0xFFu);
        cmd_buf[14] = 80u;  cmd_buf[15] = 0u;
        __fb_draw(cmd_buf, 16);

        /* Mark 4-line FB strips overlapping [y0 .. y0+5] dirty */
        uint8_t s_a = (uint8_t)(y0 >> 2);
        uint8_t s_b = (uint8_t)((y0 + 3u) >> 2);
        uint8_t s_c = (uint8_t)((y0 + 5u) >> 2);
        acc_dirty[s_a >> 3] |= (uint8_t)(1u << (s_a & 7u));
        acc_dirty[s_b >> 3] |= (uint8_t)(1u << (s_b & 7u));
        acc_dirty[s_c >> 3] |= (uint8_t)(1u << (s_c & 7u));
    }
}

int main(void) {
    uint8_t ctl = host_in[4];

    if (!vm_inited || ((ctl & 0x40u) != 0u)) {
        st2_reset();
        return 0;
    }

    uint8_t i;
    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;

    if ((uint8_t)(ctl & 3u) != pal_mode) {
        rebuild_nib_lut((uint8_t)(ctl & 3u));
    }
    if ((ctl & 0x80u) != 0u) {
        vram_dirty = 0xFFFFFFFFu;
        render_cursor = 0u;
        cpu_at_idl = 1u;
    }

    /* Flicker-free VBLANK-safe frame step (<= 10,000 VM ops = <= 2.3 ms on 160 MHz ESP8266!):
     *   - Only commit Pixie VRAM rows to FB once 1802 reaches IDL (complete drawn frame!)
     *     or after 5 slices for non-IDL polling carts. */
    if (cpu_at_idl && vram_dirty != 0u) {
        render_pixie_rows(6u);
        if (vram_dirty == 0u) cpu_at_idl = 0u;
    } else {
        cpu_at_idl = 0u;
        cdp1802_step(85u);
        if (!cpu_at_idl) {
            cpu_slices++;
            if (cpu_slices >= 5u) { cpu_slices = 0u; cpu_at_idl = 1u; }
        }
    }

    frame_cnt++;
    host_status[0] = (uint8_t)(frame_cnt & 0xFFu);
    host_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
    host_status[2] = (uint8_t)((frame_cnt >> 16) & 0xFFu);
    host_status[3] = (uint8_t)((frame_cnt >> 24) & 0xFFu);
    for (i = 0u; i < 6u; i++) host_status[4u + i] = acc_dirty[i];
    host_status[10] = (uint8_t)(r[p] & 0xFFu);
    host_status[11] = (uint8_t)(r[p] >> 8);
    host_status[12] = q;
    return 0;
}
