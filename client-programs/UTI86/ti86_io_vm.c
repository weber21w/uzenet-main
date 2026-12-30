/*
 * UTI-86 — Multi-Model TI Z80 Graphing Calculator Hardware VM (vmcc)
 *
 * Supports ALL 8 classic Z80 TI graphing calculators on generic UzeNet Coprocessor primitives:
 *   0: TI-86       (128x64 memory-mapped LCD @ $FC00, Port $00/$05/$06/$07)
 *   1: TI-85       (128x64 memory-mapped LCD @ $FC00, Port $00/$05/$07)
 *   2: TI-83 Plus  (96x64 T6A04 LCD @ $10/$11, Port $00/$02/$06/$07)
 *   3: TI-84 Plus  (96x64 T6A04 LCD @ $10/$11, Port $00/$02/$06/$07/$20)
 *   4: TI-83       (96x64 T6A04 LCD @ $10/$11, Port $00/$02 bank)
 *   5: TI-82       (96x64 T6A04 LCD @ $10/$11, Port $00/$02 bank)
 *   6: TI-73       (96x64 T6A04 LCD @ $10/$11, Port $00/$02/$06/$07)
 *   7: TI-81       (96x64 T6A04 LCD @ $10/$11, Port $00/$02 bank, 32K ROM)
 *
 * Features:
 *   - Zilog Z80 @ 6.0 MHz (100,000 T-states/frame @ 60 Hz; ~120 Hz Timer IRQ)
 *   - Direct zero-overhead 4 KiB arena-mapped $F000-$FFFF page (`ti86_vram_page`) so TI-85/86
 *     native writes to $FC00-$FFFF (and grayscale flip buffers $F800/$F400) run at full 6 MHz!
 *   - Toshiba T6A04 96x64 LCD controller (8-bit & 6-bit word modes, X/Y auto-inc, Z-scroll,
 *     contrast, 1-byte dummy read) for TI-82 / TI-83 / TI-83 Plus / TI-84 Plus.
 *   - Smooth 4-shade passive-matrix olive LCD grayscale persistence + 8-strip dirty hashing
 *     blitted 1:1 centered into FB (128x64 @ x=16,y=6 or 96x64 @ x=32,y=6).
 *   - Authentic 7x8 Port $01 keyboard matrix + 2.5mm Link Port 6 MHz 1-bit audio (APU_W_PIN_EDGE)
 *   - Port $15 [NET2P] Player 2 link pad, Port $16 frame counter, Port $17 active calc_model.
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA      0

#define MODEL_TI86        0u
#define MODEL_TI85        1u
#define MODEL_TI83P       2u
#define MODEL_TI84P       3u
#define MODEL_TI83        4u
#define MODEL_TI82        5u
#define MODEL_TI73        6u
#define MODEL_TI81        7u

#define FB_OP_SPRITE      0x05
#define SPR_PACKED_4BPP   0x04
#define APU_W_PIN_CFG     0x0C
#define APU_W_PIN_EDGE    0x0D
#define APU_PIN_ENABLE    0x01
#define APU_PIN_KEEP_LVL  0x01  /* COPROC_APU_PIN_EDGE_KEEP_LVL (0x02 is STOP_PAT) */

#define KIND_READ         0
#define KIND_WRITE        1
#define KIND_TICK         2
#define KIND_INIT         3

/* 6.0 MHz Z80 @ 60 Hz = 100,000 T-states/frame; Timer IRQ fires twice/frame (~120 Hz) */
#define TI_TICK_CYC       50000u

/* 4-shade olive-green LCD palette indices in UTI86_PAL_CALC (12..15) */
#define LCD_C0            12u /* Pale olive LCD off */
#define LCD_C1            13u /* Light gray-green (1/3 shade) */
#define LCD_C2            14u /* Dark gray-green  (2/3 shade) */
#define LCD_C3            15u /* Crisp dark ink   (solid on) */

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0..6] key_grp[0..6] active-low 7x8 TI key matrix (0xFF = all released)
 *   [7]    cfg_flags: bit0 = force LCD redraw, bit1 = ON key pressed, bit2 = real ROM bank trap
 *   [8]    p2_pad:    active-low P2 link controller (bit0=D,1=L,2=R,3=U,4=A,5=B,6=ST,7=2P_ACTIVE)
 *   [9]    calc_model: 0=TI-86, 1=TI-85, 2=TI-83+, 3=TI-84+, 4=TI-83, 5=TI-82
 *   [10..15] reserved */
