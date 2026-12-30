/*
 * UATOM Coprocessor I/O + MC6847 VDG GPU Renderer VM (compiled with vmcc).
 *
 * Handles on the ESP8266/WASM coprocessor at 1 MHz with zero per-access AVR traffic:
 *   - $B000-$B3FF: Intel 8255 PPI (keyboard matrix, MC6847 VDG mode/CSS/FS,
 *                  1-bit speaker via Port C bit 2 & BSR -> APU pin-stream)
 *   - $B800-$BFFF: MOS 6522 VIA (T1/T2 timers, IER/IFR, IRQ)
 *   - End-of-frame TICK: incremental MC6847 VDG rendering of all 9 modes
 *                  (Mode 0 32x16 text+SG4, CLEAR 1..4 4-color & 256x192 hires)
 *                  directly into the 256x192 packed 2bpp GPU framebuffer via
 *                  __fb_draw()!
 */
#include "vmcc.h"
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef int int32_t;

/* Arena slot IDs shared with AVR host */
#define SLOT_FONT    4
#define SLOT_LUT_1X  5
#define SLOT_LUT_2X  6
#define SLOT_C2_P1   7
#define SLOT_C2_P2   8
#define SLOT_C2_P3   9

/* FB_DRAW opcodes & flags */
#define FB_OP_CLEAR      0x01
#define FB_OP_RECT       0x02
#define FB_OP_BLIT_COPY  0x0E
#define FB_OP_GLYPH_RUN  0x0F
#define GLYPH_OPAQUE     0x01

/* APU_WRITE pin-edge opcode */
#define APU_W_PIN_EDGE   0x0D

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ   0
#define KIND_WRITE  1
#define KIND_TICK   2
#define KIND_INIT   3

/* -------------------------------------------------------------------------
 * Shared data layout inside SLOT_VM_DATA (8192 bytes total):
 *   atom_vram[6144] is mapped directly to 6502 $8000-$97FF via CPU_MEM_MAP!
 * ------------------------------------------------------------------------- */
uint8_t atom_vram[6144];

/* Standard 24-byte IO_HOOK_VM mailbox (coproc_io_vm_mbox_t):
 *   [0] addr           (in: guest addr)
 *   [1] val            (in: write byte; out: read byte)
 *   [2] op             (in: 0=READ, 1=WRITE, 2=TICK, 3=INIT)
 *   [3] total_cycles   (in: monotonic 6502 cycle counter)
 *   [4] ctl_flags      (out: bit0=irq_level, bit1=nmi_edge, bit2=trap_host)
 *   [5] next_event_cyc (out: next guest cycle for op=2 TICK)
 */
uint32_t io_mbox[6];

/* Host -> VM input block (written by AVR once per frame via ARENA_LOAD):
 *   [0..9]  keyboard matrix rows 0..9 (bits 0..5, active low: 0x3F = all up)
 *   [10]    modifiers: bit 6 = CTRL, bit 7 = SHIFT (active low: 0xC0 = up)
 *   [11]    bit 6 = REPT (active low), bit 0 = force full GPU redraw
 */
uint8_t host_kb[12];

/* VM -> Host status block (read by AVR via $A000 RO alias):
 *   [0] vdg_mode  (bits 4..7 of 8255 Port A: bit0=AG, bits1..3=GM0..GM2)
 *   [1] vdg_css   (bit 3 of 8255 Port C: 0 or 1)
 *   [2] spk_state (0 or 1)
 *   [3] frame_cnt (increments each TICK)
 *   [4] dirty_rows_last
 *   [5] ppi_a
 *   [6] ppi_c
 *   [7] via_ifr
 */
uint8_t host_status[8];

/* Per-row dirty hashes (192 rows * 2 B = 384 B) */
uint16_t row_hash[192];

/* Scratch buffer for __fb_draw() and __apu_write() calls */
uint8_t cmd_buf[160];

/* Hardware state */
uint8_t  ppi_a;
uint8_t  ppi_c;
uint8_t  ppi_ctrl;
uint8_t  prev_vdg_mode;
uint8_t  force_redraw;
uint8_t  spk_level;
uint8_t  spk_quiet_frames;
uint32_t last_cyc;
uint32_t frame_start_cyc;
uint32_t next_tick_cyc; /* drift-free 60 Hz frame schedule */

