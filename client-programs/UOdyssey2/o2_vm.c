/*
 * o2_vm.c — Magnavox Odyssey2 / Philips Videopac G7000 (1978) emulator in vmcc
 *
 * Runs inside the generic COPROC_CMD_VM_STEP (no firmware changes):
 *   - Intel 8048 (MCS-48) interpreter, cycle-counted (1 or 2 cycles per
 *     instruction). One emulated frame is O2_FRAME_CYC = 5,966 cycles
 *     (5.37 MHz / 15 / 60 Hz), of which the last O2_VBL_CYC are VBlank.
 *       * 12-bit PC (11-bit increment, A11 from MB0/MB1 on JMP/CALL, 0 in the ISR),
 *         P1.0-P1.1 cart banking (2K/4K/8K)
 *       * 64 B internal RAM, 8-level stack, 128 B external RAM (P1.4=0)
 *       * Timer (/32 prescaler) and event counter (T1 falling edges), TF/JTF,
 *         external VBlank IRQ ($003) and timer IRQ ($007)
 *   - Intel 8244 VDC (registers at P1.3=0): grid, dots, 12 chars + 4 quads,
 *     4 sprites, collision register $A2, shift-register/noise sound -> APU.
 *
 * Frame loop and fuel (one VM_STEP = at most 65,535 VM steps):
 *   main.c steps the VM with reset_pc = 0, so the VM keeps its own frame loop
 *   and an out-of-fuel step just pauses the VM; the next step continues where
 *   it stopped. Each frame: render the VDC state left by the last VBlank (only
 *   if a VDC register changed), run the active-display slice, raise VBlank,
 *   run the VBlank slice, update sound, __yield(). Rendering is the first thing
 *   after a yield, so it always has the full step's fuel and is never cut off.
 *   A frame whose 8048 code needs more fuel than one step simply spans two or
 *   more steps: the whole machine slows down evenly instead of losing time.
 *
 *   Wait loops are skipped: when a backward branch arrives with the same CPU
 *   state as on its previous arrival (A, PSW, F1, current register bank, and no
 *   writes to memory, ports or timer in between), nothing can change until an
 *   external event (VBlank, timer overflow/tick, IRQ), so time jumps to that
 *   event. Loops that do work (DJNZ delays, memory clears) run normally.
 *
 * T1 is 1 during VBlank and 0 during active display (no per-line HBlank).
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;

/* Arena slots (must match main.c!) */
#define SLOT_VM_CODE   0
#define SLOT_VM_DATA   1
#define SLOT_O2_FONT   2

/* Generic GPU opcodes */
#define FB_OP_CLEAR        0x01
#define FB_OP_RECT         0x02
#define FB_OP_GLYPH_RUN    0x0F
#define FB_OP_BITMAP_SCALE 0x23
#define BMS_FLAGS          0x03  /* COPROC_BMSCALE_FLAG_TRANSP0 | LSB_FIRST, 1bpp */

/* Generic APU opcodes */
#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_SRC_PULSE   1
#define APU_SRC_LFSR    3
#define APU_GATE_ON     1
#define APU_P_DUTY      1
#define APU_P_LFSR_LO   7  /* COPROC_APU_P_LFSR_TAP_LO (4 is P_VOL) */
#define APU_P_LFSR_W    6

/* Timing (8048 machine cycles) */
#define O2_FRAME_CYC  5966
#define O2_VBL_CYC    470
#define O2_ACT_CYC    (O2_FRAME_CYC - O2_VBL_CYC)
#define O2_FRAME_US   16683

/* Host <-> VM Interface (COPROC_CMD_VM_STEP in/out)
 *   host_in[0]: P1 Joystick active-LOW (b0=Up, b1=Right, b2=Down, b3=Left, b4=Fire, b5..7=1)
 *   host_in[1]: P2 Joystick active-LOW (same)
 *   host_in[2]: Keyboard pressed code (0xFF=none; row in b5..3 [0..5], col in b2..0 [0..7])
 *   host_in[3]: ctl_flags: b0=reset_cpu, b1=force_redraw, b2..3=cart_banks(0=2K,1=4K,2=8K) */
uint8_t  host_in[8];

/* host_in[4]: step counter (main.c bumps it every VM_STEP; a change during a
 *             frame means the frame ran out of fuel and continued in a new step)
 * host_status[0..3]: frame_cnt, [4..5]: pc, [6]: vdc[0xAA], [7]: vdc[0xA0] */
uint8_t  host_status[8];

/* Scratch command buffer (4-byte aligned) */
uint32_t cmd_words[8];
#define cmd_buf ((uint8_t *)cmd_words)

/* 8048 program space, in 1 KiB windows each followed by a trap byte (see
 * mcs48_exec): the BIOS ($000-$3FF) and up to eight 1 KiB cart chunks. Chunk k
 * of the cart image starts at o2_cart[k * 1025] (main.c uploads it that way).
 * win[0..3] point at the windows seen at $000/$400/$800/$C00 for the current
 * P1 bank: BIOS, chunk 2b, chunk 2b+1, chunk 2b again (2K window mirror). */
#define CHUNK 1025u
uint8_t  o2_bios[1025];     /* 1 KiB Internal BIOS ROM ($000-$3FF) + trap */
uint8_t  o2_cart[8200];     /* Up to 8 KiB Cartridge ROM, 8 x (1 KiB + trap) */
uint8_t *win[4];