uint8_t  host_in[16];

/* VM -> Host status block:
 *   [0] frame_cnt  [1] bank_a  [2] bank_b  [3] lcd_on
 *   [4] lcd_contrast [5] irq_cnt [6] link_out [7] dirty_cnt
 *   [8] calc_model [9] lcd86_port00 [10] cpu_speed */
uint8_t  host_status[16];

/* Directly mapped to Z80 $F000-$FFFF via COPROC_MAP_ARENA_RW!
 * On TI-85/86: $FC00-$FFFF (+0x0C00) is live 128x64 1bpp LCD (plus $F800/$F400/$F000 grayscale!).
 * On TI-82/83/83+/84+: top 4 KiB non-aliased RAM ($F000-$FFFF). */
uint8_t  ti86_vram_page[4096];

/* Toshiba T6A04 LCD RAM: 64 rows x 16 bytes (TI-82/83/83+/84+) */
uint8_t  lcd_ram[1024];
/* Previous-frame 1bpp snapshot (64 x 16 = 1024 B) for 4-shade grayscale on BOTH 96x64 & 128x64 */
uint8_t  lcd_prev[1024];
/* 8-row packed 4bpp strip composition buffer (8 rows x 64 B = 512 B for 128px, 48 B for 96px) */
uint8_t  strip_buf[512];
/* Per-8-row strip dirty hashes */
uint32_t strip_hash[8];

/* Hardware register state */
uint8_t  calc_model;
uint8_t  key_mask;
uint8_t  link_out, spk_state;
uint8_t  irq_mask, irq_stat, mem_mode, cpu_speed;
uint8_t  bank_a, bank_b;
uint8_t  lcd86_port00;
uint8_t  lcd_on, lcd_word8, lcd_inc, lcd_x, lcd_y, lcd_z, lcd_contrast, lcd_dummy, lcd_rbuf;
uint8_t  tick_half, frame_cnt, irq_cnt;
uint32_t next_tick_cyc;

uint8_t  cmd_buf[16];

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void push_spk(uint8_t spk) {
    link_out = spk;
    if (spk != spk_state) {
        spk_state = spk;
        cmd_buf[0] = APU_W_PIN_EDGE;
        /* Signed int8_t level (-127..+127): 0=mute, 1=+96, 2=-96, 3=+48 */
        cmd_buf[1] = (spk == 0u) ? 0u : (spk == 1u) ? 96u : (spk == 2u) ? 160u : 48u;
        cmd_buf[2] = 0;
        cmd_buf[3] = 0;
        wr32(&cmd_buf[4], io_mbox[3]);
        __apu_write(cmd_buf, 8);
    }
}

static void fb_blit_lcd_strip(int32_t strip_idx, int32_t wide128) {
    int32_t y = 6 + (strip_idx << 3);
    memset(cmd_buf, 0, 16);
    cmd_buf[0]  = FB_OP_SPRITE;
    cmd_buf[1]  = SLOT_VM_DATA;
    cmd_buf[2]  = SPR_PACKED_4BPP;
    cmd_buf[4]  = wide128 ? 16 : 32;  /* 128px @ x=16, 96px @ x=32 (both centered in 160px!) */
    cmd_buf[6]  = y;                  /* dst_y = 6..69 */
    cmd_buf[8]  = wide128 ? 128 : 96; /* src_w */
    cmd_buf[10] = 8;                  /* src_h */
    cmd_buf[12] = (uint8_t)((uint32_t)strip_buf);
    cmd_buf[13] = (uint8_t)((uint32_t)strip_buf >> 8);
    cmd_buf[14] = wide128 ? 64 : 48;  /* sheet_stride (bytes/row @ 4bpp) */
    __fb_draw(cmd_buf, 16);
}

