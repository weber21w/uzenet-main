/*
 * U2600 Atari 2600 TIA + Audio VM (vmcc) — 100% client-side on generic coprocessor!
 *
 * Uses ONLY generic coprocessor primitives:
 *   - COPROC_CPU_6502 + COPROC_CPU_CTL_SET_ADDR_MAP (6507 13-bit mirroring)
 *   - COPROC_CMD_CPU_MEM_MAP + COPROC_CMD_CPU_BANK_MAP (2K/4K/F8/F6/F4)
 *   - COPROC_CMD_CPU_BEAM (76 cyc/line, WSYNC HALT_EOL, RIOT 6532 timer,
 *     TAPE_SWALLOW, VM_FLUSH up to 256 events/flush)
 *   - COPROC_FB_OP_RASTER_LAYERS | COPROC_RL_OP_COPPERLIST (generic stateful
 *     4-byte delta copperlist + multi-row DRAW_ROWS + 15-bit pairwise collisions)
 *   - Generic APU (2 voices: PULSE + LFSR for TIA AUDC/AUDF/AUDV)
 *
 * Slot 1 layout (SLOT_PAGE0):
 *   offset    0..3    : CPU_BEAM 4B header (tape_count, cur_line)
 *   offset    4..1027 : tape_buf[1024] (up to 256 x 4B events)
 *   offset 1028..1795 : page0[768]     (6502 $0000-$02FF: CX/INPT + RIOT RAM + SWCHA/B)
 *   remaining         : mbox, host_io, cop_buf, TIA state, NTSC LUT, VM stack
 */
#include "vmcc.h"
typedef unsigned char uint8_t;
typedef signed char int8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;

#define SLOT_PAGE0             1

/* Generic GPU opcode: COPROC_FB_OP_RASTER_LAYERS (Copperlist mode) */
#define FB_OP_RASTER_LAYERS    0x1C
#define RL_OP_CLEAR_OVERLAP    0x01
#define RL_OP_DIFF_DIRTY       0x02
#define RL_OP_COPPERLIST       0x04
#define RL_OP_RESET_STATE      0x08

#define RL_LAYER_REFLECT       0x01
#define RL_LAYER_WRAP_X        0x02
#define RL_LAYER_COLLIDE       0x04

#define RLC_SET_BG             0x01
#define RLC_SET_LAYER          0x02
#define RLC_SET_GEOM           0x03
#define RLC_SET_SCALE          0x04
#define RLC_SET_BITS8          0x05
#define RLC_SET_BITS40         0x06
#define RLC_SET_COLOR          0x07
#define RLC_SET_X              0x08
#define RLC_SET_PRIO           0x09
#define RLC_DRAW_SPAN          0x0A
#define RLC_DRAW_ROWS          0x0B
#define RLC_CLEAR_OV           0x0C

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
#define KIND_INIT              3
#define KIND_BEAM_FLUSH        4

/* NTSC Atari 2600 timing */
#define A2600_CYC_LINE         76u
#define A2600_FRAME_CYC        19912u
#define A2600_HBLANK_CC        68
#define A2600_LINE_CC          228
#define A2600_VSTART           40
#define A2600_VIS_H            192

/* MUST be first global at offset 4 of Slot 1 (CPU_BEAM tape_slot = 1, max 256 events = 1024 B)! */
uint8_t tape_buf[1024];

/* MUST be second global (CPU_MEM_MAP page 0)! */
uint8_t page0[768];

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
 *   [0] swcha ($0280), [1] swchb ($0282), [2] inpt4 ($000C), [3] inpt5 ($000D),
 *   [4] force_dirty (bit0: force all rows dirty on next flush) */
uint8_t host_io[8];

/* Compact stateful copperlist stream buffer */
uint8_t  cop_buf[512];
uint16_t cop_pos;
uint16_t cx_overlap; /* 15-bit pairwise overlap accumulator written by RASTER_LAYERS */
uint8_t  cmd_buf[24];

/* TIA beam & register state */
uint16_t dedup_val[64]; /* 0..255 = last value for O(1) NO-OP skip; 0xFFFF = never skip */
uint32_t prev_beam_cyc;
uint32_t prev_fcyc;
int      tia_y;
int      tia_cc;
uint8_t  vsync_on;
uint8_t  vblank;
uint8_t  vdel_any;
uint8_t  colubk;
uint8_t  colupf;
uint8_t  colup0;
uint8_t  colup1;
uint8_t  ctrlpf;
uint8_t  pf0;
uint8_t  pf1;
uint8_t  pf2;
uint8_t  pf_dirty;
uint8_t  bg_dirty;
uint8_t  prio_dirty;

uint8_t  nusiz0;
uint8_t  nusiz1;
uint8_t  refp0;
uint8_t  refp1;
uint8_t  vdelp0;
uint8_t  vdelp1;
uint8_t  vdelbl;
uint8_t  grp0_new;
uint8_t  grp0_old;
uint8_t  grp1_new;
uint8_t  grp1_old;
uint8_t  last_g0;
uint8_t  last_g1;
uint8_t  last_m0;
uint8_t  last_m1;
uint8_t  last_bl;
uint8_t  enam0;
uint8_t  enam1;
uint8_t  enabl_new;
uint8_t  enabl_old;
uint8_t  resmp0;
uint8_t  resmp1;

uint8_t  pos_p0;
uint8_t  pos_p1;
uint8_t  pos_m0;
uint8_t  pos_m1;
uint8_t  pos_bl;
uint8_t  hmp0;
uint8_t  hmp1;
uint8_t  hmm0;
uint8_t  hmm1;
uint8_t  hmbl;

