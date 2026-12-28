/*
 * UORIC — Oric-1 / Oric Atmos (1983) Native 1 MHz 6502 + Oric ULA + AY-3-8912 IO VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Native MOS 6502A @ 1.0 MHz (COPROC_CPU_6502, 16,667 cycles/frame @ 60 Hz)
 *   - Authentic Oric ULA Video:
 *       * 240x200 Hi-Res ($A000-$BF3F) & 40x28 Text ($BB80-$BFDF) with authentic Oric
 *         Serial Attributes (0x00..0x07 Ink, 0x10..0x17 Paper, 0x18..0x1F Mode, bit7 Inverse)
 *       * Crisp 40-cell x 4px = 160x200 exact full-screen 8-color RGB renderer (25 dirty strips!)
 *   - Authentic 6522 VIA ($0300-$030F) + General Instrument AY-3-8912 3-ch + noise PSG
 *   - Oric IJK / PASE Dual Joystick + 2P EmuNet Lockstep ("oric")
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

#define ORIC_FRAME_CYC    16667u /* 6502A @ 1.0 MHz / 60 Hz */

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0] p1_pad: b0=U, b1=D, b2=L, b3=R, b4=B1, b5=B2, b6=SEL, b7=STA
 *   [1] p2_pad: [NET2P] P2 pad
 *   [2] cfg_flags: b0=force_redraw, b1=start_hires
 *   [3..4] tap_entry_lo, tap_entry_hi (loaded .TAP start address!) */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* Directly mapped 6502 RAM pages in SLOT_VM_DATA (0-wait RW!):
 *   ram_lo[8192]:  $0000-$1FFF (ZP, Stack, Page 2, User RAM $0400-$1FFF; $0300-$03FF VIA trapped!)
 *   vram_hi[12288]: $9000-$BFFF ($9800 Hi-Res Font, $A000-$BF3F Hi-Res VRAM, $B400 Text Font, $BB80 Text VRAM) */
uint8_t  ram_lo[8192];
uint8_t  vram_hi[12288];

/* 8-row packed 4bpp strip buffer (8 * 80 B = 640 B for 160 px!) */
uint8_t  strip_buf[640];
uint32_t strip_hash[25];
uint32_t strip_force; /* bit st set = strip st must repaint regardless of its hash */
uint32_t next_tick_cyc; /* deadline of the next frame tick */

/* 6522 VIA + AY-3-8912 PSG State */
uint8_t  via_ora, via_orb, via_ddra, via_ddrb, via_pcr, via_ifr, via_ier;
uint8_t  ay_reg;
uint8_t  ay_regs[16];
uint8_t  ay_on[4];
uint8_t  ula_hires; /* 0 = Text 40x28, 1 = Hi-Res 240x200 */

uint8_t  inited;
uint8_t  frame_cnt;
uint8_t  cmd_buf[20];

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void ay_update(void) {
    uint8_t mix = ay_regs[7];
    for (uint8_t ch = 0u; ch < 3u; ch++) {
        uint8_t vol = (uint8_t)(ay_regs[8u + ch] & 0x0Fu);
        uint8_t tone_off = (uint8_t)((mix >> ch) & 1u);
        uint8_t noise_off = (uint8_t)((mix >> (ch + 3u)) & 1u);
        if (vol == 0u || (tone_off && noise_off)) {
            if (ay_on[ch]) {
                cmd_buf[0] = APU_W_GATE; cmd_buf[1] = ch; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
                __apu_write(cmd_buf, 4);
                ay_on[ch] = 0u;
            }
            continue;
        }
        uint8_t wave = (!noise_off && tone_off) ? 4u : 1u;
        uint32_t hz;
        if (wave == 4u) {
            uint8_t np = (uint8_t)(ay_regs[6] & 0x1Fu);
            if (np == 0u) np = 1u;
            hz = 62500u / (uint32_t)np;
        } else {
            uint16_t per = (uint16_t)(ay_regs[ch * 2u] | ((uint16_t)(ay_regs[ch * 2u + 1u] & 0x0Fu) << 8));
            if (per == 0u) per = 1u;
            /* AY-3-8912 @ 1.0 MHz / 16 = 62,500 Hz */
            hz = 62500u / (uint32_t)per;
        }
        if (hz < 40u) hz = 40u;
        if (hz > 7000u) hz = 7000u;
        uint32_t pinc = hz * 272973u;
        cmd_buf[0] = APU_W_TRIGGER;
        cmd_buf[1] = ch; cmd_buf[2] = wave; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = (uint8_t)(vol * 10u); cmd_buf[7] = 0u;
        wr32(cmd_buf + 8, pinc);
        cmd_buf[12] = 0x0Du; cmd_buf[13] = 0u;
        wr16(cmd_buf + 14, 0u);
        __apu_write(cmd_buf, 16);
        ay_on[ch] = 1u;
    }
}