/* Minimal 6522 VIA at $B800-$B80F */
uint8_t  via_orb;
uint8_t  via_ora;
uint8_t  via_ddrb;
uint8_t  via_ddra;
uint8_t  via_acr;
uint8_t  via_pcr;
uint8_t  via_ifr;
uint8_t  via_ier;
int32_t  via_t1c;
uint16_t via_t1l;
uint8_t  via_t1_run;
int32_t  via_t2c;
uint16_t via_t2l;
uint8_t  via_t2_run;

static void wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

static void emit_pin_edge(int level, uint32_t cyc) {
    cmd_buf[0] = APU_W_PIN_EDGE;
    cmd_buf[1] = (uint8_t)(level & 0xFF);
    cmd_buf[2] = 0;
    cmd_buf[3] = 0;
    wr32(&cmd_buf[4], cyc);
    __apu_write(cmd_buf, 8);
}

static void via_update_irq(void) {
    uint8_t active = (uint8_t)(via_ifr & via_ier & 0x7F);
    if (active) {
        via_ifr = (uint8_t)(via_ifr | 0x80);
        io_mbox[4] = io_mbox[4] | 1;
    } else {
        via_ifr = (uint8_t)(via_ifr & 0x7F);
        io_mbox[4] = io_mbox[4] & ~1;
    }
    host_status[7] = via_ifr;
}

static void via_advance(uint32_t cyc) {
    uint32_t dt = cyc - last_cyc;
    last_cyc = cyc;
    if (dt == 0) return;
    if (dt > 50000) dt = 50000;

    if (via_t1_run) {
        via_t1c = via_t1c - (int32_t)dt;
        if (via_t1c < 0) {
            via_ifr = (uint8_t)(via_ifr | 0x40);
            if (via_acr & 0x40) {
                int32_t reload = (int32_t)via_t1l + 2;
                if (reload < 2) reload = 2;
                while (via_t1c < 0) via_t1c = via_t1c + reload;
            } else {
                via_t1_run = 0;
                via_t1c = via_t1c & 0xFFFF;
            }
            via_update_irq();
        }
    }
    if (via_t2_run) {
        via_t2c = via_t2c - (int32_t)dt;
        if (via_t2c < 0) {
            via_ifr = (uint8_t)(via_ifr | 0x20);
            via_t2_run = 0;
            via_t2c = via_t2c & 0xFFFF;
            via_update_irq();
        }
    }
}

static void ppi_write_portc(uint8_t val, uint32_t cyc) {
    uint8_t new_c = (uint8_t)(val & 0x0F);
    uint8_t old_spk = (uint8_t)((ppi_c >> 2) & 1);
    uint8_t new_spk = (uint8_t)((new_c >> 2) & 1);
    ppi_c = new_c;
    host_status[1] = (uint8_t)((ppi_c >> 3) & 1);
    host_status[2] = new_spk;
    if (new_spk != old_spk) {
        spk_level = new_spk;
        spk_quiet_frames = 0;
        emit_pin_edge(new_spk ? 105 : -105, cyc);
    }
}

static void atom_init(uint32_t cyc) {
    int i;
    ppi_a = 0;
    ppi_c = 0;
    ppi_ctrl = 0x8A;
    prev_vdg_mode = 0xFF;
    force_redraw = 1;
    spk_level = 0;
    spk_quiet_frames = 0;
    last_cyc = cyc;
    frame_start_cyc = cyc;

    via_orb = 0; via_ora = 0; via_ddrb = 0; via_ddra = 0;
    via_acr = 0; via_pcr = 0; via_ifr = 0; via_ier = 0;
    via_t1c = 0xFFFF; via_t1l = 0xFFFF; via_t1_run = 0;
    via_t2c = 0xFFFF; via_t2l = 0xFFFF; via_t2_run = 0;

    for (i = 0; i < 10; i++) host_kb[i] = 0x3F;
    host_kb[10] = 0xC0;
    host_kb[11] = 0x40;
    for (i = 0; i < 8; i++) host_status[i] = 0;
    for (i = 0; i < 192; i++) row_hash[i] = 0xBEEF;
}