/* Intel 8048 (MCS-48) CPU State */
uint32_t iram_w[16];   /* 64 B internal RAM (word-aligned for the idle check) */
#define iram ((uint8_t *)iram_w)
uint16_t pc;
uint8_t  acc;
uint8_t  psw;     /* b7=CY, b6=AC, b5=F0, b4=BS, b3=1, b2..0=SP */
uint8_t  f1;
uint8_t  dbf;     /* Memory bank flip-flop (0=$000-$7FF, 1=$800-$FFF) */
uint8_t  inte;    /* External VBlank IRQ enable */
uint8_t  tcnti;   /* Timer IRQ enable */
uint8_t  in_irq;
uint8_t  xirq;    /* External /INT asserted (VBlank) */
uint8_t  tirq;    /* Timer overflow IRQ pending */
uint8_t  tf;      /* Timer flag (JTF) */
uint8_t  tmr_run; /* 0 = stopped, 1 = timer (STRT T), 2 = event counter (STRT CNT) */
uint8_t  tmr_v0;  /* timer value at tmr_t0 */
uint8_t  tread;   /* MOV A,T executed since the last idle check */
uint8_t  p1;      /* Port 1 latch (0xFF on reset) */
uint8_t  p2;      /* Port 2 latch (0xFF on reset) */
uint8_t  in_vbl;  /* 1 during VBlank (T1 = 1, VDC status bit 3) */
uint8_t  cart_banks;
uint8_t  map_bank;
uint8_t  vm_inited;
uint8_t  wseq;    /* bumped by writes the idle check can't see in A/PSW/registers */
uint8_t  fx;      /* exec loop stopped early (state change that needs a re-check) */
uint8_t  vdirty;  /* a VDC register that affects the picture changed */
uint8_t  adirty;  /* a sound register changed */
uint32_t rbase;   /* 0 or 24: current register bank in iram */
uint32_t cur_pg;  /* 1 KiB page (PC bits 11..10) the executor is running in */
uint32_t jpg;     /* page base JMP/CALL go to: 2 if A11 = DBF = 1 (not in the ISR), else 0 */
uint32_t now;     /* cycle clock */
uint32_t seg_end; /* cycle at which the running exec segment stops */
uint32_t tmr_t0;  /* cycle base of the running timer */
uint32_t tmr_ovf; /* cycle of the next timer overflow */
int      fx_left;
uint32_t ic_pc, ic_a, ic_r0, ic_r1; /* idle check: state at the last backward branch */
uint32_t frame_cnt;

/* Intel 8244 Audio tracking */
uint8_t  apu_init_mask;
uint8_t  snd_last[4];
int      snd_left_us;

/* Odyssey2 Memories (inside SLOT_VM_DATA -> 0 flash wear) */
uint8_t  eram[128];    /* 128 B External RAM (P1.4=0) */
uint8_t  vdc[256];     /* 256 B Intel 8244 VDC registers (P1.3=0) */

/* Collision register: written select mask, per-frame latch, and the object
 * boxes of the last rendered picture. */
uint8_t  col_sel;
uint8_t  col_valid;
uint8_t  sp_x0[4], sp_x1[4], sp_y0[4], sp_y1[4];
uint8_t  ch_x[28], ch_y[28];  /* 12 chars + 16 quad chars, 8x8 boxes, ch_y=255 hidden */

/* Display-list scratch: the background (clear, dots, grid bars) is built and
 * drawn first, then the foreground (quads, chars, sprites) is built in the same
 * buffer and drawn with a second __fb_draw. 548 B holds the clear, all dots and
 * 32 grid rects; a busier grid is flushed in parts. */
#define DL_SIZE 548
uint8_t  dl[DL_SIZE];
uint32_t dl_pos;

static void wr16(uint8_t *p, uint32_t v) {
    p[0] = v;
    p[1] = v >> 8;
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = v;
    p[1] = v >> 8;
    p[2] = v >> 16;
    p[3] = v >> 24;
}

/* =========================================================================
 * Intel 8244 24-Bit Shift-Register & Noise Audio ($A7-$AA) -> Generic APU
 * Synced once per frame (end of VBlank) when a sound register changed.
 * ========================================================================= */
static void o2_sync_audio(void) {
    uint8_t ctl = vdc[0xAA];
    if (ctl == snd_last[3] && vdc[0xA7] == snd_last[0] &&
        vdc[0xA8] == snd_last[1] && vdc[0xA9] == snd_last[2]) return;
    snd_last[0] = vdc[0xA7]; snd_last[1] = vdc[0xA8]; snd_last[2] = vdc[0xA9]; snd_last[3] = ctl;
    uint8_t en  = (uint8_t)((ctl & 0x80u) != 0u);
    uint8_t vol = (uint8_t)(ctl & 0x0Fu);

    /* A one-shot (non-looping) pattern stops after one 24-bit pass. */
    if ((ctl & 0xC0u) == 0x80u) snd_left_us = (ctl & 0x20u) ? 6103 : 24415;
    else snd_left_us = 0;

    if (!en || vol == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        cmd_buf[4] = APU_W_VOL_PAN; cmd_buf[5] = 1u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        __apu_write(cmd_buf, 8);
        return;
    }

    uint8_t noise = (uint8_t)((ctl & 0x10u) != 0u);
    uint32_t sclk = (ctl & 0x20u) ? 3933u : 983u; /* 8244 shift clocks */
    uint32_t pat  = (uint32_t)vdc[0xA7] | ((uint32_t)vdc[0xA8] << 8) | ((uint32_t)vdc[0xA9] << 16);

    /* Count 0->1 transitions in the 24-bit pattern to get the fundamental. */
    uint32_t edges = 0u;
    uint32_t prev  = (pat >> 23) & 1u;
    uint32_t b;
    for (b = 0u; b < 24u; b++) {
        uint32_t cur = (pat >> b) & 1u;
        if (cur && !prev) edges++;
        prev = cur;
    }
    if (edges == 0u) edges = 1u;
    uint32_t hz = (sclk * edges) / 24u;
    if (hz < 45u) hz = 45u;
    if (hz > 4200u) hz = 4200u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(vol * 14u);

    if (noise) {
        /* Mute tone voice 0, drive LFSR voice 1 */
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        uint32_t nhz = (ctl & 0x20u) ? 2600u : 850u;
        uint32_t npinc = nhz * 272974u;
        if ((apu_init_mask & 2u) == 0u) {
            apu_init_mask |= 2u;
            cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 1u; cmd_buf[2] = APU_SRC_LFSR; cmd_buf[3] = 128u;
            cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
            wr32(&cmd_buf[8], npinc);
            cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
            __apu_write(cmd_buf, 16);
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 1u; cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09u;
            cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = 1u; cmd_buf[6] = APU_P_LFSR_W;  cmd_buf[7] = 17u;
            __apu_write(cmd_buf, 8);
        }
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 1u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr32(&cmd_buf[4], npinc);
        cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 1u; cmd_buf[10] = v8; cmd_buf[11] = 0u;
        __apu_write(cmd_buf, 12);
    } else {
        /* Mute noise voice 1, drive PULSE voice 0 */
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 1u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        if ((apu_init_mask & 1u) == 0u) {
            apu_init_mask |= 1u;
            cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 0u; cmd_buf[2] = APU_SRC_PULSE; cmd_buf[3] = 128u;
            cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
            wr32(&cmd_buf[8], pinc);
            cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
            __apu_write(cmd_buf, 16);
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 0u; cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = 128u;
            __apu_write(cmd_buf, 4);
        }
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr32(&cmd_buf[4], pinc);
        cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 0u; cmd_buf[10] = v8; cmd_buf[11] = 0u;
        __apu_write(cmd_buf, 12);
    }
}

