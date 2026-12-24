/*
 * USupervision — Watara Supervision (1992) Hardware VM (vmcc).
 *
 * Runs on the ESP/WASM coprocessor via 6502 memory-mapped I/O hooks
 * trapping $2000-$203F with ZERO per-register AVR traffic:
 *   - $0000-$1FFF (8 KiB): Work RAM (sv_ram[])
 *   - $4000-$5FFF (8 KiB): 160x160 2bpp LCD VRAM (48 B/line, LSB-first 4 px/byte)
 *   - $2000-$2003: LCD X/Y size & hardware pixel X/Y scroll registers
 *   - $2010-$2017: 2x Pulse sound channels (11-bit period, 4 duties, 4-bit vol, length)
 *   - $2020: Active-low 8-bit Supervision controller (R/L/D/U/B/A/SEL/START)
 *   - $2021: Link Cable Port (returns active-low P2 pad in 2P UzeNet lockstep!)
 *   - $2023/$2024: Timer counter reload & Timer IRQ ack
 *   - $2025: VBlank NMI ack
 *   - $2026: System Control (bits 7..5 = 16 KiB ROM bank via CPU_BANK_MAP,
 *            bit 0 = VBlank NMI enable, bit 1/4 = Timer IRQ enable, bit 2 = prescale, bit 3 = LCD ON)
 *   - $2027: IRQ status (bit 0 = Timer IRQ, bit 1 = DMA IRQ)
 *   - $2028-$202A: LFSR Noise channel (16 rates, 7-bit/15-bit LFSR, 4-bit vol, length)
 *   - KIND_TICK (60 Hz, 66,667 cycles @ 4.0 MHz):
 *       * Renders changed 4-line LCD strips (y=16..175, exact 1:1 160x160 pixels!)
 *         into packed 4bpp FB via COPROC_FB_OP_SPRITE
 *       * Ticks audio length counters & timer, fires VBlank NMI when enabled
 */
#include "vmcc.h"
typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;

#define SLOT_VM_DATA      1
#define FB_OP_SPRITE      0x05

/* APU opcodes */
#define APU_W_TRIGGER     0x01
#define APU_W_PITCH       0x03
#define APU_W_VOL_PAN     0x04
#define APU_W_PARAM       0x05

#define APU_SRC_PULSE     1
#define APU_SRC_LFSR      3
#define APU_GATE_ON       1
#define APU_P_DUTY        2
#define APU_P_LFSR_WIDTH  6
#define APU_P_LFSR_TAP_LO 7

/* IO_HOOK_VM mailbox ops */
#define KIND_READ   0
#define KIND_WRITE  1
#define KIND_TICK   2
#define KIND_INIT   3

/* 4,000,000 Hz / 60 Hz = 66,667 cycles/frame = 4 bands x 16,667 cycles
 * Keeps each VM tick well under the 65,535-instruction fuel limit even during full Y-scroll! */
#define SV_BAND_CYC   16667u

/* -------------------------------------------------------------------------
 * Shared data layout inside SLOT_VM_DATA (~17,760 bytes total)
 * ------------------------------------------------------------------------- */
uint8_t  sv_ram[8192];     /* $0000-$1FFF: 8 KiB Supervision Work RAM */
uint8_t  sv_vram[8192];    /* $4000-$5FFF: 8 KiB Supervision 2bpp LCD VRAM */

/* 24-byte COPROC_IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0] p1_pad  (active-low $2020: b0=R, b1=L, b2=D, b3=U, b4=B, b5=A, b6=SEL, b7=START)
 *   [1] p2_pad  (active-low $2021 Link Port for 2P lockstep, 0xFF = idle)
 *   [2] flags   (bit0 = force full LCD redraw, bit1 = 2P link active)
 *   [3..7] reserved
 */
uint8_t  host_in[8];

/* VM -> Host status block (piggybacked on CPU_STEP):
 *   [0] frame_cnt
 *   [1] lcd_xscroll
 *   [2] lcd_yscroll
 *   [3] sys_ctrl ($2026)
 *   [4..9] dirty_strips[6] (48-bit mask covering FB strips 0..47; LCD = strips 4..43)
 *   [10..15] reserved
 */
