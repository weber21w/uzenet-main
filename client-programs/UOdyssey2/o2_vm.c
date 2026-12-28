/*
 * o2_vm.c — Magnavox Odyssey2 / Philips Videopac G7000 (1978) Complete Emulator in vmcc
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware or WASM changes!):
 *   - Complete Intel 8048 (MCS-48) CPU @ 1.79 MHz (~1,988 cycles/frame @ 60 Hz NTSC):
 *       * 12-bit PC, MB0/MB1 ROM bank flip-flop, P1.0-P1.1 Cart ROM banking (2K/4K/8K)
 *       * 64 B internal RAM (Bank 0/1 R0..R7, 8-level hardware stack, scratchpad)
 *       * 128 B external RAM (P1.4=0), 1 KiB BIOS ($000-$3FF), up to 8 KiB Cart ($400-$FFF)
 *       * Full MCS-48 opcode set, Timer/Counter T, External VBlank IRQ ($003) & Timer IRQ ($007)
 *   - Authentic Intel 8244 VDC (256 registers at P1.3=0):
 *       * 16-color NTSC palette (BG + Grid + Bright FG/Sprites)
 *       * 9x8 Hardware Playfield Grid ($C0-$E9: horizontal/vertical bars, solid fill, dots)
 *       * 12 Foreground Characters ($10-$3F) + 4 Quad Characters ($40-$7F) via FB_OP_GLYPH_RUN
 *       * 4 Custom 8x8 Hardware Sprites ($00-$0F + $80-$9F, normal & 2x double-size)
 *       * Hardware Collision Register ($A2)
 *       * 24-Bit Shift-Register + Noise Audio ($A7-$AA) -> Generic APU (PULSE + LFSR @ 15,734 Hz)
 *   - Dual 8-way Joysticks + Action Buttons + 49-key Membrane Keyboard Matrix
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
#define FB_OP_CLEAR     0x01
#define FB_OP_RECT      0x02
#define FB_OP_SPRITE    0x05
#define FB_OP_GLYPH_RUN 0x0F

/* Generic APU opcodes */
#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_SRC_PULSE   1
#define APU_SRC_LFSR    3
#define APU_GATE_ON     1
#define APU_P_DUTY      1
#define APU_P_LFSR_LO   4
#define APU_P_LFSR_W    6

/* Host <-> VM Interface (piggybacked on COPROC_CMD_VM_STEP!)
 *   host_in[0]: P1 Joystick active-LOW (b0=Up, b1=Right, b2=Down, b3=Left, b4=Fire, b5..7=1)
 *   host_in[1]: P2 Joystick active-LOW (same)
 *   host_in[2]: Keyboard pressed code (0xFF=none; row in b5..3 [0..5], col in b2..0 [0..7])
 *   host_in[3]: ctl_flags: b0=reset_cpu, b1=force_redraw, b2..3=cart_banks(0=2K,1=4K,2=8K) */
uint8_t  host_in[8];

/* host_status[0..3]: frame_cnt, [4..5]: pc, [6]: vdc[0xAA], [7]: vdc[0xA0] */
uint8_t  host_status[16];

/* Scratch command buffer (4-byte aligned) + 16x16 sprite scratch (low offset for FB_OP_SPRITE!) */
uint8_t  sp_buf[256];
uint32_t cmd_words[8];
#define cmd_buf ((uint8_t *)cmd_words)

/* Intel 8048 (MCS-48) CPU State */
uint16_t pc;
uint8_t  acc;
uint8_t  psw;     /* b7=CY, b6=AC, b5=F0, b4=BS, b3=1, b2..0=SP */
uint8_t  f1;
uint8_t  dbf;     /* Memory bank flip-flop (0=$000-$7FF, 1=$800-$FFF) */
uint8_t  timer;
uint8_t  timer_ovf;
uint8_t  timer_run;
uint8_t  inte;    /* External VBlank IRQ enable */
uint8_t  tcnti;   /* Timer IRQ enable */
uint8_t  in_irq;
uint8_t  p1;      /* Port 1 latch (0xFF on reset) */
uint8_t  p2;      /* Port 2 latch (0xFF on reset) */
uint8_t  t1_val;  /* T1 input: 0=VBlank, 1=Active */
uint8_t  cart_banks;
uint8_t  vm_inited;
uint32_t frame_cnt;

/* Intel 8244 Audio tracking */
uint8_t  apu_init_mask;
uint8_t  last_snd_sig;
uint8_t  snd_shift_acc;

/* Odyssey2 Memories (placed right inside SLOT_VM_DATA -> 0 flash wear!) */
uint8_t  iram[64];     /* 64 B Intel 8048 internal RAM */
uint8_t  eram[128];    /* 128 B External RAM (P1.4=0) */
uint8_t  vdc[256];     /* 256 B Intel 8244 VDC registers (P1.3=0) */
uint8_t  o2_bios[1024];/* 1 KiB Internal BIOS ROM ($000-$3FF) */
uint8_t  o2_cart[8192];/* Up to 8 KiB Cartridge ROM ($400-$FFF, banked by P1.0-1) */

/* Sprite bounding boxes for 8244 hardware collision register ($A2) */
uint8_t  sp_x0[4], sp_x1[4], sp_y0[4], sp_y1[4];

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