/* =========================================================================
 * Program space mapping (BIOS + P1-selected cart bank)
 * ========================================================================= */
static void o2_map_rom(void) {
    uint32_t bank = (~p1) & 3u;
    uint32_t c0 = 0u;
    if (cart_banks == 1u) c0 = (bank & 1u) << 1;
    else if (cart_banks >= 2u) c0 = bank << 1;
    win[0] = o2_bios;
    win[1] = &o2_cart[c0 * CHUNK];          /* $400-$7FF */
    win[2] = &o2_cart[(c0 + 1u) * CHUNK];   /* $800-$BFF */
    win[3] = win[1];                        /* $C00-$FFF */
    map_bank = bank;
}

static void p1_written(void) {
    if (cart_banks != 0u && (((~p1) & 3u) != map_bank)) o2_map_rom();
    wseq++;
}

static void set_jpg(void) {
    jpg = (dbf && !in_irq) ? 2u : 0u;
}

/* =========================================================================
 * Collision register ($A2)
 *   bits: 0-3 sprites 0-3, 4 vertical grid, 5 horizontal grid + dots, 7 chars.
 *   Write = select mask; read = objects that overlapped a selected object in
 *   the last displayed frame (mask 0: every object involved in any overlap,
 *   which the clean-room carts rely on). Read clears the latch until the next
 *   frame. Bounding boxes, not pixels: sprite and char boxes come from the last
 *   render; the grid is tested as bars of the current grid registers.
 *   Char-vs-grid overlaps are not detected.
 * ========================================================================= */
static uint32_t ovl(uint32_t ax0, uint32_t ax1, uint32_t ay0, uint32_t ay1,
                    uint32_t bx0, uint32_t bx1, uint32_t by0, uint32_t by1) {
    return (ax0 <= bx1 && ax1 >= bx0 && ay0 <= by1 && ay1 >= by0) ? 1u : 0u;
}

static uint32_t spr_vs_grid(uint32_t s) {
    uint32_t ctl = vdc[0xA0];
    uint32_t m = 0u, r, c;
    uint32_t x0 = sp_x0[s], x1 = sp_x1[s], y0 = sp_y0[s], y1 = sp_y1[s];
    if ((ctl & 0x08u) == 0u) return 0u;
    uint32_t hh = (ctl & 0x04u) ? 22u : 3u;
    for (r = 0u; r < 9u; r++) {
        uint32_t gy = 8u + r * 22u;
        if (gy > y1 || gy + hh - 1u < y0) continue;
        for (c = 0u; c < 9u; c++) {
            uint32_t gx = 8u + c * 16u;
            if (gx > x1 || gx + 17u < x0) continue;
            if (r < 8u) { if (vdc[0xC0u + c] & (1u << r)) m |= 0x20u; }
            else if (vdc[0xD0u + c] & 1u) m |= 0x20u;
        }
    }
    for (c = 0u; c < 10u; c++) {
        uint32_t gx = 8u + c * 16u;
        uint32_t b = vdc[0xE0u + c];
        if (!b || gx > x1 || gx + 1u < x0) continue;
        for (r = 0u; r < 8u; r++) {
            uint32_t gy = 8u + r * 22u;
            if ((b & (1u << r)) && gy <= y1 && gy + 23u >= y0) m |= 0x10u;
        }
    }
    return m;
}

static uint32_t col_read(void) {
    uint32_t ov[8];
    uint32_t s, q, k, res = 0u, any = 0u;
    for (k = 0u; k < 8u; k++) ov[k] = 0u;
    for (s = 0u; s < 4u; s++) {
        if (sp_x0[s] > sp_x1[s]) continue;
        for (q = s + 1u; q < 4u; q++) {
            if (sp_x0[q] > sp_x1[q]) continue;
            if (ovl(sp_x0[s], sp_x1[s], sp_y0[s], sp_y1[s], sp_x0[q], sp_x1[q], sp_y0[q], sp_y1[q])) {
                ov[s] |= 1u << q; ov[q] |= 1u << s;
            }
        }
        for (k = 0u; k < 28u; k++) {
            if (ch_y[k] == 255u) continue;
            if (ovl(sp_x0[s], sp_x1[s], sp_y0[s], sp_y1[s], ch_x[k], ch_x[k] + 7u, ch_y[k], ch_y[k] + 7u)) {
                ov[s] |= 0x80u; ov[7] |= 1u << s; break;
            }
        }
        uint32_t g = spr_vs_grid(s);
        ov[s] |= g;
        if (g & 0x10u) ov[4] |= 1u << s;
        if (g & 0x20u) ov[5] |= 1u << s;
    }
    for (k = 0u; k < 8u; k++) {
        if (ov[k]) any |= (1u << k) | ov[k];
        if (col_sel & (1u << k)) res |= ov[k];
    }
    return col_sel ? res : any;
}

/* =========================================================================
 * External bus (MOVX): 8244 VDC when P1.3 = 0, external RAM when P1.4 = 0
 * ========================================================================= */
static uint32_t ext_rd(uint32_t addr) {
    if ((p1 & 0x08u) == 0u) {
        if (addr == 0xA1u) return in_vbl ? 0x08u : 0x00u; /* status: b3 = VBlank */
        if (addr == 0xA2u) {                              /* collisions, read clears */
            uint32_t c = col_valid ? col_read() : 0u;
            col_valid = 0u;
            return c;
        }
        if (addr == 0xA4u) return frame_cnt & 0xFFu;
        if (addr == 0xA5u) return (frame_cnt * 7u) & 0xFFu;
        return vdc[addr];
    }
    if ((p1 & 0x10u) == 0u) return eram[addr & 0x7Fu];
    return 0xFFu;
}

static void ext_wr(uint32_t addr, uint32_t val) {
    wseq++;
    if ((p1 & 0x08u) == 0u) {
        if (addr == 0xA2u) col_sel = val;
        else if (vdc[addr] != val) {
            vdc[addr] = val;
            if (addr >= 0xA7u && addr <= 0xAAu) adirty = 1u;
            else if (addr < 0xA1u || addr == 0xA3u || addr >= 0xC0u) vdirty = 1u;
        }
    }
    if ((p1 & 0x10u) == 0u) eram[addr & 0x7Fu] = val;
}

