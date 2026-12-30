/*
 * UCPC — Amstrad CPC 464 (1984) Gate Array + HD6845 CRTC + 8255 PPI + AY-3-8912 VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO CPC firmware hardcoding!):
 *   - COPROC_CPU_Z80 @ 4.00 MHz (80,000 T-states/frame @ 50 Hz PAL, 6x 300 Hz Gate Array IM 1 IRQs)
 *   - 16-bit Z80 I/O port hooks (COPROC_IO_HOOK_FLAG_Z80_IO, 0x0000..0xFFFF):
 *       * Gate Array ($7Fxx): 16 Pens + Border from authentic 27-color Amstrad hardware palette,
 *         Screen Modes 0 (160x200 16-col PIXEL-PERFECT!), 1 (320x200 4-col), 2 (640x200 2-col)
 *       * HD6845 CRTC ($BCxx/$BDxx/$BFxx): R1/R6 display size, R12/R13 hardware scroll start addr
 *       * 8255 PPI ($F4xx-$F7xx): VSync pulse on Port B bit 0, 10x8 Keyboard + Dual Joystick matrix
 *       * AY-3-8912 3-ch PSG @ 1.00 MHz via PPI Port A/C: 3x PULSE + 1x LFSR generic APU voices
 *   - Video: 16 KiB CPC VRAM ($C000-$FFFF) -> 160x200 4bpp via dirty-tracked 160x4 FB_OP_SPRITE strips
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c & bench_ucpc.c!) */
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

/* Authentic Amstrad CPC 464 PAL timing: 4.00 MHz / 50 Hz = 80,000 T-states/frame
 * Gate Array generates 300 Hz IM 1 interrupts (6 per frame = every 13,333 T-states)
 * VSync pulse on PPI Port B bit 0 is high for ~2,048 T-states (~8 scanlines). */
#define CPC_FRAME_CYC   80000u
#define CPC_IRQ_STEP    13333u
#define CPC_VSYNC_LEN   2048u
#define CPC_INT_PULSE   12u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB CPC Video RAM ($C000-$FFFF) */
uint8_t cpc_vram[16384];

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
 *   [0..9]  10 CPC keyboard matrix rows (active-low, 0xFF = none):
 *             [9] Joystick 1 (b0=Up, b1=Dn, b2=Lt, b3=Rt, b4=F1, b5=F2, b6=DEL)
 *             [6] Also carries Joystick 2 in 2P mode!
 *   [10]    cfg_flags: bit0 = force_redraw, bit1 = keep_ram_on_init (.SNA snapshot!)
 *   [11]    init_mode (0..2, default 1 for BASIC, 0 for Mode-0 games)
 *   [12..15] reserved */
uint8_t host_io[16];

/* Host-readable Gate Array palette & status block (20 bytes, read by AVR once/frame):
 *   [0..15]  16 active Gate Array pen colors in Uzebox BBGGGRRR format
 *   [16]     ga_mode (0..2)
 *   [17]     ga_border in Uzebox BBGGGRRR format
 *   [18]     pal_seq (incremented whenever any Gate Array pen or border changes)
 *   [19]     frame_seq (incremented every 50 Hz frame render) */
uint8_t ga_status[20];

/* Gate Array / CRTC / PPI / AY state */
uint8_t ga_hw_pen[17];
uint8_t ga_pen_sel;
uint8_t ga_mode;
uint8_t ga_rom_cfg;

uint8_t crtc_reg[18];
uint8_t crtc_sel;

uint8_t ppi_port_a;
uint8_t ppi_port_c;
uint8_t ppi_ctrl;
uint8_t ppi_vsync;

uint8_t ay_reg[16];
uint8_t ay_sel;
uint8_t ay_init_mask;
uint8_t ay_env_phase;
uint8_t ay_env_dir;
uint16_t ay_env_cnt;

/* Timing & frame scheduler */
uint32_t next_frame_cyc;
uint32_t vsync_end_cyc;
uint32_t next_irq_cyc;
uint32_t irq_end_cyc;
uint8_t  irq_phase;
uint8_t  irq_active;

/* Dirty-strip video cache (50 strips of 160x4 = 200 lines) */
uint32_t strip_hash[50];
uint8_t  last_vis_mode;
uint16_t last_disp_start;

/* Precomputed Mode-0 & Mode-1 byte -> 2-pixel decode LUTs (1,024 bytes total) */
uint8_t  lut_m0_l[256];
uint8_t  lut_m0_r[256];
uint8_t  lut_m1_l[256];
uint8_t  lut_m1_r[256];

