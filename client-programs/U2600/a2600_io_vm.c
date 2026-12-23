/*
 * U2600 Atari 2600 TIA + Audio VM (vmcc) — 100% client-side on generic coprocessor!
 *
 * Uses ONLY generic coprocessor primitives:
 *   - COPROC_CPU_6502 + COPROC_CPU_CTL_SET_ADDR_MAP (6507 13-bit mirroring)
 *   - COPROC_CMD_CPU_MEM_MAP + COPROC_CMD_CPU_BANK_MAP (2K/4K/F8/F6/F4)
 *   - COPROC_CMD_CPU_BEAM (76 cyc/line, WSYNC HALT_EOL, RIOT timer, TAPE_SWALLOW, VM_FLUSH)
 *   - COPROC_FB_OP_RASTER_LAYERS (generic 1bpp scanline layer compositor + 15-bit overlap)
 *   - Generic APU (2 voices: PULSE + LFSR for TIA AUDC/AUDF/AUDV)
 *
 * Slot 1 layout (SLOT_PAGE0):
 *   offset    0..2047 : tape_buf[2048] (4B CPU_BEAM hdr + up to 511 events)
 *   offset 2048..2815 : page0[768]     (6502 $0000-$02FF: CX/INPT + RIOT RAM + SWCHA/B)
 *   remaining         : mbox, host_io, span_buf, TIA state, NTSC LUT, VM stack
 */
#include "vmcc.h"
typedef unsigned char uint8_t;
typedef signed char int8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;

#define SLOT_PAGE0             1

/* Generic GPU opcode: COPROC_FB_OP_RASTER_LAYERS */
#define FB_OP_RASTER_LAYERS    0x1C
#define RL_OP_CLEAR_OVERLAP    0x01
#define RL_OP_DIFF_DIRTY       0x02
#define RL_LAYER_REFLECT       0x01
#define RL_LAYER_WRAP_X        0x02
#define RL_LAYER_COLLIDE       0x04

/* Generic APU write opcodes */
#define APU_W_TRIGGER          0x01
#define APU_W_PITCH            0x03
#define APU_W_VOL_PAN          0x04
#define APU_W_PARAM            0x05
#define APU_SRC_PULSE          1
#define APU_SRC_LFSR           3
#define APU_GATE_ON            0x01
#define APU_P_DUTY_SHAPE       1
#define APU_P_LFSR_TAP_LO      4
#define APU_P_LFSR_WIDTH       6

/* IO_HOOK_VM mailbox op kinds */
#define KIND_INIT              3
#define KIND_BEAM_FLUSH        4

/* NTSC Atari 2600 timing */
#define A2600_CYC_LINE         76u
#define A2600_LINES            262u
#define A2600_FRAME_CYC        19912u
#define A2600_HBLANK_CC        68
#define A2600_LINE_CC          228
#define A2600_VSTART           40
#define A2600_VIS_H            192

/* MUST be first global at offset 4 of Slot 1 (CPU_BEAM tape_slot = 1, max 64 events = 256 B)! */
uint8_t tape_buf[256];

/* MUST be second global at offset 2048 of Slot 1 (CPU_MEM_MAP page 0)! */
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

/* Batched COPROC_FB_OP_RASTER_LAYERS span buffer (flushed when full or on flush) */
uint8_t  span_buf[2048];
uint16_t span_pos;
uint16_t span_cnt;
uint16_t cx_overlap; /* 15-bit pairwise overlap accumulator written by RASTER_LAYERS */
uint8_t  cmd_buf[24];

/* TIA beam & register state */
uint32_t prev_beam_cyc;
int      tia_y;
int      tia_cc;
uint8_t  vsync_on;
uint8_t  vblank;
uint8_t  colubk;
uint8_t  colupf;
uint8_t  colup0;
uint8_t  colup1;
uint8_t  ctrlpf;
uint8_t  pf0;
uint8_t  pf1;
uint8_t  pf2;
uint32_t pf_lo;
uint8_t  pf_hi;
uint8_t  pf_dirty;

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

static void wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

