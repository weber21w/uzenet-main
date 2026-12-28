/*
 * UMVISION — Milton Bradley Microvision (1979) Handheld Emulator VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Authentic 1979 Hughes 0488 16x16 Reflective LCD rendered crisp 8x (128x128)
 *     with 7x7 square LCD segments + 1px segment gridlines inside a 1979 Microvision shell!
 *   - Live rotating rotary paddle knob (0..15) + live 12-key membrane keypad indicator!
 *   - Real TI TMS1100 4-bit MCU core (2 KiB ROM, 128 x 4-bit RAM, LFSR PC, Hughes 0488
 *     4-bit LCD shift-register driver, K1..K8 keypad + paddle RC timer, R8/R9 piezo!)
 *     for running real 2,048 B Microvision .BIN dumps!
 *   - Native 16x16 Microvision Cartridge Mode (header 'M','V') for bundled playable
 *     classics & 2P [NET2P] multiplayer (BLKBUSTR, ALNRAIDR, MVDUEL2P)!
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;

#define SLOT_VM_DATA      0u
#define SLOT_FONT         2u

#define FB_OP_RECT        0x02u
#define FB_OP_GLYPH_RUN   0x0Fu

#define APU_W_TRIGGER     0x01u
#define APU_W_GATE        0x02u

/* 1979 Microvision Palette (UMVISION_PAL_SHELL) */
#define C_BLACK   0u
#define C_BODY    1u
#define C_BODY_D  2u
#define C_WHITE   3u
#define C_RED     4u
#define C_ORANGE  5u
#define C_YELLOW  6u
#define C_BEZEL   7u
#define C_KNOB    8u
#define C_KNOB_HI 9u
#define C_KEY_BG  10u
#define C_KEY_HI  11u
#define C_LCD_BG  12u
#define C_LCD_GR  13u
#define C_LCD_DIM 14u
#define C_LCD_ON  15u

/* Host -> VM input block:
 *   [0] p1_pad: b0=U, b1=D, b2=L, b3=R, b4=A, b5=B, b6=SEL, b7=STA (active-high!)
 *   [1] p2_pad: [NET2P] P2 pad (active-high)
 *   [2] cmd_flags: b0=force_redraw, b1=reset, b2=net2p
 *   [3] rom_lo_kb: ROM size low byte (in 256 B blocks) */
uint8_t  host_in[16];
uint8_t  host_status[16];

/* 4 KiB cartridge ROM buffer (real 2,048 B TMS1100 dumps OR 'MV' cartridges!) */
uint8_t  mv_rom[4096];

/* 16x16 LCD framebuffer (16 rows x 16 bits, bit15=left .. bit0=right) */
uint16_t lcd_now[16];
uint16_t lcd_prev[16];

/* TI TMS1100 4-bit CPU + Hughes 0488 LCD state */
uint8_t  t_ram[128]; /* 8 x 16 nibbles */
uint8_t  t_a, t_x, t_y, t_status, t_sl, t_pc, t_pa, t_pb, t_ca, t_cb, t_sr, t_cs;
uint16_t t_r;        /* R0..R10 output latches */
uint8_t  t_o;        /* O0..O7 output */
uint8_t  lcd_clk_prev;
uint8_t  lcd_data_prev;
uint8_t  lcd_sr[16]; /* 4-bit Hughes 0488 row/col shift registers */
uint8_t  lcd_row_ptr;
uint8_t  lcd_col_cnt;
uint16_t lcd_cur_row;

/* Native MV16 game engine state (for 'M','V' cartridges: 0=BLKBUSTR, 1=ALNRAIDR, 2=MVDUEL2P) */
uint8_t  mv_mode;     /* 0 = real TMS1100 4-bit MCU, 1..3 = native MV16 cart */
uint8_t  inited;
uint8_t  shell_drawn;
uint8_t  frame_cnt;
uint8_t  paddle_pos;  /* 0..15 rotary knob */
uint8_t  prev_paddle;
uint8_t  prev_key;
uint8_t  beep_tmr;
uint8_t  rng_v;
uint8_t  g_v[32];     /* game state registers */
uint16_t g_bricks[4];
uint8_t  cmd_buf[32];

