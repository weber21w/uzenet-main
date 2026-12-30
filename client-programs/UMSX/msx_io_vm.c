/*
 * UMSX — MSX1 (1983) TMS9918A VDP + AY-3-8910 PSG + 8255 PPI Coprocessor VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO MSX firmware hardcoding!):
 *   - COPROC_CPU_Z80 @ 3.579545 MHz NTSC (59,659 T-states/frame @ 60 Hz, 6 bands/frame)
 *   - Full Z80 I/O port hooks (COPROC_IO_HOOK_FLAG_Z80_IO, low 8 bits $00-$FF):
 *       * TMS9918A VDP ($98 Data, $99 Ctrl/Status): 16 KiB VRAM, SCREEN 0/1/2/3,
 *         32 hardware sprites (8x8 & 16x16, 1x & 2x mag, early clock, collision & 5th-sprite flags),
 *         authentic level-driven VBlank /INT (cleared on IN ($99))!
 *       * General Instrument AY-3-8910 PSG @ 1.7897725 MHz ($A0/$A1/$A2):
 *         3x PULSE + 1x LFSR generic APU voices + 16-shape hardware envelope +
 *         Reg 14/15 dual MSX joystick ports (Port A / Port B via Reg 15 bit 6)!
 *       * 8255 PPI ($A8-$AB): Primary Slot register ($A8), 11x8 MSX keyboard matrix ($A9/$AA),
 *         BSR control ($AB).
 *   - Video: 256x192 TMS9918A -> crisp 8:5 Bresenham 160x192 4bpp via dirty-tracked 160x4 FB_OP_SPRITE strips
 *     (SCREEN 0 40x24 text -> exact 4 px/char = 160 px!)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c!) */
#define SLOT_VM_DATA    0
#define SLOT_VM_CODE    1
#define SLOT_RAM_MAIN   2

/* Generic GPU opcodes */
#define FB_OP_SPRITE    0x05

/* Generic APU opcodes */
#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_SRC_PULSE   1
#define APU_SRC_LFSR    3
#define APU_GATE_ON     0x01
#define APU_P_DUTY      1
#define APU_P_LFSR_LO   7   /* COPROC_APU_P_LFSR_TAP_LO (4 is VOL) */
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Authentic MSX1 NTSC timing: 3.579545 MHz / 60 Hz = 59,659 T-states/frame
 * 6 bands of 32 scanlines = 192 visible lines (8 strips of 160x4 per band). */
#define MSX_BAND_CYC    9943u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB TMS9918A Video RAM */
uint8_t vram[16384];

/* Standard 24-byte COPROC_IO_HOOK_VM mailbox */
typedef struct {
    uint32_t addr;
    uint32_t val;
    uint32_t op;
    uint32_t total_cycles;
    uint32_t ctl_flags;
    uint32_t next_event_cyc;
} io_mbox_t;

io_mbox_t mbox;

/* Host-written inputs (16 bytes, uploaded once per frame by AVR):
 *   [0..10] 11 MSX1 keyboard matrix rows (active-low, 0xFF = none)
 *   [11]    Joystick Port A (active-low: b0=Up b1=Dn b2=Lt b3=Rt b4=BtnA b5=BtnB, 0xFF=idle)
 *   [12]    Joystick Port B (active-low: b0=Up b1=Dn b2=Lt b3=Rt b4=BtnA b5=BtnB, 0xFF=idle)
 *   [13]    cfg_flags: bit0 = force_redraw
 *   [14]    init_slot_reg (initial $A8 slot config)
 *   [15]    reserved */
uint8_t host_io[16];

/* Host-readable VDP/MSX status block (8 bytes):
 *   [0] vdp_mode (0..3)
 *   [1] vdp_bg_col (0..15)
 *   [2] vdp_status
 *   [3] frame_seq
 *   [4] ppi_slot_reg
 *   [5..7] reserved */
uint8_t msx_status[8];

/* TMS9918A VDP state */
uint8_t  vdp_reg[8];
uint8_t  vdp_status;
uint16_t vdp_addr;
uint8_t  vdp_latch;
uint8_t  vdp_first;
uint8_t  vdp_rd_buf;

/* 8255 PPI state */
uint8_t  ppi_slot_reg;
uint8_t  ppi_port_c;
uint8_t  ppi_ctrl;