static uint8_t map_col(uint8_t v) {
    return ntsc_lut[(v >> 1) & 0x7F];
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
    /* Overlap channel IDs: 0=PF, 1=P0, 2=P1, 3=M0, 4=M1, 5=BL
     * Pair bits: (0,1)=0 (0,2)=1 (0,3)=2 (0,4)=3 (0,5)=4
     *            (1,2)=5 (1,3)=6 (1,4)=7 (1,5)=8
     *            (2,3)=9 (2,4)=10 (2,5)=11
     *            (3,4)=12 (3,5)=13 (4,5)=14 */
    uint8_t c0 = (uint8_t)((((o >> 9) & 1) << 7)  | (((o >> 6) & 1) << 6));  /* CXM0P:  M0-P1, M0-P0 */
    uint8_t c1 = (uint8_t)((((o >> 7) & 1) << 7)  | (((o >> 10) & 1) << 6)); /* CXM1P:  M1-P0, M1-P1 */
    uint8_t c2 = (uint8_t)((((o >> 0) & 1) << 7)  | (((o >> 8) & 1) << 6));  /* CXP0FB: P0-PF, P0-BL */
    uint8_t c3 = (uint8_t)((((o >> 1) & 1) << 7)  | (((o >> 11) & 1) << 6)); /* CXP1FB: P1-PF, P1-BL */
    uint8_t c4 = (uint8_t)((((o >> 2) & 1) << 7)  | (((o >> 13) & 1) << 6)); /* CXM0FB: M0-PF, M0-BL */
    uint8_t c5 = (uint8_t)((((o >> 3) & 1) << 7)  | (((o >> 14) & 1) << 6)); /* CXM1FB: M1-PF, M1-BL */
    uint8_t c6 = (uint8_t)((((o >> 4) & 1) << 7));                           /* CXBLPF: BL-PF */
    uint8_t c7 = (uint8_t)((((o >> 5) & 1) << 7)  | (((o >> 12) & 1) << 6)); /* CXPPMM: P0-P1, M0-M1 */
    /* Mirror across $00..$07, $10..$17, $20..$27, $30..$37 */
    uint8_t m;
    for (m = 0; m < 64; m = (uint8_t)(m + 16)) {
        page0[m + 0] = c0; page0[m + 1] = c1; page0[m + 2] = c2; page0[m + 3] = c3;
        page0[m + 4] = c4; page0[m + 5] = c5; page0[m + 6] = c6; page0[m + 7] = c7;
    }
}

static void flush_spans(void) {
    if (span_cnt == 0) return;
    cmd_buf[0] = FB_OP_RASTER_LAYERS;
    cmd_buf[1] = force_next_dirty ? 0 : RL_OP_DIFF_DIRTY;
    cmd_buf[2] = SLOT_PAGE0;
    cmd_buf[3] = SLOT_PAGE0;
    wr16(&cmd_buf[4], (uint16_t)((uint32_t)&span_buf[0]));
    wr16(&cmd_buf[6], span_cnt);
    wr16(&cmd_buf[8], (uint16_t)((uint32_t)&cx_overlap));
    wr16(&cmd_buf[10], 0);
    __fb_draw(cmd_buf, 12);
    span_pos = 0;
    span_cnt = 0;
}

static void rebuild_pf(void) {
    /* Zero-loop 20-bit playfield build via rev4[] nibble-reverse LUT:
     * Left 20 bits: PF0[4..7] -> 0..3, PF1[7..0] -> 4..11, PF2[0..7] -> 12..19 */
    uint32_t p1r = (uint32_t)(((uint32_t)rev4[pf1 & 0x0F] << 4) | (uint32_t)rev4[(pf1 >> 4) & 0x0F]);
    uint32_t half = (uint32_t)(pf0 >> 4) | (p1r << 4) | ((uint32_t)pf2 << 12);
    uint32_t right;
    if (ctrlpf & 1) {
        /* Reflected right half: reverse all 20 bits via 5 nibble lookups */
        right = (uint32_t)rev4[(half >> 16) & 0x0F]
              | ((uint32_t)rev4[(half >> 12) & 0x0F] << 4)
              | ((uint32_t)rev4[(half >> 8) & 0x0F] << 8)
              | ((uint32_t)rev4[(half >> 4) & 0x0F] << 12)
              | ((uint32_t)rev4[half & 0x0F] << 16);
    } else {
        right = half;
    }
    pf_lo = half | (right << 20);
    pf_hi = (uint8_t)((right >> 12) & 0xFFu);
    pf_dirty = 0;
}

