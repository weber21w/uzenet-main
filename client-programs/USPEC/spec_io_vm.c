/*
 * USPEC — Sinclair ZX Spectrum 16K/48K (1982) ULA + Keyboard + Kempston + Beeper + AY-3-8912 VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO Spectrum firmware hardcoding!):
 *   - COPROC_CPU_Z80 @ 3.50 MHz (69,888 T-states/frame @ 50 Hz PAL, IM 1 48-T-state /INT pulse)
 *   - 16-bit Z80 I/O port hooks (COPROC_IO_HOOK_FLAG_Z80_IO, 0x0000..0xFFFF):
 *       * ULA ($xxFE, A0==0): 8x5 keyboard matrix (A8..A15), BORDER color, 1-bit EAR Beeper
 *         via cycle-accurate COPROC_APU_W_PIN_EDGE (@ 3,500,000 Hz!)
 *       * Kempston Joystick ($001F): active-high R/L/D/U/Fire
 *       * AY-3-8912 3-ch PSG ($FFFD/$BFFD): 3x PULSE + 1x LFSR generic APU voices
 *   - ULA Video: 256x192 1bpp bitmap ($4000-$57FF) + 32x24 attributes ($5800-$5AFF) ->
 *     160x192 4bpp (exact 32 cols x 5 px = 160 px, 15 authentic Spectrum colors, FLASH!)
 *     via COPROC_FB_OP_GLYPH_RUN + 256-byte 8->5px LUT!
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c & bench_uspec.c!) */
#define SLOT_VM_DATA    0
#define SLOT_VM_CODE    1
#define SLOT_LUT_5PX    2
#define SLOT_RAM_HI     3 /* optional 32 KiB upper RAM ($8000-$FFFF) in 48K mode! */

/* Generic GPU opcodes */
#define FB_OP_RECT      0x02
#define FB_OP_GLYPH_RUN 0x0F
#define GLYPH_OPAQUE    0x01

/* Generic APU opcodes */
#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_W_PIN_EDGE  0x0D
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

/* Authentic ZX Spectrum 48K PAL timing: 3.50 MHz / 50 Hz = 69,888 T-states/frame */
#define SPEC_FRAME_CYC  69888u
#define SPEC_INT_PULSE  48u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB Spectrum low RAM ($4000-$7FFF)
 *   $4000-$57FF (0..6143):    256x192 screen bitmap (interleaved)
 *   $5800-$5AFF (6144..6911): 32x24 color attributes (FLASH|BRIGHT|PAPER|INK)
 *   $5B00-$7FFF (6912..16383): system variables / stack / user RAM */
uint8_t spec_ram[16384];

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
 *   [0..7] 8 keyboard half-rows (active-low bits 0..4, 0xFF = none):
 *            [0] $FEFE: SHIFT, Z, X, C, V
 *            [1] $FDFE: A, S, D, F, G
 *            [2] $FBFE: Q, W, E, R, T
 *            [3] $F7FE: 1, 2, 3, 4, 5  (also Sinclair P2!)
 *            [4] $EFFE: 0, 9, 8, 7, 6  (also Sinclair P1!)
 *            [5] $DFFE: P, O, I, U, Y
 *            [6] $BFFE: ENTER, L, K, J, H
 *            [7] $7FFE: SPACE, SYM, M, N, B
 *   [8]    Kempston joystick ($1F, active-high: bit0=R,1=L,2=D,3=U,4=Fire)
 *   [9]    cfg_flags: bit0 = force_redraw, bit1 = keep_ram_on_init (.SNA/.TAP!)
 *   [10]   init_border (0..7, used when keep_ram_on_init is set)
 *   [11..15] reserved */
uint8_t host_io[16];

/* VM status read back by AVR (8 bytes):
 *   [0] frame_seq
 *   [1] border (0..7)
 *   [2] dirty_rows
 *   [3] ear_bit */
uint8_t vm_status[8];

/* Per-row dirty hash (192 rows) */
uint16_t row_hash[192];

/* 4-byte-aligned command buffer (&cmd_buf[1] aligns cb[15] to 4 B!) */
uint32_t cmd_words[16];
#define cmd_buf ((uint8_t *)cmd_words)

/* ULA & Beeper state */
uint8_t  border_col;
uint8_t  ear_state;
uint8_t  frame_seq;
uint8_t  flash_inv;
uint8_t  irq_pulse;
uint8_t  force_redraw;
uint32_t frame_start_cyc;
uint32_t next_frame_cyc;

/* AY-3-8912 PSG state ($FFFD select, $BFFD write) */
uint8_t  ay_reg;
uint8_t  ay_regs[16];
uint8_t  ay_init_mask;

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