/* TIA audio state (2 channels) */
uint8_t  audc[2];
uint8_t  audf[2];
uint8_t  audv[2];
uint8_t  apu_src[2];

/* Fast lookup tables initialized in a2600_vm_init() */
uint8_t  rev4[16];
uint8_t  ns_scale[8];
uint8_t  ns_extra[8];
uint8_t  ns_stride[8];

/* Dirty row range telemetry published to page0[0x288..0x28B] */
uint8_t  frame_dmin;
uint8_t  frame_dmax;
uint8_t  frame_dcnt;
uint8_t  frame_seq;
uint8_t  force_next_dirty;
uint8_t  need_reset_state;

/* 128-color Atari 2600 NTSC (hue 0..15 x lum 0..7) -> 16-color U2600 palette */
uint8_t ntsc_lut[128] = {
    0,  1,  1,  1,  2,  2,  3,  3,
    4,  4,  4, 15,  5,  5,  5,  5,
    4,  4,  4,  6,  6,  6,  5,  5,
    4,  4,  7,  7,  6,  6,  6,  6,
    7,  7,  7,  7,  7,  8,  8,  8,
    9,  9,  9,  8,  8,  8,  8,  8,
   10, 10,  9,  9,  9,  9,  8,  8,
   10, 10, 10,  9,  9, 11, 11, 11,
   10, 10, 10, 10, 11, 11, 11, 11,
   10, 10, 10, 11, 11, 11, 12, 12,
   13, 13, 10, 12, 12, 12, 12, 12,
   13, 13, 13, 14, 14, 12, 12, 12,
   13, 13, 13, 13, 14, 14, 14, 14,
   13, 13, 13, 14, 14, 15, 15, 15,
    4,  4,  4, 15, 15, 15,  5,  5,
    4,  4,  4,  6,  6, 15,  5,  5
};

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

static void flush_copper(void) {
    if (cop_pos == 0 && !need_reset_state) return;
    uint8_t fl = (uint8_t)(RL_OP_COPPERLIST | (force_next_dirty ? 0 : RL_OP_DIFF_DIRTY));
    if (need_reset_state) {
        fl |= (RL_OP_RESET_STATE | RL_OP_CLEAR_OVERLAP);
        need_reset_state = 0;
    }
    cmd_buf[0] = FB_OP_RASTER_LAYERS;
    cmd_buf[1] = fl;
    cmd_buf[2] = SLOT_PAGE0;
    cmd_buf[3] = SLOT_PAGE0;
    uint16_t boff = (uint16_t)((uint32_t)&cop_buf[0]);
    cmd_buf[4] = (uint8_t)(boff & 0xFF);
    cmd_buf[5] = (uint8_t)(boff >> 8);
    cmd_buf[6] = (uint8_t)(cop_pos & 0xFF);
    cmd_buf[7] = (uint8_t)(cop_pos >> 8);
    uint16_t ooff = (uint16_t)((uint32_t)&cx_overlap);
    cmd_buf[8] = (uint8_t)(ooff & 0xFF);
    cmd_buf[9] = (uint8_t)(ooff >> 8);
    cmd_buf[10] = 0;
    cmd_buf[11] = 0;
    __fb_draw(cmd_buf, 12);
    cop_pos = 0;
}

static void cop4(uint8_t op, uint8_t a1, uint8_t a2, uint8_t a3) {
    if (cop_pos > 496) flush_copper();
    uint8_t *p = &cop_buf[cop_pos];
    p[0] = op; p[1] = a1; p[2] = a2; p[3] = a3;
    cop_pos = (uint16_t)(cop_pos + 4);
}

static void sync_inputs_to_page0(void) {
    uint8_t i4 = host_io[2];
    uint8_t i5 = host_io[3];
    page0[0x0280] = host_io[0];
    page0[0x0282] = host_io[1];
    page0[0x0C] = i4; page0[0x1C] = i4; page0[0x2C] = i4; page0[0x3C] = i4;
    page0[0x0D] = i5; page0[0x1D] = i5; page0[0x2D] = i5; page0[0x3D] = i5;
    if (host_io[4] & 1) {
        force_next_dirty = 1;
        host_io[4] = 0;
    }
}

static void publish_collisions(void) {
    uint16_t o = cx_overlap;
    uint8_t c0 = (uint8_t)((((o >> 9) & 1) << 7)  | (((o >> 6) & 1) << 6));
    uint8_t c1 = (uint8_t)((((o >> 7) & 1) << 7)  | (((o >> 10) & 1) << 6));
    uint8_t c2 = (uint8_t)((((o >> 0) & 1) << 7)  | (((o >> 8) & 1) << 6));
    uint8_t c3 = (uint8_t)((((o >> 1) & 1) << 7)  | (((o >> 11) & 1) << 6));
    uint8_t c4 = (uint8_t)((((o >> 2) & 1) << 7)  | (((o >> 13) & 1) << 6));
    uint8_t c5 = (uint8_t)((((o >> 3) & 1) << 7)  | (((o >> 14) & 1) << 6));
    uint8_t c6 = (uint8_t)((((o >> 4) & 1) << 7));
    uint8_t c7 = (uint8_t)((((o >> 5) & 1) << 7)  | (((o >> 12) & 1) << 6));
    page0[0] = c0; page0[1] = c1; page0[2] = c2; page0[3] = c3;
    page0[4] = c4; page0[5] = c5; page0[6] = c6; page0[7] = c7;
    page0[0x10] = c0; page0[0x11] = c1; page0[0x12] = c2; page0[0x13] = c3;
    page0[0x14] = c4; page0[0x15] = c5; page0[0x16] = c6; page0[0x17] = c7;
    page0[0x20] = c0; page0[0x21] = c1; page0[0x22] = c2; page0[0x23] = c3;
    page0[0x24] = c4; page0[0x25] = c5; page0[0x26] = c6; page0[0x27] = c7;
    page0[0x30] = c0; page0[0x31] = c1; page0[0x32] = c2; page0[0x33] = c3;
    page0[0x34] = c4; page0[0x35] = c5; page0[0x36] = c6; page0[0x37] = c7;
}