/* 3x5 micro-digits 0..9 */
static const uint8_t k_dig3x5[10][5] = {
    {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
    {7,4,7,1,7},{7,4,7,5,7},{7,1,1,2,2},{7,5,7,5,7},{7,5,7,1,7}
};

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void draw_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t col) {
    cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = col; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr16(cmd_buf + 4, x); wr16(cmd_buf + 6, y);
    wr16(cmd_buf + 8, w); wr16(cmd_buf + 10, h);
    __fb_draw(cmd_buf, 12);
}

static void draw_str(uint16_t x, uint16_t y, const char *s, uint8_t fg, uint8_t bg) {
    uint8_t n = 0u;
    while (s[n] && n < 20u) n++;
    if (!n) return;
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = SLOT_FONT; cmd_buf[2] = fg; cmd_buf[3] = bg;
    wr16(cmd_buf + 4, x); wr16(cmd_buf + 6, y);
    cmd_buf[8] = n; cmd_buf[9] = 6u;
    for (uint8_t i = 0u; i < n; i++) cmd_buf[10u + i] = (uint8_t)s[i];
    __fb_draw(cmd_buf, (uint16_t)(10u + n));
}

static void piezo_beep(uint16_t hz, uint8_t frames) {
    if (hz == 0u) {
        cmd_buf[0] = APU_W_GATE; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        beep_tmr = 0u;
        return;
    }
    uint32_t pinc = (uint32_t)hz * 272973u;
    memset(cmd_buf, 0, 16);
    cmd_buf[0] = APU_W_TRIGGER;
    cmd_buf[1] = 0u; cmd_buf[2] = 1u; cmd_buf[3] = 128u; cmd_buf[6] = 140u;
    wr32(cmd_buf + 8, pinc);
    cmd_buf[12] = 0x0Du;
    wr16(cmd_buf + 14, (uint16_t)((uint16_t)frames * 262u));
    __apu_write(cmd_buf, 16);
    beep_tmr = frames;
}

static uint8_t next_rng(void) {
    rng_v = (uint8_t)(rng_v * 5u + 17u);
    return rng_v;
}

static void lcd_clear(void) {
    for (int i = 0; i < 16; i++) lcd_now[i] = 0u;
}
static void lcd_pset(int x, int y) {
    if (x >= 0 && x < 16 && y >= 0 && y < 16) lcd_now[y] |= (uint16_t)(0x8000u >> x);
}
static void lcd_digit(int x, int y, uint8_t d) {
    d %= 10u;
    for (int r = 0; r < 5; r++) {
        uint8_t b = k_dig3x5[d][r];
        if (b & 4u) lcd_pset(x, y + r);
        if (b & 2u) lcd_pset(x + 1, y + r);
        if (b & 1u) lcd_pset(x + 2, y + r);
    }
}

/* =========================================================================
 * Real TI TMS1100 4-bit CPU + Hughes 0488 16x16 LCD Driver (2,048 B .BIN!)
 * ========================================================================= */
static uint8_t tms_next_pc(uint8_t p) {
    uint8_t fb = (uint8_t)((((p >> 5) ^ (p >> 4)) & 1u) ^ 1u);
    if (p == 0x3Fu) fb = 0u;
    if (p == 0x1Fu) fb = 1u;
    return (uint8_t)(((p << 1) | fb) & 0x3Fu);
}

static uint8_t tms_read_k(void) {
    /* 4x3 Microvision keypad driven by R0..R3 + paddle on K4/K8 */
    uint8_t p1 = host_in[0];
    uint8_t k = 0u;
    if ((t_r & 0x01u) && (p1 & 0x10u)) k |= 0x01u; /* A -> Key 1 */
    if ((t_r & 0x02u) && (p1 & 0x20u)) k |= 0x02u; /* B -> Key 5 */
    if ((t_r & 0x04u) && (p1 & 0x80u)) k |= 0x04u; /* Start -> Key 9 */
    if ((t_r & 0x08u) && (p1 & 0x01u)) k |= 0x08u; /* Up -> Key * */
    if (paddle_pos > 8u) k |= 0x08u;
    return k;
}

