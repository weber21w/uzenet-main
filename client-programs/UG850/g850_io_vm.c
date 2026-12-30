/*
 * UG850 — Sharp PC-G850V / PC-G850VS / PC-G850S Native 8 MHz Z80 Hardware IO VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Real Zilog Z80 @ 8.0 MHz (COPROC_CPU_Z80, 133,333 T-states/frame @ 60 Hz)
 *   - Authentic Sharp SED1560-compatible 144x48 STN LCD (6 pages x 144 columns = 864 B):
 *       * Port $40 (W): SED1560 LCD command (0xB0..0xB5 page, 0x10..0x1F col hi, 0x00..0x0F col lo, 0xAE/AF on/off, 0xA6/A7 inv)
 *       * Port $41 (W/R): SED1560 LCD data (reads/writes g850_vram_page[0x800 + page*144 + col], auto-inc col!)
 *       * Also directly memory-mapped at Z80 $F800-$FB5F for zero-overhead Z80 arcade rendering!
 *       * Blitted 1:1 (144x48 @ x=8..151, y=8..55) using 6 x 8-row dirty-hash strips!
 *   - Authentic Sharp PC-G850 Ports:
 *       * Port $11/$12 (W): 8x8 keyboard matrix strobe
 *       * Port $10 (R):     keyboard column read (active-high bit set when key pressed)
 *       * Port $18 (W):     1-bit Sharp piezo buzzer (COPROC_APU_W_PIN_EDGE @ 8.0 MHz)
 *       * Port $1E (W):     non-blocking APU square tone (1..255)
 *       * Port $19/$69 (W): ROM bank select (traps to host when real G850V.ROM is loaded!)
 *       * Port $70 (R):     live P1 game pad (active-low: D,L,R,U,A,B,X,Y)
 *       * Port $71 (R):     [NET2P] P2 pad (active-low: D,L,R,U,A,B,ST,2P_ACTIVE)
 *       * Port $72 (R):     60 Hz frame counter
 *       * Port $73 (R):     fast LFSR RNG byte
 *       * Port $74 (R):     model ID (0=PC-G850V, 1=PC-G850VS, 2=PC-G850S)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA      0u

#define FB_OP_SPRITE      0x05u
#define SPR_PACKED_4BPP   0x04u

#define APU_W_TRIGGER     0x01u
#define APU_W_GATE        0x02u
#define APU_W_PIN_CFG     0x0Cu
#define APU_W_PIN_EDGE    0x0Du
#define APU_PIN_ENABLE    0x01u
#define APU_PIN_KEEP_LVL  0x01u  /* COPROC_APU_PIN_EDGE_KEEP_LVL */

#define KIND_READ         0
#define KIND_WRITE        1
#define KIND_TICK         2
#define KIND_INIT         3

#define LCD_C0            12u
#define LCD_C3            15u

#define VRAM_LCD_OFF      0x800u /* $F800-$FB5F = 6 pages x 144 cols = 864 B */

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0..6] key_row[0..6] (active-high pressed bits per Sharp strobe row!)
 *   [7]    cfg_flags: bit0=force_redraw, bit2=real_rom
 *   [8]    p1_pad: active-low (D,L,R,U,A,B,X,Y)
 *   [9]    p2_pad: active-low (D,L,R,U,A,B,ST,2P_ACTIVE)
 *   [10]   calc_model: 0=PC-G850V, 1=PC-G850VS, 2=PC-G850S
 *   [11..15] reserved */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* Directly mapped to Z80 $F000-$FFFF (4,096 B): holds $F800-$FB5F 144x48 LCD VRAM! */
uint8_t  g850_vram_page[4096];

/* 8-row packed 4bpp strip buffer (8 rows x 72 B/row = 576 B for 144px!) */
uint8_t  strip_buf[576];
uint32_t strip_hash[6];

/* Hardware registers */
uint8_t  inited;
uint8_t  irq_pend;
uint8_t  lcd_page;
uint8_t  lcd_col;
uint8_t  lcd_on;
uint8_t  lcd_inv;
uint8_t  key_strobe;
uint8_t  rom_bank;
uint8_t  spk_lvl;
uint8_t  frame_cnt;
uint16_t rng_state;
uint8_t  cmd_buf[16];

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void init_pin_audio(uint32_t cyc) {
    /* coproc_apu_op_pin_cfg_t: op, flags, vol, pan, cpu_hz, init_cycle (12 B) */
    memset(cmd_buf, 0, 12);
    cmd_buf[0] = APU_W_PIN_CFG;
    cmd_buf[1] = APU_PIN_ENABLE;
    cmd_buf[2] = 120u;  /* gain */
    cmd_buf[3] = 0u;    /* pan centre */
    wr32(cmd_buf + 4, 8000000u); /* 8.0 MHz Z80 clock */
    wr32(cmd_buf + 8, cyc);
    __apu_write(cmd_buf, 12);
}