uint8_t  host_status[16];

/* LCD registers */
uint8_t  lcd_xsize;
uint8_t  lcd_ysize;
uint8_t  lcd_xscroll;
uint8_t  lcd_yscroll;
uint8_t  sys_ctrl;
uint8_t  irq_status;
uint8_t  timer_val;
uint8_t  timer_cnt;
uint8_t  link_dir;
uint8_t  cur_band;
uint8_t  acc_dirty[6];

/* Audio state (Ch0, Ch1 = Pulse; Ch2 = Noise) */
uint16_t ch_per[2];
uint8_t  ch_ctrl[2];
uint8_t  ch_len[2];
uint8_t  noise_reg0; /* $2028: hi4=freq, lo4=vol */
uint8_t  noise_len;  /* $2029 */
uint8_t  noise_ctrl; /* $202A: b1=en, b0=15-bit/7-bit */

/* Dirty strip hashes (40 x 4-line LCD strips) & 160x4 strip blit buffer */
uint16_t strip_hash[40];
uint8_t  strip_buf[640];
uint8_t  cmd_buf[20];

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void sync_irq(uint32_t nmi_edge) {
    uint32_t irq = ((irq_status & 1u) && (sys_ctrl & 0x12u)) ? 1u : 0u;
    io_mbox[4] = irq | nmi_edge;
}

static uint8_t duty_from_bits(uint8_t d) {
    if (d == 0u) return 32u;   /* 12.5% */
    if (d == 1u) return 64u;   /* 25.0% */
    if (d == 2u) return 128u;  /* 50.0% */
    return 192u;               /* 75.0% */
}

static void sync_pulse(uint8_t ch) {
    uint8_t ctrl = ch_ctrl[ch];
    uint8_t en   = (uint8_t)((ctrl >> 6) & 1u);
    uint8_t vol  = (uint8_t)(ctrl & 0x0Fu);
    uint8_t duty = duty_from_bits((uint8_t)((ctrl >> 4) & 3u));
    uint16_t per = (uint16_t)((ch_per[ch] & 0x07FFu) + 1u);

    /* Supervision clock = 4 MHz / 32 / per = 125000 / per Hz
     * phase_inc = (125000 / 15734) * 2^32 / per = (2132506000u / per) << 4 */
    uint32_t inc = (per >= 8u) ? ((2132506000u / (uint32_t)per) << 4) : 0u;
    uint8_t out_vol = (en && vol) ? (uint8_t)(vol * 14u) : 0u;

    cmd_buf[0] = APU_W_PARAM;
    cmd_buf[1] = ch;
    cmd_buf[2] = APU_P_DUTY;
    cmd_buf[3] = duty;
    cmd_buf[4] = APU_W_VOL_PAN;
    cmd_buf[5] = ch;
    cmd_buf[6] = out_vol;
    cmd_buf[7] = 0u;
    cmd_buf[8] = APU_W_PITCH;
    cmd_buf[9] = ch;
    cmd_buf[10] = 0u;
    cmd_buf[11] = 0u;
    wr32(&cmd_buf[12], inc);
    __apu_write(cmd_buf, 16);
}

static void sync_noise(void) {
    uint8_t en   = (uint8_t)((noise_ctrl >> 1) & 1u);
    uint8_t wide = (uint8_t)(noise_ctrl & 1u);
    uint8_t vol  = (uint8_t)(noise_reg0 & 0x0Fu);
    uint8_t rate = (uint8_t)((noise_reg0 >> 4) & 0x0Fu);

    /* 16 noise divider steps (higher rate = lower pitch) */
    uint32_t div = (uint32_t)(8u + ((uint32_t)rate << 3));
    uint32_t inc = (2132506000u / div) << 4;
    uint8_t out_vol = (en && vol) ? (uint8_t)(vol * 13u) : 0u;

    cmd_buf[0] = APU_W_PARAM;
    cmd_buf[1] = 2u;
    cmd_buf[2] = APU_P_LFSR_WIDTH;
    cmd_buf[3] = wide ? 15u : 7u;
    cmd_buf[4] = APU_W_PARAM;
    cmd_buf[5] = 2u;
    cmd_buf[6] = APU_P_LFSR_TAP_LO;
    cmd_buf[7] = 0x03u;
    cmd_buf[8] = APU_W_VOL_PAN;
    cmd_buf[9] = 2u;
    cmd_buf[10] = out_vol;
    cmd_buf[11] = 0u;
    cmd_buf[12] = APU_W_PITCH;
    cmd_buf[13] = 2u;
    cmd_buf[14] = 0u;
    cmd_buf[15] = 0u;
    wr32(&cmd_buf[16], inc);
    __apu_write(cmd_buf, 20);
}

