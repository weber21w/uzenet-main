/*
 * UGB — Game Boy (DMG-01) PPU + 4-Channel DMG APU + Timer + Joypad + Link Cable VM
 *
 * Runs 100% on generic UzeNet Coprocessor primitives (ZERO Game Boy firmware hardcoding!):
 *   - COPROC_CPU_Z80 with COPROC_CPU_CFG_SM83 @ 4.194304 MHz (70,224 T-states/frame @ 59.73 Hz)
 *   - COPROC_MAP_FLASH_RO + COPROC_CMD_CPU_BANK_MAP (32 KiB..512 KiB ROMs, MBC1/MBC3/MBC5)
 *   - COPROC_CMD_FB_TILE_BLIT native 2bpp BG + Window + 40 OAM sprites (160x144 pixel-exact 1:1!)
 *   - COPROC_IO_HOOK_VM on $FF00-$FF7F (HRAM $FF80-$FFFE & IE $FFFF run at native zero-overhead speed!)
 *   - Full 4-channel DMG APU (Pulse 1 + Sweep, Pulse 2, Wave/Tri, 15/7-bit LFSR Noise) -> generic APU
 *   - Authentic Game Boy Link Cable ($FF01 SB / $FF02 SC) bridged over UzeNet emunet lockstep!
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Generic APU opcodes */
#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_SRC_PULSE   1
#define APU_SRC_TRISAW  2
#define APU_SRC_LFSR    3
#define APU_GATE_ON     0x01
#define APU_P_DUTY      1
#define APU_P_LFSR_LO   4
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Authentic DMG-01 timing: 4,194,304 Hz / 70,224 = 59.7275 Hz */
#define GB_LINE_CYC     456u
#define GB_VBLANK_CYC   65664u  /* 144 * 456 */
#define GB_FRAME_CYC    70224u  /* 154 * 456 */
#define GB_IRQ_PULSE_CYC 16u    /* 13 (IRQ entry) < 16 < 29 (entry + RETI) */

/* =========================================================================
 * FIXED-OFFSET ARENA MEMORY LAYOUT (SLOT_VM_DATA, starts at offset 4)
 * ========================================================================= */
uint8_t gb_vram[8192];  /* +0x0004: $8000-$9FFF VRAM (8 KiB) */
uint8_t gb_wram[8192];  /* +0x2004: $C000-$DFFF WRAM (8 KiB) */
uint8_t gb_hi[4096];    /* +0x4004: $F000-$FFFF (OAM +0x4E04, HRAM +0x4F84, IE +0x5003) */

typedef struct {
    uint32_t addr;
    uint32_t val;
    uint32_t op;
    uint32_t total_cycles;
    uint32_t ctl_flags;
    uint32_t next_event_cyc;
} io_mbox_t;

io_mbox_t mbox;         /* +0x5004: 24-byte COPROC_IO_HOOK_VM mailbox */

/* Host-written inputs (16 bytes, uploaded by AVR once per frame):
 *   [0] joy_active_low: b0=Rt b1=Lt b2=Up b3=Dn b4=A b5=B b6=Sel b7=Start (0=pressed)
 *   [1] link_rx_byte:   byte received from peer Game Boy over UzeNet Link Cable
 *   [2] link_ctrl:      b0=net2p_active, b1=rx_complete_toggle
 *   [3..15] reserved */
uint8_t host_io[16];    /* +0x501C */

/* Host-readable snapshot returned inside CPU_STEP out_bytes (56 bytes):
 *   [0]     trap_code: b7=frame_ready, b6..0=irq_vec (0x40/0x48/0x50/0x58/0x60 or 0)
 *   [1..8]  top-of-frame LCDC, SCY, SCX, WY, WX, BGP, OBP0, OBP1
 *   [9]     frame_seq
 *   [10]    sb_tx (current $FF01 value)
 *   [11]    sc_reg (current $FF02 value: b7=armed, b0=master)
 *   [12]    split_count (0..4)
 *   [13]    apu_active_mask (bits 0..3)
 *   [14]    if_reg
 *   [15]    ie_reg
 *   [16..55] 4 mid-frame raster split entries x 10B: {ly,lcdc,scy,scx,wy,wx,bgp,obp0,obp1,0} */
uint8_t gb_snap[56];    /* +0x502C */
uint8_t gb_oam_b1[160]; /* +0x5064: Band-1 (y-72) shifted OAM copy for 2-band 160x72 FB_TILE_BLIT! */

/* =========================================================================
 * HARDWARE REGISTERS & INTERNAL STATE
 * ========================================================================= */
static uint8_t  io_raw[128];     /* Raw shadow for $FF00-$FF7F */
static uint8_t  p1_sel;          /* $FF00 bits 4..5 */
static uint8_t  prev_joy;        /* Last sampled joy_active_low for Joypad IRQ */

static uint8_t  sb_reg;          /* $FF01 Serial transfer data (RX readback) */
static uint8_t  sb_tx;           /* Outgoing TX byte written to $FF01 */
static uint8_t  sc_reg;          /* $FF02 Serial transfer control */
static uint8_t  prev_link_tog;   /* Last observed host_io[2] bit 1 */
static uint32_t serial_end_cyc;  /* Solo-mode internal clock completion timestamp */
static uint8_t  serial_solo_act;