static void lcd_step_cursor(void) {
    if (lcd_inc == 0)      lcd_y = (lcd_y - 1) & 63;
    else if (lcd_inc == 1) lcd_y = (lcd_y + 1) & 63;
    else if (lcd_inc == 2) lcd_x = (lcd_x == 0) ? 15 : (lcd_x - 1);
    else                   lcd_x = (lcd_x + 1) & 15;
}

static void render_lcd_frame(void) {
    int32_t force = host_in[7] & 1;
    int32_t wide128 = (calc_model <= MODEL_TI85) ? 1 : 0;
    int32_t row_bytes = wide128 ? 16 : 12;
    int32_t dst_stride = wide128 ? 64 : 48;
    int32_t voff = ((int32_t)(lcd86_port00 & 0x0F)) << 8;
    int32_t s, r, bx, dirty = 0;

    if (voff > 3072) voff = 3072;
    if (force) {
        memset(strip_hash, 0, sizeof(strip_hash));
        host_in[7] &= ~1;
    }

    for (s = 0; s < 8; s++) {
        uint32_t h = 2166136261u ^ ((uint32_t)lcd_on << 16) ^ ((uint32_t)wide128 << 17)
                   ^ ((uint32_t)(wide128 ? lcd86_port00 : lcd_z) << 8);
        int32_t y0 = s << 3;
        for (r = 0; r < 8; r++) {
            int32_t ly = wide128 ? (y0 + r) : ((y0 + r + lcd_z) & 63);
            int32_t roff = ly << 4;
            int32_t poff = (y0 + r) << 4;
            for (bx = 0; bx < row_bytes; bx++) {
                uint32_t c = 0u;
                if (lcd_on) {
                    c = wide128 ? (uint32_t)ti86_vram_page[voff + roff + bx]
                                : (uint32_t)lcd_ram[roff + bx];
                }
                uint32_t p = (uint32_t)lcd_prev[poff + bx];
                h = (h ^ (c | (p << 8))) * 16777619u;
            }
        }
        if (h == 0u) h = 1u;
        if (strip_hash[s] != h) {
            dirty++;
            for (r = 0; r < 8; r++) {
                int32_t ly = wide128 ? (y0 + r) : ((y0 + r + lcd_z) & 63);
                int32_t roff = ly << 4;
                int32_t poff = (y0 + r) << 4;
                int32_t dst_row = r * dst_stride;
                for (bx = 0; bx < row_bytes; bx++) {
                    int32_t cb = 0;
                    if (lcd_on) {
                        cb = wide128 ? ti86_vram_page[voff + roff + bx]
                                     : lcd_ram[roff + bx];
                    }
                    int32_t pb = lcd_prev[poff + bx];
                    int32_t d = dst_row + (bx << 2);
                    int32_t k;
                    lcd_prev[poff + bx] = (uint8_t)cb;
                    for (k = 0; k < 4; k++) {
                        int32_t sh = 6 - (k << 1);
                        int32_t c0 = (cb >> (sh + 1)) & 1;
                        int32_t p0 = (pb >> (sh + 1)) & 1;
                        int32_t c1 = (cb >> sh) & 1;
                        int32_t p1 = (pb >> sh) & 1;
                        int32_t col0 = LCD_C0 + (c0 ? (p0 ? 3 : 2) : (p0 ? 1 : 0));
                        int32_t col1 = LCD_C0 + (c1 ? (p1 ? 3 : 2) : (p1 ? 1 : 0));
                        strip_buf[d + k] = (uint8_t)((col0 << 4) | col1);
                    }
                }
            }
            fb_blit_lcd_strip(s, wide128);
            strip_hash[s] = h; /* only once the strip blit was issued */
        }
    }
    host_status[0]  = ++frame_cnt;
    host_status[1]  = bank_a;
    host_status[2]  = bank_b;
    host_status[3]  = lcd_on;
    host_status[4]  = lcd_contrast;
    host_status[5]  = irq_cnt;
    host_status[6]  = link_out;
    host_status[7]  = (uint8_t)dirty;
    host_status[8]  = calc_model;
    host_status[9]  = lcd86_port00;
    host_status[10] = cpu_speed;
}

