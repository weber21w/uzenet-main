/*
 * USG1000 Coprocessor I/O + TMS9918A VDP GPU + SN76489 PSG APU VM (vmcc).
 *
 * Runs on the ESP/WASM coprocessor via Z80 I/O port hooks
 * (COPROC_IO_HOOK_FLAG_Z80_IO) with ZERO per-port AVR traffic:
 *   - Ports $40-$7F (write, canonical $7F): TI SN76489 4-ch PSG -> Coprocessor APU
 *   - Ports $80-$BF (even=$BE Data, odd=$BF Ctrl/Status): TMS9918A VDP
 *   - Ports $C0-$FF (even=$DC P1/P2A, odd=$DD P2B, $DE/$DF PPI): Joypads / PPI
 *   - KIND_TICK (every 59,659 Z80 T-states = 60 Hz NTSC):
 *       * Invokes native GPU COPROC_FB_OP_TMS9918 to render 16-color 4bpp
 *         frame + 32 sprites into packed 160x192 FB and track dirty rows
 *       * Sets VDP status VBlank bit (0x80) and asserts Z80 maskable INT
 *         (IM1 $0038) while VDP R1 bit 5 is enabled
 *       * Pulses Z80 NMI ($0066) when SG-1000 II PAUSE button bit is set
 */
#include "vmcc.h"
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;

/* Arena slot ID for this VM data block (holds 16 KiB TMS9918A VRAM + state) */
#define SLOT_VM_DATA      1

/* Native coprocessor GPU opcode: TMS9918A 16-color 4bpp frame renderer */
#define FB_OP_TMS9918     0x10

/* APU write opcodes */
#define APU_W_TRIGGER     0x01
#define APU_W_PITCH       0x03
#define APU_W_VOL_PAN     0x04
#define APU_W_PARAM       0x05

#define APU_SRC_PULSE     1
#define APU_SRC_LFSR      3
#define APU_GATE_ON       1
#define APU_P_LFSR_WIDTH  6
#define APU_P_LFSR_TAP_LO 7
#define APU_P_LFSR_TAP_HI 8

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ   0
#define KIND_WRITE  1
#define KIND_TICK   2
#define KIND_INIT   3

/* 3,579,545 Hz / 60 Hz = 59,659 Z80 T-states per frame */
#define SG1000_FRAME_CYC  59659u

/* -------------------------------------------------------------------------
 * Shared data layout inside SLOT_VM_DATA (~16,640 bytes total):
 *   Offset 0..16383: 16 KiB TMS9918A VRAM (read directly by COPROC_FB_OP_TMS9918)
 * ------------------------------------------------------------------------- */
uint8_t  vdp_vram[16384];

/* Standard 24-byte IO_HOOK_VM mailbox (coproc_io_vm_mbox_t):
 *   [0] addr           (in: Z80 I/O port 0..255)
 *   [1] val            (in: write byte; out: read byte)
 *   [2] op             (in: 0=READ, 1=WRITE, 2=TICK, 3=INIT)
 *   [3] total_cycles   (in: monotonic Z80 T-state counter)
 *   [4] ctl_flags      (out: bit0=irq_level, bit1=nmi_edge, bit2=trap_host)
 *   [5] next_event_cyc (out: next Z80 T-state for op=2 TICK)
 */
uint32_t io_mbox[6];
uint32_t next_tick;  /* absolute cycle of the next 60 Hz frame tick */

/* Host -> VM input block (written by AVR once per frame via ARENA_LOAD):
 *   [0] joy_a   (active-low port $DC: b0=P1U, b1=P1D, b2=P1L, b3=P1R,
 *                                     b4=P1B1, b5=P1B2, b6=P2U, b7=P2D)
 *   [1] joy_b   (active-low port $DD: b0=P2L, b1=P2R, b2=P2B1, b3=P2B2, b4..7=1)
 *   [2] flags   (bit0 = force full GPU redraw, bit1 = PAUSE NMI edge)
 *   [3..7] reserved
 */
uint8_t  host_in[8];