static void sync_pending_copper(void) {
    if (pf_dirty) {
        uint32_t p1r = (uint32_t)(((uint32_t)rev4[pf1 & 0x0F] << 4) | (uint32_t)rev4[(pf1 >> 4) & 0x0F]);
        uint32_t half = (uint32_t)(pf0 >> 4) | (p1r << 4) | ((uint32_t)pf2 << 12);
        uint32_t right;
        if (ctrlpf & 1) {
            right = (uint32_t)rev4[(half >> 16) & 0x0F]
                  | ((uint32_t)rev4[(half >> 12) & 0x0F] << 4)
                  | ((uint32_t)rev4[(half >> 8) & 0x0F] << 8)
                  | ((uint32_t)rev4[(half >> 4) & 0x0F] << 12)
                  | ((uint32_t)rev4[half & 0x0F] << 16);
        } else {
            right = half;
        }
        uint32_t blo = half | (right << 20);
        uint8_t bhi = (uint8_t)((right >> 12) & 0xFFu);
        if (cop_pos > 492) flush_copper();
        uint8_t *p = &cop_buf[cop_pos];
        p[0] = RLC_SET_BITS40; p[1] = 0; p[2] = bhi; p[3] = 0;
        p[4] = (uint8_t)(blo & 0xFF);
        p[5] = (uint8_t)((blo >> 8) & 0xFF);
        p[6] = (uint8_t)((blo >> 16) & 0xFF);
        p[7] = (uint8_t)((blo >> 24) & 0xFF);
        cop_pos = (uint16_t)(cop_pos + 8);
        pf_dirty = 0;
    }
    if (bg_dirty) {
        uint8_t score = (uint8_t)((ctrlpf & 2) && !(ctrlpf & 4));
        cop4(RLC_SET_BG, colubk, score ? 80 : 0, colup1);
        cop4(RLC_SET_COLOR, 0, score ? colup0 : colupf, 0);
        bg_dirty = 0;
    }
    if (prio_dirty) {
        uint8_t hi = (uint8_t)((ctrlpf & 4) != 0);
        uint8_t f0 = (uint8_t)(RL_LAYER_WRAP_X | RL_LAYER_COLLIDE | ((refp0 & 8) ? RL_LAYER_REFLECT : 0));
        uint8_t f1 = (uint8_t)(RL_LAYER_WRAP_X | RL_LAYER_COLLIDE | ((refp1 & 8) ? RL_LAYER_REFLECT : 0));
        cop4(RLC_SET_PRIO, 0, hi ? 5 : 1, RL_LAYER_REFLECT | RL_LAYER_COLLIDE);
        cop4(RLC_SET_PRIO, 1, hi ? 4 : 5, f0);
        cop4(RLC_SET_PRIO, 2, hi ? 2 : 3, f1);
        cop4(RLC_SET_PRIO, 3, hi ? 3 : 4, RL_LAYER_WRAP_X | RL_LAYER_COLLIDE);
        cop4(RLC_SET_PRIO, 4, hi ? 1 : 2, RL_LAYER_WRAP_X | RL_LAYER_COLLIDE);
        cop4(RLC_SET_PRIO, 5, hi ? 5 : 1, RL_LAYER_WRAP_X | RL_LAYER_COLLIDE);
        prio_dirty = 0;
    }
}