static int32_t ti_io_rd(int32_t port) {
    int32_t p = port & 0xFF;

    /* Shared non-conflicting UzeNet extensions (all 6 models) */
    if (p == 0x15) return host_in[8];  /* [NET2P] P2 link pad */
    if (p == 0x16) return frame_cnt;   /* 60 Hz frame counter */
    if (p == 0x17) return calc_model;  /* Active model ID (0..5) */

    /* Port $01: Authentic 7x8 active-low TI keyboard matrix (all 6 models!) */
    if (p == 0x01) {
        int32_t res = 0xFF, g;
        for (g = 0; g < 7; g++) {
            if ((key_mask & (1 << g)) == 0) res &= host_in[g];
        }
        return res;
    }

    /* ---------------- TI-86 / TI-85 Hardware Ports ---------------- */
    if (calc_model <= MODEL_TI85) {
        if (p == 0x00) return lcd86_port00;
        if (p == 0x02) return lcd_contrast;
        if (p == 0x03) {
            int32_t st = irq_stat & 7;
            if ((host_in[7] & 2) == 0) st |= 8; /* bit3 = 1 when ON key NOT pressed */
            return st;
        }
        if (p == 0x04) return 0x00;
        if (p == 0x05) return bank_a;
        if (p == 0x06) return bank_b;
        if (p == 0x07) return ((~link_out) & 3) | ((link_out & 3) << 2);
        return 0xFF;
    }

    /* ---------------- TI-82 / TI-83 / TI-83+ / TI-84+ Hardware Ports ---------------- */
    if (p == 0x00) {
        int32_t r = ((~link_out) & 3) | ((link_out & 3) << 4);
        if (calc_model == MODEL_TI83 && (bank_a & 8)) r |= 0x10;
        return r;
    }
    if (p == 0x02) {
        if (calc_model == MODEL_TI83P || calc_model == MODEL_TI73) return 0x87;
        if (calc_model == MODEL_TI84P) return 0xE7;
        return bank_a; /* TI-82 / TI-83 / TI-81 ROM bank register */
    }
    if (p == 0x03) return irq_mask;
    if (p == 0x04) {
        int32_t st = irq_stat & 7;
        if ((host_in[7] & 2) == 0) st |= 8;
        return st;
    }
    if (p == 0x06) return bank_a;
    if (p == 0x07) return bank_b;
    if (p == 0x10) {
        return (lcd_word8 ? 0x40 : 0) | (lcd_on ? 0x20 : 0) | (lcd_inc & 3);
    }
    if (p == 0x11) {
        int32_t out = lcd_rbuf;
        if (lcd_dummy) {
            lcd_dummy = 0;
            lcd_rbuf = lcd_ram[(lcd_y << 4) + (lcd_x & 15)];
            return 0;
        }
        lcd_rbuf = lcd_ram[(lcd_y << 4) + (lcd_x & 15)];
        lcd_step_cursor();
        return out;
    }
    if (p == 0x14) return 1;
    if (p == 0x20) return cpu_speed;
    return 0xFF;
}

static void trap_bank(uint32_t which, uint8_t val) {
    if (host_in[7] & 4) {
        io_mbox[4] |= 4u | (which << 8) | ((uint32_t)val << 16);
    }
}