/* VM -> Host status block (read by AVR once per frame via ARENA_READ):
 *   [0] frame_cnt    (increments every 60 Hz VBlank)
 *   [1] vdp_r1       (VDP register 1: blank/IRQ/mode)
 *   [2] vdp_r7       (VDP register 7: fg/bg colors)
 *   [3] vdp_status   (current VDP status byte)
 *   [4] gpu_spr_stat (written by COPROC_FB_OP_TMS9918: 0x40|5th | 0x20 coll)
 *   [5] gpu_dmin     (written by COPROC_FB_OP_TMS9918: first dirty row, 0xFF=none)
 *   [6] gpu_dmax     (written by COPROC_FB_OP_TMS9918: last dirty row)
 *   [7] gpu_dcnt     (written by COPROC_FB_OP_TMS9918: dirty row count)
 */
uint8_t  host_status[8];

/* TMS9918A VDP internal registers & state */
uint8_t  vdp_regs[8];
uint16_t vdp_addr;
uint8_t  vdp_latch;
uint8_t  vdp_first;
uint8_t  vdp_read_buf;
uint8_t  vdp_status;

/* Intel 8255 PPI Port C (SC-3000 keyboard row select; 7 = SG-1000 joysticks) */
uint8_t  ppi_port_c;

/* SN76489 PSG internal state */
uint16_t psg_div[3];
uint8_t  psg_atten[4];
uint8_t  psg_noise;
uint8_t  psg_latch_ch;
uint8_t  psg_latch_vol;

/* Scratch buffer for __fb_draw() and __apu_write() calls */
uint8_t  cmd_buf[32];