static void via_pcr_write(uint8_t v) {
    via_pcr = v;
    /* Authentic Oric-1 / Atmos VIA->AY-3-8912 control lines:
     *   0xFF (CA2=1, CB2=1): Latch AY register address from Port A
     *   0xEC (CA2=0, CB2=1): Write Port A to latched AY register */
    if (v == 0xFFu) {
        ay_reg = (uint8_t)(via_ora & 0x0Fu);
    } else if (v == 0xECu) {
        ay_regs[ay_reg & 0x0Fu] = via_ora;
        if (ay_reg <= 10u) ay_update();
    }
}

static void render_oric_ula(int force) {
    /* 25 strips x 8 scanlines = 200 scanlines (160x200 full screen!).
     * Oric Hi-Res VRAM lives at $A000-$BF3F -> vram_hi[0x1000..0x2F3F] (40 bytes/row x 200 rows).
     * Oric Text VRAM lives at $BB80-$BFDF -> vram_hi[0x2B80..0x2FDF] (40 cols x 28 rows). */
    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;
    uint8_t drawn = 0u;

    /* A forced redraw invalidates every strip, so the 5-strips-per-frame budget below still
     * repaints all 25 over the next frames (bypassing the compare would stop after 5). */
    if (force) strip_force = 0x01FFFFFFu; /* all 25 strips; idempotent, so back-to-back forces can't cancel */

    for (uint8_t st = 0u; st < 25u; st++) {
        uint16_t y0 = (uint16_t)st * 8u;
        uint16_t row_base = (uint16_t)(0x1000u + y0 * 40u); /* $A000 + y*40 */
        uint32_t h = (uint32_t)ula_hires * 16777619u;
        if (ula_hires) {
            const uint32_t *wp = (const uint32_t *)(vram_hi + row_base);
            for (int i = 0; i < 80; i++) h = (h ^ wp[i]) * 16777619u;
        } else {
            const uint8_t *tp = vram_hi + 0x2B80u + (uint16_t)st * 40u;
            for (int i = 0; i < 40; i++) h = (h ^ tp[i]) * 16777619u;
        }
        if (h == strip_hash[st] && !(strip_force & ((uint32_t)1u << st))) continue;
        if (drawn >= 5u) break;
        drawn++;

        for (uint8_t r = 0u; r < 8u; r++) {
            uint8_t *dst = strip_buf + (uint16_t)r * 80u;
            uint8_t ink = 7u;   /* Default Oric White ink */
            uint8_t paper = 0u; /* Default Oric Black paper */
            const uint8_t *src = ula_hires
                ? (vram_hi + row_base + (uint16_t)r * 40u)
                : (vram_hi + 0x2B80u + (uint16_t)st * 40u);

            for (uint8_t cx = 0u; cx < 40u; cx++) {
                uint8_t b = src[cx];
                uint8_t inv = (uint8_t)((b & 0x80u) ? 7u : 0u);
                uint8_t raw = (uint8_t)(b & 0x7Fu);
                uint8_t *o = dst + cx * 2u;

                if (raw < 0x20u) {
                    /* Authentic Oric Serial Attribute! */
                    if (raw <= 0x07u) ink = raw;
                    else if (raw >= 0x10u && raw <= 0x17u) paper = (uint8_t)(raw & 7u);
                    else if (raw == 0x1Eu || raw == 0x1Fu) ula_hires = 1u;
                    else if (raw == 0x1Au || raw == 0x1Bu) ula_hires = 0u;
                    uint8_t pc = (uint8_t)(paper ^ inv);
                    uint8_t p2 = (uint8_t)((pc << 4) | pc);
                    o[0] = p2; o[1] = p2;
                    continue;
                }

                uint8_t bits;
                if (ula_hires) {
                    bits = (uint8_t)(raw & 0x3Fu);
                } else {
                    bits = (uint8_t)(vram_hi[0x2400u + (uint16_t)raw * 8u + r] & 0x3Fu);
                }
                uint8_t fg = (uint8_t)(ink ^ inv);
                uint8_t bg = (uint8_t)(paper ^ inv);
                if (bits == 0u) {
                    uint8_t b2 = (uint8_t)((bg << 4) | bg);
                    o[0] = b2; o[1] = b2;
                } else if (bits == 0x3Fu) {
                    uint8_t f2 = (uint8_t)((fg << 4) | fg);
                    o[0] = f2; o[1] = f2;
                } else {
                    /* Sample 4 crisp pixels from 6-pixel Oric cell (bits 5, 4, 2, 0 -> 160 px!) */
                    uint8_t p0 = (bits & 0x20u) ? fg : bg;
                    uint8_t p1 = (bits & 0x10u) ? fg : bg;
                    uint8_t p2 = (bits & 0x04u) ? fg : bg;
                    uint8_t p3 = (bits & 0x01u) ? fg : bg;
                    o[0] = (uint8_t)((p0 << 4) | p1);
                    o[1] = (uint8_t)((p2 << 4) | p3);
                }
            }
        }

        cmd_buf[0] = FB_OP_SPRITE;
        cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = SPR_PACKED_4BPP; cmd_buf[3] = 0u;
        wr16(cmd_buf + 4, 0u);
        wr16(cmd_buf + 6, y0);
        wr16(cmd_buf + 8, 160u);
        wr16(cmd_buf + 10, 8u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 80u);
        __fb_draw(cmd_buf, 16);
        strip_hash[st] = h; /* only once the strip is drawn: a fuel abort mid-strip redraws it */
        strip_force &= ~((uint32_t)1u << st);
    }
}

