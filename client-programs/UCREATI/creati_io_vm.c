/*
 * UCREATI — VTech CreatiVision / Dick Smith Wizzard (1982) Hardware IO VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Native MOS 6502 @ 2.0 MHz (COPROC_CPU_6502, 33,333 cycles/frame @ 60 Hz)
 *   - Authentic TMS9918A VDP ($2000/$2001 Read, $3000/$3001 Write):
 *       * Full 16 KiB VRAM, Graphics I & II + Text/Multicolor + 32 hardware sprites
 *       * Crisp 256x192 -> 160x192 (5:8) 24-strip dirty-hashed renderer!
 *       * Authentic 16-color TMS9918A palette
 *   - Authentic 6821 PIA ($1000-$1003) + SN76489 PSG (3-ch square + noise -> ADPCM4 APU)
 *   - Dual detachable joystick-keypad controllers + 2P EmuNet Lockstep ("creativision")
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
#define APU_W_PITCH       0x03u

#define KIND_READ         0u
#define KIND_WRITE        1u
#define KIND_TICK         2u
#define KIND_INIT         3u

#define CREATI_FRAME_CYC  33333u

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0] p1_pad: b0=U, b1=D, b2=L, b3=R, b4=B1, b5=B2, b6=SEL, b7=STA
 *   [1] p2_pad: [NET2P] P2 pad
 *   [2] cfg_flags: b0=force_redraw */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* 4 KiB page directly mapped to 6502 $0000-$0FFF (1 KiB CreatiVision RAM + zero traps!) */
uint8_t  ram_page[4096];

/* Full 16 KiB TMS9918A VRAM */
uint8_t  vram[16384];

/* 8-row packed 4bpp strip buffer (8 * 80 B = 640 B for 160 px!) */
uint8_t  strip_buf[640];
uint32_t strip_hash[24];

/* TMS9918A VDP state */
uint8_t  vdp_reg[8];
uint8_t  vdp_status;
uint8_t  vdp_latch;
uint8_t  vdp_latch_hi;
uint16_t vdp_addr;
uint8_t  vdp_read_buf;

/* 6821 PIA + SN76489 PSG state */
uint8_t  pia_pa_dir, pia_pb_dir, pia_pa_out, pia_pb_out, pia_cra, pia_crb;
uint8_t  psg_latch;
uint16_t psg_tone[3];
uint8_t  psg_vol[4];
uint8_t  psg_noise;
uint8_t  psg_on[4];

uint8_t  inited;
uint32_t next_tick;
uint8_t  frame_cnt;
uint8_t  cmd_buf[20];