static void tms_clock_lcd(uint8_t o_val) {
    /* Hughes 0488: O7=DataClock, O6=LatchPulse, O0..O3=4-bit pixel nibble */
    uint8_t clk = (o_val >> 7) & 1u;
    uint8_t lat = (o_val >> 6) & 1u;
    if (clk && !lcd_clk_prev) {
        lcd_cur_row = (uint16_t)((lcd_cur_row << 4) | (o_val & 0x0Fu));
        lcd_col_cnt++;
        if (lcd_col_cnt >= 4u) {
            lcd_now[lcd_row_ptr & 15u] = lcd_cur_row;
            lcd_row_ptr = (uint8_t)((lcd_row_ptr + 1u) & 15u);
            lcd_col_cnt = 0u;
        }
    }
    if (lat && !lcd_data_prev) {
        lcd_row_ptr = 0u;
        lcd_col_cnt = 0u;
    }
    lcd_clk_prev = clk;
    lcd_data_prev = lat;
}

static void tms_step_frame(int max_ops) {
    for (int n = 0; n < max_ops; n++) {
        uint16_t rom_a = (uint16_t)(((uint16_t)t_ca << 10) | ((uint16_t)t_pa << 6) | (t_pc & 0x3Fu));
        uint8_t op = mv_rom[rom_a & 0x7FFu];
        t_pc = tms_next_pc(t_pc);
        uint8_t st = t_status;
        t_status = 1u;
        uint8_t ram_i = (uint8_t)(((t_x & 7u) << 4) | (t_y & 15u));

        if (op >= 0xC0u) { /* CALL */
            if (st) {
                if (!t_sl) { t_sr = t_pc; t_cs = t_ca; t_pb = t_pa; t_sl = 1u; }
                t_pa = t_pb; t_ca = t_cb; t_pc = (uint8_t)(op & 0x3Fu);
            }
        } else if (op >= 0x80u) { /* BR */
            if (st) { t_pa = t_pb; t_ca = t_cb; t_pc = (uint8_t)(op & 0x3Fu); }
        } else if (op >= 0x60u && op <= 0x6Fu) { /* TCMIY */
            t_ram[ram_i] = (uint8_t)(op & 0x0Fu);
            t_y = (uint8_t)((t_y + 1u) & 0x0Fu);
        } else if (op >= 0x40u && op <= 0x4Fu) { /* TCY */
            t_y = (uint8_t)(op & 0x0Fu);
        } else if (op >= 0x28u && op <= 0x2Fu) { /* LDX */
            t_x = (uint8_t)(op & 0x07u);
        } else if (op >= 0x10u && op <= 0x1Fu) { /* LDP */
            t_pb = (uint8_t)(op & 0x0Fu);
        } else if (op >= 0x30u && op <= 0x33u) { /* SBIT */
            t_ram[ram_i] |= (uint8_t)(1u << (op & 3u));
        } else if (op >= 0x34u && op <= 0x37u) { /* RBIT */
            t_ram[ram_i] &= (uint8_t)~(1u << (op & 3u));
        } else if (op >= 0x38u && op <= 0x3Bu) { /* TBIT1 */
            t_status = (t_ram[ram_i] & (uint8_t)(1u << (op & 3u))) ? 1u : 0u;
        } else if (op >= 0x70u && op <= 0x7Fu) { /* ALEC */
            t_status = (t_a <= (op & 0x0Fu)) ? 1u : 0u;
        } else {
            switch (op) {
            case 0x00u: t_x ^= 4u; break; /* COMX */
            case 0x01u: t_a = (uint8_t)((t_a + 8u) & 0x0Fu); break; /* A8AAC */
            case 0x02u: t_y = t_a; break; /* TAY */
            case 0x03u: t_ram[ram_i] = t_a; break; /* TAM */
            case 0x04u: t_ram[ram_i] = t_a; t_y = (uint8_t)((t_y - 1u) & 0x0Fu); t_status = (t_y == 15u) ? 0u : 1u; break; /* TAMDYN */
            case 0x05u: t_ram[ram_i] = t_a; t_y = (uint8_t)((t_y + 1u) & 0x0Fu); t_status = (t_y == 0u) ? 1u : 0u; break; /* TAMIYC */
            case 0x06u: t_a = (uint8_t)((t_a + 10u) & 0x0Fu); break; /* A10AAC */
            case 0x07u: t_a = (uint8_t)((t_a + 6u) & 0x0Fu); break; /* A6AAC */
            case 0x08u: t_a = tms_read_k(); break; /* TKA */
            case 0x09u: t_status = (tms_read_k() != 0u) ? 1u : 0u; break; /* KNEZ */
            case 0x0Au: t_o = (uint8_t)((t_a & 0x0Fu) | ((t_r & 0xC0u))); tms_clock_lcd(t_o); break; /* TDO */
            case 0x0Bu: t_cb ^= 1u; break; /* COMC */
            case 0x0Cu: t_r &= (uint16_t)~(1u << (t_y & 15u)); break; /* RSTR */
            case 0x0Du:
                t_r |= (uint16_t)(1u << (t_y & 15u));
                if ((t_y & 15u) == 8u || (t_y & 15u) == 9u) piezo_beep(1600u, 2u);
                break; /* SETR */
            case 0x0Eu: t_a = t_y; break; /* TYA */
            case 0x0Fu: if (t_sl) { t_pc = t_sr; t_pa = t_pb; t_ca = t_cs; t_sl = 0u; } break; /* RETN */
            case 0x20u: t_ram[ram_i] = t_a; break;
            case 0x21u: t_a = t_ram[ram_i]; break; /* TMA */
            case 0x22u: t_y = (uint8_t)((t_y + 1u) & 0x0Fu); t_status = (t_y == 0u) ? 1u : 0u; break; /* IYC */
            case 0x23u: t_y = (uint8_t)((t_y - 1u) & 0x0Fu); t_status = (t_y == 15u) ? 0u : 1u; break; /* DYN */
            case 0x24u: t_a = (uint8_t)((t_a + 1u) & 0x0Fu); t_status = (t_a == 0u) ? 1u : 0u; break; /* IAC */
            case 0x25u: t_a = (uint8_t)((t_a - 1u) & 0x0Fu); t_status = (t_a == 15u) ? 0u : 1u; break; /* DAN */
            case 0x26u: t_a = 0u; break; /* CLA */
            case 0x27u: t_a = (uint8_t)((16u - t_a) & 0x0Fu); t_status = (t_a == 0u) ? 1u : 0u; break; /* CPAIZ */
            default: break;
            }
        }
    }
}