/* -------------------------------------------------------------------------
 * MC6847 VDG -> 256x192 2bpp GPU Renderer via __fb_draw()
 * ------------------------------------------------------------------------- */
static uint16_t hash_row(int off, int n) {
    /* Fast 32-bit word hash (atom_vram is 4-byte aligned, n is 16 or 32) */
    uint32_t h = 0x5A3C91E7u;
    uint32_t *wp = (uint32_t *)&atom_vram[off];
    int nw = n >> 2;
    int i;
    for (i = 0; i < nw; i++) {
        uint32_t w = wp[i];
        h = (h * 33u) ^ w ^ (uint32_t)i;
    }
    h ^= (h >> 16);
    return (uint16_t)(h & 0xFFFFu);
}

static void draw_rect(int x, int y, int w, int h, int col) {
    cmd_buf[0] = FB_OP_RECT;
    cmd_buf[1] = (uint8_t)col;
    wr16(&cmd_buf[2], (uint16_t)x);
    wr16(&cmd_buf[4], (uint16_t)y);
    wr16(&cmd_buf[6], (uint16_t)w);
    wr16(&cmd_buf[8], (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static void draw_blit_row(int sy, int dy) {
    cmd_buf[0] = FB_OP_BLIT_COPY;
    cmd_buf[1] = 0;
    wr16(&cmd_buf[2], 0);
    wr16(&cmd_buf[4], (uint16_t)sy);
    wr16(&cmd_buf[6], 0);
    wr16(&cmd_buf[8], (uint16_t)dy);
    wr16(&cmd_buf[10], 256);
    wr16(&cmd_buf[12], 1);
    __fb_draw(cmd_buf, 14);
}

static void draw_glyph_run_vram(int slot, int fg, int bg, int gw, int gh,
                                int sx, int gb, int flags, int x, int y,
                                int vram_off, int count) {
    int i;
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = (uint8_t)slot;
    cmd_buf[2] = (uint8_t)fg;
    cmd_buf[3] = (uint8_t)bg;
    cmd_buf[4] = (uint8_t)gw;
    cmd_buf[5] = (uint8_t)gh;
    cmd_buf[6] = (uint8_t)sx;
    cmd_buf[7] = 0;
    cmd_buf[8] = (uint8_t)gb;
    cmd_buf[9] = (uint8_t)flags;
    wr16(&cmd_buf[10], (uint16_t)x);
    wr16(&cmd_buf[12], (uint16_t)y);
    cmd_buf[14] = (uint8_t)count;
    for (i = 0; i < count; i++) {
        cmd_buf[15 + i] = atom_vram[vram_off + i];
    }
    __fb_draw(cmd_buf, (unsigned)(15 + count));
}

/* 4-color 2bpp row helper: copies 32 bytes from atom_vram ONCE, then dispatches
 * all 3 color passes (SLOT_C2_P1..P3) in ~1/3 the VM instructions! */
static void draw_c4_row_vram(int y, int vram_off) {
    int i;
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = SLOT_C2_P1;
    cmd_buf[2] = 1;
    cmd_buf[3] = 0;
    cmd_buf[4] = 8;
    cmd_buf[5] = 1;
    cmd_buf[6] = 8;
    cmd_buf[7] = 0;
    cmd_buf[8] = 1;
    cmd_buf[9] = GLYPH_OPAQUE;
    wr16(&cmd_buf[10], 0);
    wr16(&cmd_buf[12], (uint16_t)y);
    cmd_buf[14] = 32;
    for (i = 0; i < 32; i++) {
        cmd_buf[15 + i] = atom_vram[vram_off + i];
    }
    __fb_draw(cmd_buf, 47);

    cmd_buf[1] = SLOT_C2_P2;
    cmd_buf[2] = 2;
    cmd_buf[9] = 0;
    __fb_draw(cmd_buf, 47);

    cmd_buf[1] = SLOT_C2_P3;
    cmd_buf[2] = 3;
    __fb_draw(cmd_buf, 47);
}

/* Render one row of MC6847 Mode 0 (32 cells, 8x12 each, normal/inv/SG4) */
static void render_mode0_row(int r) {
    int base = r * 32;
    int y = r * 12;
    int c = 0;
    while (c < 32) {
        uint8_t b = atom_vram[base + c];
        if ((b & 0x80) == 0) {
            /* Batch contiguous normal (<0x40) or inverted (0x40..0x7F) chars */
            uint8_t inv = (uint8_t)(b & 0x40);
            int start = c;
            int cnt = 0;
            while (c < 32) {
                uint8_t ch = atom_vram[base + c];
                if ((ch & 0xC0) != inv) break;
                cmd_buf[15 + cnt] = (uint8_t)(ch & 0x3F);
                cnt++;
                c++;
            }
            cmd_buf[0] = FB_OP_GLYPH_RUN;
            cmd_buf[1] = SLOT_FONT;
            cmd_buf[2] = inv ? 0 : 1;
            cmd_buf[3] = inv ? 1 : 0;
            cmd_buf[4] = 8;
            cmd_buf[5] = 12;
            cmd_buf[6] = 8;
            cmd_buf[7] = 0;
            cmd_buf[8] = 12;
            cmd_buf[9] = GLYPH_OPAQUE;
            wr16(&cmd_buf[10], (uint16_t)(start * 8));
            wr16(&cmd_buf[12], (uint16_t)y);
            cmd_buf[14] = (uint8_t)cnt;
            __fb_draw(cmd_buf, (unsigned)(15 + cnt));
        } else {
            /* Semigraphics 4: bits 6..4 = color, bits 3..0 = TL,TR,BL,BR */
            int x = c * 8;
            int sg_c = (b >> 4) & 7;
            /* Map 8 MC6847 SG4 colors cleanly to our 3 Mode-0 foreground colors */
            int col = 1;
            if (sg_c == 1 || sg_c == 4 || sg_c == 7) col = 2;
            else if (sg_c == 2 || sg_c == 3 || sg_c == 5 || sg_c == 6) col = 3;
            draw_rect(x,     y,     4, 6, (b & 0x08) ? col : 0);
            draw_rect(x + 4, y,     4, 6, (b & 0x04) ? col : 0);
            draw_rect(x,     y + 6, 4, 6, (b & 0x02) ? col : 0);
            draw_rect(x + 4, y + 6, 4, 6, (b & 0x01) ? col : 0);
            c++;
        }
    }
}

/* Render one row of CLEAR 1 (64x64 4-color, 16 bytes/row, 4x3 pixels each) */
static void render_cg1_row(int r) {
    int base = r * 16;
    int y = r * 3;
    int px = 0;
    while (px < 64) {
        uint8_t b0 = atom_vram[base + (px >> 2)];
        int sh0 = 6 - ((px & 3) * 2);
        int col = (b0 >> sh0) & 3;
        int start = px;
        px++;
        while (px < 64) {
            uint8_t bn = atom_vram[base + (px >> 2)];
            int shn = 6 - ((px & 3) * 2);
            if (((bn >> shn) & 3) != col) break;
            px++;
        }
        draw_rect(start * 4, y, (px - start) * 4, 3, col);
    }
}

static void render_vdg_frame(void) {
    uint8_t mode = (uint8_t)((ppi_a >> 4) & 0x0F);
    int i;
    int dirty = 0;
    int dmin = 192;
    int dmax = 0;

    if ((host_kb[11] & 1) != 0 || mode != prev_vdg_mode) {
        force_redraw = 1;
        prev_vdg_mode = mode;
        host_kb[11] = (uint8_t)(host_kb[11] & 0xFE);
    }
    if (force_redraw) {
        for (i = 0; i < 192; i++) row_hash[i] = (uint16_t)(row_hash[i] ^ 0xFFFF);
        force_redraw = 0;
    }

    if ((mode & 1) == 0) {
        /* Mode 0: 32x16 Text + Semigraphics 4 */
        for (i = 0; i < 16; i++) {
            uint16_t h = hash_row(i * 32, 32);
            if (h != row_hash[i]) {
                int y0 = i * 12;
                int y1 = y0 + 11;
                render_mode0_row(i);
                row_hash[i] = h; /* after the draw */
                if (y0 < dmin) dmin = y0;
                if (y1 > dmax) dmax = y1;
                dirty++;
            }
        }
    } else {
        int gm = (mode >> 1) & 7;
        /* Cap dirty rows rendered per tick so a full 192-row mode switch never
         * exhausts VM fuel_limit; remaining rows finish cleanly on the next tick. */
        if (gm == 7) {
            /* CLEAR 4: 256x192 2-color (32 B/row) */
            for (i = 0; i < 192 && dirty < 64; i++) {
                uint16_t h = hash_row(i * 32, 32);
                if (h != row_hash[i]) {
                    draw_glyph_run_vram(SLOT_LUT_1X, 1, 0, 8, 1, 8, 1,
                                        GLYPH_OPAQUE, 0, i, i * 32, 32);
                    row_hash[i] = h; /* after the draw */
                    if (i < dmin) dmin = i;
                    if (i > dmax) dmax = i;
                    dirty++;
                }
            }
        } else if (gm == 6) {
            /* CLEAR 4a: 128x192 4-color (32 B/row, 2x1 px) */
            for (i = 0; i < 192 && dirty < 32; i++) {
                uint16_t h = hash_row(i * 32, 32);
                if (h != row_hash[i]) {
                    draw_c4_row_vram(i, i * 32);
                    row_hash[i] = h; /* after the draw */
                    if (i < dmin) dmin = i;
                    if (i > dmax) dmax = i;
                    dirty++;
                }
            }
        } else if (gm == 5) {
            /* CLEAR 3a: 128x192 2-color (16 B/row, 2x1 px) */
            for (i = 0; i < 192 && dirty < 48; i++) {
                uint16_t h = hash_row(i * 16, 16);
                if (h != row_hash[i]) {
                    draw_glyph_run_vram(SLOT_LUT_2X, 1, 0, 16, 1, 16, 2,
                                        GLYPH_OPAQUE, 0, i, i * 16, 16);
                    row_hash[i] = h; /* after the draw */
                    if (i < dmin) dmin = i;
                    if (i > dmax) dmax = i;
                    dirty++;
                }
            }
        } else if (gm == 4) {
            /* CLEAR 3: 128x96 4-color (32 B/row, 2x2 px) */
            for (i = 0; i < 96 && dirty < 32; i++) {
                uint16_t h = hash_row(i * 32, 32);
                if (h != row_hash[i]) {
                    int y = i * 2;
                    draw_c4_row_vram(y, i * 32);
                    draw_blit_row(y, y + 1);
                    row_hash[i] = h; /* after the draw */
                    if (y < dmin) dmin = y;
                    if (y + 1 > dmax) dmax = y + 1;
                    dirty++;
                }
            }
        } else if (gm == 3) {
            /* CLEAR 2a: 128x96 2-color (16 B/row, 2x2 px) */
            for (i = 0; i < 96 && dirty < 48; i++) {
                uint16_t h = hash_row(i * 16, 16);
                if (h != row_hash[i]) {
                    int y = i * 2;
                    draw_glyph_run_vram(SLOT_LUT_2X, 1, 0, 16, 1, 16, 2,
                                        GLYPH_OPAQUE, 0, y, i * 16, 16);
                    draw_blit_row(y, y + 1);
                    row_hash[i] = h; /* after the draw */
                    if (y < dmin) dmin = y;
                    if (y + 1 > dmax) dmax = y + 1;
                    dirty++;
                }
            }
        } else if (gm == 2) {
            /* CLEAR 2: 128x64 4-color (32 B/row, 2x3 px) */
            for (i = 0; i < 64 && dirty < 32; i++) {
                uint16_t h = hash_row(i * 32, 32);
                if (h != row_hash[i]) {
                    int y = i * 3;
                    draw_c4_row_vram(y, i * 32);
                    draw_blit_row(y, y + 1);
                    draw_blit_row(y, y + 2);
                    row_hash[i] = h; /* after the draw */
                    if (y < dmin) dmin = y;
                    if (y + 2 > dmax) dmax = y + 2;
                    dirty++;
                }
            }
        } else if (gm == 1) {
            /* CLEAR 1a: 128x64 2-color (16 B/row, 2x3 px) */
            for (i = 0; i < 64 && dirty < 64; i++) {
                uint16_t h = hash_row(i * 16, 16);
                if (h != row_hash[i]) {
                    int y = i * 3;
                    draw_glyph_run_vram(SLOT_LUT_2X, 1, 0, 16, 1, 16, 2,
                                        GLYPH_OPAQUE, 0, y, i * 16, 16);
                    draw_blit_row(y, y + 1);
                    draw_blit_row(y, y + 2);
                    row_hash[i] = h; /* after the draw */
                    if (y < dmin) dmin = y;
                    if (y + 2 > dmax) dmax = y + 2;
                    dirty++;
                }
            }
        } else {
            /* CLEAR 1 (gm == 0): 64x64 4-color (16 B/row, 4x3 px) */
            for (i = 0; i < 64 && dirty < 32; i++) {
                uint16_t h = hash_row(i * 16, 16);
                if (h != row_hash[i]) {
                    int y = i * 3;
                    render_cg1_row(i);
                    row_hash[i] = h; /* after the draw */
                    if (y < dmin) dmin = y;
                    if (y + 2 > dmax) dmax = y + 2;
                    dirty++;
                }
            }
        }
    }

    host_status[0] = mode;
    host_status[4] = (uint8_t)(dirty > 255 ? 255 : dirty);
    host_status[5] = (uint8_t)(dmin < 192 ? dmin : 0);
    host_status[6] = (uint8_t)(dmax < 192 ? dmax : 191);
}

int main(void) {
    uint16_t addr = (uint16_t)(io_mbox[0] & 0xFFFF);
    uint8_t  val  = (uint8_t)(io_mbox[1] & 0xFF);
    uint8_t  kind = (uint8_t)(io_mbox[2] & 0xFF);
    uint32_t cyc  = io_mbox[3];

    if (kind == KIND_INIT) {
        atom_init(cyc);
        io_mbox[4] = 0;
        next_tick_cyc = cyc + 16667;
        io_mbox[5] = next_tick_cyc;
        return 0;
    }

    via_advance(cyc);

    if (kind == KIND_TICK) {
        frame_start_cyc = cyc;
        /* Drift-free 60 Hz schedule (+= period); resync only if a whole period was missed */
        next_tick_cyc += 16667;
        if ((int32_t)(next_tick_cyc - cyc) <= 0) next_tick_cyc = cyc + 16667;
        io_mbox[5] = next_tick_cyc;
        host_status[3] = (uint8_t)(host_status[3] + 1);
        /* Quiet speaker auto-center after 3 silent frames */
        if (spk_quiet_frames < 4) {
            spk_quiet_frames++;
            if (spk_quiet_frames == 3) {
                emit_pin_edge(0, cyc);
            }
        }
        render_vdg_frame();
        return 0;
    }

    /* $B000-$B3FF: Intel 8255 PPI */
    if (addr >= 0xB000 && addr < 0xB400) {
        uint8_t reg = (uint8_t)(addr & 3);
        if (kind == KIND_READ) {
            if (reg == 0) {
                io_mbox[1] = ppi_a;
            } else if (reg == 1) {
                uint8_t row = (uint8_t)(ppi_a & 0x0F);
                uint8_t cols = (row < 10) ? (uint8_t)(host_kb[row] & 0x3F) : 0x3F;
                uint8_t mods = (uint8_t)(host_kb[10] & 0xC0);
                io_mbox[1] = (uint8_t)(cols | mods);
            } else if (reg == 2) {
                uint32_t phase = cyc - frame_start_cyc;
                /* Field Sync (bit 7): 0 during VBlank flyback, 1 during active scan */
                uint8_t fs = (phase < 3800) ? 0x00 : 0x80;
                uint8_t rept = (uint8_t)(host_kb[11] & 0x40);
                uint8_t clk24 = (uint8_t)(((cyc >> 8) & 1) << 4);
                io_mbox[1] = (uint8_t)((ppi_c & 0x0F) | clk24 | 0x20 | rept | fs);
            } else {
                io_mbox[1] = ppi_ctrl;
            }
        } else {
            if (reg == 0) {
                ppi_a = val;
                host_status[0] = (uint8_t)((ppi_a >> 4) & 0x0F);
            } else if (reg == 2) {
                ppi_write_portc(val, cyc);
            } else if (reg == 3) {
                if ((val & 0x80) == 0) {
                    /* 8255 Bit Set/Reset mode on Port C */
                    uint8_t bit = (uint8_t)((val >> 1) & 7);
                    if (bit < 4) {
                        uint8_t mask = (uint8_t)(1 << bit);
                        uint8_t nc = (val & 1) ? (uint8_t)(ppi_c | mask)
                                               : (uint8_t)(ppi_c & ~mask);
                        ppi_write_portc(nc, cyc);
                    }
                } else {
                    ppi_ctrl = val;
                }
            }
        }
        return 0;
    }

    /* $B800-$BFFF: MOS 6522 VIA */
    if (addr >= 0xB800 && addr <= 0xBFFF) {
        uint8_t reg = (uint8_t)(addr & 0x0F);
        if (kind == KIND_READ) {
            if (reg == 0) io_mbox[1] = via_orb;
            else if (reg == 1 || reg == 15) io_mbox[1] = via_ora;
            else if (reg == 2) io_mbox[1] = via_ddrb;
            else if (reg == 3) io_mbox[1] = via_ddra;
            else if (reg == 4) {
                via_ifr = (uint8_t)(via_ifr & ~0x40);
                via_update_irq();
                io_mbox[1] = (uint8_t)(via_t1c & 0xFF);
            } else if (reg == 5) {
                io_mbox[1] = (uint8_t)((via_t1c >> 8) & 0xFF);
            } else if (reg == 6) {
                io_mbox[1] = (uint8_t)(via_t1l & 0xFF);
            } else if (reg == 7) {
                io_mbox[1] = (uint8_t)((via_t1l >> 8) & 0xFF);
            } else if (reg == 8) {
                via_ifr = (uint8_t)(via_ifr & ~0x20);
                via_update_irq();
                io_mbox[1] = (uint8_t)(via_t2c & 0xFF);
            } else if (reg == 9) {
                io_mbox[1] = (uint8_t)((via_t2c >> 8) & 0xFF);
            } else if (reg == 11) {
                io_mbox[1] = via_acr;
            } else if (reg == 12) {
                io_mbox[1] = via_pcr;
            } else if (reg == 13) {
                io_mbox[1] = via_ifr;
            } else if (reg == 14) {
                io_mbox[1] = (uint8_t)(via_ier | 0x80);
            } else {
                io_mbox[1] = 0xFF;
            }
        } else {
            if (reg == 0) via_orb = val;
            else if (reg == 1 || reg == 15) via_ora = val;
            else if (reg == 2) via_ddrb = val;
            else if (reg == 3) via_ddra = val;
            else if (reg == 4 || reg == 6) {
                via_t1l = (uint16_t)((via_t1l & 0xFF00) | val);
            } else if (reg == 5) {
                via_t1l = (uint16_t)((via_t1l & 0x00FF) | ((uint16_t)val << 8));
                via_t1c = (int32_t)via_t1l;
                via_t1_run = 1;
                via_ifr = (uint8_t)(via_ifr & ~0x40);
                via_update_irq();
            } else if (reg == 7) {
                via_t1l = (uint16_t)((via_t1l & 0x00FF) | ((uint16_t)val << 8));
                via_ifr = (uint8_t)(via_ifr & ~0x40);
                via_update_irq();
            } else if (reg == 8) {
                via_t2l = (uint16_t)((via_t2l & 0xFF00) | val);
            } else if (reg == 9) {
                via_t2l = (uint16_t)((via_t2l & 0x00FF) | ((uint16_t)val << 8));
                via_t2c = (int32_t)via_t2l;
                via_t2_run = 1;
                via_ifr = (uint8_t)(via_ifr & ~0x20);
                via_update_irq();
            } else if (reg == 11) {
                via_acr = val;
            } else if (reg == 12) {
                via_pcr = val;
            } else if (reg == 13) {
                via_ifr = (uint8_t)(via_ifr & ~(val & 0x7F));
                via_update_irq();
            } else if (reg == 14) {
                if (val & 0x80) via_ier = (uint8_t)(via_ier | (val & 0x7F));
                else            via_ier = (uint8_t)(via_ier & ~(val & 0x7F));
                via_update_irq();
            }
        }
        return 0;
    }

    if (kind == KIND_READ) io_mbox[1] = 0xFF;
    return 0;
}
