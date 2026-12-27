/*
 * UGB — Game Boy (DMG-01) PPU + 4-Channel DMG APU + Timer + Joypad + Link Cable VM
 *
 * Wave 1+2 Coprocessor Upgrade (ZERO Game Boy firmware hardcoding!):
 *   - O(1) vmcc switch jump tables (LD_CODE16 + JMP_REG) for $FF00-$FF7F I/O & DMG APU
 *   - Native SYS_MEMOP memset()/memcpy() for init & $FF46 OAM DMA
 *   - Native SYS_CPU_IRQ (__cpu_irq) inside handle_tick() -> ZERO AVR IRQ round-trips!
 *   - Native COPROC_FB_OP_TILE_BLIT (0x24) inside handle_tick() at LY==144 onto a
 *     SINGLE-BAND 160x144 4bpp packed framebuffer (full 60 Hz LCD, zero 2-band tearing!)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA        0u
#define FB_OP_TILE_BLIT     0x24u
#define TILE_FMT_2BPP       0u
#define TILE_FL_SIGNED      0x01u
#define TILE_FL_SPR_8X16    0x02u
#define TILE_FL_CLEAR_FIRST 0x04u
#define TILE_FL_GB_SPR_OFF  0x08u
#define TILE_FL_SPR_PAL_B4  0x10u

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
#define APU_P_LFSR_LO   7   /* COPROC_APU_P_LFSR_TAP_LO (4 is VOL) */
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Authentic DMG-01 timing: 4,194,304 Hz / 70,224 = 59.7275 Hz */
#define GB_LINE_CYC      456u
#define GB_VBLANK_CYC    65664u  /* 144 * 456 */
#define GB_FRAME_CYC     70224u  /* 154 * 456 */
#define GB_IRQ_PULSE_CYC 16u

/* =========================================================================
 * FIXED-OFFSET ARENA MEMORY LAYOUT (SLOT_VM_DATA, starts at offset 4)
 * ========================================================================= */
uint8_t gb_vram[8192];  /* $8000-$9FFF VRAM (8 KiB) */
uint8_t gb_wram[8192];  /* $C000-$DFFF WRAM (8 KiB) */
uint8_t gb_hi[4096];    /* $F000-$FFFF (OAM +0xE00, HRAM +0xF80, IE +0xFFF) */

typedef struct {
    uint32_t addr;
    uint32_t val;
    uint32_t op;
    uint32_t total_cycles;
    uint32_t ctl_flags;
    uint32_t next_event_cyc;
} io_mbox_t;

io_mbox_t mbox;

/* Host-written inputs (16 bytes, uploaded by AVR once per frame):
 *   [0] joy_active_low: b0=Rt b1=Lt b2=Up b3=Dn b4=A b5=B b6=Sel b7=Start (0=pressed)
 *   [1] link_rx_byte:   byte received from peer Game Boy over UzeNet Link Cable
 *   [2] link_ctrl:      b0=net2p_active, b1=rx_complete_toggle, b2=force_redraw */
uint8_t host_io[16];

/* Compact host-readable status returned inside CPU_STEP out_bytes (16 bytes):
 *   [0] frame_seq, [1] sb_tx, [2] sc_reg, [3] apu_active_mask, [4] if_reg, [5] ie_reg, [6] lcdc */
uint8_t gb_status[16];

/* =========================================================================
 * HARDWARE REGISTERS & INTERNAL STATE
 * ========================================================================= */
static uint8_t  io_raw[128];
static uint8_t  p1_sel;
static uint8_t  prev_joy;

static uint8_t  sb_reg;
static uint8_t  sb_tx;
static uint8_t  sc_reg;
static uint8_t  prev_link_tog;
static uint32_t serial_end_cyc;
static uint8_t  serial_solo_act;

static uint32_t div_base_cyc;
static uint8_t  tima_reg;
static uint8_t  tma_reg;
static uint8_t  tac_reg;
static uint32_t tima_base_cyc;

static uint8_t  if_reg;
static uint8_t  irq_pulse_bit;
static uint32_t irq_pulse_end;

static uint8_t  lcdc;
static uint8_t  stat_en;
static uint8_t  scy;
static uint8_t  scx;
static uint8_t  lyc;
static uint8_t  bgp;
static uint8_t  obp0;
static uint8_t  obp1;
static uint8_t  wy;
static uint8_t  wx;