/* Sync one AY-3-8912 tone channel (0..2) -> generic APU voice 0..2 */
static void ay_sync_tone(int ch) {
    uint8_t mix = ay_regs[7];
    uint8_t vol4 = (uint8_t)(ay_regs[8 + ch] & 0x0Fu);
    if ((mix & (1u << ch)) != 0u || vol4 == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)ch;
        cmd_buf[2] = 0; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
        return;
    }
    uint16_t per = (uint16_t)((uint16_t)ay_regs[ch * 2] | (((uint16_t)(ay_regs[ch * 2 + 1] & 0x0Fu)) << 8));
    if (per < 2u) per = 2u;
    /* AY clock = 1,773,400 Hz -> f = 1,773,400 / (16 * per) = 110,837 / per;
     * 32-bit phase_inc @ 15,734 Hz = f * 272974 = (110837 / per) * 272974 */
    uint32_t hz = 110837u / (uint32_t)per;
    if (hz < 30u) hz = 30u;
    if (hz > 4200u) hz = 4200u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(vol4 * 12u);

    if ((ay_init_mask & (1u << ch)) == 0u) {
        ay_init_mask |= (uint8_t)(1u << ch);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = (uint8_t)ch;
        cmd_buf[2] = APU_SRC_PULSE; cmd_buf[3] = 128;
        cmd_buf[4] = 0; cmd_buf[5] = 0; cmd_buf[6] = 0; cmd_buf[7] = 0;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15; cmd_buf[14] = 0; cmd_buf[15] = 0;
        __apu_write(cmd_buf, 16);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = (uint8_t)ch;
        cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = 128;
        __apu_write(cmd_buf, 4);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = (uint8_t)ch; cmd_buf[2] = 0; cmd_buf[3] = 0;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = (uint8_t)ch;
    cmd_buf[10] = v8; cmd_buf[11] = 0;
    __apu_write(cmd_buf, 12);
}