static void advance_beam_cc(int delta_cc) {
    while (delta_cc > 0) {
        /* Fast-skip VSYNC/VBLANK lines before visible window [40..231] */
        if (tia_y < A2600_VSTART) {
            int to_vis = (A2600_VSTART - tia_y) * A2600_LINE_CC - tia_cc;
            if (delta_cc < to_vis) {
                int tot = tia_cc + delta_cc;
                tia_y += tot / A2600_LINE_CC;
                tia_cc = tot % A2600_LINE_CC;
                return;
            }
            delta_cc -= to_vis;
            tia_y = A2600_VSTART;
            tia_cc = 0;
            if (delta_cc <= 0) return;
        }
        /* Fast-skip Overscan lines [232..261] */
        if (tia_y >= A2600_VSTART + A2600_VIS_H) {
            int to_wrap = (262 - tia_y) * A2600_LINE_CC - tia_cc;
            if (delta_cc < to_wrap) {
                int tot = tia_cc + delta_cc;
                tia_y += tot / A2600_LINE_CC;
                tia_cc = tot % A2600_LINE_CC;
                return;
            }
            delta_cc -= to_wrap;
            tia_y = 0;
            tia_cc = 0;
            continue;
        }

        /* Visible window: [40..231]. Check if we can emit >= 1 full rows via DRAW_ROWS! */
        if (tia_cc <= A2600_HBLANK_CC && (tia_cc + delta_cc) >= A2600_LINE_CC) {
            int tot = tia_cc + delta_cc;
            int full;
            if (tot < 456) {
                full = 1;
            } else if (tot < 684) {
                full = 2;
            } else {
                full = tot / A2600_LINE_CC;
            }
            int max_vis = (A2600_VSTART + A2600_VIS_H) - tia_y;
            if (full > max_vis) full = max_vis;
            uint8_t fy0 = (uint8_t)(tia_y - A2600_VSTART);
            uint8_t fy1 = (uint8_t)(fy0 + full - 1);
            if (fy0 < frame_dmin) frame_dmin = fy0;
            if (fy1 > frame_dmax) frame_dmax = fy1;
            frame_dcnt = 1;
            uint8_t blk = (uint8_t)((vblank & 2) != 0);
            if (!blk && (pf_dirty | bg_dirty | prio_dirty)) sync_pending_copper();
            if (cop_pos >= 4 && cop_buf[cop_pos - 4] == RLC_DRAW_ROWS &&
                cop_buf[cop_pos - 1] == blk &&
                (uint8_t)(cop_buf[cop_pos - 3] + cop_buf[cop_pos - 2]) == fy0 &&
                (int)cop_buf[cop_pos - 2] + full <= 255) {
                cop_buf[cop_pos - 2] = (uint8_t)(cop_buf[cop_pos - 2] + full);
            } else {
                cop4(RLC_DRAW_ROWS, fy0, (uint8_t)full, blk);
            }
            delta_cc -= (full * A2600_LINE_CC - tia_cc);
            tia_y += full;
            tia_cc = 0;
            continue;
        }

        /* Partial scanline step */
        int rem = A2600_LINE_CC - tia_cc;
        int step = (delta_cc < rem) ? delta_cc : rem;
        int c0 = tia_cc;
        int c1 = tia_cc + step;
        if (c1 > A2600_HBLANK_CC) {
            uint8_t vx0 = (uint8_t)((c0 < A2600_HBLANK_CC) ? 0 : (c0 - A2600_HBLANK_CC));
            uint8_t vx1 = (uint8_t)(c1 - A2600_HBLANK_CC);
            if (vx1 > 160) vx1 = 160;
            if (vx0 < vx1) {
                uint8_t fy = (uint8_t)(tia_y - A2600_VSTART);
                if (fy < frame_dmin) frame_dmin = fy;
                if (fy > frame_dmax) frame_dmax = fy;
                frame_dcnt = 1;
                if (!(vblank & 2)) {
                    if (pf_dirty | bg_dirty | prio_dirty) sync_pending_copper();
                    cop4(RLC_DRAW_SPAN, fy, vx0, vx1);
                } else if (vx0 == 0 && vx1 == 160) {
                    cop4(RLC_DRAW_ROWS, fy, 1, 1);
                }
            }
        }
        tia_cc = c1;
        delta_cc -= step;
        if (tia_cc >= A2600_LINE_CC) {
            tia_cc = 0;
            tia_y++;
            if (tia_y >= 262) tia_y = 0;
        }
    }
}

static uint8_t strobe_pos(int is_player) {
    /* 6502 beam tape now timestamps each write at its exact final cycle */
    int cc = tia_cc;
    if (cc >= A2600_LINE_CC) cc -= A2600_LINE_CC;
    if (cc < A2600_HBLANK_CC) return is_player ? 3 : 2;
    int x = (cc - A2600_HBLANK_CC) + (is_player ? 5 : 4);
    while (x >= 160) x -= 160;
    return (uint8_t)x;
}

static uint8_t apply_hm(uint8_t pos, uint8_t hm) {
    int d = (int)((int8_t)hm >> 4);
    int np = (int)pos - d;
    if (np < 0) np += 160;
    else if (np >= 160) np -= 160;
    return (uint8_t)np;
}

static void sync_g0_g1_bl(void) {
    uint8_t g0 = (vdelp0 & 1) ? grp0_old : grp0_new;
    if (g0 != last_g0) { last_g0 = g0; cop4(RLC_SET_BITS8, 1, g0, 0); }
    uint8_t g1 = (vdelp1 & 1) ? grp1_old : grp1_new;
    if (g1 != last_g1) { last_g1 = g1; cop4(RLC_SET_BITS8, 2, g1, 0); }
    uint8_t bl = (vdelbl & 1) ? enabl_old : enabl_new;
    if (bl != last_bl) { last_bl = bl; cop4(RLC_SET_BITS8, 5, bl, 0); }
}

static void tia_sync_audio_ch(uint8_t ch) {
    uint8_t c = (uint8_t)(audc[ch] & 0x0F);
    uint8_t v = (uint8_t)(audv[ch] & 0x0F);
    uint32_t div = (uint32_t)(audf[ch] & 0x1F) + 1u;
    uint8_t vol = (c == 0 || c == 11) ? 0 : (uint8_t)(v * 15u);

    uint8_t want_src = APU_SRC_PULSE;
    uint8_t duty = 128;
    uint8_t lfsr_w = 5;
    uint8_t lfsr_tap = 0x05;
    uint32_t pinc = 0;

    if (c == 4 || c == 5) {
        want_src = APU_SRC_PULSE;
        pinc = 0xFFC6B800u / div;
    } else if (c == 12 || c == 13) {
        want_src = APU_SRC_PULSE;
        pinc = 0x55423D55u / div;
    } else if (c == 6 || c == 10) {
        want_src = APU_SRC_PULSE;
        duty = 116;
        pinc = 0x1080B000u / div;
    } else if (c == 14) {
        want_src = APU_SRC_PULSE;
        duty = 116;
        pinc = 0x05803B00u / div;
    } else if (c == 1) {
        want_src = APU_SRC_LFSR;
        lfsr_w = 4; lfsr_tap = 0x03;
        pinc = (div <= 1u) ? 0xFFFFFFFFu : ((0xFFC6B800u / div) << 1);
    } else if (c == 8) {
        want_src = APU_SRC_LFSR;
        lfsr_w = 9; lfsr_tap = 0x11;
        pinc = (div <= 1u) ? 0xFFFFFFFFu : ((0xFFC6B800u / div) << 1);
    } else if (c != 0 && c != 11) {
        want_src = APU_SRC_LFSR;
        lfsr_w = 5; lfsr_tap = 0x05;
        if (c == 15) div = div * 3u;
        pinc = (div <= 1u) ? 0xFFFFFFFFu : ((0xFFC6B800u / div) << 1);
    }

    if (apu_src[ch] != want_src) {
        apu_src[ch] = want_src;
        cmd_buf[0] = APU_W_TRIGGER;
        cmd_buf[1] = ch;
        cmd_buf[2] = want_src;
        cmd_buf[3] = duty;
        cmd_buf[4] = 0; cmd_buf[5] = 0; cmd_buf[6] = 0; cmd_buf[7] = 0;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON;
        cmd_buf[13] = 15;
        cmd_buf[14] = 0; cmd_buf[15] = 0;
        __apu_write(cmd_buf, 16);
    }

    if (want_src == APU_SRC_LFSR) {
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = ch; cmd_buf[2] = APU_P_LFSR_TAP_LO; cmd_buf[3] = lfsr_tap;
        cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = ch; cmd_buf[6] = APU_P_LFSR_WIDTH;  cmd_buf[7] = lfsr_w;
        __apu_write(cmd_buf, 8);
    } else {
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = ch; cmd_buf[2] = APU_P_DUTY_SHAPE; cmd_buf[3] = duty;
        __apu_write(cmd_buf, 4);
    }

    cmd_buf[0] = APU_W_PITCH;   cmd_buf[1] = ch; cmd_buf[2] = 0; cmd_buf[3] = 0;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = ch; cmd_buf[10] = vol; cmd_buf[11] = 0;
    __apu_write(cmd_buf, 12);
}