static uint32_t div_base_cyc;    /* Cycle timestamp where DIV == 0 */
static uint8_t  tima_reg;        /* $FF05 */
static uint8_t  tma_reg;         /* $FF06 */
static uint8_t  tac_reg;         /* $FF07 */
static uint32_t tima_base_cyc;   /* Cycle timestamp of last TIMA tick */

static uint8_t  if_reg;          /* $FF0F Interrupt flags (bits 0..4) */
static uint8_t  irq_pulse_bit;   /* Bit currently pulsed on io_irq_level */
static uint32_t irq_pulse_end;   /* Cycle timestamp to release io_irq_level */

static uint8_t  lcdc;            /* $FF40 */
static uint8_t  stat_en;         /* $FF41 bits 3..6 */
static uint8_t  scy;             /* $FF42 */
static uint8_t  scx;             /* $FF43 */
static uint8_t  lyc;             /* $FF45 */
static uint8_t  bgp;             /* $FF47 */
static uint8_t  obp0;            /* $FF48 */
static uint8_t  obp1;            /* $FF49 */
static uint8_t  wy;              /* $FF4A */
static uint8_t  wx;              /* $FF4B */

static uint32_t frame_start_cyc;
static uint8_t  vblank_fired;
static uint8_t  lyc_fired;
static uint8_t  frame_seq;

/* Top-of-frame captured PPU state (captured at LY=0 or start of frame) */
static uint8_t  top_valid;
static uint8_t  top_regs[8];     /* lcdc, scy, scx, wy, wx, bgp, obp0, obp1 */
static uint8_t  split_count;
static uint8_t  splits[40];      /* 4 x 10B */

/* =========================================================================
 * 4-CHANNEL DMG APU STATE
 * ========================================================================= */
static uint8_t  apu_init_mask;
static uint8_t  nr50, nr51, nr52;
static uint8_t  ch_on[4];
static uint8_t  ch_vol[4];
static uint8_t  ch_env_dir[4];
static uint8_t  ch_env_per[4];
static uint8_t  ch_env_cnt[4];
static uint16_t ch_len[4];
static uint8_t  ch_len_en[4];
static uint16_t ch_freq[4];      /* 11-bit raw frequency for CH0..CH2 */
static uint8_t  ch_duty[2];      /* 0..3 for CH0..CH1 */
static uint8_t  ch1_sw_per;
static uint8_t  ch1_sw_dir;
static uint8_t  ch1_sw_sh;
static uint8_t  ch1_sw_cnt;
static uint8_t  ch3_dac;
static uint8_t  ch3_vol_code;
static uint8_t  ch4_poly;        /* NR43 */
static uint8_t  apu_fs_tick;     /* 60 Hz frame-seq divider */
static uint8_t  cmd_buf[20];

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint8_t gb_duty_to_u8(uint8_t d) {
    if (d == 0u) return 32u;     /* 12.5% */
    if (d == 1u) return 64u;     /* 25% */
    if (d == 2u) return 128u;    /* 50% */
    return 192u;                 /* 75% */
}

