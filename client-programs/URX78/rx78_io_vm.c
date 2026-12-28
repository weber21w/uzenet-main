/*
 * URX78 — Bandai RX-78 Gundam (1983) Native 4.09 MHz Z80 + 3-Plane RGB IO VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Native Zilog Z80 @ 4.09 MHz (COPROC_CPU_Z80, 68,166 T-states/frame @ 60 Hz)
 *   - Authentic Bandai RX-78 3-Plane RGB Bitmap VRAM:
 *       * $B000-$BFFF: 4 KiB System Work RAM (0-wait direct RW)
 *       * $C000-$CFFF: 4 KiB Red Bitplane   (20 B/row x 184 rows = 160x184 crisp 1:1!)
 *       * $D000-$DFFF: 4 KiB Green Bitplane (20 B/row x 184 rows = 160x184)
 *       * $E000-$EFFF: 4 KiB Blue Bitplane  (20 B/row x 184 rows = 160x184)
 *       * 23 x 8-row dirty-hashed strip blitter (~0.4 ms/frame!)
 *   - Authentic TI SN76489 PSG on Port $FF -> 15.7 kHz ADPCM4 APU
 *   - Dual Joypad / Keyboard matrix on Port $F4 + 2P EmuNet Lockstep ("rx78")
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;

#define SLOT_VM_DATA      0u

#define FB_OP_RECT        0x02u
#define FB_OP_SPRITE      0x05u
#define SPR_PACKED_4BPP   0x04u

#define APU_W_TRIGGER     0x01u
#define APU_W_GATE        0x02u

#define KIND_READ         0u
#define KIND_WRITE        1u
#define KIND_TICK         2u
#define KIND_INIT         3u

#define RX78_FRAME_CYC    68166u /* Z80 @ 4.09 MHz / 60 Hz */

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0] p1_pad: b0=U, b1=D, b2=L, b3=R, b4=B1, b5=B2, b6=SEL, b7=STA
 *   [1] p2_pad: [NET2P] P2 pad
 *   [2] cfg_flags: b0=force_redraw */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* Directly mapped 4 KiB pages for native Z80 ($B000-$EFFF = 16 KiB RW, zero IO traps!) */
uint8_t  work_ram[4096]; /* $B000-$BFFF */
uint8_t  vram_r[4096];   /* $C000-$CFFF Red bitplane (20 B/row x 184 rows) */
uint8_t  vram_g[4096];   /* $D000-$DFFF Green bitplane */
uint8_t  vram_b[4096];   /* $E000-$EFFF Blue bitplane */

/* 8-row packed 4bpp strip buffer (8 * 80 B = 640 B for 160 px!) */
uint8_t  strip_buf[640];
uint32_t strip_hash[23];

/* Hardware state */
uint8_t  inited;
uint8_t  frame_cnt;
uint8_t  border_col;
uint8_t  key_row;
uint8_t  vblank_flag;
uint8_t  irq_phase;

/* SN76489 PSG state (Port $FF) */
uint8_t  psg_latch;
uint16_t psg_tone[3];
uint8_t  psg_vol[4];
uint8_t  psg_noise;
uint8_t  psg_on[4];

uint8_t  cmd_buf[20];

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void psg_update_voice(uint8_t ch) {
    uint8_t vol = (uint8_t)(psg_vol[ch] & 0x0Fu);
    if (vol >= 15u) {
        if (psg_on[ch]) {
            cmd_buf[0] = APU_W_GATE; cmd_buf[1] = ch; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
            psg_on[ch] = 0u;
        }
        return;
    }
    uint8_t amp = (uint8_t)((15u - vol) * 11u);
    uint32_t pinc;
    uint8_t wave;
    if (ch < 3u) {
        uint16_t per = psg_tone[ch];
        if (per == 0u) per = 1u;
        uint32_t hz = 127812u / (uint32_t)per; /* 4.09 MHz / 32 */
        if (hz < 40u) hz = 40u;
        if (hz > 7000u) hz = 7000u;
        pinc = hz * 272973u;
        wave = 1u;
    } else {
        uint32_t hz = (psg_noise & 3u) == 0u ? 3200u : ((psg_noise & 3u) == 1u ? 1600u : 800u);
        pinc = hz * 272973u;
        wave = 4u;
    }
    cmd_buf[0] = APU_W_TRIGGER;
    cmd_buf[1] = ch; cmd_buf[2] = wave; cmd_buf[3] = 128u;
    cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = amp; cmd_buf[7] = 0u;
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du; cmd_buf[13] = 0u;
    wr16(cmd_buf + 14, 0u);
    __apu_write(cmd_buf, 16);
    psg_on[ch] = 1u;
}

