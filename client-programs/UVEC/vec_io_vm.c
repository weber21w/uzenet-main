/*
 * UVEC GCE Vectrex 6522 VIA + Analog Vector Integrator + AY-3-8912 VM (vmcc)
 * 100% client-side on generic UzeNet Coprocessor primitives:
 *   - COPROC_CPU_6809 + COPROC_CPU_CTL_SET_ADDR_MAP + COPROC_CMD_CPU_MEM_MAP
 *   - COPROC_CMD_CPU_IO_HOOK (COPROC_IO_HOOK_VM trapping $D000-$D00F)
 *   - COPROC_FB_OP_PAL_REMAP (4bpp CRT phosphor persistence decay)
 *   - COPROC_FB_OP_LINE_BATCH (batched 6B U8 clipped vector lines + MAX_BLEND)
 *   - Generic APU (3 PULSE + 1 LFSR for AY-3-8912)
 */
#include "vmcc.h"
typedef unsigned char uint8_t;
typedef signed char int8_t;
typedef unsigned short uint16_t;
typedef short int16_t;
typedef unsigned int uint32_t;
typedef int int32_t;

#define SLOT_VM_DATA           1

/* Generic GPU opcodes */
#define FB_OP_CLEAR            0x01
#define FB_OP_PAL_REMAP        0x13
#define FB_OP_LINE_BATCH       0x1E
#define LB_FLAG_U8_COORDS      0x01
#define LB_FLAG_MAX_BLEND      0x02
#define LB_FLAG_ADD_CLAMP      0x04

/* Generic APU write opcodes */
#define APU_W_TRIGGER          0x01
#define APU_W_PITCH            0x03
#define APU_W_VOL_PAN          0x04
#define APU_W_PARAM            0x05
#define APU_SRC_PULSE          1
#define APU_SRC_LFSR           3
#define APU_GATE_ON            0x01
#define APU_P_DUTY_SHAPE       1
#define APU_P_LFSR_TAP_LO      7
#define APU_P_LFSR_WIDTH       6

/* IO_HOOK_VM mailbox op kinds */
#define KIND_READ              0
#define KIND_WRITE             1
#define KIND_TICK              2
#define KIND_INIT              3

/* Max vectors per frame (340 * 6 = 2040 bytes) */
#define MAX_VEC_SEGS           340

/* MUST be first global (1 KiB Vectrex RAM at $C800-$CBFF mapped via CPU_MEM_MAP)! */
uint8_t vec_ram[1024];

/* 24-byte COPROC_IO_HOOK_VM mailbox */
typedef struct {
    uint32_t addr;
    uint32_t val;
    uint32_t op;
    uint32_t total_cycles;
    uint32_t ctl_flags;
    uint32_t next_event_cyc;
} io_mbox_t;

io_mbox_t mbox;

/* Host-written inputs (updated by AVR via ARENA_LOAD once per frame):
 *   [0] ay_btns (active-low: bits 0..3 = P1 B1..B4, bits 4..7 = P2 B1..B4)
 *   [1] p1_x (int8 -127..127)
 *   [2] p1_y (int8 -127..127)
 *   [3] p2_x (int8 -127..127)
 *   [4] p2_y (int8 -127..127)
 *   [5] crt_cfg: bits 0..1 = palette mode (0=Color Overlay, 1..3=Mono P4/P31/P3),
 *                bits 2..3 = phosphor decay (0=Medium Trail, 1=Crisp Clear, 2=Long Trail),
 *                bit 4     = force full frame dirty
 *   [6] flush_req (host sets 1 to force frame flush if needed)
 *   [7] reserved */
uint8_t host_io[8];

/* Status read back by host (4 bytes): [0]=frame_seq, [1]=last_vec_cnt_lo, [2]=last_vec_cnt_hi, [3]=flags */
uint8_t vm_status[4];

/* Packed 6-byte U8 line segment buffer for COPROC_FB_OP_LINE_BATCH */
uint8_t  vec_buf[MAX_VEC_SEGS * 6];
uint16_t vec_cnt;

/* 16-entry 4bpp phosphor decay LUT for COPROC_FB_OP_PAL_REMAP */
uint8_t  decay_lut[16];
uint8_t  cmd_buf[24];

/* 6522 VIA registers */
uint8_t  via_orb;
uint8_t  via_ora;
uint8_t  via_ddrb;
uint8_t  via_ddra;
uint8_t  via_t1ll;
uint8_t  via_t1lh;
uint8_t  via_t2ll;
uint8_t  via_sr;
uint8_t  via_acr;
uint8_t  via_pcr;
uint8_t  via_ifr;
uint8_t  via_ier;