static uint32_t frame_start_cyc;
static uint8_t  vblank_fired;
static uint8_t  lyc_fired;
static uint8_t  frame_seq;

static uint8_t  top_valid;
static uint8_t  top_regs[8];
static uint8_t  split_count;
static uint8_t  splits[40];

/* 4-Channel DMG APU state */
static uint8_t  apu_init_mask;
static uint8_t  nr50, nr51, nr52;
static uint8_t  ch_on[4];
static uint8_t  ch_vol[4];
static uint8_t  ch_env_dir[4];
static uint8_t  ch_env_per[4];
static uint8_t  ch_env_cnt[4];
static uint16_t ch_len[4];
static uint8_t  ch_len_en[4];
static uint16_t ch_freq[4];
static uint8_t  ch_duty[2];
static uint8_t  ch1_sw_per;
static uint8_t  ch1_sw_dir;
static uint8_t  ch1_sw_sh;
static uint8_t  ch1_sw_cnt;
static uint8_t  ch3_dac;
static uint8_t  ch3_vol_code;
static uint8_t  ch4_poly;
static uint8_t  apu_fs_tick;

static uint8_t  cmd_buf[20];
static uint8_t  tb_buf[64]; /* 61 B coproc_fb_op_tile_blit_t for native __fb_draw! */