/* 2 dB/step SN76489 attenuation -> APU voice volume */
static uint8_t atten_to_vol(uint8_t atten) {
    uint8_t a = (uint8_t)(atten & 0x0F);
    if (a == 0)  return 240;
    if (a == 1)  return 196;
    if (a == 2)  return 160;
    if (a == 3)  return 132;
    if (a == 4)  return 110;
    if (a == 5)  return 92;
    if (a == 6)  return 76;
    if (a == 7)  return 64;
    if (a == 8)  return 54;
    if (a == 9)  return 46;
    if (a == 10) return 38;
    if (a == 11) return 30;
    if (a == 12) return 24;
    if (a == 13) return 18;
    if (a == 14) return 12;
    return 0;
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

static void sync_irq(uint32_t nmi_edge) {
    uint32_t irq = ((vdp_status & 0x80u) && (vdp_regs[1] & 0x20u)) ? 1u : 0u;
    io_mbox[4] = irq | nmi_edge;
}

static uint32_t sn76489_phase_inc(uint16_t div, int is_noise) {
    if (div == 0) div = 1024;
    if (div < 8) {
        return is_noise ? 0x80000000u : 0u;
    }
    /* f = 3579545 / (32 * div); phase_inc = f / 15734 * 2^32 = (1908446609 / div) << 4 */
    return (uint32_t)((1908446609u / (uint32_t)div) << 4);
}

static void psg_sync_vol(uint8_t ch) {
    cmd_buf[0] = APU_W_VOL_PAN;
    cmd_buf[1] = ch;
    cmd_buf[2] = atten_to_vol(psg_atten[ch]);
    cmd_buf[3] = 0;
    __apu_write(cmd_buf, 4);
}

static void psg_sync_tone(uint8_t ch) {
    uint32_t inc = sn76489_phase_inc(psg_div[ch], 0);
    cmd_buf[0] = APU_W_PITCH;
    cmd_buf[1] = ch;
    cmd_buf[2] = 0;
    cmd_buf[3] = 0;
    wr32(&cmd_buf[4], inc);
    __apu_write(cmd_buf, 8);
}

static void psg_sync_noise(void) {
    uint8_t rate = (uint8_t)(psg_noise & 3);
    uint8_t white = (uint8_t)((psg_noise >> 2) & 1);
    uint16_t div = 16;
    if (rate == 1) div = 32;
    else if (rate == 2) div = 64;
    else if (rate == 3) div = psg_div[2] ? psg_div[2] : 16;

    /* Sega SN76489AN 16-bit LFSR: white noise (taps 0^3) vs periodic pulse (bit 0) */
    cmd_buf[0] = APU_W_PARAM;
    cmd_buf[1] = 3;
    cmd_buf[2] = APU_P_LFSR_TAP_LO;
    cmd_buf[3] = white ? 0x09 : 0x01;
    cmd_buf[4] = APU_W_PARAM;
    cmd_buf[5] = 3;
    cmd_buf[6] = APU_P_LFSR_WIDTH;
    cmd_buf[7] = 16;
    cmd_buf[8] = APU_W_PITCH;
    cmd_buf[9] = 3;
    cmd_buf[10] = 0;
    cmd_buf[11] = 0;
    wr32(&cmd_buf[12], sn76489_phase_inc(div, 1));
    __apu_write(cmd_buf, 16);
}

static void psg_write(uint8_t val) {
    if (val & 0x80) {
        psg_latch_ch = (uint8_t)((val >> 5) & 3);
        psg_latch_vol = (uint8_t)((val >> 4) & 1);
        if (psg_latch_vol) {
            psg_atten[psg_latch_ch] = (uint8_t)(val & 0x0F);
            psg_sync_vol(psg_latch_ch);
        } else if (psg_latch_ch < 3) {
            psg_div[psg_latch_ch] = (uint16_t)((psg_div[psg_latch_ch] & 0x3F0) | (val & 0x0F));
            psg_sync_tone(psg_latch_ch);
            if (psg_latch_ch == 2 && (psg_noise & 3) == 3) psg_sync_noise();
        } else {
            psg_noise = (uint8_t)(val & 0x07);
            psg_sync_noise();
        }
    } else {
        if (psg_latch_vol) {
            psg_atten[psg_latch_ch] = (uint8_t)(val & 0x0F);
            psg_sync_vol(psg_latch_ch);
        } else if (psg_latch_ch < 3) {
            psg_div[psg_latch_ch] = (uint16_t)((psg_div[psg_latch_ch] & 0x00F) | ((uint16_t)(val & 0x3F) << 4));
            psg_sync_tone(psg_latch_ch);
            if (psg_latch_ch == 2 && (psg_noise & 3) == 3) psg_sync_noise();
        } else {
            psg_noise = (uint8_t)(val & 0x07);
            psg_sync_noise();
        }
    }
}

static void apu_init_voices(void) {
    uint8_t ch;
    for (ch = 0; ch < 4; ch++) {
        cmd_buf[0] = APU_W_TRIGGER;
        cmd_buf[1] = ch;
        cmd_buf[2] = (ch < 3) ? APU_SRC_PULSE : APU_SRC_LFSR;
        cmd_buf[3] = 128; /* 50% square duty */
        cmd_buf[4] = 0;
        cmd_buf[5] = 0;
        cmd_buf[6] = 0;   /* muted until PSG write */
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

static void sg1000_init(uint32_t cyc) {
    int i;
    for (i = 0; i < 8; i++) {
        vdp_regs[i] = 0;
        host_status[i] = 0;
    }
    vdp_addr = 0;
    vdp_latch = 0;
    vdp_first = 0;
    vdp_read_buf = 0;
    vdp_status = 0;
    ppi_port_c = 7; /* SG-1000 joystick mode by default */

    host_in[0] = 0xFF;
    host_in[1] = 0xFF;
    host_in[2] = 1; /* force first redraw */

    for (i = 0; i < 3; i++) psg_div[i] = 0;
    for (i = 0; i < 4; i++) psg_atten[i] = 15;
    psg_noise = 0;
    psg_latch_ch = 0;
    psg_latch_vol = 0;

    apu_init_voices();

    io_mbox[4] = 0;
    next_tick = cyc + SG1000_FRAME_CYC;
    io_mbox[5] = next_tick;
}

static void vdp_write_data(uint8_t val) {
    vdp_vram[vdp_addr & 0x3FFF] = val;
    vdp_read_buf = val;
    vdp_addr = (uint16_t)((vdp_addr + 1) & 0x3FFF);
    vdp_latch = 0;
}

static uint8_t vdp_read_data(void) {
    uint8_t out = vdp_read_buf;
    vdp_read_buf = vdp_vram[vdp_addr & 0x3FFF];
    vdp_addr = (uint16_t)((vdp_addr + 1) & 0x3FFF);
    vdp_latch = 0;
    return out;
}

static void vdp_write_ctrl(uint8_t val) {
    if (!vdp_latch) {
        vdp_first = val;
        vdp_latch = 1;
    } else {
        vdp_latch = 0;
        if (val & 0x80) {
            uint8_t reg = (uint8_t)(val & 0x07);
            vdp_regs[reg] = vdp_first;
            if (reg == 1) {
                host_status[1] = vdp_first;
            } else if (reg == 7) {
                host_status[2] = vdp_first;
            }
        } else {
            vdp_addr = (uint16_t)(((uint16_t)(val & 0x3F) << 8) | vdp_first);
            if (!(val & 0x40)) {
                /* Read-ahead preload on VRAM read address setup */
                vdp_read_buf = vdp_vram[vdp_addr & 0x3FFF];
                vdp_addr = (uint16_t)((vdp_addr + 1) & 0x3FFF);
            }
        }
    }
}

static uint8_t vdp_read_status(void) {
    uint8_t s = vdp_status;
    vdp_status = (uint8_t)(vdp_status & 0x1F); /* clear VBlank, 5th spr, collision */
    vdp_latch = 0;
    host_status[3] = vdp_status;
    return s;
}

static void render_vblank(uint32_t cyc) {
    int i;
    uint16_t vram_off   = (uint16_t)(uint32_t)&vdp_vram[0];
    uint16_t status_off = (uint16_t)(uint32_t)&host_status[4];
    uint32_t nmi = 0u;

    /* 16-byte COPROC_FB_OP_TMS9918 command */
    cmd_buf[0] = FB_OP_TMS9918;
    cmd_buf[1] = SLOT_VM_DATA;
    wr16(&cmd_buf[2], vram_off);
    for (i = 0; i < 8; i++) cmd_buf[4 + i] = vdp_regs[i];
    cmd_buf[12] = (uint8_t)(host_in[2] & 1u); /* bit0 = force full redraw */
    cmd_buf[13] = 0;
    wr16(&cmd_buf[14], status_off);
    __fb_draw(cmd_buf, 16);

    if (host_in[2] & 2u) nmi = 2u;
    host_in[2] = (uint8_t)(host_in[2] & ~3u);

    /* Merge sprite flags (5th sprite + collision) and assert VBlank bit 7 */
    vdp_status = (uint8_t)((vdp_status & 0x60) | 0x80 | (host_status[4] & 0x7F));
    host_status[0] = (uint8_t)(host_status[0] + 1);
    host_status[1] = vdp_regs[1];
    host_status[2] = vdp_regs[7];
    host_status[3] = vdp_status;

    /* Assert level-sensitive Z80 INT when R1 bit 5 is set + optional PAUSE NMI */
    sync_irq(nmi);

    /* Schedule next 60 Hz frame tick from the previous one (no drift from handler
     * latency); resync to now only when a whole frame late (reset, fuel loss). */
    next_tick += SG1000_FRAME_CYC;
    if ((int)(next_tick - cyc) <= 0) next_tick = cyc + SG1000_FRAME_CYC;
    io_mbox[5] = next_tick;
}

int main(void) {
    uint32_t port = io_mbox[0] & 0xFFu;
    uint32_t val  = io_mbox[1] & 0xFFu;
    uint32_t op   = io_mbox[2];
    uint32_t cyc  = io_mbox[3];

    if (op == KIND_INIT) {
        sg1000_init(cyc);
        return 0;
    }

    if (op == KIND_TICK) {
        render_vblank(cyc);
        return 0;
    }

    if (op == KIND_WRITE) {
        uint8_t hi = (uint8_t)(port & 0xC0u);
        if (hi == 0x40u) {
            psg_write((uint8_t)val);
        } else if (hi == 0x80u) {
            if (port & 1u) vdp_write_ctrl((uint8_t)val);
            else           vdp_write_data((uint8_t)val);
        } else if (hi == 0xC0u) {
            uint8_t p = (uint8_t)(port & 3u);
            if (p == 2u) {
                ppi_port_c = (uint8_t)val;
            } else if (p == 3u) {
                if (!(val & 0x80u)) {
                    uint8_t bit = (uint8_t)((val >> 1) & 7u);
                    if (val & 1u) ppi_port_c = (uint8_t)(ppi_port_c | (1u << bit));
                    else          ppi_port_c = (uint8_t)(ppi_port_c & ~(1u << bit));
                } else {
                    ppi_port_c = 7u;
                }
            }
        }
        sync_irq(0u);
        return 0;
    }

    /* KIND_READ */
    {
        uint8_t hi = (uint8_t)(port & 0xC0u);
        uint8_t r = 0xFFu;
        if (hi == 0x80u) {
            if (port & 1u) r = vdp_read_status();
            else           r = vdp_read_data();
        } else if (hi == 0xC0u) {
            if ((ppi_port_c & 7u) == 7u) {
                /* Standard Sega SG-1000 joystick ports ($DC even, $DD odd) */
                r = (port & 1u) ? host_in[1] : host_in[0];
            } else {
                r = 0xFFu;
            }
        }
        io_mbox[1] = (uint32_t)r;
        sync_irq(0u);
    }
    return 0;
}