static void apu_sync_voice(uint8_t ch) {
    if (!(nr52 & 0x80u) || !ch_on[ch]) {
        if (apu_init_mask & (uint8_t)(1u << ch)) {
            cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
            cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
        }
        return;
    }
    uint32_t pinc = 0u;
    uint8_t v8 = 0u;
    uint8_t src = APU_SRC_PULSE;
    uint8_t shape = 128u;

    if (ch < 2u) {
        uint32_t denom = 2048u - (uint32_t)(ch_freq[ch] & 0x7FFu);
        if (denom == 0u) denom = 1u;
        uint32_t hz = 131072u / denom;
        if (hz < 30u) hz = 30u;
        if (hz > 7500u) hz = 7500u;
        pinc = hz * 272974u;
        v8 = (uint8_t)(ch_vol[ch] * 10u);
        src = APU_SRC_PULSE;
        shape = gb_duty_to_u8(ch_duty[ch]);
    } else if (ch == 2u) {
        if (!ch3_dac || ch3_vol_code == 0u) {
            v8 = 0u;
        } else {
            uint32_t denom = 2048u - (uint32_t)(ch_freq[2] & 0x7FFu);
            if (denom == 0u) denom = 1u;
            uint32_t hz = 65536u / denom;
            if (hz < 30u) hz = 30u;
            if (hz > 7500u) hz = 7500u;
            pinc = hz * 272974u;
            v8 = (ch3_vol_code == 1u) ? 130u : (ch3_vol_code == 2u) ? 65u : 32u;
        }
        src = APU_SRC_TRISAW;
        shape = 0x80u; /* Clean triangle wave */
    } else {
        uint8_t s = (ch4_poly >> 4) & 0x0Fu;
        uint8_t r = ch4_poly & 0x07u;
        uint32_t div = (r == 0u) ? 8u : ((uint32_t)r * 16u);
        if (s > 13u) s = 13u;
        uint32_t hz = (s < 10u) ? (4194304u / (div << s)) : (4194304u / (div << 10));
        if (hz < 120u) hz = 120u;
        if (hz > 7800u) hz = 7800u;
        pinc = hz * 272974u;
        v8 = (uint8_t)(ch_vol[3] * 10u);
        src = APU_SRC_LFSR;
        shape = 128u;
    }

    if (v8 == 0u) {
        if (apu_init_mask & (uint8_t)(1u << ch)) {
            cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
            cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
        }
        return;
    }

    if ((apu_init_mask & (uint8_t)(1u << ch)) == 0u) {
        apu_init_mask |= (uint8_t)(1u << ch);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = ch;
        cmd_buf[2] = src; cmd_buf[3] = shape;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        if (ch == 3u) {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u;
            cmd_buf[2] = APU_P_LFSR_W; cmd_buf[3] = (ch4_poly & 0x08u) ? 7u : 15u;
            __apu_write(cmd_buf, 4);
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u;
            cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x03u;
            __apu_write(cmd_buf, 4);
        }
    }
    if (ch < 2u) {
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = ch;
        cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = shape;
        __apu_write(cmd_buf, 4);
    } else if (ch == 3u) {
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u;
        cmd_buf[2] = APU_P_LFSR_W; cmd_buf[3] = (ch4_poly & 0x08u) ? 7u : 15u;
        __apu_write(cmd_buf, 4);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = ch; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = ch;
    cmd_buf[10] = v8; cmd_buf[11] = 0u;
    __apu_write(cmd_buf, 12);
}

static void apu_step_frame_60hz(void) {
    if (!(nr52 & 0x80u)) return;
    apu_fs_tick++;
    /* Length counter: ~256 Hz -> 4 ticks per 60 Hz frame */
    uint8_t c;
    for (c = 0u; c < 4u; c++) {
        if (ch_on[c] && ch_len_en[c]) {
            if (ch_len[c] <= 4u) {
                ch_len[c] = 0u;
                ch_on[c] = 0u;
                apu_sync_voice(c);
            } else {
                ch_len[c] -= 4u;
            }
        }
    }
    /* CH1 Sweep: 128 Hz -> ~2 ticks per 60 Hz frame */
    if (ch_on[0] && ch1_sw_per != 0u && ch1_sw_sh != 0u) {
        uint8_t st;
        for (st = 0u; st < 2u; st++) {
            if (ch1_sw_cnt > 1u) {
                ch1_sw_cnt--;
            } else {
                ch1_sw_cnt = ch1_sw_per;
                uint16_t df = ch_freq[0] >> ch1_sw_sh;
                if (ch1_sw_dir) {
                    if (ch_freq[0] >= df) ch_freq[0] -= df;
                } else {
                    uint16_t nf = ch_freq[0] + df;
                    if (nf > 2047u) { ch_on[0] = 0u; break; }
                    ch_freq[0] = nf;
                }
            }
        }
        apu_sync_voice(0u);
    }
    /* Volume Envelopes: 64 Hz -> 1 tick per 60 Hz frame */
    for (c = 0u; c < 4u; c++) {
        if (c == 2u || !ch_on[c] || ch_env_per[c] == 0u) continue;
        if (ch_env_cnt[c] > 1u) {
            ch_env_cnt[c]--;
        } else {
            ch_env_cnt[c] = ch_env_per[c];
            if (ch_env_dir[c]) {
                if (ch_vol[c] < 15u) ch_vol[c]++;
            } else {
                if (ch_vol[c] > 0u) ch_vol[c]--;
            }
            apu_sync_voice(c);
        }
    }
}

static void apu_write_pulse(uint8_t ch, uint8_t off, uint8_t v) {
    uint8_t nr2 = (ch == 0u) ? io_raw[0x12] : io_raw[0x17];
    if (off == 1u) {
        ch_duty[ch] = (v >> 6) & 3u;
        ch_len[ch] = 64u - (uint16_t)(v & 0x3Fu);
        if (ch_on[ch]) apu_sync_voice(ch);
    } else if (off == 2u) {
        ch_vol[ch] = (v >> 4) & 0x0Fu;
        ch_env_dir[ch] = (v >> 3) & 1u;
        ch_env_per[ch] = v & 7u;
        if ((v & 0xF8u) == 0u) ch_on[ch] = 0u;
        apu_sync_voice(ch);
    } else if (off == 3u) {
        ch_freq[ch] = (ch_freq[ch] & 0x700u) | (uint16_t)v;
        if (ch_on[ch]) apu_sync_voice(ch);
    } else if (off == 4u) {
        ch_freq[ch] = (ch_freq[ch] & 0x0FFu) | ((uint16_t)(v & 7u) << 8);
        ch_len_en[ch] = (v >> 6) & 1u;
        if (v & 0x80u) {
            if (nr2 & 0xF8u) ch_on[ch] = 1u;
            if (ch_len[ch] == 0u) ch_len[ch] = 64u;
            ch_vol[ch] = (nr2 >> 4) & 0x0Fu;
            ch_env_cnt[ch] = ch_env_per[ch];
            if (ch == 0u) ch1_sw_cnt = ch1_sw_per;
        }
        apu_sync_voice(ch);
    }
}

static void apu_write_reg(uint8_t reg, uint8_t v) {
    io_raw[reg] = v;
    if (reg == 0x26u) {
        nr52 = (v & 0x80u);
        if (!(nr52 & 0x80u)) {
            uint8_t c;
            for (c = 0u; c < 4u; c++) { ch_on[c] = 0u; apu_sync_voice(c); }
        }
        return;
    }
    if (!(nr52 & 0x80u) && reg < 0x30u) return;

    if (reg == 0x10u) {
        ch1_sw_per = (v >> 4) & 7u;
        ch1_sw_dir = (v >> 3) & 1u;
        ch1_sw_sh  = v & 7u;
    } else if (reg >= 0x11u && reg <= 0x14u) {
        apu_write_pulse(0u, (uint8_t)(reg - 0x10u), v);
    } else if (reg >= 0x16u && reg <= 0x19u) {
        apu_write_pulse(1u, (uint8_t)(reg - 0x15u), v);
    } else if (reg == 0x1Au) {
        ch3_dac = (v & 0x80u) ? 1u : 0u;
        if (!ch3_dac) ch_on[2] = 0u;
        apu_sync_voice(2u);
    } else if (reg == 0x1Bu) {
        ch_len[2] = 256u - (uint16_t)v;
    } else if (reg == 0x1Cu) {
        ch3_vol_code = (v >> 5) & 3u;
        if (ch_on[2]) apu_sync_voice(2u);
    } else if (reg == 0x1Du) {
        ch_freq[2] = (ch_freq[2] & 0x700u) | (uint16_t)v;
        if (ch_on[2]) apu_sync_voice(2u);
    } else if (reg == 0x1Eu) {
        ch_freq[2] = (ch_freq[2] & 0x0FFu) | ((uint16_t)(v & 7u) << 8);
        ch_len_en[2] = (v >> 6) & 1u;
        if (v & 0x80u) {
            if (ch3_dac) ch_on[2] = 1u;
            if (ch_len[2] == 0u) ch_len[2] = 256u;
        }
        apu_sync_voice(2u);
    } else if (reg == 0x20u) {
        ch_len[3] = 64u - (uint16_t)(v & 0x3Fu);
    } else if (reg == 0x21u) {
        ch_vol[3] = (v >> 4) & 0x0Fu;
        ch_env_dir[3] = (v >> 3) & 1u;
        ch_env_per[3] = v & 7u;
        if ((v & 0xF8u) == 0u) ch_on[3] = 0u;
        apu_sync_voice(3u);
    } else if (reg == 0x22u) {
        ch4_poly = v;
        if (ch_on[3]) apu_sync_voice(3u);
    } else if (reg == 0x23u) {
        ch_len_en[3] = (v >> 6) & 1u;
        if (v & 0x80u) {
            if (io_raw[0x21] & 0xF8u) ch_on[3] = 1u;
            if (ch_len[3] == 0u) ch_len[3] = 64u;
            ch_vol[3] = (io_raw[0x21] >> 4) & 0x0Fu;
            ch_env_cnt[3] = ch_env_per[3];
        }
        apu_sync_voice(3u);
    } else if (reg == 0x24u) {
        nr50 = v;
    } else if (reg == 0x25u) {
        nr51 = v;
    }
}

/* =========================================================================
 * TIMER, PPU TIMING, SNAPSHOT & INTERRUPT SCHEDULER
 * ========================================================================= */
static uint8_t tac_shift(void) {
    uint8_t m = tac_reg & 3u;
    if (m == 0u) return 10u; /* 4096 Hz = 1024 T */
    if (m == 1u) return 4u;  /* 262144 Hz = 16 T */
    if (m == 2u) return 6u;  /* 65536 Hz = 64 T */
    return 8u;               /* 16384 Hz = 256 T */
}

static void tima_sync(uint32_t now) {
    if (!(tac_reg & 0x04u)) {
        tima_base_cyc = now;
        return;
    }
    uint8_t sh = tac_shift();
    uint32_t elapsed = now - tima_base_cyc;
    uint32_t ticks = elapsed >> sh;
    if (ticks == 0u) return;
    tima_base_cyc += (ticks << sh);
    uint32_t sum = (uint32_t)tima_reg + ticks;
    if (sum >= 256u) {
        uint32_t period = 256u - (uint32_t)tma_reg;
        if (period == 0u) period = 1u;
        tima_reg = (uint8_t)(tma_reg + ((sum - 256u) % period));
        if_reg |= 0x04u;
    } else {
        tima_reg = (uint8_t)sum;
    }
}

static uint32_t ppu_advance_frame(uint32_t now) {
    uint32_t rel = now - frame_start_cyc;
    if (rel >= GB_FRAME_CYC) {
        uint32_t nf = rel / GB_FRAME_CYC;
        frame_start_cyc += nf * GB_FRAME_CYC;
        rel -= nf * GB_FRAME_CYC;
        vblank_fired = 0u;
        lyc_fired = 0u;
        top_valid = 0u;
        split_count = 0u;
    }
    return rel;
}

static void capture_top_regs(void) {
    top_regs[0] = lcdc;
    top_regs[1] = scy;
    top_regs[2] = scx;
    top_regs[3] = wy;
    top_regs[4] = wx;
    top_regs[5] = bgp;
    top_regs[6] = obp0;
    top_regs[7] = obp1;
    top_valid = 1u;
}

static void record_split(uint8_t ly) {
    if (!top_valid) capture_top_regs();
    /* Coalesce if same scanline */
    if (split_count > 0u) {
        uint8_t *prev = &splits[(uint16_t)(split_count - 1u) * 10u];
        if (prev[0] == ly) {
            prev[1] = lcdc; prev[2] = scy; prev[3] = scx; prev[4] = wy;
            prev[5] = wx;   prev[6] = bgp; prev[7] = obp0; prev[8] = obp1;
            return;
        }
    }
    if (split_count >= 4u) return;
    uint8_t *dst = &splits[(uint16_t)split_count * 10u];
    dst[0] = ly;   dst[1] = lcdc; dst[2] = scy; dst[3] = scx; dst[4] = wy;
    dst[5] = wx;   dst[6] = bgp;  dst[7] = obp0; dst[8] = obp1; dst[9] = 0u;
    split_count++;
}

static void fill_snapshot(uint8_t trap_code) {
    if (!top_valid) capture_top_regs();
    gb_snap[0] = trap_code;
    uint8_t i;
    for (i = 0u; i < 8u; i++) gb_snap[1u + i] = top_regs[i];
    gb_snap[9]  = frame_seq;
    gb_snap[10] = sb_tx;
    gb_snap[11] = sc_reg;
    gb_snap[12] = split_count;
    gb_snap[13] = (uint8_t)((ch_on[0] ? 1u : 0u) | (ch_on[1] ? 2u : 0u) |
                            (ch_on[2] ? 4u : 0u) | (ch_on[3] ? 8u : 0u));
    gb_snap[14] = if_reg;
    gb_snap[15] = gb_hi[0xFFFu];
    uint16_t sb = (uint16_t)split_count * 10u;
    for (i = 0u; i < (uint8_t)sb; i++) gb_snap[16u + i] = splits[i];

    /* Build Band-1 (y - 72) shifted OAM table for seamless 160x72 2-band FB_TILE_BLIT */
    for (i = 0u; i < 40u; i++) {
        uint16_t oi = (uint16_t)i * 4u;
        uint8_t sy = gb_hi[0xE00u + oi];
        gb_oam_b1[oi]      = (sy > 72u) ? (uint8_t)(sy - 72u) : 0u;
        gb_oam_b1[oi + 1u] = gb_hi[0xE01u + oi];
        gb_oam_b1[oi + 2u] = gb_hi[0xE02u + oi];
        gb_oam_b1[oi + 3u] = gb_hi[0xE03u + oi];
    }
}

static void check_host_events(void) {
    /* Joypad edge -> Joypad IRQ ($0060) */
    uint8_t cur_joy = host_io[0];
    if ((prev_joy & (uint8_t)(~cur_joy)) != 0u) {
        if_reg |= 0x10u;
    }
    prev_joy = cur_joy;

    /* 2P UzeNet Link Cable byte arrival */
    uint8_t lctl = host_io[2];
    if ((lctl & 1u) && ((lctl & 2u) != prev_link_tog)) {
        prev_link_tog = (lctl & 2u);
        if (sc_reg & 0x80u) {
            sb_reg = host_io[1];
            sc_reg &= 0x7Fu;
            if_reg |= 0x08u;
        }
    }
}

static uint8_t highest_irq_vec(uint8_t *out_bit) {
    uint8_t pend = (uint8_t)(if_reg & gb_hi[0xFFFu] & 0x1Fu);
    if (!pend) { *out_bit = 0u; return 0u; }
    if (pend & 0x01u) { *out_bit = 0x01u; return 0x40u; }
    if (pend & 0x02u) { *out_bit = 0x02u; return 0x48u; }
    if (pend & 0x04u) { *out_bit = 0x04u; return 0x50u; }
    if (pend & 0x08u) { *out_bit = 0x08u; return 0x58u; }
    *out_bit = 0x10u;
    return 0x60u;
}

static void schedule_next_event(uint32_t now) {
    if (irq_pulse_bit) {
        mbox.next_event_cyc = irq_pulse_end;
        return;
    }
    uint32_t rel = ppu_advance_frame(now);
    uint32_t next_ev = (rel < GB_VBLANK_CYC)
                     ? (frame_start_cyc + GB_VBLANK_CYC)
                     : (frame_start_cyc + GB_FRAME_CYC);

    /* If another IE&IF interrupt is queued behind a just-finished ISR, re-check after ~1500 T (post-RETI) */
    if ((if_reg & gb_hi[0xFFFu] & 0x1Fu) != 0u) {
        uint32_t retry_c = now + 1500u;
        if ((int32_t)(retry_c - next_ev) < 0) next_ev = retry_c;
    }

    /* LYC=LY STAT interrupt wakeup */
    if ((lcdc & 0x80u) && (stat_en & 0x40u) && !lyc_fired && lyc < 154u) {
        uint32_t lyc_c = frame_start_cyc + (uint32_t)lyc * GB_LINE_CYC;
        if (lyc_c <= now) lyc_c += GB_FRAME_CYC;
        if ((int32_t)(lyc_c - next_ev) < 0) next_ev = lyc_c;
    }

    /* TIMA overflow wakeup */
    if (tac_reg & 0x04u) {
        uint8_t sh = tac_shift();
        uint32_t rem_ticks = 256u - (uint32_t)tima_reg;
        uint32_t tima_ev = tima_base_cyc + (rem_ticks << sh);
        if ((int32_t)(tima_ev - now) <= 0) tima_ev = now + 4u;
        if ((int32_t)(tima_ev - next_ev) < 0) next_ev = tima_ev;
    }

    /* Solo serial completion wakeup */
    if (serial_solo_act && (int32_t)(serial_end_cyc - next_ev) < 0) {
        next_ev = serial_end_cyc;
    }

    if ((int32_t)(next_ev - now) <= 0) next_ev = now + 4u;
    mbox.next_event_cyc = next_ev;
}

static void handle_tick(uint32_t now) {
    /* 1. Release completed 16-cycle IRQ pulse first; return immediately so current ISR can finish & RETI */
    if (irq_pulse_bit && (int32_t)(now - irq_pulse_end) >= 0) {
        if_reg &= (uint8_t)(~irq_pulse_bit);
        irq_pulse_bit = 0u;
        mbox.ctl_flags &= ~1u;
        schedule_next_event(now);
        return;
    }

    /* 2. Sync host inputs, timer, solo serial, PPU */
    check_host_events();
    tima_sync(now);

    if (serial_solo_act && (int32_t)(now - serial_end_cyc) >= 0) {
        serial_solo_act = 0u;
        sb_reg = 0xFFu;
        sc_reg &= 0x7Fu;
        if_reg |= 0x08u;
    }

    uint32_t rel = ppu_advance_frame(now);
    uint8_t ly = (lcdc & 0x80u) ? (uint8_t)(rel / GB_LINE_CYC) : 0u;

    /* LYC=LY STAT check */
    if ((lcdc & 0x80u) && (stat_en & 0x40u) && !lyc_fired && ly == lyc) {
        lyc_fired = 1u;
        if_reg |= 0x02u;
    }

    /* VBlank / frame boundary at LY == 144 */
    uint8_t frame_ready = 0u;
    if (rel >= GB_VBLANK_CYC && !vblank_fired) {
        vblank_fired = 1u;
        frame_seq++;
        frame_ready = 0x80u;
        if (lcdc & 0x80u) if_reg |= 0x01u;
        apu_step_frame_60hz();
    }

    /* 3. Fire highest-priority pending interrupt (or frame-ready trap) */
    uint8_t bit = 0u;
    uint8_t vec = 0u;
    if (!irq_pulse_bit) {
        vec = highest_irq_vec(&bit);
        if (vec) {
            irq_pulse_bit = bit;
            irq_pulse_end = now + GB_IRQ_PULSE_CYC;
            mbox.ctl_flags = 1u | 4u | ((uint32_t)vec << 8);
            fill_snapshot((uint8_t)(frame_ready | vec));
            schedule_next_event(now);
            return;
        }
    }

    if (frame_ready) {
        mbox.ctl_flags = (mbox.ctl_flags & 1u) | 4u;
        fill_snapshot(0x80u);
    }
    schedule_next_event(now);
}

/* =========================================================================
 * OAM DMA ($FF46) — Instant 160-byte copy inside SLOT_VM_DATA!
 * ========================================================================= */
static void do_oam_dma(uint8_t hi) {
    uint8_t *src = 0;
    if (hi >= 0xC0u && hi <= 0xDFu) {
        src = &gb_wram[(uint16_t)(hi - 0xC0u) << 8];
    } else if (hi >= 0xE0u && hi <= 0xFDu) {
        src = &gb_wram[(uint16_t)(hi - 0xE0u) << 8];
    } else if (hi >= 0x80u && hi <= 0x9Fu) {
        src = &gb_vram[(uint16_t)(hi - 0x80u) << 8];
    } else {
        return;
    }
    uint32_t *s32 = (uint32_t *)src;
    uint32_t *d32 = (uint32_t *)&gb_hi[0xE00u];
    uint8_t i;
    for (i = 0u; i < 40u; i += 4u) {
        d32[i]      = s32[i];
        d32[i + 1u] = s32[i + 1u];
        d32[i + 2u] = s32[i + 2u];
        d32[i + 3u] = s32[i + 3u];
    }
}

/* =========================================================================
 * I/O REGISTER READ / WRITE ($FF00-$FF7F)
 * ========================================================================= */
static uint8_t gb_io_read(uint8_t reg, uint32_t now) {
    if (reg == 0x00u) {
        uint8_t cur = host_io[0];
        uint8_t res = (uint8_t)(0xC0u | (p1_sel & 0x30u) | 0x0Fu);
        if ((p1_sel & 0x10u) == 0u) res &= (uint8_t)(0xF0u | (cur & 0x0Fu));
        if ((p1_sel & 0x20u) == 0u) res &= (uint8_t)(0xF0u | ((cur >> 4) & 0x0Fu));
        return res;
    }
    if (reg == 0x01u) return sb_reg;
    if (reg == 0x02u) return (uint8_t)(sc_reg | 0x7Eu);
    if (reg == 0x04u) return (uint8_t)(((now - div_base_cyc) >> 8) & 0xFFu);
    if (reg == 0x05u) { tima_sync(now); return tima_reg; }
    if (reg == 0x06u) return tma_reg;
    if (reg == 0x07u) return (uint8_t)(tac_reg | 0xF8u);
    if (reg == 0x0Fu) { tima_sync(now); return (uint8_t)(if_reg | 0xE0u); }
    if (reg == 0x26u) {
        uint8_t m = (uint8_t)((ch_on[0] ? 1u : 0u) | (ch_on[1] ? 2u : 0u) |
                              (ch_on[2] ? 4u : 0u) | (ch_on[3] ? 8u : 0u));
        return (uint8_t)((nr52 & 0x80u) | 0x70u | m);
    }
    if (reg == 0x40u) return lcdc;
    if (reg == 0x41u) {
        if (!(lcdc & 0x80u)) return (uint8_t)(0x80u | stat_en);
        uint32_t rel = ppu_advance_frame(now);
        uint8_t ly = (uint8_t)(rel / GB_LINE_CYC);
        uint16_t dot = (uint16_t)(rel % GB_LINE_CYC);
        uint8_t mode = (ly >= 144u) ? 1u : (dot < 80u ? 2u : (dot < 252u ? 3u : 0u));
        uint8_t eq = (ly == lyc) ? 4u : 0u;
        return (uint8_t)(0x80u | stat_en | eq | mode);
    }
    if (reg == 0x42u) return scy;
    if (reg == 0x43u) return scx;
    if (reg == 0x44u) {
        if (!(lcdc & 0x80u)) return 0u;
        return (uint8_t)(ppu_advance_frame(now) / GB_LINE_CYC);
    }
    if (reg == 0x45u) return lyc;
    if (reg == 0x47u) return bgp;
    if (reg == 0x48u) return obp0;
    if (reg == 0x49u) return obp1;
    if (reg == 0x4Au) return wy;
    if (reg == 0x4Bu) return wx;
    if (reg >= 0x10u && reg <= 0x3Fu) return io_raw[reg];
    return 0xFFu;
}

static void gb_io_write(uint8_t reg, uint8_t v, uint32_t now) {
    if (reg == 0x00u) { p1_sel = v & 0x30u; return; }
    if (reg == 0x01u) { sb_tx = v; if (!(host_io[2] & 1u)) sb_reg = v; return; }
    if (reg == 0x02u) {
        sc_reg = v & 0x81u;
        if ((sc_reg & 0x81u) == 0x81u && !(host_io[2] & 1u)) {
            /* Solo mode internal clock transfer -> 0xFF after 4096 T-states */
            serial_solo_act = 1u;
            serial_end_cyc = now + 4096u;
            schedule_next_event(now);
        }
        return;
    }
    if (reg == 0x04u) { div_base_cyc = now; return; }
    if (reg == 0x05u) { tima_sync(now); tima_reg = v; schedule_next_event(now); return; }
    if (reg == 0x06u) { tma_reg = v; return; }
    if (reg == 0x07u) {
        tima_sync(now);
        tac_reg = v & 0x07u;
        tima_base_cyc = now;
        schedule_next_event(now);
        return;
    }
    if (reg == 0x0Fu) { if_reg = v & 0x1Fu; return; }
    if (reg >= 0x10u && reg <= 0x3Fu) { apu_write_reg(reg, v); return; }
    if (reg == 0x46u) { do_oam_dma(v); return; }

    /* PPU registers — capture mid-frame raster splits cleanly! */
    uint8_t old_lcdc = lcdc;
    uint8_t changed = 0u;
    if (reg == 0x40u) {
        if (v != lcdc) {
            lcdc = v;
            changed = 1u;
            if (!(old_lcdc & 0x80u) && (lcdc & 0x80u)) {
                frame_start_cyc = now;
                vblank_fired = 0u;
                lyc_fired = 0u;
                top_valid = 0u;
                split_count = 0u;
                schedule_next_event(now);
                return;
            }
        }
    } else if (reg == 0x41u) {
        stat_en = v & 0x78u;
        schedule_next_event(now);
        return;
    } else if (reg == 0x42u) { if (v != scy) { scy = v; changed = 1u; } }
    else if (reg == 0x43u)   { if (v != scx) { scx = v; changed = 1u; } }
    else if (reg == 0x45u)   { lyc = v; lyc_fired = 0u; schedule_next_event(now); return; }
    else if (reg == 0x47u)   { if (v != bgp) { bgp = v; changed = 1u; } }
    else if (reg == 0x48u)   { if (v != obp0) { obp0 = v; changed = 1u; } }
    else if (reg == 0x49u)   { if (v != obp1) { obp1 = v; changed = 1u; } }
    else if (reg == 0x4Au)   { if (v != wy) { wy = v; changed = 1u; } }
    else if (reg == 0x4Bu)   { if (v != wx) { wx = v; changed = 1u; } }

    if (changed && (lcdc & 0x80u)) {
        uint32_t rel = ppu_advance_frame(now);
        uint8_t ly = (uint8_t)(rel / GB_LINE_CYC);
        if (ly >= 1u && ly < 144u) {
            record_split(ly);
        } else {
            top_valid = 0u; /* Updated during VBlank or LY=0 */
        }
    }
}

/* =========================================================================
 * INITIALIZATION (8x32-bit unrolled clear for uninitialized 0x55 arenas!)
 * ========================================================================= */
static void zero_u32_buf(uint8_t *buf, uint32_t bytes) {
    uint32_t *p = (uint32_t *)buf;
    uint32_t n = bytes >> 2;
    uint32_t i;
    for (i = 0u; i < n; i += 8u) {
        p[i]      = 0u; p[i + 1u] = 0u; p[i + 2u] = 0u; p[i + 3u] = 0u;
        p[i + 4u] = 0u; p[i + 5u] = 0u; p[i + 6u] = 0u; p[i + 7u] = 0u;
    }
}

static void gb_init(void) {
    zero_u32_buf(gb_vram, 8192u);
    zero_u32_buf(gb_wram, 8192u);
    zero_u32_buf(gb_hi, 4096u);
    uint16_t i;
    for (i = 0u; i < 128u; i++) io_raw[i] = 0u;
    for (i = 0u; i < 56u; i++) gb_snap[i] = 0u;
    for (i = 0u; i < 40u; i++) splits[i] = 0u;
    for (i = 0u; i < 16u; i++) host_io[i] = 0u;
    host_io[0] = 0xFFu;

    /* Authentic DMG post-boot register defaults */
    p1_sel = 0x30u;
    prev_joy = 0xFFu;
    sb_reg = 0u;
    sb_tx = 0u;
    sc_reg = 0x7Eu;
    prev_link_tog = 0u;
    serial_end_cyc = 0u;
    serial_solo_act = 0u;

    div_base_cyc = 0u;
    tima_reg = 0u;
    tma_reg = 0u;
    tac_reg = 0u;
    tima_base_cyc = 0u;

    if_reg = 0x01u;
    irq_pulse_bit = 0u;
    irq_pulse_end = 0u;

    lcdc = 0x91u;
    stat_en = 0u;
    scy = 0u; scx = 0u; lyc = 0u;
    bgp = 0xFCu; obp0 = 0xFFu; obp1 = 0xFFu;
    wy = 0u; wx = 0u;

    frame_start_cyc = 0u;
    vblank_fired = 0u;
    lyc_fired = 0u;
    frame_seq = 0u;
    top_valid = 0u;
    split_count = 0u;

    apu_init_mask = 0u;
    nr50 = 0x77u; nr51 = 0xF3u; nr52 = 0x80u;
    apu_fs_tick = 0u;
    ch1_sw_per = 0u; ch1_sw_dir = 0u; ch1_sw_sh = 0u; ch1_sw_cnt = 0u;
    ch3_dac = 0u; ch3_vol_code = 0u; ch4_poly = 0u;
    for (i = 0u; i < 4u; i++) {
        ch_on[i] = 0u; ch_vol[i] = 0u; ch_env_dir[i] = 0u;
        ch_env_per[i] = 0u; ch_env_cnt[i] = 0u;
        ch_len[i] = 0u; ch_len_en[i] = 0u; ch_freq[i] = 0u;
        if (i < 2u) ch_duty[i] = 2u;
    }

    capture_top_regs();
    fill_snapshot(0u);
    mbox.ctl_flags = 0u;
    mbox.next_event_cyc = GB_VBLANK_CYC;
}

/* =========================================================================
 * MAIN COPROC_IO_HOOK_VM ENTRY LOOP
 * ========================================================================= */
void main(void) {
    for (;;) {
        uint32_t op  = mbox.op;
        uint32_t now = mbox.total_cycles;
        if (op == KIND_INIT) {
            gb_init();
        } else if (op == KIND_READ) {
            mbox.val = (uint32_t)gb_io_read((uint8_t)(mbox.addr & 0x7Fu), now);
            if (mbox.next_event_cyc == 0u) schedule_next_event(now);
        } else if (op == KIND_WRITE) {
            gb_io_write((uint8_t)(mbox.addr & 0x7Fu), (uint8_t)(mbox.val & 0xFFu), now);
            if (mbox.next_event_cyc == 0u) schedule_next_event(now);
        } else if (op == KIND_TICK) {
            handle_tick(now);
        }
        __yield();
    }
}