/* VIA timers & shift register timing */
uint32_t t1_start_cyc;
uint32_t t1_end_cyc;
uint8_t  t1_running;
uint32_t t2_end_cyc;
uint8_t  t2_running;
uint32_t sr_start_cyc;
uint8_t  sr_active;
uint8_t  sr_shift_val;

/* Analog DAC, S&H, and vector beam integrator state */
int8_t   sh_y;
int8_t   sh_off;
int8_t   sh_z;
int32_t  beam_x;
int32_t  beam_y;
int32_t  seg_x0;
int32_t  seg_y0;
int32_t  seg_vx;
int32_t  seg_vy;
int8_t   seg_z;
uint8_t  seg_open;
uint8_t  dot_drawn;
uint32_t last_beam_cyc;
uint32_t last_flush_cyc;
uint8_t  frame_seq;
uint8_t  last_crt_cfg;
uint8_t  ifr_poll_cnt;
uint32_t fast_fwd_tgt;

/* AY-3-8912 PSG state */
uint8_t  ay_reg_sel;
uint8_t  ay_regs[16];
uint8_t  apu_inited;

/* Logarithmic AY volume table (0..15 -> 0..220) */
uint8_t  ay_vol_tab[16];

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

static void update_decay_lut(uint8_t cfg) {
    uint8_t mode = (uint8_t)(cfg & 3u);
    uint8_t fade = (uint8_t)((cfg >> 2) & 3u);
    int i;
    if (fade == 1u) {
        /* Crisp mode: instant clear */
        for (i = 0; i < 16; i++) decay_lut[i] = 0;
        return;
    }
    if (mode == 0u) {
        /* 3-band Color CRT Overlay: 1..5 cyan, 6..10 yellow/green, 11..15 red/orange */
        uint8_t step = (fade == 2u) ? 1u : 2u;
        decay_lut[0] = 0;
        for (i = 1; i <= 5; i++) {
            int nv = i - (int)step;
            decay_lut[i] = (nv < 1) ? 0 : (uint8_t)nv;
        }
        for (i = 6; i <= 10; i++) {
            int nv = i - (int)step;
            decay_lut[i] = (nv < 6) ? 0 : (uint8_t)nv;
        }
        for (i = 11; i <= 15; i++) {
            int nv = i - (int)step;
            decay_lut[i] = (nv < 11) ? 0 : (uint8_t)nv;
        }
    } else {
        /* 15-level Monochrome Phosphor ramp (P4 White / P31 Green / P3 Amber) */
        uint8_t step = (fade == 2u) ? 2u : 4u;
        decay_lut[0] = 0;
        for (i = 1; i < 16; i++) {
            int nv = i - (int)step;
            decay_lut[i] = (nv < 1) ? 0 : (uint8_t)nv;
        }
    }
}

static uint8_t map_vec_color(int sy, int8_t z) {
    int iz = (int)z;
    if (iz <= 0) return 0;
    if (iz > 127) iz = 127;
    uint8_t mode = (uint8_t)(host_io[5] & 3u);
    if (mode == 0u) {
        /* 3-band Color CRT Overlay:
         *   top HUD band (sy < 36): Yellow/Green ramp (6..10)
         *   main playfield (36..155): Cyan/Blue ramp (1..5)
         *   lower danger band (sy >= 156): Red/Orange ramp (11..15) */
        uint8_t lv = (uint8_t)((iz + 25) / 26); /* 1..5 */
        if (lv < 1) lv = 1;
        if (lv > 5) lv = 5;
        if (sy < 36) return (uint8_t)(5 + lv);
        if (sy >= 156) return (uint8_t)(10 + lv);
        return lv;
    } else {
        /* Monochrome 15-level phosphor intensity (1..15) */
        uint8_t lv = (uint8_t)((iz >> 3) + 1);
        if (lv > 15) lv = 15;
        return lv;
    }
}