/* 160x4 opaque 1-byte-per-pixel strip scratch for FB_OP_SPRITE (640 bytes) */
uint8_t  strip_px[640];

/* 4-byte-aligned GPU / APU command buffer */
uint32_t cmd_words[12];
#define cmd_buf ((uint8_t *)cmd_words)

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

/* Authentic 32-entry Amstrad CPC Gate Array hardware ink -> Uzebox BBGGGRRR palette */
static const uint8_t ga_hw_lut[32] = {
    0xA4u, 0xA4u, 0xB8u, 0xBFu, 0x80u, 0x87u, 0xA0u, 0xA7u,
    0x87u, 0xBFu, 0x3Fu, 0xFFu, 0x07u, 0xC7u, 0x27u, 0xE7u,
    0x80u, 0xB8u, 0x38u, 0xF8u, 0x00u, 0xC0u, 0x20u, 0xE0u,
    0x84u, 0xBCu, 0x3Cu, 0xFCu, 0x04u, 0xC4u, 0x24u, 0xE4u
};

static const uint8_t def_pen_lut[17] = {
    0x04u, 0x0Au, 0x13u, 0x0Cu, 0x0Bu, 0x14u, 0x15u, 0x0Du,
    0x06u, 0x1Eu, 0x12u, 0x0Eu, 0x16u, 0x17u, 0x1Cu, 0x0Fu,
    0x04u
};

static uint8_t ga_hw_to_uze(uint8_t hw) {
    return ga_hw_lut[hw & 31u];
}