static uint32_t port_in_p2(void) {
    /* Odyssey2 P2 keyboard scan / joystick select:
     *   - P1.2 == 0: P2.0..2 selects keyboard row (0..5), column in P2.5..7, P2.4=0 if pressed
     *   - P1.2 == 1 and P2.0..2 == 0/1: P1/P2 joystick in bits 0..4 (active-LOW) */
    uint32_t row = p2 & 7u;
    if ((p1 & 0x04u) == 0u) {
        uint32_t kc = host_in[2];
        if (kc != 0xFFu && ((kc >> 3) & 7u) == row) return ((kc & 7u) << 5) | (p2 & 0x0Fu);
        return 0xF0u | (p2 & 0x0Fu);
    }
    if (row == 0u) return host_in[0] | 0xE0u;
    if (row == 1u) return host_in[1] | 0xE0u;
    return p2;
}

static uint32_t port_in_bus(void) {
    /* Joystick read via INS A,BUS */
    uint32_t sel = p2 & 7u;
    if (sel == 0u) return host_in[0] | 0xE0u;
    if (sel == 1u) return host_in[1] | 0xE0u;
    return 0xFFu;
}

/* =========================================================================
 * Timer / event counter
 * ========================================================================= */
static void tmr_rebase(uint32_t t0, uint32_t v0) {
    tmr_t0 = t0; tmr_v0 = v0;
    tmr_ovf = t0 + ((256u - (v0 & 0xFFu)) << 5);
}

static uint32_t tmr_value(uint32_t t) {
    if (tmr_run == 1u) return (tmr_v0 + ((t - tmr_t0) >> 5)) & 0xFFu;
    return tmr_v0;
}

static void tmr_overflow(void) {
    tf = 1u;
    if (tcnti) tirq = 1u;
}

/* cycle clock inside the running exec segment */
#define CUR_CYC(left) (seg_end - (uint32_t)(left))

static int tmr_op(uint32_t op, int left) {
    uint32_t t = CUR_CYC(left);
    uint32_t v = tmr_value(t);
    wseq++;
    if (op == 0x62u) {                    /* MOV T,A: keep the prescaler phase */
        if (tmr_run == 1u) tmr_rebase(t - ((t - tmr_t0) & 31u), acc);
        else tmr_v0 = acc;
    } else if (op == 0x55u) {             /* STRT T: prescaler cleared */
        tmr_run = 1u; tmr_rebase(t, v);
    } else if (op == 0x45u) {             /* STRT CNT */
        tmr_run = 2u; tmr_v0 = v;
    } else {                              /* STOP TCNT */
        tmr_run = 0u; tmr_v0 = v;
    }
    fx = 1u; fx_left = left;              /* overflow point moved: re-plan the segment */
    return 0;
}

/* =========================================================================
 * Idle-loop check, called on a taken backward branch to target t.
 * Returns the remaining segment cycles (0 = skip to the end of the segment).
 * ========================================================================= */
static int idle_chk(uint32_t t, int left) {
    uint32_t a = (uint32_t)acc | ((uint32_t)psw << 8) | ((uint32_t)wseq << 16) | ((uint32_t)f1 << 24);
    uint32_t *r = (uint32_t *)&iram[rbase];
    uint32_t r0 = r[0], r1 = r[1];
    if (t == ic_pc && a == ic_a && r0 == ic_r0 && r1 == ic_r1) {
        if (tread && tmr_run == 1u) {      /* loop polls MOV A,T: stop at the next tick */
            uint32_t n = 32u - ((CUR_CYC(left) - tmr_t0) & 31u);
            tread = 0u;
            if ((int)n < left) return left - (int)n;
        }
        tread = 0u;
        return 0;
    }
    ic_pc = t; ic_a = a; ic_r0 = r0; ic_r1 = r1; tread = 0u;
    return left;
}

/* =========================================================================
 * Intel 8048 (MCS-48) instruction executor: runs until `cyc` cycles are used
 * (or an instruction asks for a re-check). Returns the leftover cycles (<= 0
 * when the segment ran out, or the unused ones when it stopped early).
 *
 * pp points at the next program byte inside the current 1 KiB window `romp`
 * (page cur_pg), so PC = cur_pg << 10 | (pp - romp). The byte after each
 * window is the trap opcode 0x01 (illegal on the 8048): running into it moves
 * to the next page of the same 2 KiB half, wrapping $7FF -> $000 and
 * $FFF -> $800 (A11 is not incremented). Block temporaries are shared
 * function locals (t, v, m) to keep the VM stack frame small; rarely used
 * opcode groups share one body and read the opcode back from pp[-1].
 * ========================================================================= */
#define OPND      (*pp)
#define OFS       ((uint32_t)(pp - romp))
#define OP        ((uint32_t)pp[-1])
#define RN        rp[pp[-1] & 7u]
#define C2        cyc--
#define IRI(i)    iram[rp[i] & 0x3Fu]
#define CY        ((uint32_t)(psw >> 7))
#define FORCE_EXIT do { fx = 1u; fx_left = cyc; cyc = 0; } while (0)
#define JCC(cond) if (cond) goto pj_take; goto pj_skip;
#define ADDV(val, cin) do { v = (val); t = (cin); \
        psw = (psw & 0x3Fu) | (((acc + v + t) >> 1) & 0x80u) | ((((acc & 0xFu) + (v & 0xFu) + t) << 2) & 0x40u); \
        acc = acc + v + t; } while (0)
#define NEWRB() do { rbase = (psw & 0x10u) ? 24u : 0u; rp = &iram[rbase]; } while (0)
#define POPPC(restore) do { t = (psw - 1u) & 7u; m = &iram[8u + (t << 1)]; v = m[1]; \
        if (restore) psw = (v & 0xF0u) | 0x08u | t; else psw = (psw & 0xF8u) | t; \
        cur_pg = (v >> 2) & 3u; romp = win[cur_pg]; pp = romp + (m[0] | ((v & 0x03u) << 8)); \
        C2; } while (0)
#define CASE8(b)  case (b): case (b) + 1: case (b) + 2: case (b) + 3: \
                  case (b) + 4: case (b) + 5: case (b) + 6: case (b) + 7:
#define CASE8S(s) case 0x00u + (s): case 0x20u + (s): case 0x40u + (s): case 0x60u + (s): \
                  case 0x80u + (s): case 0xA0u + (s): case 0xC0u + (s): case 0xE0u + (s):
#define REG8(b, M) case (b): M(0); break; case (b) + 1: M(1); break; \
        case (b) + 2: M(2); break; case (b) + 3: M(3); break; \
        case (b) + 4: M(4); break; case (b) + 5: M(5); break; \
        case (b) + 6: M(6); break; case (b) + 7: M(7); break;
#define IND2(b, M) case (b): M(0); break; case (b) + 1: M(1); break;