static void emit_vec_seg(int32_t bx0, int32_t by0, int32_t bx1, int32_t by1, int8_t z) {
    if (z <= 0 || vec_cnt >= MAX_VEC_SEGS) return;
    /* Map Vectrex integrator coords [-16384..+16383] to 160x192 centered portrait:
     *   sx = 80 + (bx >> 8)   -> [-16384..+16383] maps to [16..144] (full 0..159 range = +-20480)
     *   sy = 96 - (by >> 8) - (by >> 10) -> [-16384..+16383] maps to [176..16] */
    int sx0 = 80 + (bx0 >> 8);
    int sy0 = 96 - (by0 >> 8) - (by0 >> 10);
    int sx1 = 80 + (bx1 >> 8);
    int sy1 = 96 - (by1 >> 8) - (by1 >> 10);

    /* Reject completely offscreen segments */
    if ((sx0 < 0 && sx1 < 0) || (sx0 >= 160 && sx1 >= 160) ||
        (sy0 < 0 && sy1 < 0) || (sy0 >= 192 && sy1 >= 192)) return;

    /* Clamp endpoints to 0..159, 0..191 */
    if (sx0 < 0) sx0 = 0; else if (sx0 > 159) sx0 = 159;
    if (sx1 < 0) sx1 = 0; else if (sx1 > 159) sx1 = 159;
    if (sy0 < 0) sy0 = 0; else if (sy0 > 191) sy0 = 191;
    if (sy1 < 0) sy1 = 0; else if (sy1 > 191) sy1 = 191;

    uint8_t col = map_vec_color((sy0 + sy1) >> 1, z);
    if (!col) return;

    uint8_t *p = &vec_buf[vec_cnt * 6];
    p[0] = (uint8_t)sx0;
    p[1] = (uint8_t)sy0;
    p[2] = (uint8_t)sx1;
    p[3] = (uint8_t)sy1;
    p[4] = col;
    p[5] = (sx0 == sx1 && sy0 == sy1) ? 2 : 0; /* bright dot if single point */
    vec_cnt++;
}

static void close_open_seg(void) {
    if (seg_open) {
        emit_vec_seg(seg_x0, seg_y0, beam_x, beam_y, seg_z);
        seg_open = 0;
    }
}

static void flush_vector_frame(uint32_t now) {
    close_open_seg();
    uint8_t cfg = host_io[5];
    if ((cfg & 0x0Fu) != last_crt_cfg) {
        last_crt_cfg = (uint8_t)(cfg & 0x0Fu);
        update_decay_lut(last_crt_cfg);
    }

    /* 1. Decay or clear previous phosphor trails via 4bpp COPROC_FB_OP_PAL_REMAP */
    if (((cfg >> 2) & 3u) == 1u || (cfg & 0x10u)) {
        cmd_buf[0] = FB_OP_CLEAR;
        cmd_buf[1] = 0;
        __fb_draw(cmd_buf, 2);
        if (cfg & 0x10u) host_io[5] = (uint8_t)(cfg & ~0x10u);
    } else {
        uint16_t loff = (uint16_t)(uint32_t)decay_lut;
        cmd_buf[0] = FB_OP_PAL_REMAP;
        cmd_buf[1] = SLOT_VM_DATA;
        wr16(&cmd_buf[2], loff);
        wr16(&cmd_buf[4], 16);
        wr16(&cmd_buf[6], 0);
        wr16(&cmd_buf[8], 0);
        wr16(&cmd_buf[10], 160);
        wr16(&cmd_buf[12], 192);
        __fb_draw(cmd_buf, 14);
    }

    /* 2. Draw all buffered vector segments in one batched GPU call */
    if (vec_cnt > 0) {
        uint16_t boff = (uint16_t)(uint32_t)vec_buf;
        cmd_buf[0] = FB_OP_LINE_BATCH;
        cmd_buf[1] = SLOT_VM_DATA;
        wr16(&cmd_buf[2], boff);
        wr16(&cmd_buf[4], vec_cnt);
        cmd_buf[6] = LB_FLAG_U8_COORDS | LB_FLAG_MAX_BLEND;
        cmd_buf[7] = 15;
        __fb_draw(cmd_buf, 8);
    }

    frame_seq++;
    vm_status[0] = frame_seq;
    vm_status[1] = (uint8_t)(vec_cnt & 0xFFu);
    vm_status[2] = (uint8_t)(vec_cnt >> 8);
    vm_status[3] = 1;
    vec_cnt = 0;
    last_flush_cyc = now;
}