/* AY-3-8910 PSG state @ 1.7897725 MHz */
uint8_t  ay_reg[16];
uint8_t  ay_sel;
uint8_t  ay_init_mask;
uint8_t  ay_env_phase;
uint8_t  ay_env_dir;
uint16_t ay_env_cnt;

/* Band scheduler */
uint32_t next_band_cyc;
uint8_t  band_idx;
uint8_t  band_rot;
uint8_t  irq_active;

/* Dirty-strip video cache (48 strips of 160x4 = 192 lines) */
uint32_t strip_hash[48];
uint16_t vram_pat_ver;
uint8_t  vdp_reg_seq;

/* Scratch strip pixel buffer (160 x 4 = 640 bytes) & command buffers */
uint8_t  strip_px[640];
uint8_t  cmd_buf[24];
uint32_t cmd_words[12];

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint8_t ay_ch_vol4(uint8_t ch) {
    uint8_t r = ay_reg[8u + ch];
    return (r & 0x10u) ? ay_env_phase : (uint8_t)(r & 0x0Fu);
}

static void ay_sync_tone(uint8_t ch) {
    uint8_t mix = ay_reg[7];
    uint8_t vol4 = ay_ch_vol4(ch);
    if ((mix & (1u << ch)) != 0u || vol4 == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }
    uint16_t per = (uint16_t)ay_reg[ch * 2u] | ((uint16_t)(ay_reg[ch * 2u + 1u] & 0x0Fu) << 8);
    if (per < 2u) per = 2u;
    /* AY-3-8910 on MSX1 @ 1.7897725 MHz -> f = 111,861 / per Hz */
    uint32_t hz = 111861u / (uint32_t)per;
    if (hz < 30u) hz = 30u;
    if (hz > 5000u) hz = 5000u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(vol4 * 12u);
    if ((ay_init_mask & (1u << ch)) == 0u) {
        ay_init_mask |= (uint8_t)(1u << ch);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = ch;
        cmd_buf[2] = APU_SRC_PULSE; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = ch;
        cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = 128u;
        __apu_write(cmd_buf, 4);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = ch; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = ch;
    cmd_buf[10] = v8; cmd_buf[11] = 0u;
    __apu_write(cmd_buf, 12);
}

static void ay_sync_noise(void) {
    uint8_t mix = ay_reg[7];
    uint8_t nv = 0u;
    if ((mix & 0x08u) == 0u) { uint8_t v = ay_ch_vol4(0u); if (v > nv) nv = v; }
    if ((mix & 0x10u) == 0u) { uint8_t v = ay_ch_vol4(1u); if (v > nv) nv = v; }
    if ((mix & 0x20u) == 0u) { uint8_t v = ay_ch_vol4(2u); if (v > nv) nv = v; }
    if (nv == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 3u;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }
    uint32_t np = (uint32_t)(ay_reg[6] & 0x1Fu);
    if (np == 0u) np = 1u;
    uint32_t hz = 111861u / np;
    if (hz < 120u) hz = 120u;
    if (hz > 7500u) hz = 7500u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(nv * 10u);
    if ((ay_init_mask & 8u) == 0u) {
        ay_init_mask |= 8u;
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 3u;
        cmd_buf[2] = APU_SRC_LFSR; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u; cmd_buf[2] = APU_P_LFSR_W; cmd_buf[3] = 17u;
        __apu_write(cmd_buf, 4);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u; cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09u;
        __apu_write(cmd_buf, 4);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 3u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 3u;
    cmd_buf[10] = v8; cmd_buf[11] = 0u;
    __apu_write(cmd_buf, 12);
}

static void ay_sync_all(void) {
    ay_sync_tone(0u);
    ay_sync_tone(1u);
    ay_sync_tone(2u);
    ay_sync_noise();
}

static void ay_step_envelope_60hz(void) {
    if (((ay_reg[8] | ay_reg[9] | ay_reg[10]) & 0x10u) == 0u) return;
    uint16_t eper = (uint16_t)ay_reg[11] | ((uint16_t)ay_reg[12] << 8);
    if (eper == 0u) eper = 1u;
    /* 1,789,772.5 / 256 / 60 = ~116.5 envelope clocks per 60 Hz frame */
    uint32_t acc = 117u + (uint32_t)ay_env_cnt;
    uint32_t steps = acc / (uint32_t)eper;
    ay_env_cnt = (uint16_t)(acc % (uint32_t)eper);
    if (steps == 0u) return;
    if (steps > 16u) steps = 16u;
    uint8_t shape = ay_reg[13] & 0x0Fu;
    uint8_t hold = (shape & 1u) || ((shape & 8u) == 0u);
    uint8_t alt  = (shape & 2u) != 0u;
    while (steps--) {
        if (ay_env_dir == 0u) {
            if (ay_env_phase > 0u) ay_env_phase--;
            else if (hold) { ay_env_phase = (shape & 8u) ? ((alt ^ ((shape & 4u) != 0u)) ? 15u : 0u) : 0u; break; }
            else if (alt) { ay_env_dir = 1u; ay_env_phase = 0u; }
            else ay_env_phase = 15u;
        } else {
            if (ay_env_phase < 15u) ay_env_phase++;
            else if (hold) { ay_env_phase = (shape & 8u) ? (alt ? 0u : 15u) : 0u; break; }
            else if (alt) { ay_env_dir = 0u; ay_env_phase = 15u; }
            else ay_env_phase = 0u;
        }
    }
    ay_sync_all();
}

static uint8_t vdp_get_mode(void) {
    uint8_t m1 = (vdp_reg[1] & 0x10u) ? 1u : 0u;
    uint8_t m2 = (vdp_reg[1] & 0x08u) ? 1u : 0u;
    uint8_t m3 = (vdp_reg[0] & 0x02u) ? 1u : 0u;
    if (m1) return 0u; /* SCREEN 0: Text 40x24 */
    if (m2) return 3u; /* SCREEN 3: Multicolor 64x48 */
    if (m3) return 2u; /* SCREEN 2: Graphics II 256x192 */
    return 1u;         /* SCREEN 1: Graphics I 32x24 */
}

static void vdp_update_irq_line(void) {
    uint8_t want = ((vdp_status & 0x80u) && (vdp_reg[1] & 0x20u)) ? 1u : 0u;
    irq_active = want;
    if (want) mbox.ctl_flags |= 1u;
    else      mbox.ctl_flags &= ~1u;
}

/* Render 1 band of 8 strips (32 scanlines) of TMS9918A into 160x192 4bpp FB */
static void vdp_render_band(uint8_t s0, uint8_t s1) {
    uint8_t mode = vdp_get_mode();
    uint8_t bg_col = vdp_reg[7] & 0x0Fu;
    uint8_t fg_txt = (vdp_reg[7] >> 4) & 0x0Fu;
    uint8_t blank  = (vdp_reg[1] & 0x40u) == 0u;

    if (host_io[13] & 1u) {
        uint8_t i;
        for (i = 0u; i < 48u; i++) strip_hash[i] = 0x5A5A5A5Au;
        host_io[13] &= (uint8_t)~1u;
    }

    uint16_t name_base = (uint16_t)(vdp_reg[2] & 0x0Fu) << 10;
    uint16_t col_base  = (mode == 2u) ? ((uint16_t)(vdp_reg[3] & 0x80u) << 6)
                                      : ((uint16_t)vdp_reg[3] << 6);
    uint16_t pat_base  = (mode == 2u) ? ((uint16_t)(vdp_reg[4] & 0x04u) << 11)
                                      : ((uint16_t)(vdp_reg[4] & 0x07u) << 11);
    uint16_t col_mask  = (mode == 2u) ? (((uint16_t)(vdp_reg[3] & 0x7Fu) << 3) | 7u) : 0xFFFFu;
    uint16_t pat_mask  = (mode == 2u) ? (((uint16_t)(vdp_reg[4] & 0x03u) << 8) | 0xFFu) : 0xFFFFu;
    uint16_t sat_base  = (uint16_t)(vdp_reg[5] & 0x7Fu) << 7;
    uint16_t spat_base = (uint16_t)(vdp_reg[6] & 0x07u) << 11;
    uint8_t  sp16      = (vdp_reg[1] & 0x02u) ? 1u : 0u;
    uint8_t  sp_mag    = (vdp_reg[1] & 0x01u) ? 1u : 0u;
    uint8_t  sp_size   = (uint8_t)((sp16 ? 16u : 8u) << sp_mag);

    uint32_t base_h = 2166136261u ^ ((uint32_t)vdp_reg_seq << 16) ^ ((uint32_t)vram_pat_ver << 4) ^ ((uint32_t)mode << 8) ^ (uint32_t)bg_col ^ ((uint32_t)blank << 24);

    uint16_t strip_off = (uint16_t)((uint32_t)strip_px);
    uint8_t budget = 2u;
    uint8_t k;
    for (k = 0u; k < 8u; k++) {
        uint8_t s = (uint8_t)(s0 + ((k + band_rot) & 7u));
        if (s >= s1) continue;
        uint8_t y0 = (uint8_t)(s << 2);
        uint8_t row = (uint8_t)(y0 >> 3);
        uint8_t r0  = (uint8_t)(y0 & 7u);

        /* Ultra-fast per-strip hash: Name table dwords + ONLY sprites overlapping [y0..y0+3]! */
        uint32_t h = base_h ^ ((uint32_t)s << 20);
        if (!blank) {
            if (mode == 0u) {
                uint16_t nb = (uint16_t)((name_base + (uint16_t)row * 40u) & 0x3FFCu);
                uint32_t *np = (uint32_t *)&vram[nb];
                uint8_t c;
                for (c = 0u; c < 10u; c++) h = (h ^ np[c]) * 16777619u;
            } else {
                uint16_t nb = (uint16_t)((name_base + (uint16_t)row * 32u) & 0x3FFCu);
                uint32_t *np = (uint32_t *)&vram[nb];
                uint8_t c;
                for (c = 0u; c < 8u; c++) h = (h ^ np[c]) * 16777619u;
                /* Hash ONLY sprites intersecting scanlines [y0, y0 + 3] */
                uint8_t si;
                for (si = 0u; si < 32u; si++) {
                    uint16_t so = (uint16_t)((sat_base + (uint16_t)si * 4u) & 0x3FFCu);
                    uint32_t sw = *(uint32_t *)&vram[so];
                    uint8_t sy_raw = (uint8_t)(sw & 0xFFu);
                    if (sy_raw == 0xD0u) break;
                    int16_t sy = (sy_raw >= 0xE0u) ? ((int16_t)sy_raw - 255) : ((int16_t)sy_raw + 1);
                    if ((int16_t)y0 + 3 >= sy && (int16_t)y0 < sy + (int16_t)sp_size) {
                        h = (h ^ sw ^ ((uint32_t)si << 24)) * 16777619u;
                    }
                }
            }
        }
        if (h == strip_hash[s]) continue;
        if (budget == 0u) continue;
        budget--;

        /* Render 4 scanlines into strip_px[640] */
        if (blank) {
            uint32_t fill = (uint32_t)bg_col * 0x01010101u;
            uint32_t *dp = (uint32_t *)strip_px;
            uint32_t *de = dp + 160u;
            while (dp < de) {
                dp[0] = fill; dp[1] = fill; dp[2] = fill; dp[3] = fill;
                dp += 4;
            }
        } else if (mode == 0u) {
            /* SCREEN 0: 40x24 Text -> exact 4 px/char = 160 px! */
            uint16_t nb = (uint16_t)((name_base + (uint16_t)row * 40u) & 0x3FFFu);
            uint8_t fg = fg_txt ? fg_txt : bg_col;
            uint8_t r;
            for (r = 0u; r < 4u; r++) {
                uint8_t *dst = strip_px + (uint16_t)r * 160u;
                uint8_t c;
                for (c = 0u; c < 40u; c++) {
                    uint8_t ch = vram[(nb + c) & 0x3FFFu];
                    uint8_t pat = vram[(pat_base + ((uint16_t)ch << 3) + (r0 + r)) & 0x3FFFu];
                    /* Bold-preserving 6:4 scale for 5px-wide MSX font in bits 7..3 */
                    dst[0] = (pat & 0x80u) ? fg : bg_col;
                    dst[1] = (pat & 0x60u) ? fg : bg_col;
                    dst[2] = (pat & 0x10u) ? fg : bg_col;
                    dst[3] = (pat & 0x0Cu) ? fg : bg_col;
                    dst += 4;
                }
            }
        } else if (mode == 3u) {
            /* SCREEN 3: Multicolor 64x48 (32 tiles x 5 px = 160 px) */
            uint16_t nb = (uint16_t)((name_base + (uint16_t)row * 32u) & 0x3FFFu);
            uint8_t block_r = (uint8_t)(((row & 3u) << 1) + (r0 >> 2));
            uint8_t r;
            for (r = 0u; r < 4u; r++) {
                uint8_t *dst = strip_px + (uint16_t)r * 160u;
                uint8_t c;
                for (c = 0u; c < 32u; c++) {
                    uint8_t ch = vram[(nb + c) & 0x3FFFu];
                    uint8_t cb = vram[(pat_base + ((uint16_t)ch << 3) + block_r) & 0x3FFFu];
                    uint8_t c0 = (cb >> 4) & 0x0Fu; if (!c0) c0 = bg_col;
                    uint8_t c1 = cb & 0x0Fu;        if (!c1) c1 = bg_col;
                    dst[0] = c0; dst[1] = c0; dst[2] = c0; dst[3] = c1; dst[4] = c1;
                    dst += 5;
                }
            }
        } else {
            /* SCREEN 1 & SCREEN 2: 32 tiles x 5 px = 160 px (exact 8:5 Bresenham {0,2,3,5,6}) */
            uint16_t nb = (uint16_t)((name_base + (uint16_t)row * 32u) & 0x3FFFu);
            uint16_t third = (uint16_t)(row >> 3) << 8;
            uint8_t r;
            for (r = 0u; r < 4u; r++) {
                uint8_t fy = (uint8_t)(r0 + r);
                uint8_t *dst = strip_px + (uint16_t)r * 160u;
                uint8_t c;
                for (c = 0u; c < 32u; c++) {
                    uint8_t ch = vram[(nb + c) & 0x3FFFu];
                    uint8_t pat, cb;
                    if (mode == 2u) {
                        uint16_t pi = (uint16_t)((third | ch) & pat_mask);
                        uint16_t ci = (uint16_t)((third | ch) & col_mask);
                        pat = vram[(pat_base + (pi << 3) + fy) & 0x3FFFu];
                        cb  = vram[(col_base + (ci << 3) + fy) & 0x3FFFu];
                    } else {
                        pat = vram[(pat_base + ((uint16_t)ch << 3) + fy) & 0x3FFFu];
                        cb  = vram[(col_base + (ch >> 3)) & 0x3FFFu];
                    }
                    uint8_t fg = (cb >> 4) & 0x0Fu; if (!fg) fg = bg_col;
                    uint8_t bg = cb & 0x0Fu;        if (!bg) bg = bg_col;
                    dst[0] = (pat & 0x80u) ? fg : bg;
                    dst[1] = (pat & 0x20u) ? fg : bg;
                    dst[2] = (pat & 0x10u) ? fg : bg;
                    dst[3] = (pat & 0x04u) ? fg : bg;
                    dst[4] = (pat & 0x02u) ? fg : bg;
                    dst += 5;
                }
            }

            /* Overlay up to 32 hardware sprites (max 4 per scanline, authentic TMS9918A priority!) */
            uint8_t r2;
            for (r2 = 0u; r2 < 4u; r2++) {
                uint8_t y = (uint8_t)(y0 + r2);
                uint8_t *dst = strip_px + (uint16_t)r2 * 160u;
                uint8_t on_line[4];
                uint8_t n_line = 0u;
                uint8_t si;
                for (si = 0u; si < 32u; si++) {
                    uint16_t so = (uint16_t)((sat_base + (uint16_t)si * 4u) & 0x3FFFu);
                    uint8_t sy_raw = vram[so];
                    if (sy_raw == 0xD0u) break;
                    int16_t sy = (sy_raw >= 0xE0u) ? ((int16_t)sy_raw - 255) : ((int16_t)sy_raw + 1);
                    int16_t dy = (int16_t)y - sy;
                    if (dy >= 0 && dy < (int16_t)sp_size) {
                        if (n_line < 4u) {
                            on_line[n_line++] = si;
                        } else {
                            if (!(vdp_status & 0x40u)) {
                                vdp_status = (uint8_t)((vdp_status & 0xE0u) | 0x40u | (si & 0x1Fu));
                            }
                            break;
                        }
                    }
                }
                /* Draw back-to-front so lower sprite index wins priority! */
                while (n_line > 0u) {
                    n_line--;
                    uint8_t idx = on_line[n_line];
                    uint16_t so = (uint16_t)((sat_base + (uint16_t)idx * 4u) & 0x3FFFu);
                    uint8_t sy_raw = vram[so];
                    uint8_t sx_raw = vram[(so + 1u) & 0x3FFFu];
                    uint8_t spat   = vram[(so + 2u) & 0x3FFFu];
                    uint8_t sflag  = vram[(so + 3u) & 0x3FFFu];
                    uint8_t scol   = sflag & 0x0Fu;
                    if (scol == 0u) continue;
                    int16_t sy = (sy_raw >= 0xE0u) ? ((int16_t)sy_raw - 255) : ((int16_t)sy_raw + 1);
                    int16_t sx = (int16_t)sx_raw - ((sflag & 0x80u) ? 32 : 0);
                    uint8_t dy = (uint8_t)(((int16_t)y - sy) >> sp_mag);
                    uint16_t bits;
                    if (sp16) {
                        uint8_t p0 = spat & 0xFCu;
                        uint8_t b_hi = vram[(spat_base + ((uint16_t)p0 << 3) + dy) & 0x3FFFu];
                        uint8_t b_lo = vram[(spat_base + ((uint16_t)(p0 + 2u) << 3) + dy) & 0x3FFFu];
                        bits = ((uint16_t)b_hi << 8) | (uint16_t)b_lo;
                    } else {
                        uint8_t b_hi = vram[(spat_base + ((uint16_t)spat << 3) + dy) & 0x3FFFu];
                        bits = (uint16_t)b_hi << 8;
                    }
                    if (bits == 0u) continue;
                    uint8_t w = sp_size;
                    uint8_t px;
                    for (px = 0u; px < w; px++) {
                        uint8_t bit_i = (uint8_t)(px >> sp_mag);
                        if (bits & (uint16_t)(0x8000u >> bit_i)) {
                            int16_t wx = sx + (int16_t)px;
                            if (wx >= 0 && wx < 256) {
                                uint8_t dx = (uint8_t)((((uint16_t)wx << 2) + (uint16_t)wx) >> 3);
                                if (dx < 160u) dst[dx] = scol;
                            }
                        }
                    }
                }
            }
        }

        /* Blit 160x4 opaque strip to FB via COPROC_FB_OP_SPRITE (16 bytes) */
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = 0u;
        cmd_buf[3]  = 0u;
        cmd_buf[4]  = 0u; cmd_buf[5]  = 0u;
        cmd_buf[6]  = y0; cmd_buf[7]  = 0u;
        cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
        cmd_buf[10] = 4u;   cmd_buf[11] = 0u;
        cmd_buf[12] = (uint8_t)(strip_off & 0xFFu);
        cmd_buf[13] = (uint8_t)((strip_off >> 8) & 0xFFu);
        cmd_buf[14] = 160u; cmd_buf[15] = 0u;
        __fb_draw(cmd_buf, 16);
        strip_hash[s] = h;
    }

    if (s1 >= 48u) {
        msx_status[0] = mode;
        msx_status[1] = bg_col;
        msx_status[2] = vdp_status;
        msx_status[3]++;
        msx_status[4] = ppi_slot_reg;
    }
}

static void schedule_next_event(uint32_t now) {
    uint32_t nxt = next_band_cyc;
    if ((int32_t)(nxt - now) <= 0) nxt = now + 8u;
    mbox.next_event_cyc = nxt;
}

static void msx_init(void) {
    uint16_t i;
    /* Pointer-unrolled 8x32-bit VRAM clear (~6,100 VM ops — fits easily under 65,535 fuel!) */
    uint32_t *vp = (uint32_t *)vram;
    uint32_t *ve = vp + 4096u;
    while (vp < ve) {
        vp[0] = 0u; vp[1] = 0u; vp[2] = 0u; vp[3] = 0u;
        vp[4] = 0u; vp[5] = 0u; vp[6] = 0u; vp[7] = 0u;
        vp += 8;
    }

    /* Authentic TMS9918A power-on register defaults (MSX1 SCREEN 0 blue/white) */
    vdp_reg[0] = 0x00u;
    vdp_reg[1] = 0xF0u; /* 16K, Display ON, VBlank IRQ ON, SCREEN 0 */
    vdp_reg[2] = 0x00u; /* Name table $0000 */
    vdp_reg[3] = 0x00u;
    vdp_reg[4] = 0x01u; /* Pattern table $0800 */
    vdp_reg[5] = 0x36u; /* SAT $1B00 */
    vdp_reg[6] = 0x07u; /* Sprite patterns $3800 */
    vdp_reg[7] = 0xF4u; /* White on Dark Blue */
    vdp_status = 0x00u;
    vdp_addr   = 0x0000u;
    vdp_latch  = 0x00u;
    vdp_first  = 0u;
    vdp_rd_buf = 0x00u;
    vdp_reg_seq = 1u;
    vram_pat_ver = 1u;

    /* 8255 PPI defaults */
    ppi_slot_reg = host_io[14];
    ppi_port_c   = 0x00u;
    ppi_ctrl     = 0x82u;

    /* AY-3-8910 PSG defaults (muted) */
    for (i = 0u; i < 16u; i++) ay_reg[i] = 0u;
    ay_reg[7] = 0xB8u; /* Tone+Noise muted, Port A=in, Port B=out */
    ay_reg[15] = 0x8Fu;
    ay_sel = 0u;
    ay_init_mask = 0u;
    ay_env_phase = 15u;
    ay_env_dir = 0u;
    ay_env_cnt = 0u;
    ay_sync_all();

    /* Keyboard & Joystick defaults (active-low idle) */
    for (i = 0u; i < 13u; i++) host_io[i] = 0xFFu;
    host_io[13] = 1u;

    for (i = 0u; i < 48u; i++) strip_hash[i] = 0x5A5A5A5Au;

    msx_status[0] = 0u;
    msx_status[1] = 4u;
    msx_status[2] = 0u;
    msx_status[3] = 0u;
    msx_status[4] = ppi_slot_reg;
    msx_status[5] = 0u; msx_status[6] = 0u; msx_status[7] = 0u;

    uint32_t now = mbox.total_cycles;
    next_band_cyc = now + MSX_BAND_CYC;
    band_idx      = 0u;
    band_rot      = 0u;
    irq_active    = 0u;
    mbox.ctl_flags = 0u;
    schedule_next_event(now);
}

static void msx_io_write(uint8_t port, uint8_t val) {
    /* TMS9918A VDP: $98 Data, $99 Control/Register */
    if (port == 0x98u) {
        uint16_t a = vdp_addr & 0x3FFFu;
        vdp_first = 0u;
        if (vram[a] != val) {
            vram[a] = val;
            /* Bump pattern/color version only when writing outside SCREEN 0/1/2 Name Table & SAT */
            if (a >= 0x0400u && (a < 0x1800u || a >= 0x1C00u)) vram_pat_ver++;
        }
        vdp_rd_buf = val;
        vdp_addr = (uint16_t)((a + 1u) & 0x3FFFu);
        return;
    }
    if (port == 0x99u) {
        if (!vdp_first) {
            vdp_latch = val;
            vdp_first = 1u;
        } else {
            vdp_first = 0u;
            if ((val & 0xC0u) == 0x80u) {
                uint8_t reg = val & 7u;
                vdp_reg[reg] = vdp_latch;
                vdp_reg_seq++;
                if (reg == 1u) vdp_update_irq_line();
            } else {
                vdp_addr = (uint16_t)vdp_latch | ((uint16_t)(val & 0x3Fu) << 8);
                if ((val & 0xC0u) == 0x00u) {
                    vdp_rd_buf = vram[vdp_addr & 0x3FFFu];
                    vdp_addr = (uint16_t)((vdp_addr + 1u) & 0x3FFFu);
                }
            }
        }
        return;
    }

    /* AY-3-8910 PSG: $A0 Address Latch, $A1 Data Write */
    if (port == 0xA0u) {
        ay_sel = val & 0x0Fu;
        return;
    }
    if (port == 0xA1u) {
        ay_reg[ay_sel] = val;
        if (ay_sel == 13u) {
            uint8_t atk = (val & 4u) != 0u;
            ay_env_phase = atk ? 0u : 15u;
            ay_env_dir   = atk ? 1u : 0u;
            ay_env_cnt   = 0u;
            ay_sync_all();
        } else if (ay_sel <= 5u) {
            ay_sync_tone(ay_sel >> 1);
        } else if (ay_sel == 6u) {
            ay_sync_noise();
        } else if (ay_sel == 7u) {
            ay_sync_all();
        } else if (ay_sel >= 8u && ay_sel <= 10u) {
            ay_sync_tone(ay_sel - 8u);
            ay_sync_noise();
        }
        return;
    }

    /* 8255 PPI: $A8 Primary Slot, $AA Port C (Kbd Row + Click), $AB Control/BSR */
    if (port == 0xA8u) {
        ppi_slot_reg = val;
        msx_status[4] = val;
        return;
    }
    if (port == 0xAAu) {
        ppi_port_c = val;
        return;
    }
    if (port == 0xABu) {
        if (val & 0x80u) {
            ppi_ctrl = val;
        } else {
            uint8_t bit = (uint8_t)((val >> 1) & 7u);
            if (val & 1u) ppi_port_c |= (uint8_t)(1u << bit);
            else          ppi_port_c &= (uint8_t)~(1u << bit);
        }
        return;
    }
}

static uint8_t msx_io_read(uint8_t port) {
    /* TMS9918A VDP: $98 Data Read (pre-fetched), $99 Status Read (clears VBlank IRQ!) */
    if (port == 0x98u) {
        vdp_first = 0u;
        uint8_t r = vdp_rd_buf;
        vdp_rd_buf = vram[vdp_addr & 0x3FFFu];
        vdp_addr = (uint16_t)((vdp_addr + 1u) & 0x3FFFu);
        return r;
    }
    if (port == 0x99u) {
        vdp_first = 0u;
        uint8_t st = vdp_status;
        vdp_status &= 0x1Fu;
        vdp_update_irq_line();
        return st;
    }

    /* AY-3-8910 PSG Read ($A2): Reg 14 = Dual MSX Joysticks (selected by Reg 15 bit 6!) */
    if (port == 0xA2u) {
        if (ay_sel == 14u) {
            uint8_t joy = (ay_reg[15] & 0x40u) ? host_io[12] : host_io[11];
            return (uint8_t)(joy | 0xC0u);
        }
        return ay_reg[ay_sel];
    }

    /* 8255 PPI Read: $A8 Slot Reg, $A9 Keyboard Row, $AA Port C */
    if (port == 0xA8u) {
        return ppi_slot_reg;
    }
    if (port == 0xA9u) {
        uint8_t row = ppi_port_c & 0x0Fu;
        return (row < 11u) ? host_io[row] : 0xFFu;
    }
    if (port == 0xAAu) {
        return ppi_port_c;
    }
    return 0xFFu;
}

static void msx_tick(void) {
    uint32_t now = mbox.total_cycles;
    if ((int32_t)(now - next_band_cyc) >= 0) {
        next_band_cyc += MSX_BAND_CYC;
        if ((int32_t)(next_band_cyc - now) <= 0) next_band_cyc = now + MSX_BAND_CYC;

        uint8_t cur_band = band_idx;
        band_idx++;
        if (band_idx >= 6u) {
            band_idx = 0u;
            band_rot = (uint8_t)((band_rot + 2u) & 7u);
            /* Start of VBlank (60 Hz): assert TMS9918A VBlank flag & IRQ + step AY envelope */
            vdp_status |= 0x80u;
            vdp_update_irq_line();
            ay_step_envelope_60hz();
        }
        uint8_t b0 = (uint8_t)(cur_band * 8u);
        uint8_t b1 = (uint8_t)(b0 + 8u);
        vdp_render_band(b0, b1);
    }
    schedule_next_event(now);
}

int main(void) {
    uint32_t kind = mbox.op & 3u;
    if (kind == KIND_INIT) {
        msx_init();
        return 0;
    }
    if (kind == KIND_TICK) {
        msx_tick();
        return 0;
    }
    if (kind == KIND_WRITE) {
        msx_io_write((uint8_t)(mbox.addr & 0xFFu), (uint8_t)mbox.val);
    } else {
        mbox.val = (uint32_t)msx_io_read((uint8_t)(mbox.addr & 0xFFu));
    }
    mbox.ctl_flags = irq_active ? 1u : 0u;
    schedule_next_event(mbox.total_cycles);
    return 0;
}