#define M_INC_R(n)   rp[n]++
#define M_ADD_R(n)   ADDV(rp[n], 0u)
#define M_MOV_R_A(n) rp[n] = acc
#define M_MOV_R_N(n) { rp[n] = OPND; pp++; C2; }
#define M_DEC_R(n)   rp[n]--
#define M_DJNZ(n)    { if (--rp[n]) goto pj_loop; goto pj_skip; }
#define M_MOV_A_R(n) acc = rp[n]
#define M_INC_I(i)   { IRI(i)++; wseq++; }
#define M_XCH_I(i)   { m = &IRI(i); t = acc; acc = *m; *m = t; wseq++; }
#define M_XCHD_I(i)  { m = &IRI(i); t = acc & 0x0Fu; acc = (acc & 0xF0u) | (*m & 0x0Fu); \
                       *m = (*m & 0xF0u) | t; wseq++; }
#define M_ORL_I(i)   acc |= IRI(i)
#define M_ANL_I(i)   acc &= IRI(i)
#define M_ADD_I(i)   ADDV(IRI(i), 0u)
#define M_ADDC_I(i)  ADDV(IRI(i), CY)
#define M_MOVX_RD(i) { acc = ext_rd(rp[i]); C2; }
#define M_MOVX_WR(i) { ext_wr(rp[i], acc); C2; }
#define M_MOV_I_A(i) { IRI(i) = acc; wseq++; }
#define M_MOV_I_N(i) { IRI(i) = OPND; pp++; wseq++; C2; }
#define M_XRL_I(i)   acc ^= IRI(i)
#define M_MOV_A_I(i) acc = IRI(i)