static void integrate_to(uint32_t now) {
    if (now <= last_beam_cyc) return;

    /* Check ZERO active-low on CA2 ((via_pcr & 0x0E) == 0x0C) */
    if ((via_pcr & 0x0Eu) == 0x0Cu) {
        close_open_seg();
        dot_drawn = 0;
        beam_x = 0;
        beam_y = 0;
        last_beam_cyc = now;
        if (t1_running && now >= t1_end_cyc) { t1_running = 0; via_ifr |= 0x40; }
        if (t2_running && now >= t2_end_cyc) { t2_running = 0; via_ifr |= 0x20; }
        return;
    }

    /* Determine active RAMP interval [last_beam_cyc, t_end] */
    uint32_t t_end = last_beam_cyc;
    if (via_acr & 0x80u) {
        /* T1 controls PB7 (RAMP active LOW while T1 counting down) */
        if (t1_running) {
            t_end = (now < t1_end_cyc) ? now : t1_end_cyc;
        }
    } else {
        /* Manual PB7 control: RAMP active LOW when bit 7 of ORB is 0 */
        if ((via_orb & 0x80u) == 0u) {
            t_end = now;
        }
    }

    if (t_end > last_beam_cyc) {
        dot_drawn = 0;
        int32_t dt = (int32_t)(t_end - last_beam_cyc);
        if (dt > 2048) dt = 2048;
        int32_t vx = (int32_t)(int8_t)via_ora - (int32_t)sh_off;
        int32_t vy = (int32_t)sh_y;
        int32_t nx = beam_x + vx * dt;
        int32_t ny = beam_y + vy * dt;
        if (nx > 32767) nx = 32767; else if (nx < -32768) nx = -32768;
        if (ny > 32767) ny = 32767; else if (ny < -32768) ny = -32768;

        /* Determine beam blanking (BLANK active HIGH) */
        uint8_t blank_on = 0;
        uint8_t pat = 0;
        if ((via_acr & 0x1Cu) != 0u) {
            pat = sr_shift_val;
            if (pat == 0xFFu) blank_on = 1;
        } else if ((via_pcr & 0xE0u) == 0xE0u) {
            blank_on = 1;
            pat = 0xFFu;
        }

        if (sh_z > 0 && blank_on) {
            /* Coalesce collinear continuous beam segments into one exact vector! */
            if (seg_open && seg_vx == vx && seg_vy == vy && seg_z == sh_z) {
                beam_x = nx;
                beam_y = ny;
            } else {
                close_open_seg();
                seg_x0 = beam_x; seg_y0 = beam_y;
                seg_vx = vx; seg_vy = vy; seg_z = sh_z;
                seg_open = 1;
                beam_x = nx; beam_y = ny;
            }
        } else {
            close_open_seg();
            if (sh_z > 0 && pat != 0u && sr_active) {
                /* Patterned shift-register output (bitmap text / dashed vectors) */
                int bit = 0;
                while (bit < 8) {
                    if (pat & (uint8_t)(0x80u >> bit)) {
                        int b0 = bit;
                        while (bit < 8 && (pat & (uint8_t)(0x80u >> bit))) bit++;
                        int b1 = bit;
                        int32_t c0 = (int32_t)(sr_start_cyc + (uint32_t)(b0 * 2)) - (int32_t)last_beam_cyc;
                        int32_t c1 = (int32_t)(sr_start_cyc + (uint32_t)(b1 * 2)) - (int32_t)last_beam_cyc;
                        if (c0 < 0) c0 = 0;
                        if (c1 > dt) c1 = dt;
                        if (c1 > c0) {
                            emit_vec_seg(beam_x + vx * c0, beam_y + vy * c0,
                                         beam_x + vx * c1, beam_y + vy * c1, sh_z);
                        }
                    } else {
                        bit++;
                    }
                }
            }
            beam_x = nx;
            beam_y = ny;
        }
        /* If T1 finished inside this step, close segment cleanly at exact endpoint */
        if ((via_acr & 0x80u) && t1_running && now >= t1_end_cyc) {
            close_open_seg();
        }
    } else {
        close_open_seg();
        /* Stationary unblanked beam (RAMP off, e.g. Vectrex Dot_d / Dot_here) */
        uint8_t beam_on = 0;
        if ((via_acr & 0x1Cu) != 0u) {
            if (sr_shift_val != 0u) beam_on = 1;
        } else if ((via_pcr & 0xE0u) == 0xE0u) {
            beam_on = 1;
        }
        if (sh_z > 0 && beam_on) {
            if (!dot_drawn) {
                emit_vec_seg(beam_x, beam_y, beam_x, beam_y, sh_z);
                dot_drawn = 1;
            }
        } else {
            dot_drawn = 0;
        }
    }

    if (sr_active && now >= sr_start_cyc + 16u) {
        sr_active = 0;
        if (sr_shift_val != 0xFFu) sr_shift_val = 0;
        via_ifr |= 0x04;
    }
    if (t1_running && now >= t1_end_cyc) { t1_running = 0; via_ifr |= 0x40; }
    if (t2_running && now >= t2_end_cyc) { t2_running = 0; via_ifr |= 0x20; }
    last_beam_cyc = now;
}

static void sync_sh_mux(void) {
    /* When PB0 (MUX_EN) == 0, DAC (via_ora) feeds selected S&H channel */
    if ((via_orb & 1u) == 0u) {
        uint8_t sel = (uint8_t)((via_orb >> 1) & 3u);
        if (sel == 0u) sh_y = (int8_t)via_ora;
        else if (sel == 1u) sh_off = (int8_t)via_ora;
        else if (sel == 2u) sh_z = (int8_t)via_ora;
    }
}