static void wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint8_t gb_duty_to_u8(uint8_t d) {
    if (d == 0u) return 32u;
    if (d == 1u) return 64u;
    if (d == 2u) return 128u;
    return 192u;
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
        shape = 0x80u;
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
    uint8_t c;
    for (c = 0u; c < 4u; c++) {
        if (ch_on[c] && ch_len_en[c]) {
            if (ch_len[c] <= 4u) {
                ch_len[c] = 0u; ch_on[c] = 0u;
                apu_sync_voice(c);
            } else {
                ch_len[c] -= 4u;
            }
        }
    }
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
    for (c = 0u; c < 4u; c++) {
        if (c == 2u || !ch_on[c] || ch_env_per[c] == 0u) continue;
        if (ch_env_cnt[c] > 1u) {
            ch_env_cnt[c]--;
        } else {
            ch_env_cnt[c] = ch_env_per[c];
            if (ch_env_dir[c]) { if (ch_vol[c] < 15u) ch_vol[c]++; }
            else               { if (ch_vol[c] > 0u) ch_vol[c]--; }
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

    switch (reg) {
    case 0x10: ch1_sw_per = (v >> 4) & 7u; ch1_sw_dir = (v >> 3) & 1u; ch1_sw_sh = v & 7u; break;
    case 0x11: case 0x12: case 0x13: case 0x14: apu_write_pulse(0u, (uint8_t)(reg - 0x10u), v); break;
    case 0x16: case 0x17: case 0x18: case 0x19: apu_write_pulse(1u, (uint8_t)(reg - 0x15u), v); break;
    case 0x1A: ch3_dac = (v & 0x80u) ? 1u : 0u; if (!ch3_dac) ch_on[2] = 0u; apu_sync_voice(2u); break;
    case 0x1B: ch_len[2] = 256u - (uint16_t)v; break;
    case 0x1C: ch3_vol_code = (v >> 5) & 3u; if (ch_on[2]) apu_sync_voice(2u); break;
    case 0x1D: ch_freq[2] = (ch_freq[2] & 0x700u) | (uint16_t)v; if (ch_on[2]) apu_sync_voice(2u); break;
    case 0x1E:
        ch_freq[2] = (ch_freq[2] & 0x0FFu) | ((uint16_t)(v & 7u) << 8);
        ch_len_en[2] = (v >> 6) & 1u;
        if (v & 0x80u) { if (ch3_dac) ch_on[2] = 1u; if (ch_len[2] == 0u) ch_len[2] = 256u; }
        apu_sync_voice(2u);
        break;
    case 0x20: ch_len[3] = 64u - (uint16_t)(v & 0x3Fu); break;
    case 0x21:
        ch_vol[3] = (v >> 4) & 0x0Fu; ch_env_dir[3] = (v >> 3) & 1u; ch_env_per[3] = v & 7u;
        if ((v & 0xF8u) == 0u) ch_on[3] = 0u;
        apu_sync_voice(3u);
        break;
    case 0x22: ch4_poly = v; if (ch_on[3]) apu_sync_voice(3u); break;
    case 0x23:
        ch_len_en[3] = (v >> 6) & 1u;
        if (v & 0x80u) {
            if (io_raw[0x21] & 0xF8u) ch_on[3] = 1u;
            if (ch_len[3] == 0u) ch_len[3] = 64u;
            ch_vol[3] = (io_raw[0x21] >> 4) & 0x0Fu;
            ch_env_cnt[3] = ch_env_per[3];
        }
        apu_sync_voice(3u);
        break;
    case 0x24: nr50 = v; break;
    case 0x25: nr51 = v; break;
    default: break;
    }
}

/* =========================================================================
 * NATIVE SINGLE-BAND 160x144 PPU RENDERER (COPROC_FB_OP_TILE_BLIT = 0x24!)
 * ========================================================================= */
static void blit_gb_slice(uint8_t sy0, uint8_t sy1, const uint8_t *r) {
    if (sy1 <= sy0) return;
    uint8_t lcdc_r = r[0], scy_r = r[1], scx_r = r[2], wy_r = r[3], wx_r = r[4];
    uint8_t bgp_r  = r[5], obp0_r = r[6], obp1_r = r[7];
    uint16_t vram_off = (uint16_t)((uint32_t)gb_vram);
    uint16_t oam_off  = (uint16_t)((uint32_t)(gb_hi + 0xE00u));
    uint8_t i;

    memset(tb_buf, 0, 61u);
    tb_buf[0] = FB_OP_TILE_BLIT;
    tb_buf[1] = SLOT_VM_DATA;
    tb_buf[2] = TILE_FMT_2BPP;
    tb_buf[4] = 32u;
    tb_buf[5] = 32u;
    wr16(&tb_buf[11], oam_off);
    wr16(&tb_buf[13], (uint16_t)sy0);
    wr16(&tb_buf[15], (uint16_t)(sy1 - sy0));
    wr16(&tb_buf[17], (uint16_t)scx_r);
    wr16(&tb_buf[19], (uint16_t)scy_r);
    wr16(&tb_buf[25], 0xFFFFu); /* attr_off = none */
    for (i = 0u; i < 4u; i++) {
        tb_buf[29u + i] = (uint8_t)((bgp_r  >> (i * 2u)) & 3u);
        tb_buf[45u + i] = (uint8_t)((obp0_r >> (i * 2u)) & 3u);
        tb_buf[49u + i] = (uint8_t)((obp1_r >> (i * 2u)) & 3u);
    }

    if (!(lcdc_r & 0x80u)) {
        tb_buf[3] = TILE_FL_CLEAR_FIRST;
        wr16(&tb_buf[9], 0xFFFFu);
        tb_buf[29] = 0u;
        __fb_draw(tb_buf, 61);
        return;
    }

    uint8_t is_signed = (lcdc_r & 0x10u) ? 0u : 1u;
    uint8_t spr_en    = (lcdc_r & 0x02u) ? 1u : 0u;
    uint8_t spr_8x16  = (lcdc_r & 0x04u) ? 1u : 0u;
    uint16_t bg_map   = (uint16_t)(vram_off + ((lcdc_r & 0x08u) ? 0x1C00u : 0x1800u));
    uint16_t bg_tile  = (uint16_t)(vram_off + (is_signed ? 0x1000u : 0u));
    uint8_t fl        = (uint8_t)((is_signed ? TILE_FL_SIGNED : 0u) |
                                  (spr_8x16  ? TILE_FL_SPR_8X16 : 0u) |
                                  TILE_FL_GB_SPR_OFF | TILE_FL_SPR_PAL_B4);
    tb_buf[3] = fl;
    wr16(&tb_buf[7], bg_tile);
    wr16(&tb_buf[9], bg_map);

    if (!is_signed && !(lcdc_r & 0x20u)) {
        tb_buf[6] = spr_en ? 40u : 0u;
        __fb_draw(tb_buf, 61);
        return;
    }

    /* BG pass */
    tb_buf[6] = 0u;
    __fb_draw(tb_buf, 61);

    /* Optional Window layer */
    if ((lcdc_r & 0x20u) && wy_r < sy1 && wx_r <= 166u) {
        uint8_t wy_s = (wy_r > sy0) ? wy_r : sy0;
        uint16_t wx0 = (wx_r >= 7u) ? (uint16_t)(wx_r - 7u) : 0u;
        uint16_t wmap = (uint16_t)(vram_off + ((lcdc_r & 0x40u) ? 0x1C00u : 0x1800u));
        wr16(&tb_buf[9],  wmap);
        wr16(&tb_buf[13], (uint16_t)wy_s);
        wr16(&tb_buf[15], (uint16_t)(sy1 - wy_s));
        wr16(&tb_buf[17], (uint16_t)((256u - wx0) & 255u));
        wr16(&tb_buf[19], (uint16_t)((256u - wy_r) & 255u));
        wr16(&tb_buf[21], wx0);
        wr16(&tb_buf[23], 0u);
        __fb_draw(tb_buf, 61);
        /* Restore slice bounds for OAM pass */
        wr16(&tb_buf[13], (uint16_t)sy0);
        wr16(&tb_buf[15], (uint16_t)(sy1 - sy0));
        wr16(&tb_buf[21], 0u);
    }

    /* Optional 40 OAM Sprites pass (always unsigned $8000 tile base!) */
    if (spr_en) {
        tb_buf[3] = (uint8_t)(fl & (uint8_t)~TILE_FL_SIGNED);
        tb_buf[6] = 40u;
        wr16(&tb_buf[7], vram_off);
        wr16(&tb_buf[9], 0xFFFFu);
        __fb_draw(tb_buf, 61);
    }
}

static void render_gb_frame_native(void) {
    if (!top_valid) {
        top_regs[0] = lcdc; top_regs[1] = scy; top_regs[2] = scx; top_regs[3] = wy;
        top_regs[4] = wx;   top_regs[5] = bgp; top_regs[6] = obp0; top_regs[7] = obp1;
        top_valid = 1u;
    }
    uint8_t y_cur = 0u;
    const uint8_t *regs = top_regs;
    uint8_t i;
    for (i = 0u; i < split_count; i++) {
        const uint8_t *sp = &splits[(uint16_t)i * 10u];
        uint8_t sy = sp[0];
        if (sy > 144u) sy = 144u;
        if (sy > y_cur) {
            blit_gb_slice(y_cur, sy, regs);
            y_cur = sy;
        }
        regs = &sp[1];
    }
    if (y_cur < 144u) blit_gb_slice(y_cur, 144u, regs);
}

/* =========================================================================
 * TIMER, PPU TIMING, STATUS & ZERO-ROUNDTRIP NATIVE IRQ SCHEDULER
 * ========================================================================= */
static uint8_t tac_shift(void) {
    uint8_t m = tac_reg & 3u;
    if (m == 0u) return 10u;
    if (m == 1u) return 4u;
    if (m == 2u) return 6u;
    return 8u;
}

static void tima_sync(uint32_t now) {
    if (!(tac_reg & 0x04u)) { tima_base_cyc = now; return; }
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
    top_regs[0] = lcdc; top_regs[1] = scy; top_regs[2] = scx; top_regs[3] = wy;
    top_regs[4] = wx;   top_regs[5] = bgp; top_regs[6] = obp0; top_regs[7] = obp1;
    top_valid = 1u;
}

static void record_split(uint8_t ly) {
    if (!top_valid) capture_top_regs();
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

static void update_status(void) {
    gb_status[0] = frame_seq;
    gb_status[1] = sb_tx;
    gb_status[2] = sc_reg;
    gb_status[3] = (uint8_t)((ch_on[0] ? 1u : 0u) | (ch_on[1] ? 2u : 0u) |
                             (ch_on[2] ? 4u : 0u) | (ch_on[3] ? 8u : 0u));
    gb_status[4] = if_reg;
    gb_status[5] = gb_hi[0xFFFu];
    gb_status[6] = lcdc;
}

static void check_host_events(void) {
    uint8_t cur_joy = host_io[0];
    if ((prev_joy & (uint8_t)(~cur_joy)) != 0u) if_reg |= 0x10u;
    prev_joy = cur_joy;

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
    if (irq_pulse_bit) { mbox.next_event_cyc = irq_pulse_end; return; }
    uint32_t rel = ppu_advance_frame(now);
    uint32_t next_ev = (rel < GB_VBLANK_CYC)
                     ? (frame_start_cyc + GB_VBLANK_CYC)
                     : (frame_start_cyc + GB_FRAME_CYC);

    if ((if_reg & gb_hi[0xFFFu] & 0x1Fu) != 0u) {
        uint32_t retry_c = now + 1500u;
        if ((int32_t)(retry_c - next_ev) < 0) next_ev = retry_c;
    }
    if ((lcdc & 0x80u) && (stat_en & 0x40u) && !lyc_fired && lyc < 154u) {
        uint32_t lyc_c = frame_start_cyc + (uint32_t)lyc * GB_LINE_CYC;
        if (lyc_c <= now) lyc_c += GB_FRAME_CYC;
        if ((int32_t)(lyc_c - next_ev) < 0) next_ev = lyc_c;
    }
    if (tac_reg & 0x04u) {
        uint8_t sh = tac_shift();
        uint32_t rem_ticks = 256u - (uint32_t)tima_reg;
        uint32_t tima_ev = tima_base_cyc + (rem_ticks << sh);
        if ((int32_t)(tima_ev - now) <= 0) tima_ev = now + 4u;
        if ((int32_t)(tima_ev - next_ev) < 0) next_ev = tima_ev;
    }
    if (serial_solo_act && (int32_t)(serial_end_cyc - next_ev) < 0) next_ev = serial_end_cyc;
    if ((int32_t)(next_ev - now) <= 0) next_ev = now + 4u;
    mbox.next_event_cyc = next_ev;
}

static void handle_tick(uint32_t now) {
    if (irq_pulse_bit && (int32_t)(now - irq_pulse_end) >= 0) {
        if_reg &= (uint8_t)(~irq_pulse_bit);
        irq_pulse_bit = 0u;
        mbox.ctl_flags &= ~1u;
        schedule_next_event(now);
        return;
    }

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

    if ((lcdc & 0x80u) && (stat_en & 0x40u) && !lyc_fired && ly == lyc) {
        lyc_fired = 1u;
        if_reg |= 0x02u;
    }

    /* VBlank boundary at LY == 144: render FULL 160x144 4bpp LCD natively inside VM! */
    if (rel >= GB_VBLANK_CYC && !vblank_fired) {
        vblank_fired = 1u;
        frame_seq++;
        if (lcdc & 0x80u) if_reg |= 0x01u;
        render_gb_frame_native();
        apu_step_frame_60hz();
        update_status();
    }

    /* Fire highest-priority pending SM83 IRQ directly via SYS_CPU_IRQ (ZERO AVR round-trips!) */
    if (!irq_pulse_bit) {
        uint8_t bit = 0u;
        uint8_t vec = highest_irq_vec(&bit);
        if (vec) {
            irq_pulse_bit = bit;
            irq_pulse_end = now + GB_IRQ_PULSE_CYC;
            mbox.ctl_flags = 1u | ((uint32_t)vec << 8);
            __cpu_irq(0u, vec); /* COPROC_CPU_IRQ_PULSE */
        }
    }
    schedule_next_event(now);
}

static void do_oam_dma(uint8_t hi) {
    uint8_t *src = 0;
    if (hi >= 0xC0u && hi <= 0xDFu)      src = &gb_wram[(uint16_t)(hi - 0xC0u) << 8];
    else if (hi >= 0xE0u && hi <= 0xFDu) src = &gb_wram[(uint16_t)(hi - 0xE0u) << 8];
    else if (hi >= 0x80u && hi <= 0x9Fu) src = &gb_vram[(uint16_t)(hi - 0x80u) << 8];
    else return;
    memcpy(&gb_hi[0xE00u], src, 160u);
}

static uint8_t gb_io_read(uint8_t reg, uint32_t now) {
    switch (reg) {
    case 0x00: {
        uint8_t cur = host_io[0];
        uint8_t res = (uint8_t)(0xC0u | (p1_sel & 0x30u) | 0x0Fu);
        if ((p1_sel & 0x10u) == 0u) res &= (uint8_t)(0xF0u | (cur & 0x0Fu));
        if ((p1_sel & 0x20u) == 0u) res &= (uint8_t)(0xF0u | ((cur >> 4) & 0x0Fu));
        return res;
    }
    case 0x01: return sb_reg;
    case 0x02: return (uint8_t)(sc_reg | 0x7Eu);
    case 0x04: return (uint8_t)(((now - div_base_cyc) >> 8) & 0xFFu);
    case 0x05: tima_sync(now); return tima_reg;
    case 0x06: return tma_reg;
    case 0x07: return (uint8_t)(tac_reg | 0xF8u);
    case 0x0F: tima_sync(now); return (uint8_t)(if_reg | 0xE0u);
    case 0x26: {
        uint8_t m = (uint8_t)((ch_on[0] ? 1u : 0u) | (ch_on[1] ? 2u : 0u) |
                              (ch_on[2] ? 4u : 0u) | (ch_on[3] ? 8u : 0u));
        return (uint8_t)((nr52 & 0x80u) | 0x70u | m);
    }
    case 0x40: return lcdc;
    case 0x41: {
        if (!(lcdc & 0x80u)) return (uint8_t)(0x80u | stat_en);
        uint32_t rel = ppu_advance_frame(now);
        uint8_t ly = (uint8_t)(rel / GB_LINE_CYC);
        uint16_t dot = (uint16_t)(rel % GB_LINE_CYC);
        uint8_t mode = (ly >= 144u) ? 1u : (dot < 80u ? 2u : (dot < 252u ? 3u : 0u));
        uint8_t eq = (ly == lyc) ? 4u : 0u;
        return (uint8_t)(0x80u | stat_en | eq | mode);
    }
    case 0x42: return scy;
    case 0x43: return scx;
    case 0x44: return (lcdc & 0x80u) ? (uint8_t)(ppu_advance_frame(now) / GB_LINE_CYC) : 0u;
    case 0x45: return lyc;
    case 0x47: return bgp;
    case 0x48: return obp0;
    case 0x49: return obp1;
    case 0x4A: return wy;
    case 0x4B: return wx;
    default:
        if (reg >= 0x10u && reg <= 0x3Fu) return io_raw[reg];
        return 0xFFu;
    }
}

static void gb_io_write(uint8_t reg, uint8_t v, uint32_t now) {
    if (reg >= 0x10u && reg <= 0x3Fu) { apu_write_reg(reg, v); return; }

    uint8_t old_lcdc = lcdc;
    uint8_t changed = 0u;
    switch (reg) {
    case 0x00: p1_sel = v & 0x30u; return;
    case 0x01: sb_tx = v; if (!(host_io[2] & 1u)) sb_reg = v; return;
    case 0x02:
        sc_reg = v & 0x81u;
        if ((sc_reg & 0x81u) == 0x81u && !(host_io[2] & 1u)) {
            serial_solo_act = 1u;
            serial_end_cyc = now + 4096u;
            schedule_next_event(now);
        }
        return;
    case 0x04: div_base_cyc = now; return;
    case 0x05: tima_sync(now); tima_reg = v; schedule_next_event(now); return;
    case 0x06: tma_reg = v; return;
    case 0x07: tima_sync(now); tac_reg = v & 0x07u; tima_base_cyc = now; schedule_next_event(now); return;
    case 0x0F: if_reg = v & 0x1Fu; return;
    case 0x40:
        if (v != lcdc) {
            lcdc = v; changed = 1u;
            if (!(old_lcdc & 0x80u) && (lcdc & 0x80u)) {
                frame_start_cyc = now; vblank_fired = 0u; lyc_fired = 0u;
                top_valid = 0u; split_count = 0u;
                schedule_next_event(now);
                return;
            }
        }
        break;
    case 0x41: stat_en = v & 0x78u; schedule_next_event(now); return;
    case 0x42: if (v != scy) { scy = v; changed = 1u; } break;
    case 0x43: if (v != scx) { scx = v; changed = 1u; } break;
    case 0x45: lyc = v; lyc_fired = 0u; schedule_next_event(now); return;
    case 0x46: do_oam_dma(v); return;
    case 0x47: if (v != bgp)  { bgp  = v; changed = 1u; } break;
    case 0x48: if (v != obp0) { obp0 = v; changed = 1u; } break;
    case 0x49: if (v != obp1) { obp1 = v; changed = 1u; } break;
    case 0x4A: if (v != wy)   { wy   = v; changed = 1u; } break;
    case 0x4B: if (v != wx)   { wx   = v; changed = 1u; } break;
    default: return;
    }

    if (changed && (lcdc & 0x80u)) {
        uint32_t rel = ppu_advance_frame(now);
        uint8_t ly = (uint8_t)(rel / GB_LINE_CYC);
        if (ly >= 1u && ly < 144u) record_split(ly);
        else                       top_valid = 0u;
    }
}

static void gb_init(void) {
    uint8_t keep_md = (uint8_t)(host_io[2] & 0x08u);
    memset(gb_vram, 0, sizeof(gb_vram));
    memset(gb_wram, 0, sizeof(gb_wram));
    memset(gb_hi, 0, sizeof(gb_hi));
    memset(io_raw, 0, sizeof(io_raw));
    memset(gb_status, 0, sizeof(gb_status));
    memset(splits, 0, sizeof(splits));
    memset(host_io, 0, sizeof(host_io));
    host_io[0] = 0xFFu;
    host_io[2] = keep_md;

    p1_sel = 0x30u; prev_joy = 0xFFu;
    sb_reg = 0u; sb_tx = 0u; sc_reg = 0x7Eu;
    prev_link_tog = 0u; serial_end_cyc = 0u; serial_solo_act = 0u;

    div_base_cyc = 0u; tima_reg = 0u; tma_reg = 0u; tac_reg = 0u; tima_base_cyc = 0u;
    if_reg = 0x01u; irq_pulse_bit = 0u; irq_pulse_end = 0u;

    lcdc = 0x91u; stat_en = 0u; scy = 0u; scx = 0u; lyc = 0u;
    bgp = 0xFCu; obp0 = 0xFFu; obp1 = 0xFFu; wy = 0u; wx = 0u;

    frame_start_cyc = 0u; vblank_fired = 0u; lyc_fired = 0u;
    frame_seq = 0u; top_valid = 0u; split_count = 0u;

    apu_init_mask = 0u; nr50 = 0x77u; nr51 = 0xF3u; nr52 = 0x80u; apu_fs_tick = 0u;
    ch1_sw_per = 0u; ch1_sw_dir = 0u; ch1_sw_sh = 0u; ch1_sw_cnt = 0u;
    ch3_dac = 0u; ch3_vol_code = 0u; ch4_poly = 0u;
    memset(ch_on, 0, sizeof(ch_on));
    memset(ch_vol, 0, sizeof(ch_vol));
    memset(ch_env_dir, 0, sizeof(ch_env_dir));
    memset(ch_env_per, 0, sizeof(ch_env_per));
    memset(ch_env_cnt, 0, sizeof(ch_env_cnt));
    memset(ch_len, 0, sizeof(ch_len));
    memset(ch_len_en, 0, sizeof(ch_len_en));
    memset(ch_freq, 0, sizeof(ch_freq));
    ch_duty[0] = 2u; ch_duty[1] = 2u;

    capture_top_regs();
    update_status();
    mbox.ctl_flags = 0u;
    mbox.next_event_cyc = GB_VBLANK_CYC;
}

/* =========================================================================
 * Mega Duck / Cougar Boy Hardware Register & Bit-Swizzle Translation
 *   Exact megaduck.dev / SameDuck register map:
 *     - $FF10-$FF1B -> PPU ($FF40-$FF4B) with scrambled LCDC bit positions
 *     - $FF20-$FF2E, $FF40-$FF46 -> APU ($FF10-$FF26) with nybble-swapped
 *       NR12/NR22/NR42/NR43 and swizzled NR32 output level code
 * ========================================================================= */
static uint8_t md_to_gb_lcdc(uint8_t v) {
    return (uint8_t)((v & 0xB0u) |
                     ((v & 0x40u) ? 0x01u : 0u) |
                     ((v & 0x08u) ? 0x40u : 0u) |
                     ((v & 0x04u) ? 0x08u : 0u) |
                     ((v & 0x02u) ? 0x04u : 0u) |
                     ((v & 0x01u) ? 0x02u : 0u));
}

static uint8_t gb_to_md_lcdc(uint8_t v) {
    return (uint8_t)((v & 0xB0u) |
                     ((v & 0x01u) ? 0x40u : 0u) |
                     ((v & 0x40u) ? 0x08u : 0u) |
                     ((v & 0x08u) ? 0x04u : 0u) |
                     ((v & 0x04u) ? 0x02u : 0u) |
                     ((v & 0x02u) ? 0x01u : 0u));
}

static uint8_t md_swap_nib(uint8_t v) {
    return (uint8_t)(((v & 0x0Fu) << 4) | ((v >> 4) & 0x0Fu));
}

static uint8_t md_swizzle_nr32(uint8_t v) {
    uint8_t c = (uint8_t)((v >> 5) & 3u);
    if (c == 1u) c = 3u;
    else if (c == 3u) c = 1u;
    return (uint8_t)((v & 0x9Fu) | (c << 5));
}

static uint8_t md_map_reg(uint8_t reg, uint8_t *fl) {
    *fl = 0u;
    if (reg < 0x10u || (reg >= 0x30u && reg <= 0x3Fu)) return reg;
    switch (reg) {
    case 0x10u: *fl = 1u; return 0x40u; /* LCDC */
    case 0x11u: return 0x41u; /* STAT */
    case 0x12u: return 0x42u; /* SCY  */
    case 0x13u: return 0x43u; /* SCX  */
    case 0x14u: return 0x48u; /* OBP0 */
    case 0x15u: return 0x49u; /* OBP1 */
    case 0x16u: return 0x4Au; /* WY   */
    case 0x17u: return 0x4Bu; /* WX   */
    case 0x18u: return 0x44u; /* LY   */
    case 0x19u: return 0x45u; /* LYC  */
    case 0x1Au: return 0x46u; /* DMA  */
    case 0x1Bu: return 0x47u; /* BGP  */
    case 0x20u: return 0x10u; /* NR10 */
    case 0x21u: *fl = 2u; return 0x12u; /* NR12 (nybble swap) */
    case 0x22u: return 0x11u; /* NR11 */
    case 0x23u: return 0x13u; /* NR13 */
    case 0x24u: return 0x14u; /* NR14 */
    case 0x25u: return 0x16u; /* NR21 */
    case 0x27u: *fl = 2u; return 0x17u; /* NR22 (nybble swap) */
    case 0x28u: return 0x18u; /* NR23 */
    case 0x29u: return 0x19u; /* NR24 */
    case 0x2Au: return 0x1Au; /* NR30 */
    case 0x2Bu: return 0x1Bu; /* NR31 */
    case 0x2Cu: *fl = 4u; return 0x1Cu; /* NR32 (vol swizzle) */
    case 0x2Du: return 0x1Eu; /* NR34 */
    case 0x2Eu: return 0x1Du; /* NR33 */
    case 0x40u: return 0x20u; /* NR41 */
    case 0x41u: *fl = 2u; return 0x22u; /* NR43 (nybble swap) */
    case 0x42u: *fl = 2u; return 0x21u; /* NR42 (nybble swap) */
    case 0x43u: return 0x23u; /* NR44 */
    case 0x44u: return 0x24u; /* NR50 */
    case 0x45u: return 0x26u; /* NR52 */
    case 0x46u: return 0x25u; /* NR51 */
    default: return 0xFFu;
    }
}

void main(void) {
    for (;;) {
        uint32_t op  = mbox.op;
        uint32_t now = mbox.total_cycles;
        if (op == KIND_INIT) {
            gb_init();
        } else if (op == KIND_READ) {
            uint8_t r = (uint8_t)(mbox.addr & 0x7Fu);
            if (host_io[2] & 0x08u) {
                uint8_t fl = 0u;
                uint8_t mr = md_map_reg(r, &fl);
                uint8_t v  = (mr == 0xFFu) ? 0xFFu : gb_io_read(mr, now);
                if (fl == 1u)      v = gb_to_md_lcdc(v);
                else if (fl == 2u) v = md_swap_nib(v);
                else if (fl == 4u) v = md_swizzle_nr32(v);
                mbox.val = (uint32_t)v;
            } else {
                mbox.val = (uint32_t)gb_io_read(r, now);
            }
            if (mbox.next_event_cyc == 0u) schedule_next_event(now);
        } else if (op == KIND_WRITE) {
            uint8_t r = (uint8_t)(mbox.addr & 0x7Fu);
            uint8_t v = (uint8_t)(mbox.val & 0xFFu);
            if (host_io[2] & 0x08u) {
                uint8_t fl = 0u;
                uint8_t mr = md_map_reg(r, &fl);
                if (mr != 0xFFu) {
                    if (fl == 1u)      v = md_to_gb_lcdc(v);
                    else if (fl == 2u) v = md_swap_nib(v);
                    else if (fl == 4u) v = md_swizzle_nr32(v);
                    gb_io_write(mr, v, now);
                }
            } else {
                gb_io_write(r, v, now);
            }
            if (mbox.next_event_cyc == 0u) schedule_next_event(now);
        } else if (op == KIND_TICK) {
            handle_tick(now);
        }
        __yield();
    }
}
