/*
 * UNOS 80-Column Split-Screen App Demo (kind=4, compiled with vmcc!)
 *
 * Demonstrates how any C .UAP program can trigger & drive UNOS's 80-column
 * high-resolution code-tile window, change RGB332 colors, and dynamically
 * toggle between Full 80x23 and Hybrid Bitmapped-GUI + 80-Col Split-Screen!
 */
#include "vmcc.h"

#define T80_ACTIVE  0x80
#define T80_OPEN    0x01
#define T80_CLOSE   0x02
#define T80_CLEAR   0x04
#define T80_MORE    0x08
#define T80_WRITE   0x10

/* UNOS 80-Col VM Mailbox (must stay first global -> VM_DATA offset 4) */
struct UnosTerm80 {
    short win_x;
    short win_y;
    unsigned char key;
    unsigned char pad;       /* bit4 (16) = primary click, bit5 (32) = secondary click */
    unsigned char flags;     /* bit0 = redraw_only, bit1 = term80_active */
    unsigned char status;    /* out: T80_ACTIVE | op | flags */
    unsigned char y0;        /* top scanline (16..192, mult of 8) */
    unsigned char y1;        /* bottom scanline (24..200, mult of 8) */
    unsigned char bg;        /* RGB332 bg (0xFF w/ fg=0xFF => theme default) */
    unsigned char fg;        /* RGB332 fg */
    unsigned char cur_row;   /* 0..22, or 0xFF hidden */
    unsigned char cur_col;   /* 0..79, or 0xFF hidden */
    unsigned char row_idx;   /* target row for T80_WRITE */
    unsigned char text_len;  /* 0..80 */
    char text[80];
};

struct UnosTerm80 input;

/* 4 RGB332 color presets: White/Blk, Green CRT, Amber CRT, DOS Blue */
static const unsigned char pal_bg[4] = { 0x00, 0x00, 0x00, 0x80 };
static const unsigned char pal_fg[4] = { 0xFF, 0x38, 0x37, 0xFF };

static unsigned char pal_idx;
static unsigned char split_mode; /* 0 = full 16..200 (23 rows), 1 = hybrid 104..200 (12 rows) */
static unsigned char edit_len;
static char edit_buf[64];

static void emit_cur(int r, int len, int extra_flags) {
    input.row_idx = (unsigned char)r;
    input.text_len = (unsigned char)len;
    input.status = (unsigned char)(T80_ACTIVE | T80_WRITE | extra_flags);
    __yield();
}

static void emit_bar(int r, char ch, int extra_flags) {
    int i = 0;
    while (i < 80) {
        input.text[i] = ch;
        i = i + 1;
    }
    emit_cur(r, 80, extra_flags);
}

static void emit_ruler(int r, int digits_mode, int extra_flags) {
    int i = 0;
    while (i < 80) {
        int m = (i + 1) % 10;
        if (digits_mode) {
            input.text[i] = (char)('0' + m);
        } else if (m == 0) {
            input.text[i] = (char)('0' + ((i + 1) / 10));
        } else if (m == 5) {
            input.text[i] = '+';
        } else {
            input.text[i] = '.';
        }
        i = i + 1;
    }
    emit_cur(r, 80, extra_flags);
}

static void emit_row(int r, const char *s, int extra_flags) {
    int i = 0;
    while (s[i] && i < 80) {
        input.text[i] = s[i];
        i = i + 1;
    }
    emit_cur(r, i, extra_flags);
}

static void emit_edit_row(int r) {
    const char *pfx = "Note> ";
    int i = 0;
    int j = 0;
    while (pfx[i]) {
        input.text[i] = pfx[i];
        i = i + 1;
    }
    while (j < (int)edit_len && i < 79) {
        input.text[i] = edit_buf[j];
        i = i + 1;
        j = j + 1;
    }
    input.cur_row = (unsigned char)r;
    input.cur_col = (unsigned char)i;
    emit_cur(r, i, 0);
}

static void draw_screen(void) {
    int open_f = T80_OPEN | T80_CLEAR | T80_MORE;
    input.y0 = split_mode ? 104 : 16;
    input.y1 = 200;
    input.bg = pal_bg[pal_idx];
    input.fg = pal_fg[pal_idx];
    input.cur_row = 0xFF;
    input.cur_col = 0xFF;

    if (!split_mode) {
        emit_bar(0, '=', open_f);
        emit_row(1, "  UNOS .UAP 80-Col Split-Screen App (C + vmcc on ESP8266 Coprocessor)", T80_MORE);
        emit_bar(2, '=', T80_MORE);
        emit_ruler(3, 0, T80_MORE);
        emit_ruler(4, 1, T80_MORE);
        emit_row(6, "  Any .UAP (kind=3 GUI or kind=4 80-Col) can open an 80-col band [y0..y1].", T80_MORE);
        emit_row(8, "  * 18 clk/col (80*18=1440 clks, flush w/ 288x5 bitmapped GUI titlebar)", T80_MORE);
        emit_row(9, "  * Custom RGB332 FG/BG colors + moving hardware CRT block cursor", T80_MORE);
        emit_row(10, "  * Dynamic Hybrid Split: mix 2bpp GUI windows above + 80-col below!", T80_MORE);
        emit_row(12, "  Keys: [Type] Edit | [Tab/R-Click] Colors | [!] Split | [ESC] Exit", T80_MORE);
        emit_bar(14, '-', T80_MORE);
        emit_edit_row(16);
    } else {
        emit_bar(0, '=', open_f);
        emit_row(1, "  HYBRID SPLIT-SCREEN: 2bpp GUI (0..103) + 80-Col .UAP (104..199)", T80_MORE);
        emit_ruler(2, 1, T80_MORE);
        emit_row(4, "  Top = live 288x104 GUI desktop | Bottom = 80x12 VM app pane!", T80_MORE);
        emit_row(5, "  [!] Full 80x23 | [Tab/R-Click] Colors | [ESC] Exit", T80_MORE);
        emit_bar(7, '-', T80_MORE);
        emit_edit_row(9);
    }
}

int main(void) {
    pal_idx = 1;    /* Classic Green Phosphor CRT! */
    split_mode = 0;
    edit_len = 0;
    {
        const char *init = "Hello from a C .UAP running in 80 columns!";
        while (init[edit_len]) {
            edit_buf[edit_len] = init[edit_len];
            edit_len = (unsigned char)(edit_len + 1);
        }
    }

    draw_screen();

    for (;;) {
        unsigned char k = input.key;
        unsigned char p = input.pad;
        if (k == '!' || ((p & 16) && input.win_y < (short)(input.y0 + 16))) {
            split_mode = (unsigned char)(split_mode ^ 1);
            draw_screen();
        } else if (k == 9 || (p & 32)) {
            pal_idx = (unsigned char)((pal_idx + 1) & 3);
            draw_screen();
        } else if (k == 8 || k == 127) {
            if (edit_len > 0) edit_len = (unsigned char)(edit_len - 1);
            emit_edit_row(split_mode ? 9 : 16);
        } else if (k == 13 || k == 10) {
            edit_len = 0;
            emit_edit_row(split_mode ? 9 : 16);
        } else if (k >= 32 && k <= 126) {
            if (edit_len < 60) {
                edit_buf[edit_len] = (char)k;
                edit_len = (unsigned char)(edit_len + 1);
            }
            emit_edit_row(split_mode ? 9 : 16);
        } else {
            input.status = 0;
            __yield();
        }
    }
    return 0;
}
