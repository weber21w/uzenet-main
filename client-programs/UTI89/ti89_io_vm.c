/*
 * UTI89 — TI-89 / TI-89 Titanium / TI-92 Plus Motorola 68000 Hardware VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO TI-89 firmware hardcoding):
 *   - Motorola 68000 (COPROC_CPU_68000, big-endian)
 *   - True Dual-Plane 160x100 4-Shade Grayscale LCD mapped directly at authentic $4C00:
 *       * $4000-$5BFF -> `ti89_vram[7168]` (zero-overhead arena-mapped RAM!)
 *       * Plane 0 (Dark / Primary TI-89 LCD): $4C00-$53CF (100 rows x 20 bytes/row = 2,000 B)
 *       * Plane 1 (Light Grayscale Plane):    $5400-$5BCF (100 rows x 20 bytes/row = 2,000 B)
 *       * Blitted 1:1 full-width (160x100 @ x=0, y=4..103) using 10 x 10-row dirty strips!
 *   - Memory-mapped Hardware I/O ($FE00-$FE1F via COPROC_IO_HOOK_VM):
 *       * $FE00 (R): Live 60 Hz host frame sequence counter (host_in[10])
 *       * $FE00 (W): Present 160x100 LCD frame (hashes & blits dirty strips + advances audio)
 *       * $FE01 (R): Hardware status (lcd_mode | (calc_model << 4))
 *       * $FE02 (W): 2.5mm Link Port 1-bit speaker (COPROC_APU_W_PIN_EDGE @ 10 MHz)
 *       * $FE03 (W): Non-blocking TI-89 hardware tone SFX (COPROC_APU_W_TRIGGER, auto-cutoff)
 *       * $FE04 (W): Authentic 7x8 TI-89 keyboard matrix row mask (active-low)
 *       * $FE05 (R): Authentic 7x8 TI-89 keyboard matrix column read (active-low)
 *       * $FE06 (R): [NET2P] Player 2 link pad (active-low: D,L,R,U,A,B,ST,2P_ACTIVE)
 *       * $FE07 (R): Active model ID (0=TI-89, 1=TI-89 Titanium, 2=TI-92 Plus)
 *       * $FE08 (W): LCD control (bit0=LCD ON, bit1=4-shade grayscale ON, bit2=force redraw)
 *       * $FE0A (R): Fast 16-bit LFSR RNG byte
 *       * $FE0C (R): Live P1 game pad byte (active-low: D,L,R,U,A,B,X,Y)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA      0

#define MODEL_TI89        0u
#define MODEL_TI89T       1u
#define MODEL_TI92P       2u

#define FB_OP_SPRITE      0x05
#define SPR_PACKED_4BPP   0x04

#define APU_W_TRIGGER     0x01
#define APU_W_GATE        0x02
#define APU_W_PIN_CFG     0x0C
#define APU_W_PIN_EDGE    0x0D
#define APU_PIN_ENABLE    0x01
#define APU_PIN_KEEP_LVL  0x01  /* COPROC_APU_PIN_EDGE_KEEP_LVL (0x02 is STOP_PAT) */

#define KIND_READ         0
#define KIND_WRITE        1
#define KIND_TICK         2
#define KIND_INIT         3

/* 4-shade crisp TI-89 LCD palette indices in UTI89_PAL_CALC (12..15) */
#define LCD_C0            12u /* Classic light silver-olive LCD background */
#define LCD_C1            13u /* Light gray (1/3 shade: Plane 1 only) */
#define LCD_C2            14u /* Dark gray  (2/3 shade: Plane 0 only) */
#define LCD_C3            15u /* Crisp ink  (3/3 shade: Plane 0 + Plane 1) */

/* Plane offsets inside ti89_vram[] (which maps 68000 $4000-$5BFF!) */
#define PLANE0_OFF        0x0C00u /* $4C00-$53CF = Primary / Dark plane (2000 B) */
#define PLANE1_OFF        0x1400u /* $5400-$5BCF = Secondary / Light plane (2000 B) */

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0..6] key_row[0..6] active-low 7x8 TI-89 keypad matrix (0xFF = all released)
 *   [7]    cfg_flags: bit0 = force LCD redraw, bit1 = ON key pressed
 *   [8]    p2_pad:    active-low [NET2P] P2 pad (bit0=D,1=L,2=R,3=U,4=A,5=B,6=ST,7=2P_ACTIVE)
 *   [9]    calc_model: 0=TI-89, 1=TI-89 Titanium, 2=TI-92 Plus
 *   [10]   host_frame: increments 60 times/sec on every host VSync!
 *   [11]   p1_pad:    active-low P1 game pad (bit0=D,1=L,2=R,3=U,4=A,5=B,6=X,7=Y)
 *   [12..15] reserved */
uint8_t  host_in[16];

/* VM -> Host status block */
uint8_t  host_status[16];