static void emit_span_part(uint16_t fb_y, uint8_t x0, uint8_t x1, uint8_t pf_col_override) {
    if (x0 >= x1 || fb_y >= A2600_VIS_H) return;
    if (span_pos > 1920) flush_spans();

    if ((uint8_t)fb_y < frame_dmin) frame_dmin = (uint8_t)fb_y;
    if ((uint8_t)fb_y > frame_dmax) frame_dmax = (uint8_t)fb_y;
    frame_dcnt = 1;

    uint8_t *p = &span_buf[span_pos];
    p[0] = (uint8_t)(fb_y & 0xFF);
    p[1] = (uint8_t)(fb_y >> 8);
    p[2] = x0;
    p[3] = x1;
    p[6] = 0;
    p[7] = 0;

    if (vblank & 2) {
        p[4] = 0;
        p[5] = 0;
        span_pos = (uint16_t)(span_pos + 8);
        span_cnt++;
        return;
    }

    p[4] = colubk;
    uint8_t *lp = p + 8;
    uint8_t lc = 0;
    uint8_t pf_hi_prio = (uint8_t)((ctrlpf & 4) != 0);

    if (pf_dirty) rebuild_pf();
    if (pf_lo != 0u || pf_hi != 0u) {
        lp[0] = pf_col_override;
        lp[1] = pf_hi_prio ? 0x50 : 0x10;
        lp[2] = 0; lp[3] = 40; lp[4] = 4; lp[5] = 0;
        lp[6] = RL_LAYER_REFLECT | RL_LAYER_COLLIDE;
        lp[7] = pf_hi;
        lp[8] = (uint8_t)(pf_lo & 0xFF);
        lp[9] = (uint8_t)((pf_lo >> 8) & 0xFF);
        lp[10] = (uint8_t)((pf_lo >> 16) & 0xFF);
        lp[11] = (uint8_t)((pf_lo >> 24) & 0xFF);
        lp += 12; lc++;
    }

    uint8_t g0 = (vdelp0 & 1) ? grp0_old : grp0_new;
    if (g0) {
        uint8_t m = (uint8_t)(nusiz0 & 7);
        lp[0] = colup0;
        lp[1] = pf_hi_prio ? 0x41 : 0x51;
        lp[2] = pos_p0; lp[3] = 8;
        lp[4] = (uint8_t)((ns_extra[m] << 4) | ns_scale[m]);
        lp[5] = ns_stride[m];
        lp[6] = (uint8_t)(RL_LAYER_WRAP_X | RL_LAYER_COLLIDE | ((refp0 & 8) ? RL_LAYER_REFLECT : 0));
        lp[7] = 0; lp[8] = g0; lp[9] = 0; lp[10] = 0; lp[11] = 0;
        lp += 12; lc++;
    }

    uint8_t g1 = (vdelp1 & 1) ? grp1_old : grp1_new;
    if (g1) {
        uint8_t m = (uint8_t)(nusiz1 & 7);
        lp[0] = colup1;
        lp[1] = pf_hi_prio ? 0x22 : 0x32;
        lp[2] = pos_p1; lp[3] = 8;
        lp[4] = (uint8_t)((ns_extra[m] << 4) | ns_scale[m]);
        lp[5] = ns_stride[m];
        lp[6] = (uint8_t)(RL_LAYER_WRAP_X | RL_LAYER_COLLIDE | ((refp1 & 8) ? RL_LAYER_REFLECT : 0));
        lp[7] = 0; lp[8] = g1; lp[9] = 0; lp[10] = 0; lp[11] = 0;
        lp += 12; lc++;
    }

    if ((enam0 & 2) && !(resmp0 & 2)) {
        uint8_t m = (uint8_t)(nusiz0 & 7);
        lp[0] = colup0;
        lp[1] = pf_hi_prio ? 0x33 : 0x43;
        lp[2] = pos_m0; lp[3] = 1;
        lp[4] = (uint8_t)((ns_extra[m] << 4) | (1u << ((nusiz0 >> 4) & 3)));
        lp[5] = ns_stride[m];
        lp[6] = RL_LAYER_WRAP_X | RL_LAYER_COLLIDE;
        lp[7] = 0; lp[8] = 1; lp[9] = 0; lp[10] = 0; lp[11] = 0;
        lp += 12; lc++;
    }

    if ((enam1 & 2) && !(resmp1 & 2)) {
        uint8_t m = (uint8_t)(nusiz1 & 7);
        lp[0] = colup1;
        lp[1] = pf_hi_prio ? 0x14 : 0x24;
        lp[2] = pos_m1; lp[3] = 1;
        lp[4] = (uint8_t)((ns_extra[m] << 4) | (1u << ((nusiz1 >> 4) & 3)));
        lp[5] = ns_stride[m];
        lp[6] = RL_LAYER_WRAP_X | RL_LAYER_COLLIDE;
        lp[7] = 0; lp[8] = 1; lp[9] = 0; lp[10] = 0; lp[11] = 0;
        lp += 12; lc++;
    }

    uint8_t eb = (vdelbl & 1) ? enabl_old : enabl_new;
    if (eb) {
        lp[0] = colupf;
        lp[1] = pf_hi_prio ? 0x55 : 0x15;
        lp[2] = pos_bl; lp[3] = 1;
        lp[4] = (uint8_t)(1u << ((ctrlpf >> 4) & 3));
        lp[5] = 0;
        lp[6] = RL_LAYER_WRAP_X | RL_LAYER_COLLIDE;
        lp[7] = 0; lp[8] = 1; lp[9] = 0; lp[10] = 0; lp[11] = 0;
        lp += 12; lc++;
    }

    p[5] = lc;
    span_pos = (uint16_t)(span_pos + 8 + (uint16_t)lc * 12u);
    span_cnt++;
}