static void apu_init_voices(void) {
    uint8_t ch;
    for (ch = 0u; ch < 3u; ch++) {
        cmd_buf[0] = APU_W_TRIGGER;
        cmd_buf[1] = ch;
        cmd_buf[2] = (ch < 2u) ? APU_SRC_PULSE : APU_SRC_LFSR;
        cmd_buf[3] = 128u;
        cmd_buf[4] = 0u;
        cmd_buf[5] = 0u;
        cmd_buf[6] = 0u;
        cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], 0u);
        cmd_buf[12] = APU_GATE_ON;
        cmd_buf[13] = 15u;
        cmd_buf[14] = 0u;
        cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
    }
    sync_noise();
}

static void sv_init(uint32_t cyc) {
    uint8_t i;
    lcd_xsize   = 160u;
    lcd_ysize   = 160u;
    lcd_xscroll = 0u;
    lcd_yscroll = 0u;
    sys_ctrl    = 0x09u; /* LCD ON + NMI enable default */
    irq_status  = 0u;
    timer_val   = 0u;
    timer_cnt   = 0u;
    link_dir    = 0u;
    cur_band    = 0u;
    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;

    ch_per[0] = 0u; ch_per[1] = 0u;
    ch_ctrl[0] = 0u; ch_ctrl[1] = 0u;
    ch_len[0] = 0u; ch_len[1] = 0u;
    noise_reg0 = 0u; noise_len = 0u; noise_ctrl = 0u;

    host_in[0] = 0xFFu;
    host_in[1] = 0xFFu;
    host_in[2] = 1u; /* force initial LCD render */
    for (i = 0u; i < 16u; i++) host_status[i] = 0u;
    for (i = 0u; i < 40u; i++) strip_hash[i] = 0xA55Au;

    apu_init_voices();
    io_mbox[4] = 0u;
    io_mbox[5] = cyc + SV_BAND_CYC;
}

