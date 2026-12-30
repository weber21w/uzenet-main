/*
 * UINTV Coprocessor I/O + STIC AY-3-8900 GPU + AY-3-8914 PSG VM (vmcc).
 *
 * Runs on the ESP8266/WASM coprocessor via CP1610 split MMIO hooks
 * (COPROC_IO_HOOK_FLAG_INTV_SPLIT) with ZERO per-access AVR traffic:
 *   - $0000-$003F: STIC (AY-3-8900) registers (MOB X/Y/A/C, $20 DispEn,
 *                  $21 ColorStack/FGBG mode, $28-$2B Color Stack, $2C Border,
 *                  $30-$31 Delay X/Y, $32 Border Extension)
 *   - $01F0-$01FF: GI AY-3-8914 3-channel Tone + Noise + Envelope PSG
 *                  + Left ($01FF) & Right ($01FE) Hand Controllers
 *   - KIND_TICK (every 14,915 CP1610 cycles = 60 Hz VBlank):
 *       * Invokes native GPU COPROC_FB_OP_STIC to render 160x192 16-color
 *         4bpp frame + 8 MOBs + latch hardware collisions into $0018-$001F
 *       * Steps AY-3-8914 hardware envelope generator
 *       * Pulses CP1610 INTRM ($1004) via ctl_flags bit 1
 */
#include "vmcc.h"
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;

/* Arena slot IDs shared with AVR host */
#define SLOT_PAGE0        1   /* Page 0 RAM ($0000-$035F) + VM data */
#define SLOT_GROM_GRAM    2   /* $3000-$37FF GROM (2048 B) + $3800-$39FF GRAM (512 B) */

/* GPU opcode: native STIC AY-3-8900 16-color 4bpp frame renderer */
#define FB_OP_STIC        0x1B
#define STIC_FLAG_ENABLE  0x01
#define STIC_FLAG_FGBG    0x02
#define STIC_FLAG_FORCE   0x04

/* APU write opcodes */
#define APU_W_TRIGGER     0x01
#define APU_W_PITCH       0x03
#define APU_W_VOL_PAN     0x04
#define APU_W_PARAM       0x05

#define APU_SRC_PULSE     1
#define APU_SRC_LFSR      3
#define APU_GATE_ON       0x01
#define APU_P_LFSR_TAP_LO 7
#define APU_P_LFSR_WIDTH  6

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ         0
#define KIND_WRITE        1
#define KIND_TICK         2
#define KIND_INIT         3

/* NTSC Intellivision: 894,886 Hz / 60 Hz = 14,915 CP1610 cycles/frame */
#define INTV_FRAME_CYCLES 14915u

/* MUST be first global at offset 0 of Slot 1!
 *   0x0000..0x007F (0..127)    : STIC registers ($0000-$003F, 64 x u16 LE)
 *   0x0200..0x03DF (512..991)  : Scratchpad RAM ($0100-$01EF, direct CP1610 RAM)
 *   0x0400..0x06BF (1024..1727): System RAM ($0200-$035F; BACKTAB @ 1024..1503) */
uint8_t page0_ram[1728];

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

/* Host-written state (updated via ARENA_LOAD from AVR once per frame):
 *   [0] pad_left  ($01FF active-low, 0xFF = idle)
 *   [1] pad_right ($01FE active-low, 0xFF = idle)
 *   [2] force_render (bit0: force full dirty redraw on next tick)
 *   [3] reserved
 *   [4..7] gpu_status: [dmin, dmax, dcnt, frame_lo] */
uint8_t host_io[8];

/* STIC mode latches */
uint8_t stic_disp_en;
uint8_t stic_fgbg;
uint8_t stic_frame_cnt;

/* AY-3-8914 PSG state (14 registers $01F0-$01FD) */
uint8_t  psg_reg[14];
uint8_t  env_level;     /* 0..15 */
uint8_t  env_dir;       /* 0=down, 1=up */
uint8_t  env_holding;
uint32_t env_accum;
uint32_t next_tick_cyc; /* drift-free 60 Hz VBlank schedule */

/* Scratch buffer for __fb_draw() and __apu_write() */
uint8_t  cmd_buf[32];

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