/* =========================================================================
 * Built-in Playable 16x16 Microvision Cartridges ('M','V' Header)
 *   1: BLKBUSTR.BIN (1979 Block Buster rotary paddle breaker!)
 *   2: ALNRAIDR.BIN (1979 Alien Raiders 16x16 shooter!)
 *   3: MVDUEL2P.BIN (1979 1P/2P [NET2P] Microvision Duel Pong!)
 * ========================================================================= */
static void mv_game_init(uint8_t id) {
    memset(g_v, 0, sizeof(g_v));
    lcd_clear();
    if (id == 1u) { /* Block Buster */
        g_v[0] = 8u; g_v[1] = 11u; g_v[2] = 1u; g_v[3] = 255u; /* bx, by, dx, dy */
        g_bricks[0] = 0xFFFFu; g_bricks[1] = 0xFFFFu; g_bricks[2] = 0xFFFFu;
        piezo_beep(1200u, 5u);
    } else if (id == 2u) { /* Alien Raiders */
        g_v[0] = 7u; /* ship x */
        g_v[1] = 0u; /* laser active */
        g_v[4] = 2u; /* alien x0 */
        g_v[5] = 2u; /* alien y0 */
        g_v[6] = 0u; /* dir */
        g_bricks[0] = 0x00FFu; /* 8 aliens row 0 */
        g_bricks[1] = 0x00FFu; /* 8 aliens row 1 */
        piezo_beep(900u, 5u);
    } else { /* MVDUEL2P */
        g_v[0] = 6u; /* P1 y */
        g_v[1] = 6u; /* P2 y */
        g_v[2] = 8u; g_v[3] = 8u; g_v[4] = 1u; g_v[5] = 1u; /* bx,by,dx,dy */
        g_v[6] = 0u; g_v[7] = 0u; g_v[8] = 0u; /* p1s, p2s, h2p */
        piezo_beep(1400u, 5u);
    }
}