static void ti_io_wr(int32_t port, int32_t val) {
    int32_t p = port & 0xFF;
    int32_t v = val & 0xFF;

    if (p == 0x01) { key_mask = (uint8_t)v; return; }

    /* ---------------- TI-86 / TI-85 Hardware Ports ---------------- */
    if (calc_model <= MODEL_TI85) {
        if (p == 0x00) {
            lcd86_port00 = (uint8_t)(v & 0x3F);
            return;
        }
        if (p == 0x02) { lcd_contrast = (uint8_t)(v & 31); return; }
        if (p == 0x03) {
            irq_mask = (uint8_t)v;
            lcd_on = (v & 8) ? 1 : 0;
            irq_stat &= irq_mask;
            if ((irq_stat & irq_mask) == 0) io_mbox[4] &= ~1u;
            return;
        }
        if (p == 0x04) { mem_mode = (uint8_t)v; return; }
        if (p == 0x05) {
            if (bank_a != (uint8_t)v) {
                bank_a = (uint8_t)v;
                host_status[1] = bank_a;
                trap_bank(0u, bank_a);
            }
            return;
        }
        if (p == 0x06) {
            if (bank_b != (uint8_t)v) {
                bank_b = (uint8_t)v;
                host_status[2] = bank_b;
                trap_bank(1u, bank_b);
            }
            return;
        }
        if (p == 0x07) {
            /* TI-85/86 Link Port (bits 2..3 tip/ring, also accept bits 0..1) -> 6 MHz 1-bit audio */
            uint8_t spk = (uint8_t)(((v >> 2) & 3) ^ (v & 3));
            push_spk(spk);
            return;
        }
        return;
    }

    /* ---------------- TI-82 / TI-83 / TI-83+ / TI-84+ Hardware Ports ---------------- */
    if (p == 0x00) {
        push_spk((uint8_t)(v & 3u));
        if (calc_model == MODEL_TI83) {
            uint8_t nb = (uint8_t)((bank_a & 0xF7u) | ((v & 0x10) ? 8u : 0u));
            if (nb != bank_a) {
                bank_a = nb;
                host_status[1] = bank_a;
                trap_bank(0u, bank_a);
            }
        }
        return;
    }
    if (p == 0x02) {
        if (calc_model == MODEL_TI82 || calc_model == MODEL_TI83 || calc_model == MODEL_TI81) {
            uint8_t nb = (calc_model == MODEL_TI81) ? (uint8_t)(v & 1u)
                       : (calc_model == MODEL_TI82) ? (uint8_t)(v & 7u)
                       : (uint8_t)((bank_a & 8u) | (v & 0x87u));
            if (nb != bank_a) {
                bank_a = nb;
                host_status[1] = bank_a;
                trap_bank(0u, bank_a);
            }
        }
        return;
    }
    if (p == 0x03) {
        irq_mask = (uint8_t)v;
        irq_stat &= irq_mask;
        if ((irq_stat & irq_mask) == 0) io_mbox[4] &= ~1u;
        return;
    }
    if (p == 0x04) { mem_mode = (uint8_t)v; return; }
    if (p == 0x06) {
        if (bank_a != (uint8_t)v) {
            bank_a = (uint8_t)v;
            host_status[1] = bank_a;
            trap_bank(0u, bank_a);
        }
        return;
    }
    if (p == 0x07) {
        if (bank_b != (uint8_t)v) {
            bank_b = (uint8_t)v;
            host_status[2] = bank_b;
            trap_bank(1u, bank_b);
        }
        return;
    }
    if (p == 0x20) { cpu_speed = (uint8_t)(v & 1u); return; }
    if (p == 0x10) {
        if (v == 0x00)      lcd_word8 = 0;
        else if (v == 0x01) lcd_word8 = 1;
        else if (v == 0x02) lcd_on = 0;
        else if (v == 0x03) lcd_on = 1;
        else if (v >= 0x04 && v <= 0x07) lcd_inc = (uint8_t)(v & 3);
        else if (v >= 0x20 && v <= 0x3F) { lcd_x = (uint8_t)(v & 31); lcd_dummy = 1; }
        else if (v >= 0x40 && v <= 0x7F) { lcd_z = (uint8_t)(v & 63); }
        else if (v >= 0x80 && v <= 0xBF) { lcd_y = (uint8_t)(v & 63); lcd_dummy = 1; }
        else if (v >= 0xC0)              { lcd_contrast = (uint8_t)(v & 63); }
        return;
    }
    if (p == 0x11) {
        if (lcd_word8) {
            if (lcd_x < 16) lcd_ram[(lcd_y << 4) + lcd_x] = (uint8_t)v;
        } else {
            int32_t bit = lcd_x * 6;
            if (bit < 96) {
                int32_t bi = bit >> 3, sh = bit & 7;
                int32_t roff = lcd_y << 4;
                int32_t d6 = v & 0x3F;
                if (sh <= 2) {
                    int32_t m = 0x3F << (2 - sh);
                    lcd_ram[roff + bi] = (uint8_t)((lcd_ram[roff + bi] & ~m) | (d6 << (2 - sh)));
                } else {
                    int32_t hi_bits = 8 - sh;
                    int32_t lo_bits = 6 - hi_bits;
                    int32_t m0 = (1 << hi_bits) - 1;
                    int32_t m1 = ((1 << lo_bits) - 1) << (8 - lo_bits);
                    lcd_ram[roff + bi] = (uint8_t)((lcd_ram[roff + bi] & ~m0) | (d6 >> lo_bits));
                    if (bi + 1 < 12) {
                        lcd_ram[roff + bi + 1] = (uint8_t)((lcd_ram[roff + bi + 1] & ~m1) | ((d6 << (8 - lo_bits)) & 0xFF));
                    }
                }
            }
        }
        lcd_step_cursor();
        return;
    }
}