static void hw_init(void) {
    ram_lo[0] = 0u; /* keep direct-mapped RAM & VRAM alive in vmcc */
    vram_hi[0] = 0u;
    for (int i = 0; i < 25; i++) strip_hash[i] = 0x5A5A5A5Au;
    strip_force = 0x01FFFFFFu;
    for (int i = 0; i < 16; i++) ay_regs[i] = 0u;
    ay_regs[7] = 0x3Fu;
    for (int i = 0; i < 4; i++) ay_on[i] = 0u;
    via_ora = via_orb = via_ddra = via_ddrb = via_pcr = via_ifr = via_ier = 0u;
    ay_reg = 0u;
    ula_hires = (host_in[2] & 2u) ? 1u : 1u; /* Hi-Res ready */
    frame_cnt = 0u;
    inited = 1u;
}

int main(void) {
    uint16_t addr = (uint16_t)io_mbox[0];
    uint8_t  val  = (uint8_t)(io_mbox[1] & 0xFFu);
    uint32_t kind = io_mbox[2];
    uint32_t cyc  = io_mbox[3];

    if (kind == KIND_INIT || !inited) {
        hw_init();
        io_mbox[4] = 0u;
        next_tick_cyc = cyc + ORIC_FRAME_CYC;
        io_mbox[5] = next_tick_cyc;
        if (kind == KIND_INIT || kind == KIND_TICK) return 0;
    }

    if (kind == KIND_TICK) {
        via_ifr |= 0xC0u; /* Timer 1 IRQ flag */
        int force = (host_in[2] & 1u) ? 1 : 0;
        if (force) host_in[2] &= (uint8_t)~1u;
        /* Raise the IRQ and schedule the next frame BEFORE rendering: if the render runs out of
         * fuel the VM is abandoned and only the mailbox survives. Schedule from the previous
         * deadline (no drift); resync if a whole frame behind or implausibly far ahead. */
        io_mbox[4] = (via_ier & 0x40u) ? 1u : 0u;
        next_tick_cyc += ORIC_FRAME_CYC;
        {
            uint32_t ahead = next_tick_cyc - cyc; /* wraps huge when the deadline is behind */
            if (ahead == 0u || ahead > 2u * ORIC_FRAME_CYC) next_tick_cyc = cyc + ORIC_FRAME_CYC;
        }
        io_mbox[5] = next_tick_cyc;
        render_oric_ula(force);
        frame_cnt++;
        host_status[0] = frame_cnt;
        host_status[1] = ula_hires;
        host_status[2] = ay_regs[8];
        host_status[3] = vram_hi[0x1000u];
    } else if (kind == KIND_READ) {
        uint8_t ret = 0xFFu;
        uint8_t r = (uint8_t)(addr & 0x1Fu);
        if (r == 0x00u) ret = via_orb;
        else if (r == 0x01u || r == 0x0Fu) ret = via_ora;
        else if (r == 0x04u) { ret = 0u; via_ifr &= (uint8_t)~0x40u; } /* T1C-L ack IRQ */
        else if (r == 0x0Du) ret = via_ifr;
        else if (r == 0x0Eu) ret = via_ier;
        else if (r == 0x10u) ret = host_in[0]; /* IJK/PASE P1 Joystick (active-high) */
        else if (r == 0x11u) ret = host_in[1]; /* IJK/PASE P2 Joystick [NET2P] */
        else if (r == 0x12u) ret = host_in[3]; /* Loaded .TAP entry lo */
        else if (r == 0x13u) ret = host_in[4]; /* Loaded .TAP entry hi */
        io_mbox[1] = ret;
        io_mbox[4] = ((via_ifr & 0x40u) && (via_ier & 0x40u)) ? 1u : 0u;
    } else if (kind == KIND_WRITE) {
        uint8_t r = (uint8_t)(addr & 0x1Fu);
        if (r == 0x00u) via_orb = val;
        else if (r == 0x01u || r == 0x0Fu) via_ora = val;
        else if (r == 0x02u) via_ddrb = val;
        else if (r == 0x03u) via_ddra = val;
        else if (r == 0x0Cu) via_pcr_write(val);
        else if (r == 0x0Du) via_ifr &= (uint8_t)~val;
        else if (r == 0x0Eu) {
            if (val & 0x80u) via_ier |= (uint8_t)(val & 0x7Fu);
            else via_ier &= (uint8_t)~(val & 0x7Fu);
        } else if (r == 0x18u) {
            /* Fast ULA Hi-Res VRAM clear strobe */
            uint32_t *w = (uint32_t *)(vram_hi + 0x1000u);
            for (int i = 0; i < 2000; i++) w[i] = 0x40404040u;
        }
        io_mbox[4] = ((via_ifr & 0x40u) && (via_ier & 0x40u)) ? 1u : 0u;
    }
    return 0;
}