static void apply_tia_write(uint8_t reg, uint8_t val) {
    if (reg < 0x15) {
        switch (reg) {
            case 0x00: /* VSYNC */
                if ((val & 2) && !vsync_on) { vsync_on = 1; tia_y = 0; }
                else if (!(val & 2) && vsync_on) { vsync_on = 0; tia_y = 3; }
                break;
            case 0x01: vblank = val; dedup_val[0x01] = val; break;
            case 0x04: /* NUSIZ0 */
                dedup_val[0x04] = val;
                if (nusiz0 != val) {
                    nusiz0 = val;
                    uint8_t m = (uint8_t)(val & 7);
                    uint8_t mw = (uint8_t)(1u << ((val >> 4) & 3));
                    cop4(RLC_SET_SCALE, 1, (uint8_t)((ns_extra[m] << 4) | ns_scale[m]), ns_stride[m]);
                    cop4(RLC_SET_SCALE, 3, (uint8_t)((ns_extra[m] << 4) | mw), ns_stride[m]);
                }
                break;
            case 0x05: /* NUSIZ1 */
                dedup_val[0x05] = val;
                if (nusiz1 != val) {
                    nusiz1 = val;
                    uint8_t m = (uint8_t)(val & 7);
                    uint8_t mw = (uint8_t)(1u << ((val >> 4) & 3));
                    cop4(RLC_SET_SCALE, 2, (uint8_t)((ns_extra[m] << 4) | ns_scale[m]), ns_stride[m]);
                    cop4(RLC_SET_SCALE, 4, (uint8_t)((ns_extra[m] << 4) | mw), ns_stride[m]);
                }
                break;
            case 0x06: {
                dedup_val[0x06] = val;
                uint8_t c = ntsc_lut[(val >> 1) & 0x7F];
                if (colup0 != c) {
                    colup0 = c;
                    cop4(RLC_SET_COLOR, 1, c, 0);
                    cop4(RLC_SET_COLOR, 3, c, 0);
                    if (ctrlpf & 2) bg_dirty = 1;
                }
                break;
            }
            case 0x07: {
                dedup_val[0x07] = val;
                uint8_t c = ntsc_lut[(val >> 1) & 0x7F];
                if (colup1 != c) {
                    colup1 = c;
                    cop4(RLC_SET_COLOR, 2, c, 0);
                    cop4(RLC_SET_COLOR, 4, c, 0);
                    if (ctrlpf & 2) bg_dirty = 1;
                }
                break;
            }
            case 0x08: {
                dedup_val[0x08] = val;
                uint8_t c = ntsc_lut[(val >> 1) & 0x7F];
                if (colupf != c) {
                    colupf = c;
                    cop4(RLC_SET_COLOR, 5, c, 0);
                    bg_dirty = 1;
                }
                break;
            }
            case 0x09: {
                dedup_val[0x09] = val;
                uint8_t c = ntsc_lut[(val >> 1) & 0x7F];
                if (colubk != c) { colubk = c; bg_dirty = 1; }
                break;
            }
            case 0x0A: /* CTRLPF */
                dedup_val[0x0A] = val;
                if (ctrlpf != val) {
                    uint8_t diff = (uint8_t)(ctrlpf ^ val);
                    ctrlpf = val;
                    if (diff & 1) pf_dirty = 1;
                    if (diff & 6) bg_dirty = 1;
                    if (diff & 4) prio_dirty = 1;
                    if (diff & 0x30) cop4(RLC_SET_SCALE, 5, (uint8_t)(1u << ((val >> 4) & 3)), 0);
                }
                break;
            case 0x0B: dedup_val[0x0B] = val; if (refp0 != val) { refp0 = val; prio_dirty = 1; } break;
            case 0x0C: dedup_val[0x0C] = val; if (refp1 != val) { refp1 = val; prio_dirty = 1; } break;
            case 0x0D: dedup_val[0x0D] = val; if (pf0 != val) { pf0 = val; pf_dirty = 1; } break;
            case 0x0E: dedup_val[0x0E] = val; if (pf1 != val) { pf1 = val; pf_dirty = 1; } break;
            case 0x0F: dedup_val[0x0F] = val; if (pf2 != val) { pf2 = val; pf_dirty = 1; } break;
            case 0x10:
                pos_p0 = strobe_pos(1); cop4(RLC_SET_X, 1, pos_p0, 0);
                if (resmp0 & 2) { pos_m0 = (uint8_t)((pos_p0 + 4) % 160); cop4(RLC_SET_X, 3, pos_m0, 0); }
                break;
            case 0x11:
                pos_p1 = strobe_pos(1); cop4(RLC_SET_X, 2, pos_p1, 0);
                if (resmp1 & 2) { pos_m1 = (uint8_t)((pos_p1 + 4) % 160); cop4(RLC_SET_X, 4, pos_m1, 0); }
                break;
            case 0x12: pos_m0 = strobe_pos(0); cop4(RLC_SET_X, 3, pos_m0, 0); break;
            case 0x13: pos_m1 = strobe_pos(0); cop4(RLC_SET_X, 4, pos_m1, 0); break;
            case 0x14: pos_bl = strobe_pos(0); cop4(RLC_SET_X, 5, pos_bl, 0); break;
            default: break;
        }
        return;
    }
    switch (reg) {
        case 0x15: dedup_val[0x15] = val; if (audc[0] != val) { audc[0] = val; tia_sync_audio_ch(0); } break;
        case 0x16: dedup_val[0x16] = val; if (audc[1] != val) { audc[1] = val; tia_sync_audio_ch(1); } break;
        case 0x17: dedup_val[0x17] = val; if (audf[0] != val) { audf[0] = val; tia_sync_audio_ch(0); } break;
        case 0x18: dedup_val[0x18] = val; if (audf[1] != val) { audf[1] = val; tia_sync_audio_ch(1); } break;
        case 0x19: dedup_val[0x19] = val; if (audv[0] != val) { audv[0] = val; tia_sync_audio_ch(0); } break;
        case 0x1A: dedup_val[0x1A] = val; if (audv[1] != val) { audv[1] = val; tia_sync_audio_ch(1); } break;
        case 0x1B: /* GRP0 */
            grp0_new = val;
            grp1_old = grp1_new;
            sync_g0_g1_bl();
            break;
        case 0x1C: /* GRP1 */
            grp1_new = val;
            grp0_old = grp0_new;
            enabl_old = enabl_new;
            sync_g0_g1_bl();
            break;
        case 0x1D: { /* ENAM0 */
            enam0 = val;
            dedup_val[0x1D] = val;
            uint8_t on = (uint8_t)(((val & 2) && !(resmp0 & 2)) ? 1 : 0);
            if (on != last_m0) { last_m0 = on; cop4(RLC_SET_BITS8, 3, on, 0); }
            break;
        }
        case 0x1E: { /* ENAM1 */
            enam1 = val;
            dedup_val[0x1E] = val;
            uint8_t on = (uint8_t)(((val & 2) && !(resmp1 & 2)) ? 1 : 0);
            if (on != last_m1) { last_m1 = on; cop4(RLC_SET_BITS8, 4, on, 0); }
            break;
        }
        case 0x1F: /* ENABL */
            enabl_new = (uint8_t)((val >> 1) & 1);
            if (!vdel_any) dedup_val[0x1F] = val;
            sync_g0_g1_bl();
            break;
        case 0x20: hmp0 = val; dedup_val[0x20] = val; break;
        case 0x21: hmp1 = val; dedup_val[0x21] = val; break;
        case 0x22: hmm0 = val; dedup_val[0x22] = val; break;
        case 0x23: hmm1 = val; dedup_val[0x23] = val; break;
        case 0x24: hmbl = val; dedup_val[0x24] = val; break;
        case 0x25:
            vdelp0 = val; dedup_val[0x25] = val;
            vdel_any = (uint8_t)((vdelp0 | vdelp1 | vdelbl) & 1);
            if (vdel_any) { dedup_val[0x1B] = 0xFFFF; dedup_val[0x1C] = 0xFFFF; dedup_val[0x1F] = 0xFFFF; }
            sync_g0_g1_bl();
            break;
        case 0x26:
            vdelp1 = val; dedup_val[0x26] = val;
            vdel_any = (uint8_t)((vdelp0 | vdelp1 | vdelbl) & 1);
            if (vdel_any) { dedup_val[0x1B] = 0xFFFF; dedup_val[0x1C] = 0xFFFF; dedup_val[0x1F] = 0xFFFF; }
            sync_g0_g1_bl();
            break;
        case 0x27:
            vdelbl = val; dedup_val[0x27] = val;
            vdel_any = (uint8_t)((vdelp0 | vdelp1 | vdelbl) & 1);
            if (vdel_any) { dedup_val[0x1B] = 0xFFFF; dedup_val[0x1C] = 0xFFFF; dedup_val[0x1F] = 0xFFFF; }
            sync_g0_g1_bl();
            break;
        case 0x28: { /* RESMP0 */
            resmp0 = val;
            if (val & 2) { pos_m0 = (uint8_t)((pos_p0 + 4) % 160); cop4(RLC_SET_X, 3, pos_m0, 0); }
            uint8_t on = (uint8_t)(((enam0 & 2) && !(resmp0 & 2)) ? 1 : 0);
            if (on != last_m0) { last_m0 = on; cop4(RLC_SET_BITS8, 3, on, 0); }
            break;
        }
        case 0x29: { /* RESMP1 */
            resmp1 = val;
            if (val & 2) { pos_m1 = (uint8_t)((pos_p1 + 4) % 160); cop4(RLC_SET_X, 4, pos_m1, 0); }
            uint8_t on = (uint8_t)(((enam1 & 2) && !(resmp1 & 2)) ? 1 : 0);
            if (on != last_m1) { last_m1 = on; cop4(RLC_SET_BITS8, 4, on, 0); }
            break;
        }
        case 0x2A: /* HMOVE */
            if (hmp0) { pos_p0 = apply_hm(pos_p0, hmp0); cop4(RLC_SET_X, 1, pos_p0, 0); }
            if (hmp1) { pos_p1 = apply_hm(pos_p1, hmp1); cop4(RLC_SET_X, 2, pos_p1, 0); }
            if (resmp0 & 2) { pos_m0 = (uint8_t)((pos_p0 + 4) % 160); cop4(RLC_SET_X, 3, pos_m0, 0); }
            else if (hmm0) { pos_m0 = apply_hm(pos_m0, hmm0); cop4(RLC_SET_X, 3, pos_m0, 0); }
            if (resmp1 & 2) { pos_m1 = (uint8_t)((pos_p1 + 4) % 160); cop4(RLC_SET_X, 4, pos_m1, 0); }
            else if (hmm1) { pos_m1 = apply_hm(pos_m1, hmm1); cop4(RLC_SET_X, 4, pos_m1, 0); }
            if (hmbl) { pos_bl = apply_hm(pos_bl, hmbl); cop4(RLC_SET_X, 5, pos_bl, 0); }
            break;
        case 0x2B:
            hmp0 = 0; hmp1 = 0; hmm0 = 0; hmm1 = 0; hmbl = 0;
            dedup_val[0x20] = 0; dedup_val[0x21] = 0; dedup_val[0x22] = 0; dedup_val[0x23] = 0; dedup_val[0x24] = 0;
            break;
        case 0x2C: /* CXCLR */
            cop4(RLC_CLEAR_OV, 0, 0, 0);
            cx_overlap = 0;
            break;
        default: break;
    }
}