static int mcs48_exec(int cyc) {
    uint8_t *romp, *pp, *m;
    uint8_t *rp = &iram[rbase];
    uint16_t t, v;   /* not register candidates: keep r8-r11 for pp, romp, rp, cyc */
    cur_pg = (pc >> 10) & 3u;
    romp = win[cur_pg];
    pp = romp + (pc & 0x3FFu);
    while (cyc > 0) {
        cyc--;
        switch (*pp++) {
        case 0x00: break;                                           /* NOP */
        case 0x01:                                                  /* trap: end of a 1 KiB window */
            if (pp == romp + CHUNK) { cur_pg ^= 1u; romp = win[cur_pg]; pp = romp; cyc++; }
            break;                                                  /* else: illegal, 1-cycle NOP */
        case 0x02: C2; break;                                       /* OUTL BUS,A (no bus latch) */
        case 0x03: ADDV(OPND, 0u); pp++; C2; break;                 /* ADD A,#n */
        case 0x05: inte = 1u; wseq++; FORCE_EXIT; break;            /* EN I */
        case 0x07: acc--; break;                                    /* DEC A */
        case 0x08: acc = port_in_bus(); C2; break;                  /* INS A,BUS */
        case 0x09: acc = p1; C2; break;                             /* IN A,P1 */
        case 0x0A: acc = port_in_p2(); C2; break;                   /* IN A,P2 */
        case 0x0C: case 0x0D: case 0x0E: case 0x0F:                 /* MOVD A,Pp (no 8243) */
            acc = 0x0Fu; C2; break;
        IND2(0x10, M_INC_I)                                         /* INC @Ri */
        case 0x13: ADDV(OPND, CY); pp++; C2; break;                 /* ADDC A,#n */
        case 0x15: inte = 0u; wseq++; break;                        /* DIS I */
        case 0x16: if (tf) { tf = 0u; wseq++; goto pj_take; } goto pj_skip; /* JTF */
        case 0x17: acc++; break;                                    /* INC A */
        REG8(0x18, M_INC_R)                                         /* INC Rr */
        IND2(0x20, M_XCH_I)                                         /* XCH A,@Ri */
        case 0x23: acc = OPND; pp++; C2; break;                     /* MOV A,#n */
        case 0x25: tcnti = 1u; wseq++; FORCE_EXIT; break;           /* EN TCNTI */
        case 0x26: goto pj_take;                                    /* JNT0 (T0 = 0) */
        case 0x27: acc = 0u; break;                                 /* CLR A */
        CASE8(0x28) t = acc; acc = RN; RN = t; break;               /* XCH A,Rr */
        IND2(0x30, M_XCHD_I)                                        /* XCHD A,@Ri */
        case 0x35: tcnti = 0u; tirq = 0u; wseq++; break;            /* DIS TCNTI */
        case 0x36: goto pj_skip;                                    /* JT0 */
        case 0x37: acc = ~acc; break;                               /* CPL A */
        case 0x39: p1 = acc; goto p1_chg;                           /* OUTL P1,A */
        case 0x3A: p2 = acc; wseq++; C2; break;                     /* OUTL P2,A */
        case 0x3C: case 0x3D: case 0x3E: case 0x3F: C2; break;      /* MOVD Pp,A */
        IND2(0x40, M_ORL_I)                                         /* ORL A,@Ri */
        case 0x42: acc = tmr_value(CUR_CYC(cyc)); tread = 1u; break;/* MOV A,T */
        case 0x43: acc |= OPND; pp++; C2; break;                    /* ORL A,#n */
        case 0x45: case 0x55: case 0x62: case 0x65:                 /* STRT CNT / STRT T / MOV T,A / STOP TCNT */
            cyc = tmr_op(OP, cyc); break;
        case 0x46: JCC(!in_vbl)                                     /* JNT1 */
        case 0x47: acc = (acc << 4) | (acc >> 4); break;            /* SWAP A */
        CASE8(0x48) acc |= RN; break;                               /* ORL A,Rr */
        IND2(0x50, M_ANL_I)                                         /* ANL A,@Ri */
        case 0x53: acc &= OPND; pp++; C2; break;                    /* ANL A,#n */
        case 0x56: JCC(in_vbl)                                      /* JT1 */
        case 0x57:                                                  /* DA A */
            t = acc;
            if ((t & 0x0Fu) > 9u || (psw & 0x40u)) { t += 6u; if (t > 0xFFu) psw |= 0x80u; t &= 0xFFu; }
            if ((t >> 4) > 9u || (psw & 0x80u)) { t += 0x60u; if (t > 0xFFu) psw |= 0x80u; }
            acc = t;
            break;
        CASE8(0x58) acc &= RN; break;                               /* ANL A,Rr */
        IND2(0x60, M_ADD_I)                                         /* ADD A,@Ri */
        case 0x67: t = psw & 0x80u;                                 /* RRC A */
            psw = (psw & 0x7Fu) | ((acc & 1u) << 7); acc = (acc >> 1) | t; break;
        REG8(0x68, M_ADD_R)                                         /* ADD A,Rr */
        IND2(0x70, M_ADDC_I)                                        /* ADDC A,@Ri */
        case 0x75: break;                                           /* ENT0 CLK */
        case 0x76: JCC(f1)                                          /* JF1 */
        case 0x77: acc = (acc >> 1) | (acc << 7); break;            /* RR A */
        CASE8(0x78) ADDV(RN, CY); break;                            /* ADDC A,Rr */
        IND2(0x80, M_MOVX_RD)                                       /* MOVX A,@Ri */
        case 0x83: POPPC(0); break;                                 /* RET */
        case 0x85: psw &= 0xDFu; break;                             /* CLR F0 */
        case 0x86: JCC(xirq)                                        /* JNI */
        case 0x88: case 0x98: pp++; C2; break;                      /* ORL/ANL BUS,#n */
        case 0x89: p1 |= OPND; pp++; goto p1_chg;                   /* ORL P1,#n */
        case 0x8A: p2 |= OPND; pp++; wseq++; C2; break;             /* ORL P2,#n */
        case 0x8C: case 0x8D: case 0x8E: case 0x8F: C2; break;      /* ORLD Pp,A */
        IND2(0x90, M_MOVX_WR)                                       /* MOVX @Ri,A */
        case 0x93:                                                  /* RETR */
            POPPC(1); NEWRB(); in_irq = 0u; set_jpg(); FORCE_EXIT; break;
        case 0x95: psw ^= 0x20u; break;                             /* CPL F0 */
        case 0x96: JCC(acc != 0u)                                   /* JNZ */
        case 0x97: psw &= 0x7Fu; break;                             /* CLR C */
        case 0x99: p1 &= OPND; pp++; goto p1_chg;                   /* ANL P1,#n */
        case 0x9A: p2 &= OPND; pp++; wseq++; C2; break;             /* ANL P2,#n */
        case 0x9C: case 0x9D: case 0x9E: case 0x9F: C2; break;      /* ANLD Pp,A */
        IND2(0xA0, M_MOV_I_A)                                       /* MOV @Ri,A */
        case 0xA3: acc = romp[(OFS & 0x300u) | acc]; C2; break;     /* MOVP A,@A */
        case 0xA5: f1 = 0u; break;                                  /* CLR F1 */
        case 0xA7: psw ^= 0x80u; break;                             /* CPL C */
        REG8(0xA8, M_MOV_R_A)                                       /* MOV Rr,A */
        IND2(0xB0, M_MOV_I_N)                                       /* MOV @Ri,#n */
        case 0xB3: t = OFS & 0x300u; pp = romp + (t | romp[t | acc]); C2; break; /* JMPP @A */
        case 0xB5: f1 ^= 1u; break;                                 /* CPL F1 */
        case 0xB6: JCC(psw & 0x20u)                                 /* JF0 */
        REG8(0xB8, M_MOV_R_N)                                       /* MOV Rr,#n */
        case 0xC5: psw &= 0xEFu; NEWRB(); wseq++; break;            /* SEL RB0 */
        case 0xC6: JCC(acc == 0u)                                   /* JZ */
        case 0xC7: acc = psw; break;                                /* MOV A,PSW */
        REG8(0xC8, M_DEC_R)                                         /* DEC Rr */
        IND2(0xD0, M_XRL_I)                                         /* XRL A,@Ri */
        case 0xD3: acc ^= OPND; pp++; C2; break;                    /* XRL A,#n */
        case 0xD5: psw |= 0x10u; NEWRB(); wseq++; break;            /* SEL RB1 */
        case 0xD7: psw = acc | 0x08u; NEWRB(); break;               /* MOV PSW,A */
        CASE8(0xD8) acc ^= RN; break;                               /* XRL A,Rr */
        case 0xE3: acc = o2_bios[0x300u | acc]; C2; break;          /* MOVP3 A,@A */
        case 0xE5: dbf = 0u; set_jpg(); wseq++; break;              /* SEL MB0 */
        case 0xE6: JCC(!(psw & 0x80u))                              /* JNC */
        case 0xE7: acc = (acc << 1) | (acc >> 7); break;            /* RL A */
        REG8(0xE8, M_DJNZ)                                          /* DJNZ Rr,addr */
        IND2(0xF0, M_MOV_A_I)                                       /* MOV A,@Ri */
        case 0xF5: dbf = 1u; set_jpg(); wseq++; break;              /* SEL MB1 */
        case 0xF6: JCC(psw & 0x80u)                                 /* JC */
        case 0xF7: t = CY;                                          /* RLC A */
            psw = (psw & 0x7Fu) | (acc & 0x80u); acc = (acc << 1) | t; break;
        REG8(0xF8, M_MOV_A_R)                                       /* MOV A,Rr */
        CASE8S(0x12) JCC(acc & (1u << (OP >> 5)))                   /* JB0..JB7 */
        CASE8S(0x04)                                                /* JMP addr11 */
            t = ((OP & 0xE0u) << 3) | OPND;
            v = jpg + (t >> 10);
            if (v == cur_pg && (t & 0x3FFu) < OFS) cyc = idle_chk(t | (v << 10), cyc);
            cur_pg = v; romp = win[v]; pp = romp + (t & 0x3FFu); C2; break;
        CASE8S(0x14)                                                /* CALL addr11 */
            v = (cur_pg << 10) + OFS + 1u;                          /* return address */
            v = (v & 0x7FFu) | ((cur_pg & 2u) << 10);
            t = psw & 7u; m = &iram[8u + (t << 1)];
            m[0] = v; m[1] = (v >> 8) | (psw & 0xF0u);
            psw = (psw & 0xF8u) | ((t + 1u) & 7u);
            t = ((OP & 0xE0u) << 3) | OPND;
            cur_pg = jpg + (t >> 10); romp = win[cur_pg]; pp = romp + (t & 0x3FFu); C2; break;
        default: break;                                             /* undefined: 1-cycle NOP */

        /* shared tails (reached by goto only) */
        pj_take:                                                    /* conditional page jump taken */
            t = (OFS & 0x300u) | OPND;
            if (t < OFS) cyc = idle_chk(t | (cur_pg << 10), cyc);
            pp = romp + t; C2; break;
        pj_loop:                                                    /* DJNZ taken (never idle) */
            pp = romp + ((OFS & 0x300u) | OPND); C2; break;
        pj_skip:                                                    /* not taken: skip operand */
            pp++; C2; break;
        p1_chg:                                                     /* P1 written: bank may change */
            t = OFS; p1_written(); romp = win[cur_pg]; pp = romp + t; C2; break;
        }
    }
    pc = (cur_pg << 10) | OFS;
    if (fx) { fx = 0u; cyc = fx_left; }
    return cyc;
}