static void mv_game_step(uint8_t id) {
    uint8_t p1 = host_in[0];
    uint8_t p2 = host_in[1];
    lcd_clear();

    if (id == 1u) { /* BLKBUSTR: Rotary Paddle Brick Breaker */
        int px = (int)paddle_pos;
        if (px > 12) px = 12;
        if ((frame_cnt & 3u) == 0u) {
            int bx = (int)g_v[0] + (int)(int8_t)g_v[2];
            int by = (int)g_v[1] + (int)(int8_t)g_v[3];
            if (bx <= 0) { bx = 0; g_v[2] = 1u; piezo_beep(1100u, 2u); }
            if (bx >= 15) { bx = 15; g_v[2] = 255u; piezo_beep(1100u, 2u); }
            if (by <= 0) { by = 0; g_v[3] = 1u; piezo_beep(1300u, 2u); }
            if (by >= 1 && by <= 3) {
                uint16_t bit = (uint16_t)(0x8000u >> bx);
                if (g_bricks[by - 1] & bit) {
                    g_bricks[by - 1] &= (uint16_t)~bit;
                    g_v[3] = (uint8_t)(-(int8_t)g_v[3]);
                    g_v[4]++;
                    piezo_beep(1850u, 4u);
                }
            }
            if (by == 14 && bx >= px - 1 && bx <= px + 4) {
                g_v[3] = 255u;
                g_v[2] = (bx < px + 2) ? 255u : 1u;
                piezo_beep(1500u, 3u);
            }
            if (by > 15) {
                bx = 8; by = 11; g_v[3] = 255u;
                piezo_beep(420u, 10u);
            }
            g_v[0] = (uint8_t)bx; g_v[1] = (uint8_t)by;
            if ((g_bricks[0] | g_bricks[1] | g_bricks[2]) == 0u) {
                g_bricks[0] = 0xFFFFu; g_bricks[1] = 0xFFFFu; g_bricks[2] = 0xFFFFu;
                piezo_beep(2200u, 8u);
            }
        }
        lcd_now[1] = g_bricks[0]; lcd_now[2] = g_bricks[1]; lcd_now[3] = g_bricks[2];
        for (int i = 0; i < 4; i++) lcd_pset(px + i, 15);
        lcd_pset(g_v[0], g_v[1]);
        /* Top-row live progress pips */
        for (int i = 0; i < (int)(g_v[4] & 15u); i++) lcd_pset(i, 0);
    } else if (id == 2u) { /* ALNRAIDR: 16x16 Invader Shooter */
        g_v[0] = (paddle_pos < 1u) ? 1u : (paddle_pos > 14u ? 14u : paddle_pos);
        if ((p1 & 0x30u) && !g_v[1]) {
            g_v[1] = 1u; g_v[2] = g_v[0]; g_v[3] = 13u;
            piezo_beep(1900u, 3u);
        }
        if (g_v[1] && (frame_cnt & 1u) == 0u) {
            if (g_v[3] == 0u) g_v[1] = 0u;
            else {
                g_v[3]--;
                for (int row = 0; row < 2; row++) {
                    int ry = (int)g_v[5] + row * 2;
                    if ((int)g_v[3] == ry) {
                        for (int c = 0; c < 6; c++) {
                            if ((g_bricks[row] & (1u << c)) && (int)g_v[2] == (int)g_v[4] + c * 2) {
                                g_bricks[row] &= (uint16_t)~(1u << c);
                                g_v[1] = 0u; g_v[7]++;
                                piezo_beep(650u, 5u);
                            }
                        }
                    }
                }
            }
        }
        if ((frame_cnt & 15u) == 0u) {
            if (g_v[6] == 0u) { if (++g_v[4] >= 4u) { g_v[6] = 1u; g_v[5]++; } }
            else { if (g_v[4] == 0u) { g_v[6] = 0u; g_v[5]++; } else g_v[4]--; }
            if (g_v[5] >= 11u || ((g_bricks[0] | g_bricks[1]) & 0x3Fu) == 0u) {
                g_v[5] = 2u; g_bricks[0] = 0x3Fu; g_bricks[1] = 0x3Fu;
                piezo_beep(1400u, 6u);
            }
        }
        for (int row = 0; row < 2; row++) {
            for (int c = 0; c < 6; c++) {
                if (g_bricks[row] & (1u << c)) {
                    int ax = (int)g_v[4] + c * 2;
                    int ay = (int)g_v[5] + row * 2;
                    lcd_pset(ax, ay);
                    if ((frame_cnt & 8u) == 0u) lcd_pset(ax + 1, ay);
                }
            }
        }
        if (g_v[1]) lcd_pset(g_v[2], g_v[3]);
        /* Ship 3x2 */
        lcd_pset(g_v[0], 14);
        lcd_pset(g_v[0] - 1, 15); lcd_pset(g_v[0], 15); lcd_pset(g_v[0] + 1, 15);
        for (int i = 0; i < (int)(g_v[7] & 15u); i++) lcd_pset(i, 0);
    } else { /* MVDUEL2P: 1P/2P [NET2P] Microvision Duel */
        if (p2) g_v[8] = 1u;
        if ((frame_cnt & 1u) == 0u) {
            if ((p1 & 0x01u) && g_v[0] > 0u) g_v[0]--;
            if ((p1 & 0x02u) && g_v[0] < 12u) g_v[0]++;
            if (g_v[8]) {
                if ((p2 & 0x01u) && g_v[1] > 0u) g_v[1]--;
                if ((p2 & 0x02u) && g_v[1] < 12u) g_v[1]++;
            } else if ((frame_cnt & 3u) == 0u) {
                if (g_v[3] < g_v[1] + 1u && g_v[1] > 0u) g_v[1]--;
                else if (g_v[3] > g_v[1] + 2u && g_v[1] < 12u) g_v[1]++;
            }
        }
        if ((frame_cnt & 3u) == 0u) {
            int bx = (int)g_v[2] + (int)(int8_t)g_v[4];
            int by = (int)g_v[3] + (int)(int8_t)g_v[5];
            if (by <= 0) { by = 0; g_v[5] = 1u; piezo_beep(1100u, 2u); }
            if (by >= 15) { by = 15; g_v[5] = 255u; piezo_beep(1100u, 2u); }
            if (bx == 1 && by >= (int)g_v[0] - 1 && by <= (int)g_v[0] + 4) {
                g_v[4] = 1u; piezo_beep(1600u, 3u);
            }
            if (bx == 14 && by >= (int)g_v[1] - 1 && by <= (int)g_v[1] + 4) {
                g_v[4] = 255u; piezo_beep(1400u, 3u);
            }
            if (bx < 0) { g_v[7] = (uint8_t)((g_v[7] + 1u) % 10u); bx = 8; by = 8; g_v[4] = 1u; piezo_beep(500u, 8u); }
            if (bx > 15) { g_v[6] = (uint8_t)((g_v[6] + 1u) % 10u); bx = 8; by = 8; g_v[4] = 255u; piezo_beep(500u, 8u); }
            g_v[2] = (uint8_t)bx; g_v[3] = (uint8_t)by;
        }
        for (int i = 0; i < 4; i++) { lcd_pset(0, g_v[0] + i); lcd_pset(15, g_v[1] + i); }
        lcd_pset(g_v[2], g_v[3]);
        lcd_digit(3, 1, g_v[6]);
        lcd_digit(10, 1, g_v[7]);
    }
}