static void psg_write(uint8_t v) {
    if (v & 0x80u) {
        psg_latch = v;
        uint8_t ch = (uint8_t)((v >> 5) & 3u);
        if (v & 0x10u) {
            psg_vol[ch] = (uint8_t)(v & 0x0Fu);
            psg_update_voice(ch);
        } else if (ch < 3u) {
            psg_tone[ch] = (uint16_t)((psg_tone[ch] & 0x3F0u) | (v & 0x0Fu));
            psg_update_voice(ch);
        } else {
            psg_noise = (uint8_t)(v & 0x07u);
            psg_update_voice(3u);
        }
    } else {
        uint8_t ch = (uint8_t)((psg_latch >> 5) & 3u);
        if (psg_latch & 0x10u) {
            psg_vol[ch] = (uint8_t)(v & 0x0Fu);
            psg_update_voice(ch);
        } else if (ch < 3u) {
            psg_tone[ch] = (uint16_t)((psg_tone[ch] & 0x00Fu) | ((uint16_t)(v & 0x3Fu) << 4));
            psg_update_voice(ch);
        }
    }
}

static void render_rx78(int force) {
    if (force) {
        /* Invalidate every strip so the 5-strips-per-frame budget keeps redrawing them on
         * later frames too (bypassing the compare only fixed the first 5). */
        for (uint8_t i = 0u; i < 23u; i++) strip_hash[i] = 0x55555555u;
        cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = (uint8_t)(border_col & 7u); cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr16(cmd_buf + 4, 0u); wr16(cmd_buf + 6, 0u); wr16(cmd_buf + 8, 160u); wr16(cmd_buf + 10, 8u);
        __fb_draw(cmd_buf, 12);
        wr16(cmd_buf + 6, 192u);
        __fb_draw(cmd_buf, 12);
    }

    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;
    uint8_t drawn = 0u;
    /* 23 strips x 8 scanlines = 184 scanlines (y=8..191), 20 bytes/row = 160 px exact 1:1! */
    for (uint8_t st = 0u; st < 23u; st++) {
        uint16_t base = (uint16_t)st * 160u; /* 8 rows * 20 bytes = 160 B per plane */
        uint32_t h = 2166136261u;
        const uint32_t *wr = (const uint32_t *)(vram_r + base);
        const uint32_t *wg = (const uint32_t *)(vram_g + base);
        const uint32_t *wb = (const uint32_t *)(vram_b + base);
        for (int i = 0; i < 40; i++) {
            h = (h ^ wr[i]) * 16777619u;
            h = (h ^ wg[i]) * 16777619u;
            h = (h ^ wb[i]) * 16777619u;
        }
        if (h == strip_hash[st]) continue;
        if (drawn >= 5u) break;
        drawn++;

        for (uint8_t r = 0u; r < 8u; r++) {
            uint16_t ro = (uint16_t)(base + (uint16_t)r * 20u);
            uint8_t *dst = strip_buf + (uint16_t)r * 80u;
            for (uint8_t bx = 0u; bx < 20u; bx++) {
                uint8_t br = vram_r[ro + bx];
                uint8_t bg = vram_g[ro + bx];
                uint8_t bb = vram_b[ro + bx];
                uint8_t *o = dst + bx * 4u;
                if ((br | bg | bb) == 0u) {
                    *(uint32_t *)o = 0u;
                    continue;
                }
                for (uint8_t pair = 0u; pair < 4u; pair++) {
                    uint8_t c0 = (uint8_t)(((br >> 7) & 1u) | (((bg >> 7) & 1u) << 1) | (((bb >> 7) & 1u) << 2));
                    uint8_t c1 = (uint8_t)(((br >> 6) & 1u) | (((bg >> 6) & 1u) << 1) | (((bb >> 6) & 1u) << 2));
                    br <<= 2; bg <<= 2; bb <<= 2;
                    o[pair] = (uint8_t)((c0 << 4) | c1);
                }
            }
        }

        cmd_buf[0] = FB_OP_SPRITE;
        cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = SPR_PACKED_4BPP; cmd_buf[3] = 0u;
        wr16(cmd_buf + 4, 0u);
        wr16(cmd_buf + 6, (uint16_t)(8u + (uint16_t)st * 8u));
        wr16(cmd_buf + 8, 160u);
        wr16(cmd_buf + 10, 8u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 80u);
        __fb_draw(cmd_buf, 16);
        strip_hash[st] = h; /* only once the strip draw was issued */
    }
}