static uint8_t default_pen_hw(uint8_t p) {
    return def_pen_lut[(p < 17u) ? p : 16u];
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
    uint16_t per = (uint16_t)ay_reg[ch * 2u] |
                   ((uint16_t)(ay_reg[ch * 2u + 1u] & 0x0Fu) << 8);
    if (per < 2u) per = 2u;
    /* CPC AY-3-8912 clock = 1,000,000 Hz -> f = 62,500 / per Hz
     * 32-bit phase_inc @ 15,734 Hz = hz * 272,974 */
    uint32_t hz = 62500u / (uint32_t)per;
    if (hz < 30u) hz = 30u;
    if (hz > 4200u) hz = 4200u;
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
    uint32_t hz = 62500u / np;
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
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u; cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09u;
        cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = 3u; cmd_buf[6] = APU_P_LFSR_W;  cmd_buf[7] = 17u;
        __apu_write(cmd_buf, 8);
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

static void ay_step_envelope_50hz(void) {
    if (((ay_reg[8] | ay_reg[9] | ay_reg[10]) & 0x10u) == 0u) return;
    uint16_t eper = (uint16_t)ay_reg[11] | ((uint16_t)ay_reg[12] << 8);
    if (eper == 0u) eper = 1u;
    uint32_t acc = 78u + (uint32_t)ay_env_cnt;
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

static void build_decode_luts(void) {
    uint32_t b;
    for (b = 0u; b < 256u; b++) {
        /* Mode 0 (160x200, 16 colors):
         *   Left pixel  pen: bit0=b7, bit1=b3, bit2=b5, bit3=b1
         *   Right pixel pen: bit0=b6, bit1=b2, bit2=b4, bit3=b0 */
        uint8_t l0 = (uint8_t)(((b & 0x80u) >> 7) | ((b & 0x08u) >> 2) |
                               ((b & 0x20u) >> 3) | ((b & 0x02u) << 2));
        uint8_t r0 = (uint8_t)(((b & 0x40u) >> 6) | ((b & 0x04u) >> 1) |
                               ((b & 0x10u) >> 2) | ((b & 0x01u) << 3));
        lut_m0_l[b] = l0;
        lut_m0_r[b] = r0;

        /* Mode 1 (320x200, 4 colors -> bold-preserving 2:1 to 160x200): */
        uint8_t p0 = (uint8_t)(((b & 0x08u) >> 2) | ((b & 0x80u) >> 7));
        uint8_t p1 = (uint8_t)(((b & 0x04u) >> 1) | ((b & 0x40u) >> 6));
        uint8_t p2 = (uint8_t)(((b & 0x02u) >> 0) | ((b & 0x20u) >> 5));
        uint8_t p3 = (uint8_t)(((b & 0x01u) << 1) | ((b & 0x10u) >> 4));
        lut_m1_l[b] = p0 ? p0 : p1;
        lut_m1_r[b] = p2 ? p2 : p3;
    }
}

static void cpc_render_band(uint8_t s0, uint8_t s1) {
    uint16_t disp_start = (uint16_t)(((((uint16_t)crtc_reg[12] & 0x03u) << 8) | (uint16_t)crtc_reg[13]) << 1);
    uint8_t  mode = ga_mode & 3u;
    if ((host_io[10] & 1u) || (mode != last_vis_mode) || (disp_start != last_disp_start)) {
        uint8_t i;
        for (i = 0u; i < 50u; i++) strip_hash[i] = 0x5A5A5A5Au;
        host_io[10] &= (uint8_t)~1u;
        last_vis_mode = mode;
        last_disp_start = disp_start;
    }

    uint16_t strip_off = (uint16_t)((uint32_t)strip_px);
    const uint8_t *ll = (mode == 0u) ? lut_m0_l : lut_m1_l;
    const uint8_t *lr = (mode == 0u) ? lut_m0_r : lut_m1_r;
    uint8_t budget = 3u;
    uint8_t s;
    for (s = s0; s < s1; s++) {
        uint8_t y0 = (uint8_t)(s << 2);
        uint8_t cr = (uint8_t)(y0 >> 3);
        uint8_t r0 = (uint8_t)(y0 & 7u);
        uint16_t row_base = (uint16_t)((disp_start + (uint16_t)cr * 80u) & 0x07FFu);

        /* Fast 32-bit dirty hash over the 4 scanlines x 80 bytes */
        uint32_t h = 2166136261u ^ ((uint32_t)mode << 24);
        uint8_t r;
        for (r = 0u; r < 4u; r++) {
            uint16_t bank = (uint16_t)((uint16_t)(r0 + r) << 11);
            uint16_t addr = row_base;
            uint8_t x;
            for (x = 0u; x < 80u; x += 4u) {
                uint16_t o = (uint16_t)(bank | (addr & 0x07FFu));
                uint32_t w = *(uint32_t *)&cpc_vram[o];
                h = (h ^ w) * 16777619u;
                addr = (uint16_t)(addr + 4u);
            }
        }
        if (h == strip_hash[s]) continue;
        if (budget == 0u) continue;
        budget--;

        /* Decode 4 scanlines into strip_px[640] (160 px/line) */
        uint16_t di = 0u;
        for (r = 0u; r < 4u; r++) {
            uint16_t bank = (uint16_t)((uint16_t)(r0 + r) << 11);
            uint16_t addr = row_base;
            uint8_t x;
            if (mode <= 1u) {
                for (x = 0u; x < 80u; x++) {
                    uint8_t b = cpc_vram[bank | (addr & 0x07FFu)];
                    strip_px[di]      = ll[b];
                    strip_px[di + 1u] = lr[b];
                    di += 2u;
                    addr++;
                }
            } else {
                for (x = 0u; x < 80u; x++) {
                    uint8_t b = cpc_vram[bank | (addr & 0x07FFu)];
                    strip_px[di]      = (b & 0xF0u) ? 1u : 0u;
                    strip_px[di + 1u] = (b & 0x0Fu) ? 1u : 0u;
                    di += 2u;
                    addr++;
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

    if (s1 >= 50u) {
        ga_status[16] = mode;
        ga_status[19]++;
    }
}

static void schedule_next_event(uint32_t now) {
    uint32_t nxt = next_frame_cyc;
    if (ppi_vsync && (int32_t)(vsync_end_cyc - nxt) < 0) nxt = vsync_end_cyc;
    if (irq_active) {
        if ((int32_t)(irq_end_cyc - nxt) < 0) nxt = irq_end_cyc;
    } else {
        if ((int32_t)(next_irq_cyc - nxt) < 0) nxt = next_irq_cyc;
    }
    if ((int32_t)(nxt - now) <= 0) nxt = now + 8u;
    mbox.next_event_cyc = nxt;
}

static void cpc_init(void) {
    uint16_t i;
    uint8_t keep = (host_io[10] & 2u) != 0u;
    build_decode_luts();

    if (!keep) {
        uint32_t *vp = (uint32_t *)cpc_vram;
        uint32_t *ve = vp + 4096u;
        while (vp < ve) {
            vp[0] = 0u; vp[1] = 0u; vp[2] = 0u; vp[3] = 0u;
            vp[4] = 0u; vp[5] = 0u; vp[6] = 0u; vp[7] = 0u;
            vp += 8;
        }
        for (i = 0u; i < 17u; i++) ga_hw_pen[i] = default_pen_hw((uint8_t)i);
        ga_mode = (host_io[11] <= 2u) ? host_io[11] : 1u;
        for (i = 0u; i < 18u; i++) crtc_reg[i] = 0u;
        crtc_reg[0]  = 63u;
        crtc_reg[1]  = 40u;
        crtc_reg[2]  = 46u;
        crtc_reg[3]  = 0x8Eu;
        crtc_reg[4]  = 38u;
        crtc_reg[6]  = 25u;
        crtc_reg[7]  = 30u;
        crtc_reg[9]  = 7u;
        crtc_reg[12] = 0x30u;
        crtc_reg[13] = 0x00u;
        for (i = 0u; i < 16u; i++) ay_reg[i] = 0u;
        ay_reg[7] = 0x3Fu;
    }
    for (i = 0u; i < 16u; i++) ga_status[i] = ga_hw_to_uze(ga_hw_pen[i]);
    ga_status[16] = ga_mode;
    ga_status[17] = ga_hw_to_uze(ga_hw_pen[16]);
    ga_status[18] = 1u;
    ga_status[19] = 0u;

    ga_pen_sel = 0u;
    ga_rom_cfg = (uint8_t)(0x80u | (ga_mode & 3u));
    crtc_sel = 0u;
    ppi_port_a = 0xFFu;
    ppi_port_c = 0u;
    ppi_ctrl = 0x82u;
    ppi_vsync = 1u;
    ay_sel = 0u;
    ay_init_mask = 0u;
    ay_env_phase = 15u;
    ay_env_dir = 0u;
    ay_env_cnt = 0u;

    for (i = 0u; i < 10u; i++) host_io[i] = 0xFFu;
    host_io[10] = 1u;
    for (i = 0u; i < 50u; i++) strip_hash[i] = 0x5A5A5A5Au;
    last_vis_mode = 0xFFu;
    last_disp_start = 0xFFFFu;

    ay_sync_all();

    uint32_t now = mbox.total_cycles;
    next_frame_cyc = now + CPC_FRAME_CYC;
    vsync_end_cyc  = now + CPC_VSYNC_LEN;
    next_irq_cyc   = now + CPC_IRQ_STEP;
    irq_end_cyc    = now;
    irq_phase      = 0u;
    irq_active     = 0u;
    mbox.ctl_flags = 0u;
    schedule_next_event(now);
}

static void ppi_exec_ay(uint8_t ctrl_c) {
    uint8_t fn = (uint8_t)(ctrl_c & 0xC0u);
    if (fn == 0xC0u) {
        ay_sel = ppi_port_a & 0x0Fu;
    } else if (fn == 0x80u) {
        if (ay_sel < 14u) {
            ay_reg[ay_sel] = ppi_port_a;
            if (ay_sel == 13u) {
                uint8_t atk = (ppi_port_a & 4u) != 0u;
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
        }
    } else if (fn == 0x40u) {
        if (ay_sel == 14u) {
            uint8_t row = ppi_port_c & 0x0Fu;
            ppi_port_a = (row < 10u) ? host_io[row] : 0xFFu;
        } else if (ay_sel < 14u) {
            ppi_port_a = ay_reg[ay_sel];
        } else {
            ppi_port_a = 0xFFu;
        }
    }
}

static void cpc_io_write(uint16_t port, uint8_t val) {
    /* 1. Gate Array: A15=0, A14=1 ($7Fxx) */
    if ((port & 0xC000u) == 0x4000u) {
        uint8_t cmd = (uint8_t)(val & 0xC0u);
        if (cmd == 0x00u) {
            ga_pen_sel = (val & 0x10u) ? 16u : (uint8_t)(val & 0x0Fu);
        } else if (cmd == 0x40u) {
            uint8_t hw = val & 0x1Fu;
            if (ga_hw_pen[ga_pen_sel] != hw) {
                ga_hw_pen[ga_pen_sel] = hw;
                uint8_t uze = ga_hw_to_uze(hw);
                if (ga_pen_sel < 16u) ga_status[ga_pen_sel] = uze;
                else ga_status[17] = uze;
                ga_status[18]++;
            }
        } else if (cmd == 0x80u) {
            ga_rom_cfg = val;
            uint8_t nm = val & 3u;
            if (nm <= 2u) {
                ga_mode = nm;
                ga_status[16] = nm;
            }
            if (val & 0x10u) {
                irq_active = 0u;
                mbox.ctl_flags &= ~1u;
            }
        }
    }

    /* 2. HD6845 CRTC: A14=0 ($BCxx select, $BDxx write) */
    if ((port & 0x4000u) == 0u) {
        uint16_t sub = port & 0x0300u;
        if (sub == 0x0000u) {
            crtc_sel = val & 0x1Fu;
        } else if (sub == 0x0100u) {
            if (crtc_sel < 18u) crtc_reg[crtc_sel] = val;
        }
    }

    /* 3. 8255 PPI: A11=0 ($F4xx Port A, $F6xx Port C, $F7xx Control) */
    if ((port & 0x0800u) == 0u) {
        uint16_t sub = port & 0x0300u;
        if (sub == 0x0000u) {
            ppi_port_a = val;
            if ((ppi_port_c & 0xC0u) != 0u) ppi_exec_ay(ppi_port_c);
        } else if (sub == 0x0200u) {
            ppi_port_c = val;
            ppi_exec_ay(val);
        } else if (sub == 0x0300u) {
            if (val & 0x80u) {
                ppi_ctrl = val;
                ppi_port_a = 0u;
                ppi_port_c = 0u;
            } else {
                uint8_t bit = (uint8_t)((val >> 1) & 7u);
                if (val & 1u) ppi_port_c |= (uint8_t)(1u << bit);
                else          ppi_port_c &= (uint8_t)~(1u << bit);
                ppi_exec_ay(ppi_port_c);
            }
        }
    }
}

static uint8_t cpc_io_read(uint16_t port) {
    if ((port & 0x0800u) == 0u) {
        uint16_t sub = port & 0x0300u;
        if (sub == 0x0000u) {
            if ((ppi_port_c & 0xC0u) == 0x40u && ay_sel == 14u) {
                uint8_t row = ppi_port_c & 0x0Fu;
                ppi_port_a = (row < 10u) ? host_io[row] : 0xFFu;
            }
            return ppi_port_a;
        }
        if (sub == 0x0100u) {
            return (uint8_t)(0x3Eu | (ppi_vsync ? 1u : 0u));
        }
        if (sub == 0x0200u) {
            return ppi_port_c;
        }
    }
    if ((port & 0x4300u) == 0x0300u) {
        return (crtc_sel < 18u) ? crtc_reg[crtc_sel] : 0u;
    }
    return 0xFFu;
}

static void cpc_tick(void) {
    uint32_t now = mbox.total_cycles;

    if (ppi_vsync && (int32_t)(now - vsync_end_cyc) >= 0) {
        ppi_vsync = 0u;
    }

    if (irq_active && (int32_t)(now - irq_end_cyc) >= 0) {
        irq_active = 0u;
        mbox.ctl_flags &= ~1u;
    }

    if (!irq_active && (int32_t)(now - next_irq_cyc) >= 0) {
        irq_active = 1u;
        mbox.ctl_flags |= 1u;
        irq_end_cyc = now + CPC_INT_PULSE;
        next_irq_cyc += CPC_IRQ_STEP;
        if ((int32_t)(next_irq_cyc - now) <= 0) next_irq_cyc = now + CPC_IRQ_STEP;
        /* Render 1/6th of the 50-strip 160x200 frame on each 300 Hz Gate Array tick (8 or 9 strips/band!) */
        uint8_t b0 = (uint8_t)(irq_phase * 8u + (irq_phase >= 3u ? 1u : 0u) + (irq_phase >= 5u ? 1u : 0u));
        uint8_t b1 = (uint8_t)(b0 + ((irq_phase == 2u || irq_phase == 4u) ? 9u : 8u));
        cpc_render_band(b0, b1);
        irq_phase++;
        if (irq_phase >= 6u) irq_phase = 0u;
    }

    if ((int32_t)(now - next_frame_cyc) >= 0) {
        next_frame_cyc += CPC_FRAME_CYC;
        if ((int32_t)(next_frame_cyc - now) <= 0) next_frame_cyc = now + CPC_FRAME_CYC;
        ppi_vsync = 1u;
        vsync_end_cyc = now + CPC_VSYNC_LEN;
        ay_step_envelope_50hz();
    }

    schedule_next_event(now);
}

int main(void) {
    uint32_t kind = mbox.op & 3u;
    if (kind == KIND_INIT) {
        cpc_init();
        return 0;
    }
    if (kind == KIND_TICK) {
        cpc_tick();
        return 0;
    }
    if (kind == KIND_WRITE) {
        cpc_io_write((uint16_t)mbox.addr, (uint8_t)mbox.val);
    } else {
        mbox.val = (uint32_t)cpc_io_read((uint16_t)mbox.addr);
    }
    mbox.ctl_flags = irq_active ? 1u : 0u;
    schedule_next_event(mbox.total_cycles);
    return 0;
}