/* Sync AY-3-8912 noise channel -> generic APU voice 3 (LFSR) */
static void ay_sync_noise(void) {
    uint8_t mix = ay_regs[7];
    uint8_t nv = 0;
    if ((mix & 0x08u) == 0u && (ay_regs[8] & 0x0Fu) > nv) nv = (uint8_t)(ay_regs[8] & 0x0Fu);
    if ((mix & 0x10u) == 0u && (ay_regs[9] & 0x0Fu) > nv) nv = (uint8_t)(ay_regs[9] & 0x0Fu);
    if ((mix & 0x20u) == 0u && (ay_regs[10] & 0x0Fu) > nv) nv = (uint8_t)(ay_regs[10] & 0x0Fu);
    if (nv == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 3; cmd_buf[2] = 0; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
        return;
    }
    uint32_t np = (uint32_t)(ay_regs[6] & 0x1Fu);
    if (np == 0u) np = 1u;
    uint32_t hz = 110837u / np;
    if (hz < 120u) hz = 120u;
    if (hz > 7500u) hz = 7500u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(nv * 10u);

    if ((ay_init_mask & 8u) == 0u) {
        ay_init_mask |= 8u;
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 3;
        cmd_buf[2] = APU_SRC_LFSR; cmd_buf[3] = 128;
        cmd_buf[4] = 0; cmd_buf[5] = 0; cmd_buf[6] = 0; cmd_buf[7] = 0;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15; cmd_buf[14] = 0; cmd_buf[15] = 0;
        __apu_write(cmd_buf, 16);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3; cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09;
        cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = 3; cmd_buf[6] = APU_P_LFSR_W;  cmd_buf[7] = 17;
        __apu_write(cmd_buf, 8);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 3; cmd_buf[2] = 0; cmd_buf[3] = 0;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 3; cmd_buf[10] = v8; cmd_buf[11] = 0;
    __apu_write(cmd_buf, 12);
}

/* Fast 32-bit hash of one Spectrum scanline (32 B bitmap + 32 B attributes + flash) */
static uint16_t hash_spec_row(int bm_off, int at_off, uint32_t salt) {
    uint32_t h = 0x71C53E9Du ^ salt;
    uint32_t *bp = (uint32_t *)&spec_ram[bm_off];
    uint32_t *ap = (uint32_t *)&spec_ram[at_off];
    int i;
    for (i = 0; i < 8; i += 2) {
        h = (h * 33u) ^ bp[i] ^ (ap[i] << 1);
        h = (h * 33u) ^ bp[i + 1] ^ (ap[i + 1] << 1);
    }
    h ^= (h >> 16);
    return (uint16_t)(h & 0xFFFFu);
}

/* Render one ZX Spectrum scanline (32 cells x 5 px = 160 px exact!) using GLYPH_RUN */
static void draw_spec_row(int y, int bm_off, int at_off) {
    uint8_t *bm = &spec_ram[bm_off];
    uint8_t *at = &spec_ram[at_off];
    uint8_t *cb = &cmd_buf[1];
    int c = 0;
    while (c < 32) {
        uint8_t attr = at[c];
        int start = c;
        int cnt = 0;
        uint8_t any = 0;
        uint8_t all = 0xFFu;
        while (c < 32 && at[c] == attr) {
            uint8_t b = bm[c];
            cb[15 + cnt] = b;
            any |= b;
            all &= b;
            cnt++;
            c++;
        }
        uint8_t br  = (uint8_t)((attr >> 3) & 8u);
        uint8_t ink = (uint8_t)(br | (attr & 7u));
        uint8_t pap = (uint8_t)(br | ((attr >> 3) & 7u));
        if ((attr & 0x80u) != 0u && flash_inv != 0u) {
            uint8_t t = ink; ink = pap; pap = t;
        }
        if (any == 0u || all == 0xFFu) {
            /* Solid PAPER or solid INK run -> single fast FB_OP_RECT! */
            cb[0] = FB_OP_RECT;
            cb[1] = (any == 0u) ? pap : ink;
            wr16(&cb[2], (uint16_t)(start * 5));
            wr16(&cb[4], (uint16_t)y);
            wr16(&cb[6], (uint16_t)(cnt * 5));
            wr16(&cb[8], 1);
            __fb_draw(cb, 10);
        } else {
            cb[0] = FB_OP_GLYPH_RUN;
            cb[1] = SLOT_LUT_5PX;
            cb[2] = ink;
            cb[3] = pap;
            cb[4] = 5;  /* glyph_w = 5 px (32 * 5 = 160 exact!) */
            cb[5] = 1;  /* glyph_h = 1 px */
            cb[6] = 5;  /* stride_x = 5 px */
            cb[7] = 0;
            cb[8] = 1;  /* bytes_per_glyph = 1 */
            cb[9] = GLYPH_OPAQUE;
            wr16(&cb[10], (uint16_t)(start * 5));
            wr16(&cb[12], (uint16_t)y);
            cb[14] = (uint8_t)cnt;
            __fb_draw(cb, (unsigned)(15 + cnt));
        }
    }
}

static void render_ula_frame(void) {
    if ((host_io[9] & 1u) != 0u) {
        force_redraw = 1;
        host_io[9] = (uint8_t)(host_io[9] & 0xFEu);
    }
    if (force_redraw) {
        int i;
        for (i = 0; i < 192; i++) row_hash[i] = (uint16_t)(row_hash[i] ^ 0xFFFFu);
        force_redraw = 0;
    }

    frame_seq++;
    flash_inv = (uint8_t)((frame_seq >> 4) & 1u);
    uint32_t fsalt = (uint32_t)flash_inv << 24;

    int y;
    int dirty = 0;
    for (y = 0; y < 192; y++) {
        int bm_off = ((y & 0xC0) << 5) | ((y & 0x07) << 8) | ((y & 0x38) << 2);
        int at_off = 6144 + ((y >> 3) << 5);
        uint16_t h = hash_spec_row(bm_off, at_off, fsalt);
        if (h != row_hash[y]) {
            draw_spec_row(y, bm_off, at_off);
            row_hash[y] = h;
            dirty++;
            if (dirty >= 32) break;
        }
    }

    vm_status[0] = frame_seq;
    vm_status[1] = border_col;
    vm_status[2] = (uint8_t)dirty;
    vm_status[3] = ear_state;
}

static void spec_init(uint32_t cyc) {
    int i;
    if ((host_io[9] & 2u) == 0u) {
        uint32_t *wp = (uint32_t *)spec_ram;
        for (i = 0; i < 4096; i++) wp[i] = 0;
        /* Classic Spectrum white paper / black ink default attributes */
        for (i = 6144; i < 6912; i++) spec_ram[i] = 0x38u;
        border_col = 7;
    } else {
        border_col = (uint8_t)(host_io[10] & 7u);
    }

    for (i = 0; i < 8; i++) host_io[i] = 0xFFu;
    host_io[8] = 0;
    for (i = 0; i < 16; i++) ay_regs[i] = 0;
    ay_reg = 0;
    ay_init_mask = 0;
    for (i = 0; i < 4; i++) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)i; cmd_buf[2] = 0; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
    }
    ear_state = 0;
    cmd_buf[0] = APU_W_PIN_EDGE; cmd_buf[1] = 0; cmd_buf[2] = 0; cmd_buf[3] = 0;
    wr32(&cmd_buf[4], 0);
    __apu_write(cmd_buf, 8);

    for (i = 0; i < 192; i++) row_hash[i] = 0xBEEFu;
    for (i = 0; i < 8; i++) vm_status[i] = 0;
    frame_seq = 0;
    flash_inv = 0;
    irq_pulse = 0;
    force_redraw = 1;
    frame_start_cyc = cyc;
    next_frame_cyc = cyc + SPEC_FRAME_CYC;
    mbox.next_event_cyc = next_frame_cyc;
    mbox.ctl_flags = 0;
}