static void ti_tick(void) {
    uint32_t now = io_mbox[3];
    next_tick_cyc += TI_TICK_CYC;
    if (next_tick_cyc <= now) next_tick_cyc = now + TI_TICK_CYC;
    io_mbox[5] = next_tick_cyc;

    /* Assert ~120 Hz Timer IRQ if enabled in Port $03 */
    if (irq_mask & 2) {
        irq_stat |= 2;
        io_mbox[4] |= 1u;
        irq_cnt++;
    }
    if ((host_in[7] & 2) && (irq_mask & 1)) {
        irq_stat |= 1;
        io_mbox[4] |= 1u;
    }

    /* Render LCD every 2nd tick (= 60 Hz!) and advance 6 MHz audio pin clock */
    tick_half ^= 1;
    if (tick_half == 0) {
        cmd_buf[0] = APU_W_PIN_EDGE;
        cmd_buf[1] = 0;
        cmd_buf[2] = APU_PIN_KEEP_LVL;
        cmd_buf[3] = 0;
        wr32(&cmd_buf[4], now);
        __apu_write(cmd_buf, 8);
        render_lcd_frame();
    }
}

static void ti_init(void) {
    memset(lcd_ram, 0, sizeof(lcd_ram));
    memset(lcd_prev, 0, sizeof(lcd_prev));
    memset(strip_hash, 0, sizeof(strip_hash));
    memset(host_status, 0, sizeof(host_status));
    calc_model = host_in[9];
    if (calc_model > MODEL_TI81) calc_model = MODEL_TI86;
    key_mask = 0xFF; link_out = 0; spk_state = 0;
    irq_mask = 0x0B; irq_stat = 0; mem_mode = 0; cpu_speed = 0;
    bank_a = 1; bank_b = (calc_model <= MODEL_TI85) ? 0x41 : 0x81;
    lcd86_port00 = 0x3C; /* Default TI-85/86 LCD address = $FC00 */
    lcd_on = 1; lcd_word8 = 1; lcd_inc = 1;
    lcd_x = 0; lcd_y = 0; lcd_z = 0; lcd_contrast = 24; lcd_dummy = 1; lcd_rbuf = 0;
    tick_half = 0; frame_cnt = 0; irq_cnt = 0;
    next_tick_cyc = io_mbox[3] + TI_TICK_CYC;

    /* Enable cycle-accurate 6.0 MHz 1-bit link speaker DAC on APU */
    cmd_buf[0] = APU_W_PIN_CFG;
    cmd_buf[1] = APU_PIN_ENABLE;
    cmd_buf[2] = 220u;
    cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], 6000000u);
    wr32(&cmd_buf[8], io_mbox[3]);
    __apu_write(cmd_buf, 12);

    cmd_buf[0] = APU_W_PIN_EDGE; cmd_buf[1] = 0; cmd_buf[2] = 0; cmd_buf[3] = 0;
    wr32(&cmd_buf[4], io_mbox[3]);
    __apu_write(cmd_buf, 8);

    io_mbox[4] = 0u;
    io_mbox[5] = next_tick_cyc;
    render_lcd_frame();
}

int main(void) {
    for (;;) {
        uint32_t op = io_mbox[2];
        io_mbox[4] &= 1u;
        if (op == KIND_READ)       io_mbox[1] = ti_io_rd(io_mbox[0] & 0xFFFF);
        else if (op == KIND_WRITE) ti_io_wr(io_mbox[0] & 0xFFFF, io_mbox[1] & 0xFF);
        else if (op == KIND_TICK)  ti_tick();
        else if (op == KIND_INIT)  ti_init();
        __yield();
    }
    return 0;
}