static void trigger_beep(uint8_t pitch) {
    if (pitch == 0u) {
        cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }
    uint32_t pinc = 35000000u + (uint32_t)pitch * 3200000u;
    memset(cmd_buf, 0, 16);
    cmd_buf[0] = APU_W_TRIGGER;
    cmd_buf[1] = 0u;
    cmd_buf[2] = 1u;   /* PULSE */
    cmd_buf[3] = 128u; /* 50% duty */
    cmd_buf[6] = 150u; /* volume */
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du;
    wr16(cmd_buf + 14, 720u); /* ~45 ms */
    __apu_write(cmd_buf, 16);
}

static void render_lcd(void) {
    int force = (host_in[7] & 1u) ? 1 : 0;
    if (force) {
        for (int s = 0; s < 6; s++) strip_hash[s] = 0x55555555u;
        host_in[7] &= (uint8_t)~1u;
    }
    uint16_t sbuf_off = (uint16_t)(unsigned long)strip_buf;
    uint8_t xor_m = lcd_inv ? 0xFFu : 0x00u;

    /* 6 SED1560 pages x 144 vertical-byte columns -> 6 strips of 8x144 pixels! */
    for (int p = 0; p < 6; p++) {
        uint8_t *src = g850_vram_page + VRAM_LCD_OFF + p * 144;
        uint32_t h = (2166136261u ^ ((uint32_t)lcd_on << 8) ^ xor_m);
        uint32_t *w = (uint32_t *)src;
        for (int i = 0; i < 36; i++) h = (h ^ w[i]) * 16777619u;
        if (!force && h == strip_hash[p]) continue;

        /* Unpack 144 vertical columns (bit0=top row .. bit7=bottom row) into 8x72 packed 4bpp */
        for (int row = 0; row < 8; row++) {
            uint8_t bit = (uint8_t)(1u << row);
            uint8_t *dst = strip_buf + row * 72;
            if (!lcd_on) {
                memset(dst, 0xCCu, 72);
            } else {
                for (int x = 0; x < 72; x++) {
                    uint8_t b0 = (uint8_t)(src[x * 2] ^ xor_m);
                    uint8_t b1 = (uint8_t)(src[x * 2 + 1] ^ xor_m);
                    uint8_t c0 = (b0 & bit) ? LCD_C3 : LCD_C0;
                    uint8_t c1 = (b1 & bit) ? LCD_C3 : LCD_C0;
                    dst[x] = (uint8_t)((c0 << 4) | c1);
                }
            }
        }

        memset(cmd_buf, 0, 16);
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = SPR_PACKED_4BPP;
        wr16(cmd_buf + 4, 8u);                   /* dst_x = 8 (centers 144px in 160px!) */
        wr16(cmd_buf + 6, (uint16_t)(8 + p * 8));/* dst_y = 8..55 */
        wr16(cmd_buf + 8, 144u);
        wr16(cmd_buf + 10, 8u);
        wr16(cmd_buf + 12, sbuf_off);
        wr16(cmd_buf + 14, 72u);
        __fb_draw(cmd_buf, 16);
        strip_hash[p] = h; /* only once the strip draw was issued */
    }
    host_status[0] = frame_cnt;
    host_status[1] = lcd_on;
    host_status[2] = rom_bank;
}

static uint32_t g850_io_rd(uint32_t port) {
    uint8_t p = (uint8_t)(port & 0xFFu);
    if (p == 0x10u) {
        uint8_t res = 0u;
        for (int g = 0; g < 7; g++) {
            if (key_strobe & (1u << g)) res |= host_in[g];
        }
        return res;
    }
    if (p == 0x40u) return (lcd_on ? 0x00u : 0x20u); /* SED1560 status (not busy) */
    if (p == 0x41u) {
        uint8_t v = 0u;
        if (lcd_page < 6u && lcd_col < 144u) {
            v = g850_vram_page[VRAM_LCD_OFF + (uint16_t)lcd_page * 144u + lcd_col];
            if (lcd_col < 143u) lcd_col++;
        }
        return v;
    }
    if (p == 0x70u) return host_in[8];  /* P1 game pad */
    if (p == 0x71u) return host_in[9];  /* [NET2P] P2 pad */
    if (p == 0x72u) return frame_cnt;   /* 60 Hz frame counter */
    if (p == 0x73u) {
        uint16_t bit = (uint16_t)(((rng_state >> 0) ^ (rng_state >> 2) ^ (rng_state >> 3) ^ (rng_state >> 5)) & 1u);
        rng_state = (uint16_t)((rng_state >> 1) | (bit << 15));
        return rng_state & 0xFFu;
    }
    if (p == 0x74u) return host_in[10]; /* model ID */
    return 0xFFu;
}