static void emit_span(uint16_t fb_y, uint8_t x0, uint8_t x1) {
    if (pf_dirty) rebuild_pf();
    if ((ctrlpf & 2) && !(ctrlpf & 4) && !(vblank & 2) && (pf_lo != 0u || pf_hi != 0u)) {
        if (x0 < 80) {
            uint8_t mid = (x1 < 80) ? x1 : 80;
            emit_span_part(fb_y, x0, mid, colup0);
        }
        if (x1 > 80) {
            uint8_t mid = (x0 > 80) ? x0 : 80;
            emit_span_part(fb_y, mid, x1, colup1);
        }
    } else {
        emit_span_part(fb_y, x0, x1, colupf);
    }
}

static void advance_beam_cc(int delta_cc) {
    while (delta_cc > 0) {
        int rem = A2600_LINE_CC - tia_cc;
        int step = (delta_cc < rem) ? delta_cc : rem;
        int c0 = tia_cc;
        int c1 = tia_cc + step;
        if (c1 > A2600_HBLANK_CC && tia_y >= A2600_VSTART && tia_y < A2600_VSTART + A2600_VIS_H) {
            int vx0 = (c0 < A2600_HBLANK_CC) ? 0 : (c0 - A2600_HBLANK_CC);
            int vx1 = c1 - A2600_HBLANK_CC;
            if (vx1 > 160) vx1 = 160;
            if (vx0 < vx1) {
                emit_span((uint16_t)(tia_y - A2600_VSTART), (uint8_t)vx0, (uint8_t)vx1);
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
    /* Beam event dot is instruction start; +9 cc = write cycle, +5/+4 cc = TIA strobe delay */
    int cc = tia_cc + 9;
    if (cc >= A2600_LINE_CC) cc -= A2600_LINE_CC;
    if (cc < A2600_HBLANK_CC) return is_player ? 3 : 2;
    int x = (cc - A2600_HBLANK_CC) + (is_player ? 5 : 4);
    while (x >= 160) x -= 160;
    return (uint8_t)x;
}

static uint8_t apply_hm(uint8_t pos, uint8_t hm) {
    int d = (int)((int8_t)hm >> 4);
    int np = (int)pos - d;
    while (np < 0) np += 160;
    while (np >= 160) np -= 160;
    return (uint8_t)np;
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
        pinc = (div <= 2u) ? 0xFFFFFFFFu : (0xFFC6B800u / (div >> 1));
    } else if (c == 8) {
        want_src = APU_SRC_LFSR;
        lfsr_w = 9; lfsr_tap = 0x11;
        pinc = (div <= 2u) ? 0xFFFFFFFFu : (0xFFC6B800u / (div >> 1));
    } else if (c != 0 && c != 11) {
        want_src = APU_SRC_LFSR;
        lfsr_w = 5; lfsr_tap = 0x05;
        if (c == 15) div = div * 3u;
        pinc = (div <= 2u) ? 0xFFFFFFFFu : (0xFFC6B800u / (div >> 1));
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
    switch (reg) {
        case 0x00: /* VSYNC */
            if ((val & 2) && !vsync_on) { vsync_on = 1; tia_y = 0; }
            else if (!(val & 2) && vsync_on) { vsync_on = 0; tia_y = 3; }
            break;
        case 0x01: vblank = val; break;
        case 0x04: nusiz0 = val; break;
        case 0x05: nusiz1 = val; break;
        case 0x06: colup0 = map_col(val); break;
        case 0x07: colup1 = map_col(val); break;
        case 0x08: colupf = map_col(val); break;
        case 0x09: colubk = map_col(val); break;
        case 0x0A: ctrlpf = val; pf_dirty = 1; break;
        case 0x0B: refp0 = val; break;
        case 0x0C: refp1 = val; break;
        case 0x0D: pf0 = val; pf_dirty = 1; break;
        case 0x0E: pf1 = val; pf_dirty = 1; break;
        case 0x0F: pf2 = val; pf_dirty = 1; break;
        case 0x10: pos_p0 = strobe_pos(1); break;
        case 0x11: pos_p1 = strobe_pos(1); break;
        case 0x12: pos_m0 = strobe_pos(0); break;
        case 0x13: pos_m1 = strobe_pos(0); break;
        case 0x14: pos_bl = strobe_pos(0); break;
        case 0x15: audc[0] = val; tia_sync_audio_ch(0); break;
        case 0x16: audc[1] = val; tia_sync_audio_ch(1); break;
        case 0x17: audf[0] = val; tia_sync_audio_ch(0); break;
        case 0x18: audf[1] = val; tia_sync_audio_ch(1); break;
        case 0x19: audv[0] = val; tia_sync_audio_ch(0); break;
        case 0x1A: audv[1] = val; tia_sync_audio_ch(1); break;
        case 0x1B: grp0_new = val; grp1_old = grp1_new; break;
        case 0x1C: grp1_new = val; grp0_old = grp0_new; enabl_old = enabl_new; break;
        case 0x1D: enam0 = val; break;
        case 0x1E: enam1 = val; break;
        case 0x1F: enabl_new = (uint8_t)((val >> 1) & 1); break;
        case 0x20: hmp0 = val; break;
        case 0x21: hmp1 = val; break;
        case 0x22: hmm0 = val; break;
        case 0x23: hmm1 = val; break;
        case 0x24: hmbl = val; break;
        case 0x25: vdelp0 = val; break;
        case 0x26: vdelp1 = val; break;
        case 0x27: vdelbl = val; break;
        case 0x28: resmp0 = val; if (val & 2) pos_m0 = (uint8_t)((pos_p0 + 4) % 160); break;
        case 0x29: resmp1 = val; if (val & 2) pos_m1 = (uint8_t)((pos_p1 + 4) % 160); break;
        case 0x2A: /* HMOVE */
            pos_p0 = apply_hm(pos_p0, hmp0);
            pos_p1 = apply_hm(pos_p1, hmp1);
            pos_m0 = apply_hm(pos_m0, hmm0);
            pos_m1 = apply_hm(pos_m1, hmm1);
            pos_bl = apply_hm(pos_bl, hmbl);
            break;
        case 0x2B: hmp0 = 0; hmp1 = 0; hmm0 = 0; hmm1 = 0; hmbl = 0; break;
        case 0x2C: /* CXCLR */
            flush_spans();
            cx_overlap = 0;
            publish_collisions();
            break;
        default: break;
    }
}

static void a2600_vm_init(void) {
    int i;
    for (i = 0; i < 768; i++) page0[i] = 0;
    /* Populate 4-bit reverse & NUSIZ LUTs once on cold init */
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
    prev_beam_cyc = 0;
    tia_y = 0; tia_cc = 0;
    vsync_on = 0; vblank = 2;
    colubk = 0; colupf = 0; colup0 = 0; colup1 = 0;
    ctrlpf = 0; pf0 = 0; pf1 = 0; pf2 = 0;
    pf_lo = 0; pf_hi = 0; pf_dirty = 0;
    nusiz0 = 0; nusiz1 = 0; refp0 = 0; refp1 = 0;
    vdelp0 = 0; vdelp1 = 0; vdelbl = 0;
    grp0_new = 0; grp0_old = 0; grp1_new = 0; grp1_old = 0;
    enam0 = 0; enam1 = 0; enabl_new = 0; enabl_old = 0;
    resmp0 = 0; resmp1 = 0;
    pos_p0 = 0; pos_p1 = 0; pos_m0 = 0; pos_m1 = 0; pos_bl = 0;
    hmp0 = 0; hmp1 = 0; hmm0 = 0; hmm1 = 0; hmbl = 0;
    audc[0] = 0; audc[1] = 0; audf[0] = 0; audf[1] = 0; audv[0] = 0; audv[1] = 0;
    apu_src[0] = 0; apu_src[1] = 0;
    span_pos = 0; span_cnt = 0; cx_overlap = 0;
    frame_dmin = 192; frame_dmax = 0; frame_dcnt = 0; frame_seq = 0;
    force_next_dirty = 1;
    host_io[0] = 0xFF; host_io[1] = 0x0B; host_io[2] = 0x80; host_io[3] = 0x80; host_io[4] = 1;
    sync_inputs_to_page0();
    tia_sync_audio_ch(0);
    tia_sync_audio_ch(1);
    page0[0x288] = 0; page0[0x289] = 191; page0[0x28A] = 192; page0[0x28B] = 0;
}

static void handle_beam_flush(uint32_t end_cyc, uint32_t reason) {
    sync_inputs_to_page0();
    /* vmcc places first global (tape_buf) at offset 4, right after CPU_BEAM's 4B header! */
    uint16_t cnt = rd16(tape_buf - 4);
    if (cnt > 64) cnt = 64;

    uint32_t cur_fcyc = prev_beam_cyc % A2600_FRAME_CYC;
    uint32_t cur_cyc = prev_beam_cyc;
    uint16_t i;
    for (i = 0; i < cnt; i++) {
        uint8_t *ep = &tape_buf[i * 4];
        uint16_t ld = rd16(ep);
        uint8_t reg = ep[2];
        uint8_t val = ep[3];
        uint32_t ev_line = (uint32_t)(ld >> 7);
        uint32_t ev_dot  = (uint32_t)(ld & 0x7Fu);
        uint32_t ev_fcyc = ev_line * A2600_CYC_LINE + ev_dot;
        int dcyc = (int)(ev_fcyc - cur_fcyc);
        if (dcyc < 0) dcyc += (int)A2600_FRAME_CYC;
        if (dcyc > 0) {
            advance_beam_cc(dcyc * 3);
            cur_cyc += (uint32_t)dcyc;
            cur_fcyc = ev_fcyc;
        }
        apply_tia_write(reg, val);
    }

    if (end_cyc > cur_cyc) {
        uint32_t rem = end_cyc - cur_cyc;
        if (rem > A2600_FRAME_CYC) rem = A2600_FRAME_CYC;
        advance_beam_cc((int)(rem * 3u));
        cur_cyc = end_cyc;
    }
    prev_beam_cyc = end_cyc;
    flush_spans();
    if (reason != 1u) publish_collisions();

    if (reason == 2u) {
        /* End-of-step: publish dirty row range telemetry to page0[0x288..0x28B] */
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