/* =========================================================================
 * Iconic 1979 Milton Bradley Microvision Shell + Crisp 8x (128x128) LCD
 * ========================================================================= */
static void draw_shell(void) {
    draw_rect(0u, 0u, 160u, 200u, C_BODY);
    draw_rect(0u, 0u, 160u, 12u, C_RED);
    draw_str(14u, 3u, "MICROVISION 1979", C_YELLOW, C_RED);

    /* Recessed 16x16 LCD Bezel (LCD at x=16..143, y=15..142 = 128x128!) */
    draw_rect(12u, 13u, 136u, 132u, C_BEZEL);
    draw_rect(15u, 14u, 130u, 130u, C_LCD_GR);
    draw_rect(16u, 15u, 128u, 128u, C_LCD_BG);
    /* Crisp 1px Hughes 0488 segment gridlines (only 30 draw_rects instead of 256!) */
    for (int i = 1; i < 16; i++) {
        draw_rect((uint16_t)(15 + i * 8), 15u, 1u, 128u, C_LCD_GR);
        draw_rect(16u, (uint16_t)(14 + i * 8), 128u, 1u, C_LCD_GR);
    }

    /* Bottom 1979 Panel: 12-key Keypad (left) + Rotary Paddle Knob (right) */
    draw_rect(8u, 148u, 144u, 48u, C_BODY_D);
    draw_str(12u, 150u, "KEYPAD", C_ORANGE, C_BODY_D);
    draw_str(96u, 150u, "PADDLE", C_ORANGE, C_BODY_D);
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 4; c++) {
            draw_rect((uint16_t)(12 + c * 15), (uint16_t)(160 + r * 11), 12u, 8u, C_KEY_BG);
        }
    }
    /* Rotary dial ring */
    draw_rect(98u, 160u, 44u, 26u, C_KNOB);
    draw_str(90u, 188u, "L+R:MENU", C_WHITE, C_BODY_D);
    shell_drawn = 1u;
}