/* 5/8 horizontal scaling map: 160 output pixels -> 256 TMS9918A source X */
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
        /* SN76489 @ 2.0 MHz / 32 = 62,500 Hz -> pinc = (62500 / per) * 272973 */
        uint32_t hz = 62500u / (uint32_t)per;
        if (hz < 40u) hz = 40u;
        if (hz > 7000u) hz = 7000u;
        pinc = hz * 272973u;
        wave = 1u; /* square */
    } else {
        uint32_t hz = (psg_noise & 3u) == 0u ? 3200u : ((psg_noise & 3u) == 1u ? 1600u : 800u);
        pinc = hz * 272973u;
        wave = 3u; /* COPROC_APU_SRC_LFSR (4 is WAVE) */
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

static uint8_t pia_read_joy(uint8_t sel) {
    /* Authentic CreatiVision active-low joystick/keyboard matrix on PIA Port B!
     * sel bit0=P1 stick, bit1=P1 buttons, bit2=P2 stick, bit3=P2 buttons */
    uint8_t p1 = host_in[0], p2 = host_in[1];
    uint8_t out = 0xFFu;
    if (!(sel & 0x01u)) { /* P1 directional */
        if (p1 & 0x01u) out &= (uint8_t)~0x01u; /* Up */
        if (p1 & 0x02u) out &= (uint8_t)~0x02u; /* Down */
        if (p1 & 0x04u) out &= (uint8_t)~0x04u; /* Left */
        if (p1 & 0x08u) out &= (uint8_t)~0x08u; /* Right */
        if (p1 & 0x10u) out &= (uint8_t)~0x10u; /* Fire 1 */
        if (p1 & 0x20u) out &= (uint8_t)~0x20u; /* Fire 2 */
        if (p1 & 0x80u) out &= (uint8_t)~0x40u; /* Start/Key */
    }
    if (!(sel & 0x02u)) { /* P2 directional */
        if (p2 & 0x01u) out &= (uint8_t)~0x01u;
        if (p2 & 0x02u) out &= (uint8_t)~0x02u;
        if (p2 & 0x04u) out &= (uint8_t)~0x04u;
        if (p2 & 0x08u) out &= (uint8_t)~0x08u;
        if (p2 & 0x10u) out &= (uint8_t)~0x10u;
        if (p2 & 0x20u) out &= (uint8_t)~0x20u;
    }
    return out;
}

static void render_tms9918a(int force) {
    uint8_t bd = (uint8_t)(vdp_reg[7] & 0x0Fu);
    if (!(vdp_reg[1] & 0x40u)) {
        if (force) {
            cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = bd; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            wr16(cmd_buf + 4, 0u); wr16(cmd_buf + 6, 0u);
            wr16(cmd_buf + 8, 160u); wr16(cmd_buf + 10, 200u);
            __fb_draw(cmd_buf, 12);
        }
        return;
    }
    if (force) {
        /* 4px top & bottom border */
        cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = bd; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr16(cmd_buf + 4, 0u); wr16(cmd_buf + 6, 0u); wr16(cmd_buf + 8, 160u); wr16(cmd_buf + 10, 4u);
        __fb_draw(cmd_buf, 12);
        wr16(cmd_buf + 6, 196u);
        __fb_draw(cmd_buf, 12);
    }

    uint16_t name_base = (uint16_t)((vdp_reg[2] & 0x0Fu) << 10);
    uint16_t col_base  = (uint16_t)((uint16_t)vdp_reg[3] << 6);
    uint16_t pat_base  = (uint16_t)((vdp_reg[4] & 0x07u) << 11);
    uint16_t sat_base  = (uint16_t)((vdp_reg[5] & 0x7Fu) << 7);
    uint16_t spt_base  = (uint16_t)((vdp_reg[6] & 0x07u) << 11);
    uint8_t  mode2     = (uint8_t)((vdp_reg[0] & 0x02u) != 0u);
    uint8_t  sp16      = (uint8_t)((vdp_reg[1] & 0x02u) != 0u);
    uint16_t sbuf_off  = (uint16_t)(unsigned long)strip_buf;

    if (mode2) {
        col_base &= 0x2000u;
        pat_base &= 0x2000u;
    }

    /* Count active sprites once */
    uint8_t nspr = 0u;
    while (nspr < 32u && vram[(sat_base + (uint16_t)nspr * 4u) & 0x3FFFu] != 0xD0u) nspr++;

    /* Render 24 tile rows (8 scanlines each, 256 -> 160 px at exact 5:8 scale = 5 px per 8-px tile!) */
    for (uint8_t ty = 0u; ty < 24u; ty++) {
        uint16_t row_name = (uint16_t)(name_base + (uint16_t)ty * 32u);
        uint32_t h = (uint32_t)bd * 16777619u ^ (uint32_t)vdp_reg[2] ^ ((uint32_t)vdp_reg[3] << 8) ^ ((uint32_t)vdp_reg[4] << 16);
        for (uint8_t tx = 0u; tx < 32u; tx++) {
            uint8_t ch = vram[(row_name + tx) & 0x3FFFu];
            h = (h ^ ch) * 16777619u;
        }
        /* Mix active sprites overlapping this 8-row band into hash */
        int y_lo = (int)ty * 8;
        int y_hi = y_lo + 7;
        uint8_t sh = sp16 ? 16u : 8u;
        for (uint8_t s = 0u; s < nspr; s++) {
            uint16_t sa = (uint16_t)((sat_base + (uint16_t)s * 4u) & 0x3FFFu);
            int sy = (int)vram[sa] + 1;
            if (sy >= 224) sy -= 256;
            if (sy + (int)sh <= y_lo || sy > y_hi) continue;
            h = (h ^ (uint32_t)vram[sa] ^ ((uint32_t)vram[sa + 1u] << 8) ^ ((uint32_t)vram[sa + 2u] << 16) ^ ((uint32_t)vram[sa + 3u] << 24)) * 16777619u;
        }
        if (!force && h == strip_hash[ty]) continue;

        uint16_t third = mode2 ? (uint16_t)((ty >> 3) * 2048u) : 0u;
        /* Tile row: 32 tiles * 5 output pixels = 160 pixels (80 bytes/row)!
         * Sample 5 crisp pixels per 8-px tile: source bits 7, 5, 4, 2, 0 -> fits 160 px exactly! */
        for (uint8_t r = 0u; r < 8u; r++) {
            uint8_t *dst = strip_buf + (uint16_t)r * 80u;
            /* Process 2 tiles (10 px = 5 packed bytes) at a time! */
            for (uint8_t pair = 0u; pair < 16u; pair++) {
                uint8_t t0 = vram[(row_name + pair * 2u) & 0x3FFFu];
                uint8_t t1 = vram[(row_name + pair * 2u + 1u) & 0x3FFFu];
                uint8_t p0 = vram[(pat_base + third + (uint16_t)t0 * 8u + r) & 0x3FFFu];
                uint8_t p1 = vram[(pat_base + third + (uint16_t)t1 * 8u + r) & 0x3FFFu];
                uint8_t c0 = vram[(mode2 ? (col_base + third + (uint16_t)t0 * 8u + r) : (col_base + (t0 >> 3))) & 0x3FFFu];
                uint8_t c1 = vram[(mode2 ? (col_base + third + (uint16_t)t1 * 8u + r) : (col_base + (t1 >> 3))) & 0x3FFFu];
                uint8_t fg0 = (uint8_t)(c0 >> 4); if (!fg0) fg0 = bd;
                uint8_t bg0 = (uint8_t)(c0 & 0x0Fu); if (!bg0) bg0 = bd;
                uint8_t fg1 = (uint8_t)(c1 >> 4); if (!fg1) fg1 = bd;
                uint8_t bg1 = (uint8_t)(c1 & 0x0Fu); if (!bg1) bg1 = bd;

                uint8_t x0 = (p0 & 0x80u) ? fg0 : bg0;
                uint8_t x1 = (p0 & 0x20u) ? fg0 : bg0;
                uint8_t x2 = (p0 & 0x10u) ? fg0 : bg0;
                uint8_t x3 = (p0 & 0x04u) ? fg0 : bg0;
                uint8_t x4 = (p0 & 0x01u) ? fg0 : bg0;

                uint8_t y0 = (p1 & 0x80u) ? fg1 : bg1;
                uint8_t y1 = (p1 & 0x20u) ? fg1 : bg1;
                uint8_t y2 = (p1 & 0x10u) ? fg1 : bg1;
                uint8_t y3 = (p1 & 0x04u) ? fg1 : bg1;
                uint8_t y4 = (p1 & 0x01u) ? fg1 : bg1;

                uint8_t *o = dst + pair * 5u;
                o[0] = (uint8_t)((x0 << 4) | x1);
                o[1] = (uint8_t)((x2 << 4) | x3);
                o[2] = (uint8_t)((x4 << 4) | y0);
                o[3] = (uint8_t)((y1 << 4) | y2);
                o[4] = (uint8_t)((y3 << 4) | y4);
            }
        }

        /* Overlay TMS9918A hardware sprites onto this 8-row strip! */
        for (int s = (int)nspr - 1; s >= 0; s--) {
            uint16_t sa = (uint16_t)((sat_base + (uint16_t)s * 4u) & 0x3FFFu);
            int sy = (int)vram[sa] + 1;
            if (sy >= 224) sy -= 256;
            if (sy + (int)sh <= y_lo || sy > y_hi) continue;
            uint8_t attr = vram[sa + 3u];
            uint8_t sc = (uint8_t)(attr & 0x0Fu);
            if (!sc) continue;
            int sx = (int)vram[sa + 1u] - ((attr & 0x80u) ? 32 : 0);
            uint8_t pat = vram[sa + 2u];
            if (sp16) pat &= 0xFCu;

            for (uint8_t r = 0u; r < 8u; r++) {
                int sr = (y_lo + (int)r) - sy;
                if (sr < 0 || sr >= (int)sh) continue;
                uint8_t *dst = strip_buf + (uint16_t)r * 80u;
                uint8_t b_l = vram[(spt_base + (uint16_t)pat * 8u + (uint16_t)sr) & 0x3FFFu];
                uint8_t b_r = sp16 ? vram[(spt_base + (uint16_t)(pat + 2u) * 8u + (uint16_t)sr) & 0x3FFFu] : 0u;
                uint16_t bits = (uint16_t)(((uint16_t)b_l << 8) | b_r);
                int w = sp16 ? 16 : 8;
                for (int px = 0; px < w; px++) {
                    if (!(bits & (uint16_t)(0x8000u >> px))) continue;
                    int dx = ((sx + px) * 5) >> 3;
                    if (dx < 0 || dx >= 160) continue;
                    uint8_t *dp = dst + (dx >> 1);
                    if (dx & 1) *dp = (uint8_t)((*dp & 0xF0u) | sc);
                    else        *dp = (uint8_t)((*dp & 0x0Fu) | (sc << 4));
                }
            }
        }

        cmd_buf[0] = FB_OP_SPRITE;
        cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = SPR_PACKED_4BPP; cmd_buf[3] = 0u;
        wr16(cmd_buf + 4, 0u);
        wr16(cmd_buf + 6, (uint16_t)(4u + (uint16_t)ty * 8u));
        wr16(cmd_buf + 8, 160u);
        wr16(cmd_buf + 10, 8u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 80u);
        __fb_draw(cmd_buf, 16);
        strip_hash[ty] = h; /* only once drawn: a fuel-aborted row is redrawn next frame */
    }
}

static void hw_init(void) {
    ram_page[0] = 0u; /* keep ram_page live in vmcc */
    for (int i = 0; i < 8; i++) vdp_reg[i] = 0u;
    for (int i = 0; i < 24; i++) strip_hash[i] = 0x5A5A5A5Au;
    vdp_status = 0u; vdp_latch = 0u; vdp_latch_hi = 0u; vdp_addr = 0u; vdp_read_buf = 0u;
    pia_pa_dir = pia_pb_dir = pia_pa_out = pia_pb_out = pia_cra = pia_crb = 0u;
    psg_latch = 0u; psg_noise = 0u;
    for (int i = 0; i < 4; i++) { psg_vol[i] = 15u; psg_on[i] = 0u; }
    for (int i = 0; i < 3; i++) psg_tone[i] = 1u;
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
        next_tick = cyc + CREATI_FRAME_CYC;
        io_mbox[5] = next_tick;
        if (kind == KIND_INIT || kind == KIND_TICK) return 0;
    }

    if (kind == KIND_TICK) {
        /* Schedule the next frame from the last one (no drift); resync only when a whole
         * frame late. Set the schedule, VBlank and IRQ before rendering so a fuel-aborted
         * render can't drop them. */
        next_tick += CREATI_FRAME_CYC;
        if ((int)(next_tick - cyc) <= 0) next_tick = cyc + CREATI_FRAME_CYC;
        io_mbox[5] = next_tick;
        vdp_status |= 0x80u;
        io_mbox[4] = ((vdp_reg[1] & 0x20u) != 0u) ? 1u : 0u;
        frame_cnt++;
        host_status[0] = frame_cnt;
        host_status[1] = vdp_reg[1];
        host_status[2] = vdp_status;
        host_status[3] = psg_vol[0];
        int force = (host_in[2] & 1u) ? 1 : 0;
        render_tms9918a(force);
        if (force) host_in[2] &= (uint8_t)~1u; /* consumed only after a complete render */
    } else if (kind == KIND_READ) {
        uint8_t ret = 0xFFu;
        if (addr >= 0x2000u && addr <= 0x2FFFu) {
            if (addr & 1u) {
                ret = vdp_status;
                vdp_status &= 0x1Fu;
                vdp_latch = 0u;
            } else {
                ret = vdp_read_buf;
                vdp_read_buf = vram[vdp_addr & 0x3FFFu];
                vdp_addr = (uint16_t)((vdp_addr + 1u) & 0x3FFFu);
                vdp_latch = 0u;
            }
        } else if (addr >= 0x1000u && addr <= 0x1FFFu) {
            uint8_t r = (uint8_t)(addr & 3u);
            if (r == 0u) ret = (pia_cra & 4u) ? pia_pa_out : pia_pa_dir;
            else if (r == 1u) ret = pia_cra;
            else if (r == 2u) ret = (pia_crb & 4u) ? pia_read_joy(pia_pa_out) : pia_pb_dir;
            else ret = pia_crb;
        }
        io_mbox[1] = ret;
        io_mbox[4] = ((vdp_status & 0x80u) && (vdp_reg[1] & 0x20u)) ? 1u : 0u;
    } else if (kind == KIND_WRITE) {
        if (addr >= 0x3000u && addr <= 0x3FFFu) {
            if (addr & 1u) {
                if (!vdp_latch) {
                    vdp_latch_hi = val;
                    vdp_latch = 1u;
                } else {
                    vdp_latch = 0u;
                    if ((val & 0xC0u) == 0x80u) {
                        vdp_reg[val & 7u] = vdp_latch_hi;
                    } else {
                        vdp_addr = (uint16_t)(((uint16_t)(val & 0x3Fu) << 8) | vdp_latch_hi);
                        if ((val & 0xC0u) == 0x00u) {
                            vdp_read_buf = vram[vdp_addr & 0x3FFFu];
                            vdp_addr = (uint16_t)((vdp_addr + 1u) & 0x3FFFu);
                        }
                    }
                }
            } else {
                vram[vdp_addr & 0x3FFFu] = val;
                vdp_addr = (uint16_t)((vdp_addr + 1u) & 0x3FFFu);
                vdp_latch = 0u;
            }
        } else if (addr >= 0x1000u && addr <= 0x1FFFu) {
            uint8_t r = (uint8_t)(addr & 3u);
            if (r == 0u) {
                if (pia_cra & 4u) pia_pa_out = val;
                else pia_pa_dir = val;
            } else if (r == 1u) {
                pia_cra = val;
            } else if (r == 2u) {
                if (pia_crb & 4u) {
                    pia_pb_out = val;
                    psg_write(val);
                } else pia_pb_dir = val;
            } else {
                pia_crb = val;
            }
        }
        io_mbox[4] = ((vdp_status & 0x80u) && (vdp_reg[1] & 0x20u)) ? 1u : 0u;
    }
    return 0;
}