/* =========================================================================
 * Intel 8244 VDC renderer (grid + dots + chars + quads + 4 sprites -> 160x192)
 * Display lists are built in persistent buffers and sent in a few __fb_draw
 * calls; sprites are drawn straight from vdc[$80-$9F] with 1bpp BITMAP_SCALE.
 * ========================================================================= */
static void dl_flush(void) {
    if (dl_pos) { __fb_draw(dl, dl_pos); dl_pos = 0u; }
}

static void rect_add(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t col) {
    uint8_t *p;
    if (dl_pos + 10u > DL_SIZE) dl_flush();
    p = &dl[dl_pos];                 /* all grid coords < 256 and on screen */
    p[0] = FB_OP_RECT; p[1] = col;
    p[2] = x; p[3] = 0u; p[4] = y; p[5] = 0u;
    p[6] = w; p[7] = 0u; p[8] = h; p[9] = 0u;
    dl_pos += 10u;
}

/* GLYPH_RUN header from SLOT_O2_FONT, 8x8 glyphs, transparent background */
static uint8_t *glyph_hdr(uint32_t col, uint32_t x, uint32_t y, uint32_t stride, uint32_t count) {
    uint8_t *p = &dl[dl_pos];
    p[0] = FB_OP_GLYPH_RUN; p[1] = SLOT_O2_FONT; p[2] = col; p[3] = 0u;
    p[4] = 8u; p[5] = 8u; p[6] = stride; p[7] = 0u; p[8] = 8u; p[9] = 0u;
    p[10] = x; p[11] = 0u; p[12] = y; p[13] = 0u; p[14] = count;
    dl_pos += 15u + count;
    return p + 15;
}

static void render_8244_frame(void) {
    uint32_t ctl  = vdc[0xA0];
    uint32_t cols = vdc[0xA3];
    uint32_t gcol = (cols & 7u) | ((cols & 0x40u) ? 8u : 0u);
    uint32_t c, r, s;
    uint8_t *p;

    /* 1. Background clear */
    dl[0] = FB_OP_CLEAR;
    dl[1] = (cols >> 3) & 7u;
    dl_pos = 2u;

    /* 2. Grid dots ($A0 bit 6): 9 rows of 10 dots, before the bars (same colour) */
    if (ctl & 0x40u) {
        for (r = 0u; r < 9u; r++) {
            p = glyph_hdr(gcol, 8u, 8u + r * 22u, 16u, 10u);
            for (c = 0u; c < 10u; c++) p[c] = 63u;
        }
    }

    /* 3. 9x8 playfield grid ($C0-$E9), contiguous runs merged */
    if (ctl & 0x08u) {
        uint32_t fill = (ctl & 0x04u) ? 1u : 0u;
        uint32_t h_any = vdc[0xC0] | vdc[0xC1] | vdc[0xC2] | vdc[0xC3] |
                         vdc[0xC4] | vdc[0xC5] | vdc[0xC6] | vdc[0xC7] | vdc[0xC8];
        for (r = 0u; r < 8u; r++) {
            uint32_t mask = 1u << r;
            if ((h_any & mask) == 0u) continue;
            c = 0u;
            while (c < 9u) {
                if ((vdc[0xC0u + c] & mask) == 0u) { c++; continue; }
                uint32_t st = c;
                while (c < 9u && (vdc[0xC0u + c] & mask) != 0u) c++;
                rect_add(8u + st * 16u, 8u + r * 22u, (c - st) * 16u + (fill ? 0u : 2u), fill ? 22u : 3u, gcol);
            }
        }
        c = 0u;
        while (c < 9u) {
            if ((vdc[0xD0u + c] & 1u) == 0u) { c++; continue; }
            uint32_t st = c;
            while (c < 9u && (vdc[0xD0u + c] & 1u) != 0u) c++;
            rect_add(8u + st * 16u, 184u, (c - st) * 16u + 2u, 3u, gcol);
        }
        for (c = 0u; c < 10u; c++) {
            uint32_t b = vdc[0xE0u + c];
            if (!b) continue;
            uint32_t gx = 8u + c * 16u;
            if (b == 0xFFu) { rect_add(gx, 8u, 2u, 178u, gcol); continue; }
            r = 0u;
            while (r < 8u) {
                if ((b & (1u << r)) == 0u) { r++; continue; }
                uint32_t st = r;
                while (r < 8u && (b & (1u << r)) != 0u) r++;
                rect_add(gx, 8u + st * 22u, 2u, (r - st) * 22u + 2u, gcol);
            }
        }
    }
    dl_flush();

    /* 4. Foreground ($A0 bit 5): 4 quads, 12 chars, 4 sprites (max 444 B) */
    for (s = 0u; s < 4u; s++) { sp_x0[s] = 255u; sp_x1[s] = 0u; sp_y0[s] = 255u; sp_y1[s] = 0u; }
    for (c = 0u; c < 28u; c++) ch_y[c] = 255u;
    if ((ctl & 0x20u) == 0u) return;

    for (c = 0u; c < 4u; c++) {
        uint32_t base = 0x40u + (c << 4);
        uint32_t qy = vdc[base], qx = vdc[base + 1u];
        if (qy >= 192u || qx >= 160u) continue;
        p = glyph_hdr(((vdc[base + 3u] >> 1) & 7u) | 8u, qx, qy, 12u, 4u);
        for (r = 0u; r < 4u; r++) {
            uint32_t off = base + (r << 2);
            uint32_t g = ((vdc[off + 2u] >> 3) | ((vdc[off + 3u] & 1u) << 5)) & 63u;
            p[r] = g;
            if (g != 12u) { ch_x[12u + (c << 2) + r] = qx + r * 12u; ch_y[12u + (c << 2) + r] = qy; }
        }
    }
    for (c = 0u; c < 12u; c++) {
        uint32_t off = 0x10u + (c << 2);
        uint32_t y = vdc[off], x = vdc[off + 1u], attr = vdc[off + 3u];
        uint32_t g = ((vdc[off + 2u] >> 3) | ((attr & 1u) << 5)) & 63u;
        if (y >= 192u || x >= 160u || g == 12u) continue;       /* 12 = space */
        p = glyph_hdr(((attr >> 1) & 7u) | 8u, x, y, 8u, 1u);
        p[0] = g;
        ch_x[c] = x; ch_y[c] = y;
    }
    for (s = 0u; s < 4u; s++) {
        uint32_t sy = vdc[s << 2], sx = vdc[(s << 2) + 1u], sa = vdc[(s << 2) + 2u];
        if (sy >= 192u || sx >= 160u) continue;
        uint32_t dim = (sa & 4u) ? 16u : 8u;
        sp_x0[s] = sx; sp_x1[s] = (sx + dim > 159u) ? 159u : (sx + dim - 1u);
        sp_y0[s] = sy; sp_y1[s] = (sy + dim > 191u) ? 191u : (sy + dim - 1u);
        /* 1bpp BITMAP_SCALE straight from vdc[$80 + 8s], bit 0 = leftmost pixel */
        p = &dl[dl_pos];
        __memop(1, p, 0, 44);
        p[0] = FB_OP_BITMAP_SCALE; p[1] = SLOT_VM_DATA; p[3] = BMS_FLAGS;
        wr16(&p[4], (uint32_t)&vdc[0x80u + (s << 3)]);
        p[6] = 1u; p[8] = 8u; p[10] = 8u;
        p[12] = sx; p[14] = sy; p[16] = dim; p[18] = dim;
        p[29] = ((sa >> 3) & 7u) | 8u;
        dl_pos += 44u;
    }
    dl_flush();
}