static void ay_sync_channel(uint8_t ch) {
    uint8_t mix = ay_regs[7];
    uint8_t amp_reg = ay_regs[8 + ch];
    uint8_t v = (amp_reg & 0x10u) ? 12u : (uint8_t)(amp_reg & 0x0Fu);
    uint8_t vol = ((mix & (uint8_t)(1u << ch)) == 0u) ? ay_vol_tab[v] : 0u;
    uint16_t per = (uint16_t)ay_regs[ch * 2] | ((uint16_t)(ay_regs[ch * 2 + 1] & 0x0Fu) << 8);
    if (per == 0u) vol = 0u;
    uint32_t pinc = 0u;
    if (per > 0u) {
        pinc = (per <= 6u) ? 0xFFFFFFFFu : ((0xBEBC2000u / (uint32_t)per) << 3);
    }
    cmd_buf[0] = APU_W_PITCH;   cmd_buf[1] = ch; cmd_buf[2] = 0; cmd_buf[3] = 0;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = ch; cmd_buf[10] = vol; cmd_buf[11] = 0;
    __apu_write(cmd_buf, 12);
}

static void ay_sync_noise(void) {
    uint8_t mix = ay_regs[7];
    uint8_t nvol = 0u;
    uint8_t ch;
    for (ch = 0; ch < 3; ch++) {
        if ((mix & (uint8_t)(0x08u << ch)) == 0u) {
            uint8_t amp = ay_regs[8 + ch];
            uint8_t lv = (amp & 0x10u) ? 12u : (uint8_t)(amp & 0x0Fu);
            if (ay_vol_tab[lv] > nvol) nvol = ay_vol_tab[lv];
        }
    }
    uint8_t np = (uint8_t)(ay_regs[6] & 0x1Fu);
    if (np == 0u) np = 1u;
    /* AY noise clock = 1.5MHz / (16 * np) -> LFSR step rate */
    uint32_t pinc = (np <= 6u) ? 0xFFFFFFFFu : ((0xBEBC2000u / (uint32_t)np) << 3);
    cmd_buf[0] = APU_W_PITCH;   cmd_buf[1] = 3; cmd_buf[2] = 0; cmd_buf[3] = 0;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 3; cmd_buf[10] = nvol; cmd_buf[11] = 0;
    __apu_write(cmd_buf, 12);
}

static void ay_handle_bus(void) {
    /* PB4 = BDIR, PB3 = BC1 */
    uint8_t ctrl = (uint8_t)((via_orb >> 3) & 3u);
    if (ctrl == 3u) {
        /* Latch register address */
        ay_reg_sel = (uint8_t)(via_ora & 0x0Fu);
    } else if (ctrl == 2u) {
        /* Write selected register */
        uint8_t r = ay_reg_sel;
        if (r < 14u && ay_regs[r] != via_ora) {
            ay_regs[r] = via_ora;
            if (r <= 1u) ay_sync_channel(0);
            else if (r <= 3u) ay_sync_channel(1);
            else if (r <= 5u) ay_sync_channel(2);
            else if (r == 6u) ay_sync_noise();
            else if (r == 7u) {
                ay_sync_channel(0); ay_sync_channel(1); ay_sync_channel(2); ay_sync_noise();
            } else if (r == 8u) { ay_sync_channel(0); ay_sync_noise(); }
            else if (r == 9u) { ay_sync_channel(1); ay_sync_noise(); }
            else if (r == 10u) { ay_sync_channel(2); ay_sync_noise(); }
        }
    }
}