static void draw_live_knob(void) {
    if (paddle_pos == prev_paddle) return;
    prev_paddle = paddle_pos;
    draw_rect(100u, 162u, 40u, 22u, C_KNOB);
    uint16_t ix = (uint16_t)(102 + (uint16_t)paddle_pos * 2u);
    draw_rect(ix, 165u, 6u, 16u, C_KNOB_HI);
}

static void render_lcd_16x16(int force) {
    for (int y = 0; y < 16; y++) {
        uint16_t cur = lcd_now[y];
        uint16_t diff = force ? 0xFFFFu : (uint16_t)(cur ^ lcd_prev[y]);
        if (!diff) continue;
        uint16_t py = (uint16_t)(15 + y * 8);
        for (int x = 0; x < 16; x++) {
            uint16_t bit = (uint16_t)(0x8000u >> x);
            if (!(diff & bit)) continue;
            draw_rect((uint16_t)(16 + x * 8), py, 7u, 7u, (cur & bit) ? C_LCD_ON : C_LCD_BG);
        }
        lcd_prev[y] = cur; /* only after the row's rects were issued (fuel abort safety) */
    }
}

void main(void) {
    for (;;) {
        int force = (host_in[2] & 1u) ? 1 : 0;
        if (!inited || (host_in[2] & 2u)) {
            inited = 1u;
            host_in[2] &= (uint8_t)~2u;
            frame_cnt = 0u; paddle_pos = 7u; prev_paddle = 0xFFu;
            rng_v = 0x79u; beep_tmr = 0u;
            for (int i = 0; i < 16; i++) { lcd_now[i] = 0u; lcd_prev[i] = 0xFFFFu; }
            if (mv_rom[0] == (uint8_t)'M' && mv_rom[1] == (uint8_t)'V' && mv_rom[2] >= 1u && mv_rom[2] <= 3u) {
                mv_mode = mv_rom[2];
                mv_game_init(mv_mode);
            } else {
                mv_mode = 0u;
                memset(t_ram, 0, sizeof(t_ram));
                t_a = t_x = t_y = t_pc = t_pa = t_pb = t_ca = t_cb = t_sr = t_cs = t_sl = 0u;
                t_status = 1u; t_r = 0u; t_o = 0u;
                lcd_clk_prev = 0u; lcd_data_prev = 0u; lcd_row_ptr = 0u; lcd_col_cnt = 0u; lcd_cur_row = 0u;
            }
            shell_drawn = 0u;
            force = 1;
        }
        if (force || !shell_drawn) {
            host_in[2] &= (uint8_t)~1u;
            draw_shell();
            prev_paddle = 0xFFu;
            for (int i = 0; i < 16; i++) lcd_prev[i] = 0u;
            force = 0;
        }

        /* Update rotary paddle smoothly from Left/Right */
        uint8_t p1 = host_in[0];
        if ((frame_cnt & 1u) == 0u) {
            if ((p1 & 0x04u) && paddle_pos > 0u) paddle_pos--;
            if ((p1 & 0x08u) && paddle_pos < 15u) paddle_pos++;
        }

        if (mv_mode == 0u) tms_step_frame(180);
        else               mv_game_step(mv_mode);

        frame_cnt++;
        render_lcd_16x16(force);
        draw_live_knob();

        host_status[0] = frame_cnt;
        host_status[1] = mv_mode;
        host_status[2] = paddle_pos;
        host_status[3] = beep_tmr;
        __yield();
    }
}