static void a2600_vm_init(void) {
    int i;
    for (i = 0; i < 768; i++) page0[i] = 0;
    for (i = 0; i < 64; i++) dedup_val[i] = 0xFFFF;
    dedup_val[0x01] = 2;
    for (i = 0x04; i <= 0x0F; i++) dedup_val[i] = 0;
    for (i = 0x15; i <= 0x27; i++) dedup_val[i] = 0;
    for (i = 0; i < 16; i++) {
        rev4[i] = (uint8_t)(((i & 1) << 3) | ((i & 2) << 1) | ((i & 4) >> 1) | ((i & 8) >> 3));
    }
    ns_scale[0] = 1; ns_extra[0] = 0; ns_stride[0] = 0;
    ns_scale[1] = 1; ns_extra[1] = 1; ns_stride[1] = 16;
    ns_scale[2] = 1; ns_extra[2] = 1; ns_stride[2] = 32;
    ns_scale[3] = 1; ns_extra[3] = 2; ns_stride[3] = 16;
    ns_scale[4] = 1; ns_extra[4] = 1; ns_stride[4] = 64;
    ns_scale[5] = 2; ns_extra[5] = 0; ns_stride[5] = 0;
    ns_scale[6] = 1; ns_extra[6] = 2; ns_stride[6] = 32;
    ns_scale[7] = 4; ns_extra[7] = 0; ns_stride[7] = 0;

    prev_beam_cyc = 0; prev_fcyc = 0;
    tia_y = 0; tia_cc = 0;
    vsync_on = 0; vblank = 2; vdel_any = 0;
    colubk = 0; colupf = 0; colup0 = 0; colup1 = 0;
    ctrlpf = 0; pf0 = 0; pf1 = 0; pf2 = 0;
    pf_dirty = 0; bg_dirty = 1; prio_dirty = 1;
    nusiz0 = 0; nusiz1 = 0; refp0 = 0; refp1 = 0;
    vdelp0 = 0; vdelp1 = 0; vdelbl = 0;
    grp0_new = 0; grp0_old = 0; grp1_new = 0; grp1_old = 0;
    last_g0 = 0; last_g1 = 0; last_m0 = 0; last_m1 = 0; last_bl = 0;
    enam0 = 0; enam1 = 0; enabl_new = 0; enabl_old = 0;
    resmp0 = 0; resmp1 = 0;
    pos_p0 = 0; pos_p1 = 0; pos_m0 = 0; pos_m1 = 0; pos_bl = 0;
    hmp0 = 0; hmp1 = 0; hmm0 = 0; hmm1 = 0; hmbl = 0;
    audc[0] = 0; audc[1] = 0; audf[0] = 0; audf[1] = 0; audv[0] = 0; audv[1] = 0;
    apu_src[0] = 0; apu_src[1] = 0;
    cop_pos = 0; cx_overlap = 0;
    frame_dmin = 192; frame_dmax = 0; frame_dcnt = 0; frame_seq = 0;
    force_next_dirty = 1;
    need_reset_state = 1;

    /* Emit static geometry of the 6 generic raster layers ONCE */
    cop4(RLC_SET_GEOM,  0, 0, 40); cop4(RLC_SET_SCALE, 0, 4, 0);
    cop4(RLC_SET_GEOM,  1, 0,  8); cop4(RLC_SET_SCALE, 1, 1, 0);
    cop4(RLC_SET_GEOM,  2, 0,  8); cop4(RLC_SET_SCALE, 2, 1, 0);
    cop4(RLC_SET_GEOM,  3, 0,  1); cop4(RLC_SET_SCALE, 3, 1, 0);
    cop4(RLC_SET_GEOM,  4, 0,  1); cop4(RLC_SET_SCALE, 4, 1, 0);
    cop4(RLC_SET_GEOM,  5, 0,  1); cop4(RLC_SET_SCALE, 5, 1, 0);
    sync_pending_copper();
    flush_copper();

    host_io[0] = 0xFF; host_io[1] = 0x0B; host_io[2] = 0x80; host_io[3] = 0x80; host_io[4] = 1;
    sync_inputs_to_page0();
    tia_sync_audio_ch(0);
    tia_sync_audio_ch(1);
    page0[0x288] = 0; page0[0x289] = 191; page0[0x28A] = 192; page0[0x28B] = 0;
}