static uint8_t via_read(uint8_t reg, uint32_t now) {
    /* Fast path for tight IFR polling loops (BIT <$0D / BEQ) */
    if (reg == 0x0D) {
        if (t1_running && now >= t1_end_cyc) integrate_to(now);
        else if (t2_running && now >= t2_end_cyc) integrate_to(now);
        else if (sr_active && now >= sr_start_cyc + 16u) integrate_to(now);
        uint8_t f = (uint8_t)(via_ifr & 0x7Fu);
        if (f & via_ier & 0x7Fu) f |= 0x80u;
        if (ifr_poll_cnt < 255) ifr_poll_cnt++;
        if (t1_running && t1_end_cyc > now) {
            fast_fwd_tgt = t1_end_cyc;
        } else if (ifr_poll_cnt >= 2 && t2_running && t2_end_cyc > now) {
            fast_fwd_tgt = t2_end_cyc;
        }
        return f;
    }
    ifr_poll_cnt = 0;
    if (t1_running || !(via_acr & 0x80u)) integrate_to(now);
    else last_beam_cyc = now;
    switch (reg) {
        case 0x00: { /* ORB / IRB (bit 5 = joystick analog comparator!) */
            uint8_t sel = (uint8_t)((via_orb >> 1) & 3u);
            int8_t pot = 0;
            if (sel == 0u) pot = (int8_t)host_io[1];      /* P1 X */
            else if (sel == 1u) pot = (int8_t)host_io[2]; /* P1 Y */
            else if (sel == 2u) pot = (int8_t)host_io[3]; /* P2 X */
            else pot = (int8_t)host_io[4];                /* P2 Y */
            uint8_t cmp = ((int)pot > (int)(int8_t)via_ora) ? 0x20u : 0x00u;
            uint8_t pb7 = (via_acr & 0x80u) ? (t1_running ? 0x00u : 0x80u) : (via_orb & 0x80u);
            return (uint8_t)((via_orb & 0x5Fu) | cmp | pb7);
        }
        case 0x01: /* ORA / IRA */
        case 0x0F: {
            if (((via_orb >> 3) & 3u) == 1u) {
                /* AY-3-8912 Read! Reg 14 = active-low P1/P2 controller buttons */
                if (ay_reg_sel == 14u) return host_io[0];
                return ay_regs[ay_reg_sel & 0x0Fu];
            }
            return via_ora;
        }
        case 0x02: return via_ddrb;
        case 0x03: return via_ddra;
        case 0x04: /* T1C-L (clears IFR.T1) */
            via_ifr &= (uint8_t)~0x40u;
            if (t1_running && t1_end_cyc > now) return (uint8_t)((t1_end_cyc - now) & 0xFFu);
            return 0xFF;
        case 0x05: /* T1C-H */
            if (t1_running && t1_end_cyc > now) return (uint8_t)(((t1_end_cyc - now) >> 8) & 0xFFu);
            return 0xFF;
        case 0x06: return via_t1ll;
        case 0x07: return via_t1lh;
        case 0x08: /* T2C-L (clears IFR.T2) */
            via_ifr &= (uint8_t)~0x20u;
            if (t2_running && t2_end_cyc > now) return (uint8_t)((t2_end_cyc - now) & 0xFFu);
            return 0xFF;
        case 0x09: /* T2C-H */
            if (t2_running && t2_end_cyc > now) return (uint8_t)(((t2_end_cyc - now) >> 8) & 0xFFu);
            return 0xFF;
        case 0x0A: via_ifr &= (uint8_t)~0x04u; return via_sr;
        case 0x0B: return via_acr;
        case 0x0C: return via_pcr;
        case 0x0D: {
            uint8_t f = (uint8_t)(via_ifr & 0x7Fu);
            if (f & via_ier & 0x7Fu) f |= 0x80u;
            return f;
        }
        case 0x0E: return (uint8_t)(via_ier | 0x80u);
        default:   return 0xFF;
    }
}

static void via_write(uint8_t reg, uint8_t val, uint32_t now) {
    ifr_poll_cnt = 0;
    if (t1_running || !(via_acr & 0x80u) || seg_open) integrate_to(now);
    else last_beam_cyc = now;
    if (reg == 0x01) { /* ORA (DAC + AY bus) */
        via_ora = val;
        if ((via_orb & 1u) == 0u) {
            uint8_t sel = (uint8_t)((via_orb >> 1) & 3u);
            if (sel == 0u) sh_y = (int8_t)val;
            else if (sel == 1u) sh_off = (int8_t)val;
            else if (sel == 2u) sh_z = (int8_t)val;
        }
        if (via_orb & 0x18u) ay_handle_bus();
        return;
    }
    if (reg == 0x00) { /* ORB */
        via_orb = val;
        if ((val & 1u) == 0u) {
            uint8_t sel = (uint8_t)((val >> 1) & 3u);
            if (sel == 0u) sh_y = (int8_t)via_ora;
            else if (sel == 1u) sh_off = (int8_t)via_ora;
            else if (sel == 2u) sh_z = (int8_t)via_ora;
        }
        if (val & 0x18u) ay_handle_bus();
        return;
    }
    if (reg == 0x05) { /* T1C-H: starts T1 countdown & drives PB7 (RAMP) LOW! */
        via_t1lh = val;
        uint32_t cnt = (uint32_t)via_t1ll | ((uint32_t)val << 8);
        t1_start_cyc = now;
        t1_end_cyc = now + cnt + 2u;
        t1_running = 1;
        via_ifr &= (uint8_t)~0x40u;
        return;
    }
    if (reg == 0x0A) { /* SR: Shift Register */
        via_sr = val;
        sr_shift_val = val;
        sr_start_cyc = now;
        sr_active = (val != 0u) ? 1u : 0u;
        via_ifr &= (uint8_t)~0x04u;
        return;
    }
    if (reg == 0x04 || reg == 0x06) { via_t1ll = val; return; }
    switch (reg) {
        case 0x0F:
            via_ora = val;
            sync_sh_mux();
            if (via_orb & 0x18u) ay_handle_bus();
            break;
        case 0x02: via_ddrb = val; break;
        case 0x03: via_ddra = val; break;
        case 0x07:
            via_t1lh = val;
            via_ifr &= (uint8_t)~0x40u;
            break;
        case 0x08: /* T2L-L */
            via_t2ll = val;
            break;
        case 0x09: { /* T2C-H: Wait_Recal 50 Hz frame refresh! */
            uint32_t cnt = (uint32_t)via_t2ll | ((uint32_t)val << 8);
            t2_end_cyc = now + cnt + 2u;
            t2_running = 1;
            via_ifr &= (uint8_t)~0x20u;
            /* Auto-flush completed vector frame on Wait_Recal T2 reload */
            if (cnt >= 10000u && (vec_cnt > 0 || (now - last_flush_cyc) >= 15000u)) {
                flush_vector_frame(now);
            }
            break;
        }
        case 0x0B: via_acr = val; break;
        case 0x0C:
            via_pcr = val;
            if ((val & 0x0Eu) == 0x0Cu) { beam_x = 0; beam_y = 0; }
            break;
        case 0x0D:
            via_ifr &= (uint8_t)~(val & 0x7Fu);
            break;
        case 0x0E:
            if (val & 0x80u) via_ier |= (uint8_t)(val & 0x7Fu);
            else via_ier &= (uint8_t)~(val & 0x7Fu);
            break;
        default: break;
    }
}