static void render_lcd_band(uint32_t cyc) {
    uint8_t band = cur_band;
    uint8_t force = (uint8_t)(host_in[2] & 1u);
    uint8_t i;

    if (band == 0u) {
        for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
    }

    uint8_t xs = lcd_xscroll;
    uint8_t ys = lcd_yscroll;
    uint8_t xb0 = (uint8_t)(xs >> 2);
    while (xb0 >= 48u) xb0 = (uint8_t)(xb0 - 48u);
    uint8_t sub = (uint8_t)(xs & 3u);
    uint8_t sh_r = (uint8_t)(sub << 1);
    uint8_t sh_l = (uint8_t)(8u - sh_r);

    uint8_t s_start = (uint8_t)(band * 10u);
    uint8_t s_end   = (uint8_t)(s_start + 10u);
    uint8_t s;
    for (s = s_start; s < s_end; s++) {
        uint16_t h = (uint16_t)(0x1234u + ((uint16_t)xs << 5) + ys);
        uint8_t dy;
        for (dy = 0u; dy < 4u; dy++) {
            uint16_t sy = (uint16_t)((s << 2) + dy) + (uint16_t)ys;
            while (sy >= 170u) sy = (uint16_t)(sy - 170u);
            uint16_t rbase = (uint16_t)(sy * 48u);
            uint8_t col = xb0;
            uint8_t c;
            for (c = 0u; c < 40u; c++) {
                uint8_t b = sv_vram[rbase + col];
                h = (uint16_t)(h * 33u + (uint16_t)b);
                col++;
                if (col >= 48u) col = 0u;
            }
        }
        if (!force && h == strip_hash[s]) continue;
        strip_hash[s] = h;

        /* Unpack 160x4 2bpp LCD strip into strip_buf[640] (values 0..3) */
        for (dy = 0u; dy < 4u; dy++) {
            uint16_t sy = (uint16_t)((s << 2) + dy) + (uint16_t)ys;
            while (sy >= 170u) sy = (uint16_t)(sy - 170u);
            uint16_t rbase = (uint16_t)(sy * 48u);
            uint16_t dst = (uint16_t)dy * 160u;
            uint8_t col = xb0;
            uint8_t c;
            if (sub == 0u) {
                for (c = 0u; c < 40u; c++) {
                    uint8_t b = sv_vram[rbase + col];
                    strip_buf[dst]      = (uint8_t)(b & 3u);
                    strip_buf[dst + 1u] = (uint8_t)((b >> 2) & 3u);
                    strip_buf[dst + 2u] = (uint8_t)((b >> 4) & 3u);
                    strip_buf[dst + 3u] = (uint8_t)((b >> 6) & 3u);
                    dst = (uint16_t)(dst + 4u);
                    col++;
                    if (col >= 48u) col = 0u;
                }
            } else {
                for (c = 0u; c < 40u; c++) {
                    uint8_t col2 = (uint8_t)(col + 1u);
                    if (col2 >= 48u) col2 = 0u;
                    uint8_t b = (uint8_t)((sv_vram[rbase + col] >> sh_r) |
                                          (sv_vram[rbase + col2] << sh_l));
                    strip_buf[dst]      = (uint8_t)(b & 3u);
                    strip_buf[dst + 1u] = (uint8_t)((b >> 2) & 3u);
                    strip_buf[dst + 2u] = (uint8_t)((b >> 4) & 3u);
                    strip_buf[dst + 3u] = (uint8_t)((b >> 6) & 3u);
                    dst = (uint16_t)(dst + 4u);
                    col = col2;
                }
            }
        }

        /* Blit 160x4 opaque strip at FB y0 = 16 + s*4 (FB strip index = s + 4) */
        uint8_t fb_strip = (uint8_t)(s + 4u);
        uint8_t y0 = (uint8_t)(fb_strip << 2);
        uint16_t soff = (uint16_t)((uint32_t)&strip_buf[0]);
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = 0u;
        cmd_buf[3]  = 0u;
        cmd_buf[4]  = 0u;   cmd_buf[5]  = 0u;
        cmd_buf[6]  = y0;   cmd_buf[7]  = 0u;
        cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
        cmd_buf[10] = 4u;   cmd_buf[11] = 0u;
        cmd_buf[12] = (uint8_t)(soff & 0xFFu);
        cmd_buf[13] = (uint8_t)((soff >> 8) & 0xFFu);
        cmd_buf[14] = 160u; cmd_buf[15] = 0u;
        __fb_draw(cmd_buf, 16);

        acc_dirty[fb_strip >> 3] |= (uint8_t)(1u << (fb_strip & 7u));
    }

    uint32_t nmi = 0u;
    if (band == 3u) {
        cur_band = 0u;
        host_in[2] = (uint8_t)(host_in[2] & ~1u);
        for (i = 0u; i < 6u; i++) host_status[4u + i] = acc_dirty[i];

        /* Tick audio length counters at 60 Hz */
        for (i = 0u; i < 2u; i++) {
            if (ch_len[i] > 0u) {
                ch_len[i]--;
                if (ch_len[i] == 0u) {
                    ch_ctrl[i] = (uint8_t)(ch_ctrl[i] & ~0x40u);
                    sync_pulse(i);
                }
            }
        }
        if (noise_len > 0u) {
            noise_len--;
            if (noise_len == 0u) {
                noise_ctrl = (uint8_t)(noise_ctrl & ~0x02u);
                sync_noise();
            }
        }

        /* Tick Supervision countdown timer */
        if (timer_val > 0u) {
            if (timer_cnt > 0u) {
                timer_cnt--;
                if (timer_cnt == 0u) {
                    irq_status |= 1u;
                    timer_cnt = timer_val;
                }
            }
        }

        host_status[0] = (uint8_t)(host_status[0] + 1u);
        host_status[1] = lcd_xscroll;
        host_status[2] = lcd_yscroll;
        host_status[3] = sys_ctrl;

        /* Pulse VBlank NMI when enabled ($2026 bit 0) */
        if (sys_ctrl & 1u) nmi = 2u;
    } else {
        cur_band = (uint8_t)(band + 1u);
    }

    sync_irq(nmi);
    io_mbox[5] = cyc + SV_BAND_CYC;
}