/* 4-bit AY-3-8914 log volume -> APU voice volume (balanced 4-voice mix) */
static uint8_t ay_vol_lut(uint8_t v) {
    v &= 0x0F;
    if (v == 0)  return 0;
    if (v == 1)  return 8;
    if (v == 2)  return 12;
    if (v == 3)  return 16;
    if (v == 4)  return 22;
    if (v == 5)  return 30;
    if (v == 6)  return 40;
    if (v == 7)  return 52;
    if (v == 8)  return 68;
    if (v == 9)  return 86;
    if (v == 10) return 108;
    if (v == 11) return 132;
    if (v == 12) return 158;
    if (v == 13) return 186;
    if (v == 14) return 214;
    return 240;
}

static uint32_t ay_phase_inc(uint16_t period, int is_noise) {
    if (period == 0) period = is_noise ? 1 : 4096;
    if (!is_noise && period < 8) return 0u;
    /* AY-3-8914 clock = 3,579,545 / 32 = 111,860.8 Hz */
    return (uint32_t)((1908446609u / (uint32_t)period) << 4);
}

static uint8_t ay_chan_vol(uint8_t ch) {
    uint8_t vr = psg_reg[11 + ch];
    uint8_t emode = (uint8_t)((vr >> 4) & 3);
    if (emode == 0) return (uint8_t)(vr & 0x0F);
    if (emode == 1) return (uint8_t)(env_level >> 2);
    if (emode == 2) return (uint8_t)(env_level >> 1);
    return env_level;
}

static void psg_sync_vols(void) {
    uint8_t mix = psg_reg[8];
    uint8_t ch;
    uint8_t max_noise = 0;
    for (ch = 0; ch < 3; ch++) {
        uint8_t v = ay_chan_vol(ch);
        uint8_t tone_on  = (uint8_t)(((mix >> ch) & 1) == 0);
        uint8_t noise_on = (uint8_t)(((mix >> (ch + 3)) & 1) == 0);
        uint8_t tv = tone_on ? ay_vol_lut(v) : 0;
        if (noise_on && v > max_noise) max_noise = v;
        cmd_buf[0] = APU_W_VOL_PAN;
        cmd_buf[1] = ch;
        cmd_buf[2] = tv;
        cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
    }
    cmd_buf[0] = APU_W_VOL_PAN;
    cmd_buf[1] = 3;
    cmd_buf[2] = ay_vol_lut(max_noise);
    cmd_buf[3] = 0;
    __apu_write(cmd_buf, 4);
}

static void psg_sync_tone(uint8_t ch) {
    uint16_t per = (uint16_t)((uint16_t)psg_reg[ch] | ((uint16_t)(psg_reg[4 + ch] & 0x0F) << 8));
    cmd_buf[0] = APU_W_PITCH;
    cmd_buf[1] = ch;
    cmd_buf[2] = 0;
    cmd_buf[3] = 0;
    wr32(&cmd_buf[4], ay_phase_inc(per, 0));
    __apu_write(cmd_buf, 8);
}

static void psg_sync_noise(void) {
    uint16_t per = (uint16_t)(psg_reg[9] & 0x1F);
    if (per == 0) per = 1;
    cmd_buf[0] = APU_W_PARAM;
    cmd_buf[1] = 3;
    cmd_buf[2] = APU_P_LFSR_TAP_LO;
    cmd_buf[3] = 0x09; /* 17-bit AY noise polynomial (bits 0^3) */
    cmd_buf[4] = APU_W_PARAM;
    cmd_buf[5] = 3;
    cmd_buf[6] = APU_P_LFSR_WIDTH;
    cmd_buf[7] = 17;
    cmd_buf[8] = APU_W_PITCH;
    cmd_buf[9] = 3;
    cmd_buf[10] = 0;
    cmd_buf[11] = 0;
    wr32(&cmd_buf[12], ay_phase_inc(per, 1));
    __apu_write(cmd_buf, 16);
}

static void psg_env_restart(void) {
    uint8_t shape = (uint8_t)(psg_reg[10] & 0x0F);
    env_holding = 0;
    env_accum = 0;
    if (shape & 4) {
        env_level = 0;
        env_dir = 1;
    } else {
        env_level = 15;
        env_dir = 0;
    }
    psg_sync_vols();
}