static void vec_vm_init(void) {
    int i;
    for (i = 0; i < 1024; i++) vec_ram[i] = 0;
    for (i = 0; i < 16; i++) ay_regs[i] = 0;
    ay_regs[7] = 0x3F; /* all muted */

    ay_vol_tab[0] = 0;   ay_vol_tab[1] = 3;   ay_vol_tab[2] = 5;   ay_vol_tab[3] = 8;
    ay_vol_tab[4] = 12;  ay_vol_tab[5] = 17;  ay_vol_tab[6] = 24;  ay_vol_tab[7] = 34;
    ay_vol_tab[8] = 48;  ay_vol_tab[9] = 66;  ay_vol_tab[10] = 88; ay_vol_tab[11] = 115;
    ay_vol_tab[12] = 144; ay_vol_tab[13] = 174; ay_vol_tab[14] = 200; ay_vol_tab[15] = 225;

    via_orb = 0x81; via_ora = 0; via_ddrb = 0xDF; via_ddra = 0xFF;
    via_t1ll = 0x7F; via_t1lh = 0; via_t2ll = 0; via_sr = 0;
    via_acr = 0x98; via_pcr = 0xCE; via_ifr = 0; via_ier = 0;
    t1_start_cyc = 0; t1_end_cyc = 0; t1_running = 0;
    t2_end_cyc = 0; t2_running = 0;
    sr_start_cyc = 0; sr_active = 0; sr_shift_val = 0;
    sh_y = 0; sh_off = 0; sh_z = 0x5F;
    beam_x = 0; beam_y = 0;
    seg_x0 = 0; seg_y0 = 0; seg_vx = 0; seg_vy = 0; seg_z = 0; seg_open = 0;
    last_beam_cyc = 0; last_flush_cyc = 0;
    vec_cnt = 0; frame_seq = 0; last_crt_cfg = 0xFF; dot_drawn = 0;
    ifr_poll_cnt = 0; fast_fwd_tgt = 0;
    ay_reg_sel = 0;

    host_io[0] = 0xFF; host_io[1] = 0; host_io[2] = 0;
    host_io[3] = 0; host_io[4] = 0; host_io[5] = 0; host_io[6] = 0; host_io[7] = 0;
    vm_status[0] = 0; vm_status[1] = 0; vm_status[2] = 0; vm_status[3] = 0;
    update_decay_lut(0);

    /* Trigger 3 PULSE voices (ch 0..2) + 1 LFSR noise voice (ch 3) at vol=0 */
    uint8_t ch;
    for (ch = 0; ch < 4; ch++) {
        uint8_t src = (ch < 3) ? APU_SRC_PULSE : APU_SRC_LFSR;
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = ch; cmd_buf[2] = src; cmd_buf[3] = 128;
        cmd_buf[4] = 0; cmd_buf[5] = 0; cmd_buf[6] = 0; cmd_buf[7] = 0;
        wr32(&cmd_buf[8], 0);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15; cmd_buf[14] = 0; cmd_buf[15] = 0;
        __apu_write(cmd_buf, 16);
        if (ch == 3) {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3; cmd_buf[2] = APU_P_LFSR_TAP_LO; cmd_buf[3] = 0x09;
            cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = 3; cmd_buf[6] = APU_P_LFSR_WIDTH;  cmd_buf[7] = 17;
            __apu_write(cmd_buf, 8);
        } else {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = ch; cmd_buf[2] = APU_P_DUTY_SHAPE; cmd_buf[3] = 128;
            __apu_write(cmd_buf, 4);
        }
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch; cmd_buf[2] = 0; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
    }
    apu_inited = 1;
}