int main(void) {
    uint16_t addr = (uint16_t)(io_mbox[0] & 0xFFFFu);
    uint8_t  val  = (uint8_t)(io_mbox[1] & 0xFFu);
    uint32_t op   = io_mbox[2];
    uint32_t cyc  = io_mbox[3];

    if (op == KIND_INIT) {
        sv_init(cyc);
        return 0;
    }

    if (op == KIND_TICK) {
        render_lcd_band(cyc);
        return 0;
    }

    uint8_t reg = (uint8_t)(addr & 0x3Fu);

    if (op == KIND_WRITE) {
        if (reg == 0x00u)      lcd_xsize = val;
        else if (reg == 0x01u) lcd_ysize = val;
        else if (reg == 0x02u) lcd_xscroll = val;
        else if (reg == 0x03u) lcd_yscroll = val;
        else if (reg == 0x10u) { ch_per[0] = (uint16_t)((ch_per[0] & 0x0700u) | val); sync_pulse(0u); }
        else if (reg == 0x11u) { ch_per[0] = (uint16_t)((ch_per[0] & 0x00FFu) | ((uint16_t)(val & 7u) << 8)); sync_pulse(0u); }
        else if (reg == 0x12u) { ch_ctrl[0] = val; sync_pulse(0u); }
        else if (reg == 0x13u) { ch_len[0] = val; }
        else if (reg == 0x14u) { ch_per[1] = (uint16_t)((ch_per[1] & 0x0700u) | val); sync_pulse(1u); }
        else if (reg == 0x15u) { ch_per[1] = (uint16_t)((ch_per[1] & 0x00FFu) | ((uint16_t)(val & 7u) << 8)); sync_pulse(1u); }
        else if (reg == 0x16u) { ch_ctrl[1] = val; sync_pulse(1u); }
        else if (reg == 0x17u) { ch_len[1] = val; }
        else if (reg == 0x22u) { link_dir = val; }
        else if (reg == 0x23u) { timer_val = val; timer_cnt = val; }
        else if (reg == 0x26u) { sys_ctrl = val; }
        else if (reg == 0x28u) { noise_reg0 = val; sync_noise(); }
        else if (reg == 0x29u) { noise_len = val; }
        else if (reg == 0x2Au) { noise_ctrl = val; sync_noise(); }
        sync_irq(0u);
        return 0;
    }

    /* KIND_READ */
    {
        uint8_t r = 0xFFu;
        if (reg == 0x00u)      r = lcd_xsize;
        else if (reg == 0x01u) r = lcd_ysize;
        else if (reg == 0x02u) r = lcd_xscroll;
        else if (reg == 0x03u) r = lcd_yscroll;
        else if (reg == 0x20u) r = host_in[0]; /* Active-low P1 Supervision pad */
        else if (reg == 0x21u) r = host_in[1]; /* Active-low Link Port (P2 pad) */
        else if (reg == 0x22u) r = link_dir;
        else if (reg == 0x24u) { irq_status = (uint8_t)(irq_status & ~1u); r = 0u; }
        else if (reg == 0x25u) { r = 0u; }
        else if (reg == 0x26u) r = sys_ctrl;
        else if (reg == 0x27u) r = irq_status;
        io_mbox[1] = (uint32_t)r;
        sync_irq(0u);
    }
    return 0;
}