/* =========================================================================
 * Reset, slices, frame loop
 * ========================================================================= */
static void o2_reset(void) {
    uint32_t i;
    pc = 0u; acc = 0u; psw = 0x08u; f1 = 0u; dbf = 0u;
    inte = 0u; tcnti = 0u; in_irq = 0u; xirq = 0u; tirq = 0u; tf = 0u;
    tmr_run = 0u; tmr_v0 = 0u; tread = 0u; tmr_t0 = 0u; tmr_ovf = 0u;
    p1 = 0xFFu; p2 = 0xFFu; in_vbl = 0u;
    rbase = 0u; wseq = 0u; fx = 0u; fx_left = 0; now = 0u; seg_end = 0u;
    ic_pc = 0xFFFFFFFFu; ic_a = 0u; ic_r0 = 0u; ic_r1 = 0u;
    cart_banks = (host_in[3] >> 2) & 3u;
    o2_bios[1024] = 0x01u;                 /* trap bytes after each 1 KiB window */
    for (i = 0u; i < 8u; i++) o2_cart[i * CHUNK + 1024u] = 0x01u;
    o2_map_rom();
    set_jpg();
    apu_init_mask = 0u; snd_left_us = 0; adirty = 0u;
    snd_last[0] = 0u; snd_last[1] = 0u; snd_last[2] = 0u; snd_last[3] = 0xFFu;
    frame_cnt = 0u; col_sel = 0u; col_valid = 0u;

    __memop(1, iram, 0, 64);
    __memop(1, eram, 0, 128);
    __memop(1, vdc, 0, 256);
    /* Hide all sprites & characters initially (Y=0xF8) */
    for (i = 0u; i < 4u; i++)  vdc[i << 2] = 0xF8u;
    for (i = 0u; i < 12u; i++) vdc[0x10u + (i << 2)] = 0xF8u;
    for (i = 0u; i < 4u; i++)  vdc[0x40u + (i << 4)] = 0xF8u;
    vdirty = 1u;

    cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    cmd_buf[4] = APU_W_VOL_PAN; cmd_buf[5] = 1u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
    __apu_write(cmd_buf, 8);
    vm_inited = 1u;
}

static void take_irq(uint32_t vec) {
    uint32_t sp = psw & 7u;
    uint8_t *s = &iram[8u + (sp << 1)];
    s[0] = pc;
    s[1] = ((pc >> 8) & 0x0Fu) | (psw & 0xF0u);
    psw = (psw & 0xF8u) | ((sp + 1u) & 7u);
    pc = vec; in_irq = 1u; set_jpg(); wseq++;
    now += 2u;
}

/* Run the 8048 for ncyc cycles, splitting at timer overflows and IRQs. */
static void run_slice(uint32_t ncyc) {
    uint32_t end = now + ncyc;
    while ((int)(end - now) > 0) {
        if (tmr_run == 1u && (int)(now - tmr_ovf) >= 0) { tmr_overflow(); tmr_rebase(tmr_ovf, 0u); }
        if (!in_irq) {
            if (xirq && inte) { xirq = 0u; take_irq(3u); }
            else if (tirq && tcnti) { tirq = 0u; take_irq(7u); }
        }
        int lim = (int)(end - now);
        if (tmr_run == 1u) { int d = (int)(tmr_ovf - now); if (d < lim) lim = d; }
        if (lim <= 0) continue;
        seg_end = now + (uint32_t)lim;
        int left = mcs48_exec(lim);
        now = seg_end - (uint32_t)left;
    }
}

static void frame_end_audio(void) {
    if (adirty) { adirty = 0u; o2_sync_audio(); }
    else if (snd_left_us > 0) {
        snd_left_us -= O2_FRAME_US;
        if (snd_left_us <= 0) { vdc[0xAA] &= 0x7Fu; o2_sync_audio(); }
    }
}

int main(void) {
    uint32_t step0;
    if (!vm_inited || (host_in[3] & 1u)) {
        o2_reset();
        __yield();
    }
    for (;;) {
        step0 = host_in[4];
        /* Picture for this frame = VDC state left by the previous VBlank. */
        if (host_in[3] & 2u) vdirty = 1u;
        if (vdirty) { vdirty = 0u; render_8244_frame(); }
        col_valid = 1u;

        in_vbl = 0u;                       /* active display: T1 = 0 */
        run_slice(O2_ACT_CYC);
        in_vbl = 1u; xirq = 1u;            /* VBlank: T1 = 1, /INT -> $003 */
        run_slice(O2_VBL_CYC);
        in_vbl = 0u; xirq = 0u;
        if (tmr_run == 2u) {               /* event counter: T1 falling edge */
            tmr_v0++;
            if (tmr_v0 == 0u) tmr_overflow();
        }
        frame_end_audio();

        frame_cnt++;
        host_status[0] = frame_cnt;
        host_status[1] = frame_cnt >> 8;
        host_status[2] = frame_cnt >> 16;
        host_status[3] = frame_cnt >> 24;
        host_status[4] = pc;
        host_status[5] = pc >> 8;
        host_status[6] = vdc[0xAA];
        host_status[7] = vdc[0xA0];
        /* Wait for the next VM_STEP only if this frame fit in the current one;
         * a frame that ran out of fuel goes straight on (catch-up, never ahead
         * of the host's 60 Hz). */
        if (host_in[4] == step0) __yield();
    }
    return 0;
}