void main(void) {
    while (1) {
        uint32_t op = mbox.op;
        uint32_t now = mbox.total_cycles;
        fast_fwd_tgt = 0;
        if (op == KIND_WRITE) {
            uint8_t reg = (uint8_t)(mbox.addr & 0x0Fu);
            uint8_t val = (uint8_t)(mbox.val & 0xFFu);
            ifr_poll_cnt = 0;
            if (!t1_running && (via_acr & 0x80u) && !seg_open && !via_ier) {
                last_beam_cyc = now;
                if (reg == 0x01) {
                    via_ora = val;
                    if ((via_orb & 1u) == 0u) {
                        uint8_t sel = (uint8_t)((via_orb >> 1) & 3u);
                        if (sel == 0u) sh_y = (int8_t)val;
                        else if (sel == 1u) sh_off = (int8_t)val;
                        else if (sel == 2u) sh_z = (int8_t)val;
                    }
                    if (via_orb & 0x18u) ay_handle_bus();
                    mbox.ctl_flags = 0;
                    __yield(); continue;
                }
                if (reg == 0x00) {
                    via_orb = val;
                    if ((val & 1u) == 0u) {
                        uint8_t sel = (uint8_t)((val >> 1) & 3u);
                        if (sel == 0u) sh_y = (int8_t)via_ora;
                        else if (sel == 1u) sh_off = (int8_t)via_ora;
                        else if (sel == 2u) sh_z = (int8_t)via_ora;
                    }
                    if (val & 0x18u) ay_handle_bus();
                    mbox.ctl_flags = 0;
                    __yield(); continue;
                }
                if (reg == 0x05) {
                    via_t1lh = val;
                    uint32_t cnt = (uint32_t)via_t1ll | ((uint32_t)val << 8);
                    t1_start_cyc = now;
                    t1_end_cyc = now + cnt + 2u;
                    t1_running = 1;
                    via_ifr &= (uint8_t)~0x40u;
                    mbox.ctl_flags = 0;
                    __yield(); continue;
                }
                if (reg == 0x0A) {
                    via_sr = val; sr_shift_val = val; sr_start_cyc = now;
                    sr_active = (val != 0u) ? 1u : 0u;
                    via_ifr &= (uint8_t)~0x04u;
                    mbox.ctl_flags = 0;
                    __yield(); continue;
                }
                if (reg == 0x04) {
                    via_t1ll = val;
                    mbox.ctl_flags = 0;
                    __yield(); continue;
                }
            }
            via_write(reg, val, now);
        } else if (op == KIND_READ) {
            uint8_t reg = (uint8_t)(mbox.addr & 0x0Fu);
            if (reg == 0x0D && !via_ier && t1_running && now < t1_end_cyc) {
                mbox.val = (uint32_t)(via_ifr & 0x7Fu);
                mbox.ctl_flags = 8u; /* COPROC_IO_CTL_FAST_FWD */
                mbox.next_event_cyc = t1_end_cyc;
                __yield(); continue;
            }
            mbox.val = (uint32_t)via_read(reg, now);
        } else if (op == KIND_TICK) {
            ifr_poll_cnt = 0;
            integrate_to(now);
            if (host_io[6] || (now - last_flush_cyc) >= 45000u) {
                host_io[6] = 0;
                flush_vector_frame(now);
            }
        } else if (op == KIND_INIT) {
            vec_vm_init();
            mbox.ctl_flags = 0;
            mbox.next_event_cyc = 30000u;
            __yield();
            continue;
        }
        uint32_t ctl = ((via_ifr & via_ier & 0x7Fu) != 0u) ? 1u : 0u;
        if (fast_fwd_tgt) {
            mbox.ctl_flags = ctl | 8u; /* COPROC_IO_CTL_FAST_FWD */
            mbox.next_event_cyc = fast_fwd_tgt;
        } else {
            mbox.ctl_flags = ctl;
            uint32_t nxt = last_flush_cyc + 30000u;
            if (nxt <= now) nxt = now + 30000u;
            if (via_ier & 0x60u) {
                if (t1_running && (via_ier & 0x40u) && t1_end_cyc < nxt) nxt = t1_end_cyc;
                if (t2_running && (via_ier & 0x20u) && t2_end_cyc < nxt) nxt = t2_end_cyc;
            }
            mbox.next_event_cyc = nxt;
        }
        __yield();
    }
}