int main(void) {
    uint32_t kind = mbox.op;
    uint32_t cyc  = mbox.total_cycles;

    if (kind == KIND_INIT) {
        spec_init(cyc);
        return 0;
    }

    if (kind == KIND_TICK) {
        if (irq_pulse == 0u) {
            /* Start of 50 Hz VBlank: assert Z80 /INT for 48 T-states, then render ULA! */
            frame_start_cyc = cyc;
            /* from the previous due time so the 50 Hz frame can't drift; resync if a whole frame late */
            next_frame_cyc += SPEC_FRAME_CYC;
            if ((int32_t)(next_frame_cyc - cyc) <= 0) next_frame_cyc = cyc + SPEC_FRAME_CYC;
            irq_pulse = 1;
            mbox.ctl_flags = 1u; /* /INT active! */
            mbox.next_event_cyc = cyc + SPEC_INT_PULSE;
            render_ula_frame();
        } else {
            /* End of 48-T-state /INT pulse: release /INT high until next frame! */
            irq_pulse = 0;
            mbox.ctl_flags = 0u;
            mbox.next_event_cyc = next_frame_cyc;
        }
        return 0;
    }

    {
        uint16_t port  = (uint16_t)(mbox.addr & 0xFFFFu);
        uint8_t  port8 = (uint8_t)(port & 0xFFu);
        uint8_t  val   = (uint8_t)(mbox.val & 0xFFu);

        if (kind == KIND_WRITE) {
            if ((port8 & 1u) == 0u) {
                /* ULA port $FE (any even port): bits 0..2 = border, bit 4 = EAR speaker */
                border_col = (uint8_t)(val & 7u);
                uint8_t ear = (uint8_t)((val >> 4) & 1u);
                if (ear != ear_state) {
                    ear_state = ear;
                    cmd_buf[0] = APU_W_PIN_EDGE;
                    cmd_buf[1] = ear ? 100u : 156u; /* +100 / -100 signed int8 */
                    cmd_buf[2] = 0;
                    cmd_buf[3] = 0;
                    wr32(&cmd_buf[4], 0);
                    __apu_write(cmd_buf, 8);
                }
            } else if ((port & 0xC002u) == 0xC000u) {
                /* AY-3-8912 register select ($FFFD) */
                ay_reg = (uint8_t)(val & 0x0Fu);
            } else if ((port & 0xC002u) == 0x8000u) {
                /* AY-3-8912 data write ($BFFD) */
                ay_regs[ay_reg] = val;
                if (ay_reg < 6u) {
                    ay_sync_tone((int)(ay_reg >> 1));
                } else if (ay_reg == 6u) {
                    ay_sync_noise();
                } else if (ay_reg == 7u) {
                    ay_sync_tone(0); ay_sync_tone(1); ay_sync_tone(2);
                    ay_sync_noise();
                } else if (ay_reg >= 8u && ay_reg <= 10u) {
                    ay_sync_tone((int)(ay_reg - 8u));
                    ay_sync_noise();
                }
            }
        } else {
            /* KIND_READ */
            if ((port8 & 1u) == 0u) {
                /* ULA port $FE: scan active-low keyboard half-rows selected by A8..A15! */
                uint8_t row_sel = (uint8_t)(port >> 8);
                uint8_t res = 0xBFu; /* bits 7,5=1; bit 6=EAR=0 */
                int r;
                for (r = 0; r < 8; r++) {
                    if ((row_sel & (1u << r)) == 0u) {
                        res = (uint8_t)(res & host_io[r]);
                    }
                }
                mbox.val = res;
            } else if (port8 == 0x1Fu) {
                /* Kempston Joystick ($1F): active-high R,L,D,U,Fire */
                mbox.val = host_io[8];
            } else if ((port & 0xC002u) == 0xC000u) {
                /* AY-3-8912 register read ($FFFD) */
                mbox.val = ay_regs[ay_reg];
            } else {
                mbox.val = 0xFFu;
            }
        }

        /* Preserve current /INT state & next event! */
        mbox.ctl_flags = irq_pulse ? 1u : 0u;
        mbox.next_event_cyc = irq_pulse ? (frame_start_cyc + SPEC_INT_PULSE) : next_frame_cyc;
        return 0;
    }
}