static void psg_env_tick_frame(void) {
    uint8_t any_env = (uint8_t)(((psg_reg[11] | psg_reg[12] | psg_reg[13]) >> 4) & 3);
    if (!any_env || env_holding) return;
    uint32_t per = (uint32_t)psg_reg[3] | ((uint32_t)psg_reg[7] << 8);
    if (per == 0) per = 1;
    /* AY envelope clocks at 111,861 / (16 * per) Hz -> steps/frame = 116.5 / per */
    uint32_t thresh = per * 960u;
    env_accum += 111861u;
    uint8_t changed = 0;
    uint8_t guard = 0;
    while (env_accum >= thresh && guard < 16) {
        env_accum -= thresh;
        guard++;
        changed = 1;
        uint8_t shape = (uint8_t)(psg_reg[10] & 0x0F);
        if (env_dir) {
            if (env_level < 15) {
                env_level++;
            } else {
                if (!(shape & 8)) { env_level = 0; env_holding = 1; break; }
                if (shape & 1) {
                    if (shape & 2) env_level = 0;
                    env_holding = 1; break;
                }
                if (shape & 2) { env_dir = 0; env_level = 15; }
                else { env_level = 0; }
            }
        } else {
            if (env_level > 0) {
                env_level--;
            } else {
                if (!(shape & 8)) { env_level = 0; env_holding = 1; break; }
                if (shape & 1) {
                    if (shape & 2) env_level = 15;
                    env_holding = 1; break;
                }
                if (shape & 2) { env_dir = 1; env_level = 0; }
                else { env_level = 15; }
            }
        }
    }
    if (changed) psg_sync_vols();
}

static void apu_init_voices(void) {
    uint8_t ch;
    for (ch = 0; ch < 4; ch++) {
        cmd_buf[0] = APU_W_TRIGGER;
        cmd_buf[1] = ch;
        cmd_buf[2] = (ch < 3) ? APU_SRC_PULSE : APU_SRC_LFSR;
        cmd_buf[3] = 128;
        cmd_buf[4] = 0;
        cmd_buf[5] = 0;
        cmd_buf[6] = 0;
        cmd_buf[7] = 0;
        wr32(&cmd_buf[8], 0);
        cmd_buf[12] = APU_GATE_ON;
        cmd_buf[13] = 15;
        cmd_buf[14] = 0;
        cmd_buf[15] = 0;
        __apu_write(cmd_buf, 16);
    }
    psg_sync_noise();
}

static void intv_init(uint32_t cyc) {
    int i;
    for (i = 0; i < 128; i++) page0_ram[i] = 0;
    for (i = 0; i < 14; i++) psg_reg[i] = 0;
    psg_reg[8] = 0x3F; /* all tone & noise muted */
    stic_disp_en = 0;
    stic_fgbg = 0;
    stic_frame_cnt = 0;
    env_level = 0;
    env_dir = 0;
    env_holding = 1;
    env_accum = 0;
    host_io[0] = 0xFF; /* P1 left controller idle */
    host_io[1] = 0xFF; /* P2 right controller idle */
    host_io[2] = 1;    /* force initial render */
    host_io[4] = 0;
    host_io[5] = 191;
    host_io[6] = 0;
    host_io[7] = 0;
    apu_init_voices();
    next_tick_cyc = cyc + INTV_FRAME_CYCLES;
    mbox.next_event_cyc = next_tick_cyc;
    mbox.ctl_flags = 0;
}

static uint16_t intv_read(uint16_t addr) {
    /* STIC registers $0000-$003F */
    if (addr <= 0x003Fu) {
        if (addr == 0x0021u) {
            /* Reading $0021 switches STIC into Color Stack mode */
            stic_fgbg = 0;
            return 0xFFFFu;
        }
        if (addr == 0x0020u) return 0xFFFFu;
        return rd16(&page0_ram[addr * 2u]);
    }
    /* AY-3-8914 PSG + Hand Controllers $01F0-$01FF */
    if (addr >= 0x01F0u && addr <= 0x01FFu) {
        uint8_t r = (uint8_t)(addr - 0x01F0u);
        if (r == 14) return (uint16_t)host_io[1]; /* $01FE: Right controller */
        if (r == 15) return (uint16_t)host_io[0]; /* $01FF: Left controller */
        return (uint16_t)psg_reg[r];
    }
    return 0xFFFFu;
}