static void handle_beam_flush(uint32_t end_cyc, uint32_t reason) {
    sync_inputs_to_page0();
    uint16_t cnt = rd16(tape_buf - 4);
    if (cnt > 256) cnt = 256;

    uint32_t cur_fcyc = prev_fcyc;
    uint32_t cur_cyc = prev_beam_cyc;
    uint8_t *ep = tape_buf;
    uint8_t *ep_end = tape_buf + (cnt << 2);
    while (ep < ep_end) {
        uint8_t reg = ep[2];
        uint8_t val = ep[3];
        /* O(1) NO-OP filter across all non-strobe TIA registers BEFORE beam advance! */
        if ((uint16_t)val == dedup_val[reg]) { ep += 4; continue; }

        uint16_t ld = (uint16_t)((uint16_t)ep[0] | ((uint16_t)ep[1] << 8));
        ep += 4;
        uint32_t ev_fcyc = (uint32_t)(ld >> 7) * A2600_CYC_LINE + (uint32_t)(ld & 0x7Fu);
        int dcyc = (int)(ev_fcyc - cur_fcyc);
        if (dcyc < 0) dcyc += (int)A2600_FRAME_CYC;
        if (dcyc > 0) {
            int dcc = dcyc + dcyc + dcyc;
            cur_cyc += (uint32_t)dcyc;
            cur_fcyc = ev_fcyc;
            int ncc = tia_cc + dcc;
            if (ncc <= A2600_HBLANK_CC) {
                tia_cc = ncc;
            } else {
                advance_beam_cc(dcc);
            }
        }
        /* Dispatch non-noop register write */
        if (reg >= 0x1B && reg <= 0x1E) {
            if (reg == 0x1B) { /* GRP0 */
                grp0_new = val;
                grp1_old = grp1_new;
                if (vdel_any) sync_g0_g1_bl();
                else { dedup_val[0x1B] = val; if (val != last_g0) { last_g0 = val; cop4(RLC_SET_BITS8, 1, val, 0); } }
            } else if (reg == 0x1C) { /* GRP1 */
                grp1_new = val;
                grp0_old = grp0_new;
                enabl_old = enabl_new;
                if (vdel_any) sync_g0_g1_bl();
                else { dedup_val[0x1C] = val; if (val != last_g1) { last_g1 = val; cop4(RLC_SET_BITS8, 2, val, 0); } }
            } else if (reg == 0x1D) { /* ENAM0 */
                enam0 = val; dedup_val[0x1D] = val;
                uint8_t on = (uint8_t)(((val & 2) && !(resmp0 & 2)) ? 1 : 0);
                if (on != last_m0) { last_m0 = on; cop4(RLC_SET_BITS8, 3, on, 0); }
            } else { /* 0x1E: ENAM1 */
                enam1 = val; dedup_val[0x1E] = val;
                uint8_t on = (uint8_t)(((val & 2) && !(resmp1 & 2)) ? 1 : 0);
                if (on != last_m1) { last_m1 = on; cop4(RLC_SET_BITS8, 4, on, 0); }
            }
        } else if (reg >= 0x0D && reg <= 0x0F) {
            dedup_val[reg] = val;
            if (reg == 0x0D) { pf0 = val; pf_dirty = 1; }
            else if (reg == 0x0E) { pf1 = val; pf_dirty = 1; }
            else { pf2 = val; pf_dirty = 1; }
        } else {
            apply_tia_write(reg, val);
        }
    }

    if (end_cyc > cur_cyc) {
        uint32_t rem = end_cyc - cur_cyc;
        if (rem > A2600_FRAME_CYC) rem = A2600_FRAME_CYC;
        cur_fcyc += rem;
        while (cur_fcyc >= A2600_FRAME_CYC) cur_fcyc -= A2600_FRAME_CYC;
        advance_beam_cc((int)(rem * 3u));
    }
    prev_beam_cyc = end_cyc;
    prev_fcyc = cur_fcyc;
    flush_copper();
    if (reason != 1u) publish_collisions();

    if (reason == 2u) {
        frame_seq++;
        if (force_next_dirty) {
            page0[0x288] = 0;
            page0[0x289] = 191;
            page0[0x28A] = 192;
            force_next_dirty = 0;
        } else if (frame_dcnt) {
            page0[0x288] = frame_dmin;
            page0[0x289] = frame_dmax;
            page0[0x28A] = (uint8_t)(frame_dmax - frame_dmin + 1);
        } else {
            page0[0x288] = 0;
            page0[0x289] = 0;
            page0[0x28A] = 0;
        }
        page0[0x28B] = frame_seq;
        frame_dmin = 192;
        frame_dmax = 0;
        frame_dcnt = 0;
    }
}

void main(void) {
    while (1) {
        uint32_t op = mbox.op;
        if (op == KIND_INIT) {
            a2600_vm_init();
            mbox.ctl_flags = 0;
            mbox.next_event_cyc = 0;
        } else if (op == KIND_BEAM_FLUSH) {
            handle_beam_flush(mbox.addr, mbox.val);
            mbox.ctl_flags = 0;
            mbox.next_event_cyc = 0;
        }
        __yield();
    }
}