/* Directly mapped to 68000 $4000-$5BFF (4K page 4 + 3K page 5 = 7,168 B):
 * Holds authentic TI-89 $4C00 Primary LCD plane AND $5400 Grayscale plane! */
uint8_t  ti89_vram[7168];

/* 10-row packed 4bpp strip composition buffer (10 rows x 80 B/row = 800 B for 160px!) */
uint8_t  strip_buf[800];
/* 10 strip dirty hashes (10 strips x 10 rows = 100 LCD rows!) */
uint32_t strip_hash[10];

/* Hardware register state */
uint8_t  calc_model;
uint8_t  key_mask;
uint8_t  lcd_mode;      /* bit0=LCD ON, bit1=4-shade grayscale ON */
uint8_t  link_out, spk_state;
uint8_t  frame_cnt;
uint16_t rng_state;

uint8_t  cmd_buf[16];

static void wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void fb_blit_strip(int32_t strip_idx) {
    int32_t y = 4 + strip_idx * 10;
    memset(cmd_buf, 0, 16);
    cmd_buf[0]  = FB_OP_SPRITE;
    cmd_buf[1]  = SLOT_VM_DATA;
    cmd_buf[2]  = SPR_PACKED_4BPP;
    cmd_buf[4]  = 0;   /* dst_x = 0 (full 160px 1:1!) */
    cmd_buf[6]  = y;   /* dst_y = 4..103 */
    cmd_buf[8]  = 160; /* src_w = 160 */
    cmd_buf[10] = 10;  /* src_h = 10 */
    cmd_buf[12] = (uint8_t)((uint32_t)strip_buf);
    cmd_buf[13] = (uint8_t)((uint32_t)strip_buf >> 8);
    cmd_buf[14] = 80;  /* sheet_stride = 80 B/row (160 px @ 4bpp) */
    __fb_draw(cmd_buf, 16);
}

static void render_lcd_frame(void) {
    int32_t force = host_in[7] & 1;
    int32_t on = lcd_mode & 1;
    int32_t gray = (lcd_mode >> 1) & 1;
    int32_t s, r, bx, dirty = 0;

    if (force) {
        memset(strip_hash, 0, sizeof(strip_hash));
        host_in[7] &= ~1;
    }

    for (s = 0; s < 10; s++) {
        uint32_t h = 2166136261u ^ ((uint32_t)lcd_mode << 16);
        int32_t y0 = s * 10;
        for (r = 0; r < 10; r++) {
            int32_t roff = (y0 + r) * 20;
            for (bx = 0; bx < 20; bx++) {
                uint32_t p0 = on ? (uint32_t)ti89_vram[PLANE0_OFF + roff + bx] : 0u;
                uint32_t p1 = (on && gray) ? (uint32_t)ti89_vram[PLANE1_OFF + roff + bx] : p0;
                h = (h ^ (p0 | (p1 << 8))) * 16777619u;
            }
        }
        if (h == 0u) h = 1u;
        if (strip_hash[s] != h) {
            dirty++;
            for (r = 0; r < 10; r++) {
                int32_t roff = (y0 + r) * 20;
                int32_t dst_row = r * 80;
                for (bx = 0; bx < 20; bx++) {
                    int32_t b0 = on ? ti89_vram[PLANE0_OFF + roff + bx] : 0;
                    int32_t b1 = (on && gray) ? ti89_vram[PLANE1_OFF + roff + bx] : b0;
                    int32_t d = dst_row + (bx << 2);
                    int32_t k;
                    for (k = 0; k < 4; k++) {
                        int32_t sh = 6 - (k << 1);
                        int32_t hi0 = (b0 >> (sh + 1)) & 1;
                        int32_t hi1 = (b1 >> (sh + 1)) & 1;
                        int32_t lo0 = (b0 >> sh) & 1;
                        int32_t lo1 = (b1 >> sh) & 1;
                        int32_t c0 = LCD_C0 + ((hi0 << 1) | hi1);
                        int32_t c1 = LCD_C0 + ((lo0 << 1) | lo1);
                        strip_buf[d + k] = (uint8_t)((c0 << 4) | c1);
                    }
                }
            }
            fb_blit_strip(s);
            strip_hash[s] = h; /* only once drawn: a fuel-aborted strip is redrawn next present */
        }
    }

    host_status[0] = ++frame_cnt;
    host_status[1] = lcd_mode;
    host_status[2] = calc_model;
    host_status[3] = (uint8_t)dirty;
    host_status[4] = host_in[10];
}