static void g850_io_wr(uint32_t port, uint8_t val, uint32_t cyc) {
    uint8_t p = (uint8_t)(port & 0xFFu);
    if (p == 0x11u || p == 0x12u) { key_strobe = val; return; }
    if (p == 0x18u) {
        uint8_t lvl = (val & 0x30u) ? 1u : 0u;
        if (lvl != spk_lvl) {
            spk_lvl = lvl;
            /* coproc_apu_op_pin_edge_t: op, level (int8), flags, reserved, cycle */
            cmd_buf[0] = APU_W_PIN_EDGE;
            cmd_buf[1] = lvl ? 96u : 0u;
            cmd_buf[2] = 0u;
            cmd_buf[3] = 0u;
            wr32(cmd_buf + 4, cyc);
            __apu_write(cmd_buf, 8);
        }
        return;
    }
    if (p == 0x1Eu) { trigger_beep(val); return; }
    if (p == 0x19u || p == 0x69u) {
        rom_bank = val;
        if (host_in[7] & 4u) {
            io_mbox[4] |= 4u | (((uint32_t)val << 16) | ((p == 0x69u) ? 0x100u : 0u));
        }
        return;
    }
    if (p == 0x40u) {
        if ((val & 0xF0u) == 0xB0u)      lcd_page = (uint8_t)(val & 0x07u);
        else if ((val & 0xF0u) == 0x10u) lcd_col = (uint8_t)((lcd_col & 0x0Fu) | ((val & 0x0Fu) << 4));
        else if ((val & 0xF0u) == 0x00u) lcd_col = (uint8_t)((lcd_col & 0xF0u) | (val & 0x0Fu));
        else if (val == 0xAEu)           lcd_on = 0u;
        else if (val == 0xAFu)           lcd_on = 1u;
        else if (val == 0xA6u)           lcd_inv = 0u;
        else if (val == 0xA7u)           lcd_inv = 1u;
        return;
    }
    if (p == 0x41u) {
        if (lcd_page < 6u && lcd_col < 144u) {
            g850_vram_page[VRAM_LCD_OFF + (uint16_t)lcd_page * 144u + lcd_col] = val;
            if (lcd_col < 143u) lcd_col++;
        }
        return;
    }
    if (p == 0x75u) { render_lcd(); return; }
    if (p == 0x76u) { irq_pend = 0u; return; }
}

int main(void) {
    uint32_t addr = io_mbox[0];
    uint32_t val  = io_mbox[1];
    uint32_t kind = io_mbox[2];
    uint32_t cyc  = io_mbox[3];
    io_mbox[4] = 0u;

    if (!inited || kind == KIND_INIT) {
        inited = 1u; irq_pend = 0u;
        lcd_page = 0u; lcd_col = 0u; lcd_on = 1u; lcd_inv = 0u;
        key_strobe = 0u; rom_bank = 0u; spk_lvl = 0u; frame_cnt = 0u;
        rng_state = 0x850Fu;
        for (int i = 0; i < 6; i++) strip_hash[i] = 0x55555555u;
        init_pin_audio(cyc);
        render_lcd();
        io_mbox[5] = cyc + 133333u; /* Schedule 60 Hz Z80 frame tick @ 8.0 MHz */
        if (kind == KIND_TICK || kind == KIND_INIT) return 0;
    }
    if (kind == KIND_READ) {
        io_mbox[1] = g850_io_rd(addr);
        io_mbox[4] = irq_pend;
    } else if (kind == KIND_WRITE) {
        g850_io_wr(addr, (uint8_t)(val & 0xFFu), cyc);
        io_mbox[4] |= irq_pend;
    } else if (kind == KIND_TICK) {
        /* Next tick from the previous due time (resync if a whole frame late); IRQ and next
         * event are set before the render so a fuel-exhausted render can't drop them. */
        uint32_t due = io_mbox[5] ? io_mbox[5] : cyc;
        uint32_t nxt = due + 133333u;
        if ((int32_t)(nxt - cyc) <= 0) nxt = cyc + 133333u;
        frame_cnt++;
        irq_pend = 1u;
        io_mbox[4] = 1u; /* bit0 = Z80 maskable IRQ level (IM 1 -> $0038!) */
        io_mbox[5] = nxt;
        render_lcd();
    }
    return 0;
}