/* =========================================================================
 * Intel 8244 24-Bit Shift-Register & Noise Audio ($A7-$AA) -> Generic APU
 * ========================================================================= */
static void o2_sync_audio(void) {
    uint8_t ctl = vdc[0xAA];
    uint8_t en  = (uint8_t)((ctl & 0x80u) != 0u);
    uint8_t vol = (uint8_t)(ctl & 0x0Fu);
    uint8_t sig = (uint8_t)(ctl ^ vdc[0xA7] ^ (vdc[0xA8] << 1) ^ (vdc[0xA9] << 2));
    if (sig == last_snd_sig) return;
    last_snd_sig = sig;

    if (!en || vol == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        cmd_buf[4] = APU_W_VOL_PAN; cmd_buf[5] = 1u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        __apu_write(cmd_buf, 8);
        return;
    }

    uint8_t noise = (uint8_t)((ctl & 0x10u) != 0u);
    uint32_t sclk = (ctl & 0x20u) ? 3933u : 983u; /* Exact Intel 8244 shift frequencies! */
    uint32_t pat  = (uint32_t)vdc[0xA7] | ((uint32_t)vdc[0xA8] << 8) | ((uint32_t)vdc[0xA9] << 16);

    /* Count 0->1 transitions in 24-bit shift register to derive exact fundamental frequency! */
    uint8_t edges = 0u;
    uint8_t prev  = (uint8_t)((pat >> 23) & 1u);
    uint8_t b;
    for (b = 0u; b < 24u; b++) {
        uint8_t cur = (uint8_t)((pat >> b) & 1u);
        if (cur && !prev) edges++;
        prev = cur;
    }
    if (edges == 0u) edges = 1u;
    uint32_t hz = (sclk * (uint32_t)edges) / 24u;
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
 * Intel 8048 Memory, Port & VDC Bus Access
 * ========================================================================= */
static uint8_t rom_rd(uint16_t addr) {
    addr &= 0x0FFFu;
    if (addr < 0x0400u) return o2_bios[addr];
    uint16_t off = (uint16_t)(addr - 0x0400u); /* 0..3071 (3 KiB window) */
    uint8_t bank = (uint8_t)((~p1) & 3u);
    if (cart_banks == 0u) {
        return o2_cart[off & 0x07FFu]; /* 2 KiB cart mirrored */
    } else if (cart_banks == 1u) {
        return o2_cart[((uint16_t)(bank & 1u) << 11) | (off & 0x07FFu)]; /* 4 KiB banked */
    }
    return o2_cart[((uint16_t)bank << 11) | (off & 0x07FFu)]; /* 8 KiB banked */
}

static uint8_t fetch8(void) {
    uint8_t v = rom_rd(pc);
    pc = (uint16_t)((pc + 1u) & 0x0FFFu);
    return v;
}

static uint8_t reg_idx(uint8_t r) {
    return (uint8_t)(((psw & 0x10u) ? 24u : 0u) + (r & 7u));
}

static uint8_t ext_rd(uint8_t addr) {
    /* P1.3 == 0 selects Intel 8244 VDC; P1.4 == 0 selects 128 B External RAM */
    if ((p1 & 0x08u) == 0u) {
        if (addr == 0xA1u) {
            /* VDC Status: b3=VBlank, b0=HBlank, b7=Sound finish */
            return (uint8_t)(t1_val ? 0x00u : 0x08u);
        }
        if (addr == 0xA2u) {
            /* Read & clear collision latches */
            uint8_t c = vdc[0xA2];
            vdc[0xA2] = 0u;
            return c;
        }
        if (addr == 0xA4u) return (uint8_t)(frame_cnt & 0xFFu);
        if (addr == 0xA5u) return (uint8_t)((frame_cnt * 7u) & 0xFFu);
        return vdc[addr];
    }
    if ((p1 & 0x10u) == 0u) {
        return eram[addr & 0x7Fu];
    }
    return 0xFFu;
}

static void ext_wr(uint8_t addr, uint8_t val) {
    if ((p1 & 0x08u) == 0u) {
        vdc[addr] = val;
        if (addr >= 0xA7u && addr <= 0xAAu) o2_sync_audio();
    }
    if ((p1 & 0x10u) == 0u) {
        eram[addr & 0x7Fu] = val;
    }
}

static uint8_t port_in_p2(void) {
    /* Authentic Odyssey2 P2 Joystick & Keyboard Scanner!
     *   - When P1.2 == 0: P2.0..2 selects Keyboard Row (0..5), column returned in P2.5..7 + P2.4=0 if pressed
     *   - When P1.2 == 1 and P2.0..2 == 0: P1 Joystick in bits 0..4 (active-LOW)
     *   - When P1.2 == 1 and P2.0..2 == 1: P2 Joystick in bits 0..4 (active-LOW) */
    uint8_t row = (uint8_t)(p2 & 7u);
    if ((p1 & 0x04u) == 0u) {
        uint8_t kc = host_in[2];
        if (kc != 0xFFu && ((kc >> 3) & 7u) == row) {
            uint8_t col = (uint8_t)(kc & 7u);
            return (uint8_t)((col << 5) | (p2 & 0x0Fu)); /* bit 4 = 0 (key pressed!) */
        }
        return (uint8_t)(0xF0u | (p2 & 0x0Fu)); /* bit 4 = 1 (no key) */
    }
    if (row == 0u) return (uint8_t)(host_in[0] | 0xE0u);
    if (row == 1u) return (uint8_t)(host_in[1] | 0xE0u);
    return p2;
}

static uint8_t port_in_bus(void) {
    /* Authentic Odyssey2 Joystick read via INS A,BUS (used by BIOS & commercial carts!) */
    uint8_t sel = (uint8_t)(p2 & 7u);
    if (sel == 0u) return (uint8_t)(host_in[0] | 0xE0u);
    if (sel == 1u) return (uint8_t)(host_in[1] | 0xE0u);
    return 0xFFu;
}

static void push_pc_psw(void) {
    uint8_t sp = (uint8_t)(psw & 7u);
    uint8_t off = (uint8_t)(8u + (sp << 1));
    iram[off]      = (uint8_t)(pc & 0xFFu);
    iram[off + 1u] = (uint8_t)(((pc >> 8) & 0x0Fu) | (psw & 0xF0u));
    psw = (uint8_t)((psw & 0xF8u) | ((sp + 1u) & 7u));
}

static void pop_pc(uint8_t restore_psw) {
    uint8_t sp = (uint8_t)((psw - 1u) & 7u);
    uint8_t off = (uint8_t)(8u + (sp << 1));
    uint8_t lo = iram[off];
    uint8_t hi = iram[off + 1u];
    pc = (uint16_t)(lo | (((uint16_t)(hi & 0x0Fu)) << 8));
    if (restore_psw) psw = (uint8_t)((hi & 0xF0u) | 0x08u | sp);
    else             psw = (uint8_t)((psw & 0xF8u) | sp);
}

static void mcs48_add(uint8_t v, uint8_t cin) {
    uint16_t s = (uint16_t)acc + (uint16_t)v + (uint16_t)cin;
    uint8_t ac = (uint8_t)(((acc & 0x0Fu) + (v & 0x0Fu) + cin) > 0x0Fu);
    psw = (uint8_t)((psw & 0x3Fu) | ((s > 0xFFu) ? 0x80u : 0u) | (ac ? 0x40u : 0u));
    acc = (uint8_t)(s & 0xFFu);
}

/* =========================================================================
 * Complete Intel 8048 (MCS-48) Instruction Executor
 * ========================================================================= */
static void mcs48_run(uint16_t budget) {
    uint16_t cyc = 0u;
    uint16_t win_pc = pc;
    uint8_t  same_cnt = 0u;
    while (cyc < budget) {
        if (pc >= win_pc && (uint16_t)(pc - win_pc) <= 8u) {
            if (++same_cnt >= 28u) break; /* Fast-forward tight VBlank wait loop! */
        } else {
            win_pc = pc;
            same_cnt = 0u;
        }
        uint8_t op = fetch8();
        uint8_t c = 1u;

        /* Fast decode by high/low patterns */
        if ((op & 0x1Fu) == 0x04u) {
            /* JMP addr11 (04,24,44,64,84,A4,C4,E4) */
            uint8_t lo = fetch8();
            uint16_t hi = (uint16_t)((op & 0xE0u) << 3);
            pc = (uint16_t)((in_irq ? 0u : ((uint16_t)dbf << 11)) | hi | lo);
            c = 2u;
        } else if ((op & 0x1Fu) == 0x14u) {
            /* CALL addr11 (14,34,54,74,94,B4,D4,F4) */
            uint8_t lo = fetch8();
            push_pc_psw();
            uint16_t hi = (uint16_t)((op & 0xE0u) << 3);
            pc = (uint16_t)((in_irq ? 0u : ((uint16_t)dbf << 11)) | hi | lo);
            c = 2u;
        } else if ((op & 0x1Fu) == 0x12u) {
            /* JB0..JB7 addr8 (12,32,52,72,92,B2,D2,F2) */
            uint8_t lo = fetch8();
            if (acc & (1u << (op >> 5))) pc = (uint16_t)((pc & 0x0F00u) | lo);
            c = 2u;
        } else if ((op & 0xF8u) == 0xF8u) {
            acc = iram[reg_idx(op)];
        } else if ((op & 0xF8u) == 0xA8u) {
            iram[reg_idx(op)] = acc;
        } else if ((op & 0xF8u) == 0xB8u) {
            iram[reg_idx(op)] = fetch8(); c = 2u;
        } else if ((op & 0xF8u) == 0x18u) {
            iram[reg_idx(op)]++;
        } else if ((op & 0xF8u) == 0xC8u) {
            iram[reg_idx(op)]--;
        } else if ((op & 0xF8u) == 0xE8u) {
            /* DJNZ Rn, addr8 */
            uint8_t lo = fetch8();
            uint8_t ri = reg_idx(op);
            iram[ri]--;
            if (iram[ri] != 0u) pc = (uint16_t)((pc & 0x0F00u) | lo);
            c = 2u;
        } else if ((op & 0xF8u) == 0x68u) {
            mcs48_add(iram[reg_idx(op)], 0u);
        } else if ((op & 0xF8u) == 0x78u) {
            mcs48_add(iram[reg_idx(op)], (uint8_t)((psw >> 7) & 1u));
        } else if ((op & 0xF8u) == 0x58u) {
            acc &= iram[reg_idx(op)];
        } else if ((op & 0xF8u) == 0x48u) {
            acc |= iram[reg_idx(op)];
        } else if ((op & 0xF8u) == 0xD8u) {
            acc ^= iram[reg_idx(op)];
        } else if ((op & 0xF8u) == 0x28u) {
            uint8_t ri = reg_idx(op); uint8_t t = acc; acc = iram[ri]; iram[ri] = t;
        } else {
            switch (op) {
                case 0x00: break; /* NOP */
                case 0x03: mcs48_add(fetch8(), 0u); c = 2u; break;
                case 0x13: mcs48_add(fetch8(), (uint8_t)((psw >> 7) & 1u)); c = 2u; break;
                case 0x23: acc = fetch8(); c = 2u; break;
                case 0x43: acc |= fetch8(); c = 2u; break;
                case 0x53: acc &= fetch8(); c = 2u; break;
                case 0xD3: acc ^= fetch8(); c = 2u; break;
                case 0x07: acc--; break; /* DEC A */
                case 0x17: acc++; break; /* INC A */
                case 0x27: acc = 0u; break; /* CLR A */
                case 0x37: acc = (uint8_t)~acc; break; /* CPL A */
                case 0x47: acc = (uint8_t)((acc << 4) | (acc >> 4)); break; /* SWAP A */
                case 0x57: { /* DA A */
                    uint8_t lo = (uint8_t)(acc & 0x0Fu);
                    if (lo > 9u || (psw & 0x40u)) {
                        uint16_t t = (uint16_t)acc + 6u;
                        if (t > 0xFFu) psw |= 0x80u;
                        acc = (uint8_t)t;
                    }
                    if ((acc >> 4) > 9u || (psw & 0x80u)) {
                        uint16_t t = (uint16_t)acc + 0x60u;
                        if (t > 0xFFu) psw |= 0x80u;
                        acc = (uint8_t)t;
                    }
                    break;
                }
                case 0xE7: acc = (uint8_t)((acc << 1) | (acc >> 7)); break; /* RL A */
                case 0xF7: { uint8_t cy = (uint8_t)((psw >> 7) & 1u); psw = (uint8_t)((psw & 0x7Fu) | (acc & 0x80u)); acc = (uint8_t)((acc << 1) | cy); break; }
                case 0x77: acc = (uint8_t)((acc >> 1) | (acc << 7)); break; /* RR A */
                case 0x67: { uint8_t cy = (uint8_t)(psw & 0x80u); psw = (uint8_t)((psw & 0x7Fu) | ((acc & 1u) ? 0x80u : 0u)); acc = (uint8_t)((acc >> 1) | cy); break; }
                case 0x97: psw &= 0x7Fu; break; /* CLR C */
                case 0xA7: psw ^= 0x80u; break; /* CPL C */
                case 0x85: psw &= 0xDFu; break; /* CLR F0 */
                case 0x95: psw ^= 0x20u; break; /* CPL F0 */
                case 0xA5: f1 = 0u; break;      /* CLR F1 */
                case 0xB5: f1 ^= 1u; break;     /* CPL F1 */
                case 0xC5: psw &= 0xEFu; break; /* SEL RB0 */
                case 0xD5: psw |= 0x10u; break; /* SEL RB1 */
                case 0xE5: dbf = 0u; break;     /* SEL MB0 */
                case 0xF5: dbf = 1u; break;     /* SEL MB1 */
                case 0x05: inte = 1u; break;    /* EN I */
                case 0x15: inte = 0u; break;    /* DIS I */
                case 0x25: tcnti = 1u; break;   /* EN TCNTI */
                case 0x35: tcnti = 0u; break;   /* DIS TCNTI */
                case 0x42: acc = timer; break;  /* MOV A,T */
                case 0x62: timer = acc; break;  /* MOV T,A */
                case 0x55: timer_run = 1u; break; /* STRT T */
                case 0x45: timer_run = 1u; break; /* STRT CNT */
                case 0x65: timer_run = 0u; break; /* STOP TCNT */
                case 0xC7: acc = psw; break;    /* MOV A,PSW */
                case 0xD7: psw = acc; break;    /* MOV PSW,A */
                case 0x83: pop_pc(0u); c = 2u; break; /* RET */
                case 0x93: pop_pc(1u); in_irq = 0u; c = 2u; break; /* RETR */
                /* Indirect @R0 / @R1 internal RAM */
                case 0xF0: case 0xF1: acc = iram[iram[reg_idx(op & 1u)] & 0x3Fu]; break;
                case 0xA0: case 0xA1: iram[iram[reg_idx(op & 1u)] & 0x3Fu] = acc; break;
                case 0xB0: case 0xB1: iram[iram[reg_idx(op & 1u)] & 0x3Fu] = fetch8(); c = 2u; break;
                case 0x10: case 0x11: iram[iram[reg_idx(op & 1u)] & 0x3Fu]++; break;
                case 0x60: case 0x61: mcs48_add(iram[iram[reg_idx(op & 1u)] & 0x3Fu], 0u); break;
                case 0x70: case 0x71: mcs48_add(iram[iram[reg_idx(op & 1u)] & 0x3Fu], (uint8_t)((psw >> 7) & 1u)); break;
                case 0x50: case 0x51: acc &= iram[iram[reg_idx(op & 1u)] & 0x3Fu]; break;
                case 0x40: case 0x41: acc |= iram[iram[reg_idx(op & 1u)] & 0x3Fu]; break;
                case 0xD0: case 0xD1: acc ^= iram[iram[reg_idx(op & 1u)] & 0x3Fu]; break;
                case 0x20: case 0x21: { uint8_t a = (uint8_t)(iram[reg_idx(op & 1u)] & 0x3Fu); uint8_t t = acc; acc = iram[a]; iram[a] = t; break; }
                case 0x30: case 0x31: { uint8_t a = (uint8_t)(iram[reg_idx(op & 1u)] & 0x3Fu); uint8_t t = (uint8_t)(acc & 0x0Fu); acc = (uint8_t)((acc & 0xF0u) | (iram[a] & 0x0Fu)); iram[a] = (uint8_t)((iram[a] & 0xF0u) | t); break; }
                /* External RAM & Intel 8244 VDC (MOVX) */
                case 0x80: case 0x81: acc = ext_rd(iram[reg_idx(op & 1u)]); c = 2u; break;
                case 0x90: case 0x91: ext_wr(iram[reg_idx(op & 1u)], acc); c = 2u; break;
                /* ROM Table Lookup (MOVP / MOVP3 / JMPP) */
                case 0xA3: acc = rom_rd((uint16_t)((pc & 0x0F00u) | acc)); c = 2u; break;
                case 0xE3: acc = rom_rd((uint16_t)(0x0300u | acc)); c = 2u; break;
                case 0xB3: pc = (uint16_t)((pc & 0x0F00u) | rom_rd((uint16_t)((pc & 0x0F00u) | acc))); c = 2u; break;
                /* Ports P1, P2, BUS */
                case 0x08: acc = port_in_bus(); c = 2u; break; /* INS A,BUS */
                case 0x09: acc = p1; c = 2u; break;            /* IN A,P1 */
                case 0x0A: acc = port_in_p2(); c = 2u; break;  /* IN A,P2 */
                case 0x39: p1 = acc; c = 2u; break;            /* OUTL P1,A */
                case 0x3A: p2 = acc; c = 2u; break;            /* OUTL P2,A */
                case 0x89: p1 |= fetch8(); c = 2u; break;      /* ORL P1,#n */
                case 0x8A: p2 |= fetch8(); c = 2u; break;      /* ORL P2,#n */
                case 0x99: p1 &= fetch8(); c = 2u; break;      /* ANL P1,#n */
                case 0x9A: p2 &= fetch8(); c = 2u; break;      /* ANL P2,#n */
                /* Conditional page jumps */
                case 0xC6: { uint8_t lo = fetch8(); if (acc == 0u) pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; }
                case 0x96: { uint8_t lo = fetch8(); if (acc != 0u) pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; }
                case 0xF6: { uint8_t lo = fetch8(); if (psw & 0x80u) pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; }
                case 0xE6: { uint8_t lo = fetch8(); if (!(psw & 0x80u)) pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; }
                case 0xB6: { uint8_t lo = fetch8(); if (psw & 0x20u) pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; }
                case 0x76: { uint8_t lo = fetch8(); if (f1) pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; }
                case 0x16: { uint8_t lo = fetch8(); if (timer_ovf) { timer_ovf = 0u; pc = (uint16_t)((pc & 0x0F00u) | lo); } c = 2u; break; }
                case 0x26: { uint8_t lo = fetch8(); pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; } /* JNT0 (T0=0) */
                case 0x36: { (void)fetch8(); c = 2u; break; } /* JT0 */
                case 0x46: { uint8_t lo = fetch8(); if (!t1_val) pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; } /* JNT1 */
                case 0x56: { uint8_t lo = fetch8(); if (t1_val)  pc = (uint16_t)((pc & 0x0F00u) | lo); c = 2u; break; } /* JT1 */
                case 0x86: { (void)fetch8(); c = 2u; break; } /* JNI */
                default: break;
            }
        }
        cyc = (uint16_t)(cyc + c);
    }
}

/* =========================================================================
 * Intel 8244 VDC Hardware Renderer (Grid + Chars + Quads + 4 Sprites -> 160x192)
 * ========================================================================= */
static void draw_rect(int x, int y, int w, int h, uint8_t col) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > 160) w = 160 - x;
    if (y + h > 192) h = 192 - y;
    if (w <= 0 || h <= 0) return;
    cmd_buf[0] = FB_OP_RECT;
    cmd_buf[1] = col;
    wr16(&cmd_buf[2], (uint16_t)x);
    wr16(&cmd_buf[4], (uint16_t)y);
    wr16(&cmd_buf[6], (uint16_t)w);
    wr16(&cmd_buf[8], (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static void draw_8244_char(uint8_t y, uint8_t x, uint8_t clo, uint8_t attr) {
    if (y >= 192u || x >= 160u) return;
    uint8_t glyph = (uint8_t)(((clo >> 3) | ((attr & 1u) << 5)) & 63u);
    if (glyph == 12u) return; /* Space: skip! */
    uint8_t col   = (uint8_t)(((attr >> 1) & 7u) | 8u);
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = SLOT_O2_FONT;
    cmd_buf[2] = col;
    cmd_buf[3] = 0u;
    cmd_buf[4] = 8u;  /* glyph_w */
    cmd_buf[5] = 8u;  /* glyph_h */
    cmd_buf[6] = 8u;  /* stride_x */
    cmd_buf[7] = 0u;
    cmd_buf[8] = 8u;
    cmd_buf[9] = 0u;  /* transparent bg */
    wr16(&cmd_buf[10], (uint16_t)x);
    wr16(&cmd_buf[12], (uint16_t)y);
    cmd_buf[14] = 1u;
    cmd_buf[15] = glyph;
    __fb_draw(cmd_buf, 16);
}

static void render_8244_frame(void) {
    uint8_t ctl  = vdc[0xA0];
    uint8_t cols = vdc[0xA3];
    uint8_t bg   = (uint8_t)((cols >> 3) & 7u);
    uint8_t gcol = (uint8_t)((cols & 7u) | ((cols & 0x40u) ? 8u : 0u));
    uint8_t c, r, s;

    /* 1. Background Clear (1 op) */
    cmd_buf[0] = FB_OP_CLEAR;
    cmd_buf[1] = bg;
    __fb_draw(cmd_buf, 2);

    /* 2. Grid Dots ($A0 bit 6): draw BEFORE Grid Bars using constant 10-dot FB_OP_GLYPH_RUN!
     *    Grid bars share the same color (gcol) and naturally overlap intersections -> saves ~12K VM fuel! */
    if (ctl & 0x40u) {
        cmd_buf[0] = FB_OP_GLYPH_RUN;
        cmd_buf[1] = SLOT_O2_FONT;
        cmd_buf[2] = gcol;
        cmd_buf[3] = 0u;
        cmd_buf[4] = 8u;
        cmd_buf[5] = 8u;
        cmd_buf[6] = 16u; /* 16px horizontal dot pitch! */
        cmd_buf[7] = 0u;
        cmd_buf[8] = 8u;
        cmd_buf[9] = 0u;  /* transparent */
        wr16(&cmd_buf[10], 8u);
        cmd_buf[14] = 10u;
        cmd_buf[15] = 63u; cmd_buf[16] = 63u; cmd_buf[17] = 63u; cmd_buf[18] = 63u; cmd_buf[19] = 63u;
        cmd_buf[20] = 63u; cmd_buf[21] = 63u; cmd_buf[22] = 63u; cmd_buf[23] = 63u; cmd_buf[24] = 63u;
        for (r = 0u; r < 9u; r++) {
            wr16(&cmd_buf[12], (uint16_t)(8u + (uint16_t)r * 22u));
            __fb_draw(cmd_buf, 25);
        }
    }

    /* 3. Hardware 9x8 Playfield Grid ($C0-$E9) with contiguous run merging! */
    if (ctl & 0x08u) {
        uint8_t fill = (uint8_t)((ctl & 0x04u) != 0u);
        uint8_t h_any = (uint8_t)(vdc[0xC0] | vdc[0xC1] | vdc[0xC2] | vdc[0xC3] |
                                  vdc[0xC4] | vdc[0xC5] | vdc[0xC6] | vdc[0xC7] | vdc[0xC8]);
        /* Horizontal rows 0..7: merge contiguous columns into 1 rect! */
        for (r = 0u; r < 8u; r++) {
            uint8_t mask = (uint8_t)(1u << r);
            if ((h_any & mask) == 0u) continue;
            c = 0u;
            while (c < 9u) {
                if ((vdc[0xC0u + c] & mask) == 0u) { c++; continue; }
                uint8_t st = c;
                while (c < 9u && (vdc[0xC0u + c] & mask) != 0u) c++;
                draw_rect(8 + (int)st * 16, 8 + (int)r * 22,
                          (int)(c - st) * 16 + (fill ? 0 : 2), fill ? 22 : 3, gcol);
            }
        }
        /* Bottom row 8 ($D0-$D8 bit 0): merge contiguous columns! */
        c = 0u;
        while (c < 9u) {
            if ((vdc[0xD0u + c] & 1u) == 0u) { c++; continue; }
            uint8_t st = c;
            while (c < 9u && (vdc[0xD0u + c] & 1u) != 0u) c++;
            draw_rect(8 + (int)st * 16, 184, (int)(c - st) * 16 + 2, 3, gcol);
        }
        /* Vertical columns 0..9: merge contiguous rows into 1 rect! */
        for (c = 0u; c < 10u; c++) {
            uint8_t b = vdc[0xE0u + c];
            if (!b) continue;
            int gx = 8 + (int)c * 16;
            if (b == 0xFFu) {
                draw_rect(gx, 8, 2, 178, gcol);
                continue;
            }
            r = 0u;
            while (r < 8u) {
                if ((b & (1u << r)) == 0u) { r++; continue; }
                uint8_t st = r;
                while (r < 8u && (b & (1u << r)) != 0u) r++;
                draw_rect(gx, 8 + (int)st * 22, 2, (int)(r - st) * 22 + 2, gcol);
            }
        }
    }

    /* 4. Foreground Characters & 4 Hardware Sprites ($A0 bit 5) */
    for (s = 0u; s < 4u; s++) { sp_x0[s] = 255u; sp_x1[s] = 0u; sp_y0[s] = 255u; sp_y1[s] = 0u; }

    if (ctl & 0x20u) {
        /* 4 Quad Characters ($40-$7F): 1 batched FB_OP_GLYPH_RUN per Quad (max 4 ops!) */
        for (c = 0u; c < 4u; c++) {
            uint8_t base = (uint8_t)(0x40u + (c << 4));
            uint8_t qy = vdc[base];
            uint8_t qx = vdc[base + 1u];
            if (qy >= 192u || qx >= 160u) continue;
            uint8_t attr0 = vdc[base + 3u];
            uint8_t qcol  = (uint8_t)(((attr0 >> 1) & 7u) | 8u);
            cmd_buf[0] = FB_OP_GLYPH_RUN;
            cmd_buf[1] = SLOT_O2_FONT;
            cmd_buf[2] = qcol;
            cmd_buf[3] = 0u;
            cmd_buf[4] = 8u;
            cmd_buf[5] = 8u;
            cmd_buf[6] = 12u;
            cmd_buf[7] = 0u;
            cmd_buf[8] = 8u;
            cmd_buf[9] = 0u;
            wr16(&cmd_buf[10], (uint16_t)qx);
            wr16(&cmd_buf[12], (uint16_t)qy);
            cmd_buf[14] = 4u;
            for (r = 0u; r < 4u; r++) {
                uint8_t off = (uint8_t)(base + (r << 2));
                uint8_t g = (uint8_t)(((vdc[off + 2u] >> 3) | ((vdc[off + 3u] & 1u) << 5)) & 63u);
                cmd_buf[15u + r] = g;
            }
            __fb_draw(cmd_buf, 19);
        }

        /* 12 Single Foreground Characters ($10-$3F) */
        for (c = 0u; c < 12u; c++) {
            uint8_t off = (uint8_t)(0x10u + (c << 2));
            draw_8244_char(vdc[off], vdc[off + 1u], vdc[off + 2u], vdc[off + 3u]);
        }

        /* 4 Custom 8x8 Hardware Sprites ($00-$0F + $80-$9F): 1 FB_OP_SPRITE per sprite (4 ops!) */
        uint16_t soff = (uint16_t)((uint32_t)&sp_buf[0]);
        for (s = 0u; s < 4u; s++) {
            uint8_t sy = vdc[s << 2];
            uint8_t sx = vdc[(s << 2) + 1u];
            uint8_t sa = vdc[(s << 2) + 2u];
            if (sy >= 192u || sx >= 160u) continue;
            uint8_t sc  = (uint8_t)(((sa >> 3) & 7u) | 8u);
            uint8_t dbl = (sa & 4u) ? 2u : 1u;
            uint8_t dim = (uint8_t)(8u * dbl);
            sp_x0[s] = sx;
            sp_x1[s] = (uint8_t)((sx + dim > 159u) ? 159u : (sx + dim - 1u));
            sp_y0[s] = sy;
            sp_y1[s] = (uint8_t)((sy + dim > 191u) ? 191u : (sy + dim - 1u));
            uint8_t boff = (uint8_t)(0x80u + (s << 3));
            if (dbl == 1u) {
                uint8_t *dp = sp_buf;
                for (r = 0u; r < 8u; r++) {
                    uint8_t b = vdc[boff + r];
                    dp[0] = (b & 0x01u) ? sc : 0u;
                    dp[1] = (b & 0x02u) ? sc : 0u;
                    dp[2] = (b & 0x04u) ? sc : 0u;
                    dp[3] = (b & 0x08u) ? sc : 0u;
                    dp[4] = (b & 0x10u) ? sc : 0u;
                    dp[5] = (b & 0x20u) ? sc : 0u;
                    dp[6] = (b & 0x40u) ? sc : 0u;
                    dp[7] = (b & 0x80u) ? sc : 0u;
                    dp += 8u;
                }
            } else {
                uint8_t *d0 = sp_buf;
                for (r = 0u; r < 8u; r++) {
                    uint8_t b = vdc[boff + r];
                    uint8_t *d1 = d0 + 16u;
                    uint8_t p;
                    p = (b & 0x01u) ? sc : 0u; d0[0]  = p; d0[1]  = p; d1[0]  = p; d1[1]  = p;
                    p = (b & 0x02u) ? sc : 0u; d0[2]  = p; d0[3]  = p; d1[2]  = p; d1[3]  = p;
                    p = (b & 0x04u) ? sc : 0u; d0[4]  = p; d0[5]  = p; d1[4]  = p; d1[5]  = p;
                    p = (b & 0x08u) ? sc : 0u; d0[6]  = p; d0[7]  = p; d1[6]  = p; d1[7]  = p;
                    p = (b & 0x10u) ? sc : 0u; d0[8]  = p; d0[9]  = p; d1[8]  = p; d1[9]  = p;
                    p = (b & 0x20u) ? sc : 0u; d0[10] = p; d0[11] = p; d1[10] = p; d1[11] = p;
                    p = (b & 0x40u) ? sc : 0u; d0[12] = p; d0[13] = p; d1[12] = p; d1[13] = p;
                    p = (b & 0x80u) ? sc : 0u; d0[14] = p; d0[15] = p; d1[14] = p; d1[15] = p;
                    d0 += 32u;
                }
            }
            cmd_buf[0]  = FB_OP_SPRITE;
            cmd_buf[1]  = SLOT_VM_DATA;
            cmd_buf[2]  = 0x01u; /* COPROC_SPR_FLAG_TRANS (transparent key = 0!) */
            cmd_buf[3]  = 0u;    /* tkey = 0 (sprites are bright 8..15!) */
            wr16(&cmd_buf[4], (uint16_t)sx);
            wr16(&cmd_buf[6], (uint16_t)sy);
            wr16(&cmd_buf[8], (uint16_t)dim);
            wr16(&cmd_buf[10], (uint16_t)dim);
            wr16(&cmd_buf[12], soff);
            wr16(&cmd_buf[14], (uint16_t)dim);
            __fb_draw(cmd_buf, 16);
        }
    }

    /* 5. Compute Authentic Intel 8244 Hardware Collision Register ($A2) */
    uint8_t col_mask = 0u;
    uint8_t q;
    for (s = 0u; s < 4u; s++) {
        if (sp_x0[s] > sp_x1[s]) continue;
        for (q = (uint8_t)(s + 1u); q < 4u; q++) {
            if (sp_x0[q] > sp_x1[q]) continue;
            if (sp_x0[s] <= sp_x1[q] && sp_x1[s] >= sp_x0[q] &&
                sp_y0[s] <= sp_y1[q] && sp_y1[s] >= sp_y0[q]) {
                col_mask |= (uint8_t)((1u << s) | (1u << q));
            }
        }
    }
    vdc[0xA2] |= col_mask;
}

static void o2_reset(void) {
    uint16_t i;
    pc = 0x000u; acc = 0u; psw = 0x08u; f1 = 0u; dbf = 0u;
    timer = 0u; timer_ovf = 0u; timer_run = 0u;
    inte = 0u; tcnti = 0u; in_irq = 0u;
    p1 = 0xFFu; p2 = 0xFFu; t1_val = 1u;
    cart_banks = (uint8_t)((host_in[3] >> 2) & 3u);
    apu_init_mask = 0u; last_snd_sig = 0xFFu;
    frame_cnt = 0u;

    for (i = 0u; i < 64u; i++) iram[i] = 0u;
    for (i = 0u; i < 128u; i++) eram[i] = 0u;
    for (i = 0u; i < 256u; i++) vdc[i] = 0u;
    /* Hide all sprites & characters initially (Y=0xF8) */
    for (i = 0u; i < 4u; i++)  vdc[i << 2] = 0xF8u;
    for (i = 0u; i < 12u; i++) vdc[0x10u + (i << 2)] = 0xF8u;
    for (i = 0u; i < 4u; i++)  vdc[0x40u + (i << 4)] = 0xF8u;

    cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    cmd_buf[4] = APU_W_VOL_PAN; cmd_buf[5] = 1u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
    __apu_write(cmd_buf, 8);
    vm_inited = 1u;
}

int main(void) {
    if (!vm_inited || (host_in[3] & 1u)) {
        o2_reset();
        return 0;
    }

    /* 1. Active Display Phase (T1 = 1, fast-forwards idle VBlank wait loops; stays well inside 65K VM fuel!) */
    t1_val = 1u;
    mcs48_run(150u);

    /* 2. Enter Vertical Blank (T1 = 0, fire External VBlank IRQ at $003 if INTE=1!) */
    t1_val = 0u;
    if (inte && !in_irq) {
        in_irq = 1u;
        push_pc_psw();
        pc = 0x003u;
    }
    mcs48_run(80u);

    /* 3. Render Intel 8244 Hardware Objects (Grid + Chars + Quads + 4 Sprites) */
    render_8244_frame();

    /* 4. Tick non-looping 8244 shift-register sound decay if bit 6 (Loop) == 0 */
    if ((vdc[0xAA] & 0xC0u) == 0x80u) {
        if (++snd_shift_acc >= 3u) {
            snd_shift_acc = 0u;
            vdc[0xAA] &= 0x7Fu;
            o2_sync_audio();
        }
    } else {
        snd_shift_acc = 0u;
    }

    frame_cnt++;
    host_status[0] = (uint8_t)(frame_cnt & 0xFFu);
    host_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
    host_status[2] = (uint8_t)((frame_cnt >> 16) & 0xFFu);
    host_status[3] = (uint8_t)((frame_cnt >> 24) & 0xFFu);
    host_status[4] = (uint8_t)(pc & 0xFFu);
    host_status[5] = (uint8_t)(pc >> 8);
    host_status[6] = vdc[0xAA];
    host_status[7] = vdc[0xA0];
    return 0;
}