static void trigger_beep(uint8_t pitch) {
    if (pitch == 0u) {
        cmd_buf[0] = APU_W_GATE;
        cmd_buf[1] = 0u;
        cmd_buf[2] = 0u;
        cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }
    /* Crisp auto-cutoff square tone on APU voice 0 (~55 ms) */
    uint32_t pinc = 30000000u + (uint32_t)pitch * 3500000u;
    memset(cmd_buf, 0, 16);
    cmd_buf[0] = APU_W_TRIGGER;
    cmd_buf[1] = 0u;   /* voice 0 */
    cmd_buf[2] = 1u;   /* COPROC_APU_SRC_PULSE */
    cmd_buf[3] = 128u; /* 50% duty */
    cmd_buf[6] = 160u; /* volume */
    wr32(&cmd_buf[8], pinc);
    cmd_buf[12] = 0x0Du; /* GATE_ON | RST_PHASE | RST_ENV */
    wr16(&cmd_buf[14], 880u); /* ~56 ms @ 15,734 Hz */
    __apu_write(cmd_buf, 16);
}

static int32_t ti89_io_rd(int32_t addr) {
    int32_t reg = addr & 0x1F;
    if (reg == 0x00) return host_in[10]; /* 60 Hz VSync frame sequence */
    if (reg == 0x01) return (lcd_mode & 0x0F) | ((calc_model & 0x0F) << 4);
    if (reg == 0x02) return ((~link_out) & 3);
    if (reg == 0x05) {
        int32_t res = 0xFF, g;
        for (g = 0; g < 7; g++) {
            if ((key_mask & (1 << g)) == 0) res &= host_in[g];
        }
        return res;
    }
    if (reg == 0x06) return host_in[8];  /* [NET2P] P2 link pad */
    if (reg == 0x07) return calc_model;  /* 0=TI-89, 1=TI-89T, 2=TI-92+ */
    if (reg == 0x0A) {
        /* 16-bit Galois LFSR RNG */
        uint16_t lsb = rng_state & 1u;
        rng_state >>= 1;
        if (lsb) rng_state ^= 0xB400u;
        if (rng_state == 0u) rng_state = 0xACE1u;
        return (int32_t)(rng_state & 0xFFu);
    }
    if (reg == 0x0C) return host_in[11]; /* Live P1 game pad */
    return 0xFF;
}

static void ti89_io_wr(int32_t addr, int32_t val) {
    int32_t reg = addr & 0x1F;
    uint8_t v = (uint8_t)(val & 0xFF);
    if (reg == 0x00) {
        /* Present 160x100 4-shade grayscale LCD frame + advance pin audio clock */
        cmd_buf[0] = APU_W_PIN_EDGE;
        cmd_buf[1] = 0;
        cmd_buf[2] = APU_PIN_KEEP_LVL;
        cmd_buf[3] = 0;
        wr32(&cmd_buf[4], io_mbox[3]);
        __apu_write(cmd_buf, 8);
        render_lcd_frame();
        return;
    }
    if (reg == 0x02) {
        uint8_t spk = v & 3u;
        link_out = spk;
        if (spk != spk_state) {
            spk_state = spk;
            cmd_buf[0] = APU_W_PIN_EDGE;
            cmd_buf[1] = (spk == 0u) ? 0u : (spk == 1u) ? 96u : (spk == 2u) ? 160u : 48u;
            cmd_buf[2] = 0;
            cmd_buf[3] = 0;
            wr32(&cmd_buf[4], io_mbox[3]);
            __apu_write(cmd_buf, 8);
        }
        return;
    }
    if (reg == 0x03) { trigger_beep(v); return; }
    if (reg == 0x04) { key_mask = v; return; }
    if (reg == 0x08) {
        lcd_mode = v & 3u;
        if (v & 4u) memset(strip_hash, 0, sizeof(strip_hash));
        return;
    }
}

static void ti89_init(void) {
    memset(strip_hash, 0, sizeof(strip_hash));
    memset(host_status, 0, sizeof(host_status));
    calc_model = host_in[9];
    if (calc_model > MODEL_TI92P) calc_model = MODEL_TI89;
    key_mask = 0xFF;
    lcd_mode = 3u; /* LCD ON + 4-shade dual-plane grayscale ON */
    link_out = 0u; spk_state = 0u; frame_cnt = 0u;
    rng_state = 0xACE1u;

    /* Enable 10.0 MHz 1-bit link speaker DAC on APU */
    cmd_buf[0] = APU_W_PIN_CFG;
    cmd_buf[1] = APU_PIN_ENABLE;
    cmd_buf[2] = 200u;
    cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], 10000000u);
    wr32(&cmd_buf[8], io_mbox[3]);
    __apu_write(cmd_buf, 12);

    io_mbox[4] = 0u;
    io_mbox[5] = 0xFFFFFFFFu;
    render_lcd_frame();
}

int main(void) {
    for (;;) {
        uint32_t op = io_mbox[2];
        io_mbox[4] &= 1u;
        if (op == KIND_READ)       io_mbox[1] = ti89_io_rd(io_mbox[0] & 0xFFFF);
        else if (op == KIND_WRITE) ti89_io_wr(io_mbox[0] & 0xFFFF, io_mbox[1] & 0xFF);
        else if (op == KIND_INIT)  ti89_init();
        __yield();
    }
    return 0;
}