static void hw_init(void) {
    work_ram[0] = 0u; /* keep direct-mapped RAM & RGB planes alive in vmcc */
    vram_r[0] = 0u; vram_g[0] = 0u; vram_b[0] = 0u;
    for (int i = 0; i < 23; i++) strip_hash[i] = 0x5A5A5A5Au;
    frame_cnt = 0u; border_col = 0u; key_row = 0u; vblank_flag = 0u;
    psg_latch = 0u; psg_noise = 0u;
    for (int i = 0; i < 4; i++) { psg_vol[i] = 15u; psg_on[i] = 0u; }
    for (int i = 0; i < 3; i++) psg_tone[i] = 1u;
    inited = 1u;
}

int main(void) {
    uint8_t  port = (uint8_t)(io_mbox[0] & 0xFFu);
    uint8_t  val  = (uint8_t)(io_mbox[1] & 0xFFu);
    uint32_t kind = io_mbox[2];
    uint32_t cyc  = io_mbox[3];

    if (kind == KIND_INIT || !inited) {
        hw_init();
        io_mbox[4] = 0u;
        io_mbox[5] = cyc + RX78_FRAME_CYC;
        if (kind == KIND_INIT || kind == KIND_TICK) return 0;
    }

    if (kind == KIND_TICK) {
        if (irq_phase == 0u) {
            /* Schedule from the previous due time (not "now") so the frame rate can't drift;
             * resync if a whole period late. IRQ + next event are set before the render so a
             * fuel-exhausted render can't drop this frame's IRQ or re-fire the tick. */
            uint32_t due = io_mbox[5] ? io_mbox[5] : cyc;
            uint32_t nxt = due + 120u;
            if ((int)(nxt - cyc) <= 0) nxt = cyc + 120u;
            vblank_flag = 1u;
            irq_phase = 1u;
            io_mbox[4] = 1u; /* Assert short 120 T-state IM1 IRQ pulse! */
            io_mbox[5] = nxt;
            int force = (host_in[2] & 1u) ? 1 : 0;
            render_rx78(force);
            if (force) host_in[2] &= (uint8_t)~1u; /* consumed only after the forced render */
            frame_cnt++;
            host_status[0] = frame_cnt;
            host_status[1] = border_col;
            host_status[2] = psg_vol[0];
            host_status[3] = vram_r[160];
        } else {
            uint32_t due = io_mbox[5] ? io_mbox[5] : cyc;
            uint32_t nxt = due + (RX78_FRAME_CYC - 120u);
            if ((int)(nxt - cyc) <= 0) nxt = cyc + (RX78_FRAME_CYC - 120u);
            irq_phase = 0u;
            io_mbox[4] = 0u; /* Deassert IRQ cleanly! */
            io_mbox[5] = nxt;
        }
    } else if (kind == KIND_READ) {
        uint8_t ret = 0xFFu;
        if (port == 0xF4u) {
            ret = (key_row & 1u) ? host_in[1] : host_in[0];
        } else if (port == 0xF0u) {
            ret = vblank_flag ? 0x80u : 0x00u;
            vblank_flag = 0u;
        } else if (port == 0xF5u) {
            ret = host_in[1];
        }
        io_mbox[1] = ret;
        io_mbox[4] = irq_phase;
    } else if (kind == KIND_WRITE) {
        if (port == 0xFFu) psg_write(val);
        else if (port == 0xF4u) key_row = val;
        else if (port == 0xF6u) border_col = (uint8_t)(val & 7u);
        else if (port == 0xF7u) {
            /* Hardware 3-plane VRAM clear strobe */
            uint32_t *wr = (uint32_t *)vram_r;
            uint32_t *wg = (uint32_t *)vram_g;
            uint32_t *wb = (uint32_t *)vram_b;
            for (int i = 0; i < 920; i++) { wr[i] = 0u; wg[i] = 0u; wb[i] = 0u; }
        }
        io_mbox[4] = irq_phase;
    }
    return 0;
}