static void intv_write(uint16_t addr, uint16_t val) {
    /* STIC registers $0000-$003F */
    if (addr <= 0x003Fu) {
        if (addr == 0x0020u) {
            /* Writing $0020 enables display for the upcoming frame */
            stic_disp_en = 1;
            return;
        }
        if (addr == 0x0021u) {
            /* Writing $0021 switches STIC into FG/BG mode */
            stic_fgbg = 1;
            return;
        }
        wr16(&page0_ram[addr * 2u], val);
        return;
    }
    /* AY-3-8914 PSG $01F0-$01FD */
    if (addr >= 0x01F0u && addr <= 0x01FDu) {
        uint8_t r = (uint8_t)(addr - 0x01F0u);
        uint8_t v = (uint8_t)(val & 0xFFu);
        psg_reg[r] = v;
        if (r <= 2) {
            psg_sync_tone(r);
        } else if (r >= 4 && r <= 6) {
            psg_sync_tone((uint8_t)(r - 4));
        } else if (r == 8 || r >= 11) {
            psg_sync_vols();
        } else if (r == 9) {
            psg_sync_noise();
        } else if (r == 10) {
            psg_env_restart();
        }
    }
}

static void intv_render_vblank(void) {
    uint8_t flags = 0;
    if (stic_disp_en) flags |= STIC_FLAG_ENABLE;
    if (stic_fgbg)    flags |= STIC_FLAG_FGBG;
    if (host_io[2] & 1) {
        flags |= STIC_FLAG_FORCE;
        host_io[2] = (uint8_t)(host_io[2] & ~1);
    }

    /* 16-byte COPROC_FB_OP_STIC command */
    cmd_buf[0] = FB_OP_STIC;
    cmd_buf[1] = SLOT_PAGE0;     /* sysram_slot */
    wr16(&cmd_buf[2], (uint16_t)((uint32_t)&page0_ram[1024])); /* backtab_off ($0200) */
    cmd_buf[4] = SLOT_GROM_GRAM; /* grom_slot */
    cmd_buf[5] = SLOT_GROM_GRAM; /* gram_slot */
    wr16(&cmd_buf[6], 0u);       /* grom_off */
    wr16(&cmd_buf[8], 2048u);    /* gram_off */
    cmd_buf[10] = SLOT_PAGE0;    /* stic_slot */
    cmd_buf[11] = flags;
    wr16(&cmd_buf[12], (uint16_t)((uint32_t)&page0_ram[0]));   /* stic_off ($0000) */
    wr16(&cmd_buf[14], (uint16_t)((uint32_t)&host_io[4]));
    __fb_draw(cmd_buf, 16);

    /* Display handshake must be re-armed by writing $0020 in the next VBlank ISR */
    stic_disp_en = 0;
    stic_frame_cnt++;
    host_io[7] = stic_frame_cnt;
}

void main(void) {
    while (1) {
        uint32_t op = mbox.op;
        if (op == KIND_READ) {
            mbox.val = (uint32_t)intv_read((uint16_t)mbox.addr);
            mbox.ctl_flags = 0;
        } else if (op == KIND_WRITE) {
            intv_write((uint16_t)mbox.addr, (uint16_t)mbox.val);
            mbox.ctl_flags = 0;
        } else if (op == KIND_TICK) {
            /* Pulse CP1610 INTRM ($1004) and schedule next 60 Hz VBlank first, so a
             * fuel stop inside the render can't drop the interrupt. The schedule is
             * drift-free (+= period); resync only if a whole period was missed. */
            mbox.ctl_flags = 2u;
            next_tick_cyc += INTV_FRAME_CYCLES;
            if ((int)(next_tick_cyc - mbox.total_cycles) <= 0)
                next_tick_cyc = mbox.total_cycles + INTV_FRAME_CYCLES;
            mbox.next_event_cyc = next_tick_cyc;
            intv_render_vblank();
            psg_env_tick_frame();
        } else if (op == KIND_INIT) {
            intv_init(mbox.total_cycles);
        }
        __yield();
    }
}
