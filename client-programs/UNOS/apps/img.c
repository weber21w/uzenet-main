/* UNOS Embedded Image Viewer (IMG.UAP, kind=5, compiled w/ vmcc)
 * Renders 96x56 2bpp SLOT_IMAGE (slot 4) directly via ESP8266 SPRITE op!
 * Supports Saturn, Horizon, Net fetch, Save to SD, and Set Desktop Wallpaper. */
#include "unos_app.h"

static unsigned char preset, wall_on;
static char caption[18];

static void set_cap(const char *s) {
    int i = 0;
    while (s[i] && i < 17) { caption[i] = s[i]; i++; }
    caption[i] = 0;
}

static void gen_preset(int idx) {
    int y, x;
    preset = (unsigned char)idx;
    set_cap(idx == 0 ? "Saturn" : "Horizon");
    for (y = 0; y < 56; y++) {
        int dy = y - 26; if (dy < 0) dy = -dy;
        int i;
        for (i = 0; i < 24; i++) input.buf[i] = 0;
        for (x = 0; x < 96; x++) {
            int dx = x - 48, c, bx;
            if (dx < 0) dx = -dx;
            if (idx == 0) {
                c = (dx + dy <= 20) ? (2 + ((x + y) & 1)) : (((x ^ y) & 31) == 5 ? 1 : 0);
            } else {
                c = (y < 28) ? (y >> 3) : (((y & 3) == 0 || ((x + y) & 7) == 0) ? 3 : 0);
            }
            bx = x >> 2;
            input.buf[bx] = (unsigned char)((input.buf[bx] << 2) | (c & 3));
        }
        host_io(MBOX_WALL, 1, y * 24, 24);
    }
    host_io(MBOX_WALL, 5, 0, 0); /* Flush IMG_SPI_ADDR -> ESP SLOT_IMAGE */
}

static void fb_sprite96(int rx, int ry) {
    unsigned char *p;
    if (dl_pos > 110) dl_flush();
    p = dl + dl_pos;
    p[0] = 0x05; /* COPROC_FB_OP_SPRITE (16 B) */
    p[1] = 4;    /* SLOT_IMAGE */
    p[2] = 0;    /* flags */
    p[3] = 0;    /* reserved */
    *(short *)(p + 4) = (short)(g_wx + rx);
    *(short *)(p + 6) = (short)(g_wy + ry);
    *(unsigned short *)(p + 8) = 96;
    *(unsigned short *)(p + 10) = 56;
    *(unsigned short *)(p + 12) = 0;
    *(unsigned short *)(p + 14) = 96;
    dl_pos = (unsigned short)(dl_pos + 16);
}

static void render(void) {
    dw_begin();
    dw_text(10, 18, caption, 0);
    dw_bevel(44, 28, 98, 58, 0, 0);
    fb_sprite96(45, 29);
    dw_btn(8,   92, 32, 14, "Sat", preset == 0);
    dw_btn(42,  92, 32, 14, "Sun", preset == 1);
    dw_btn(76,  92, 32, 14, "Net", 0);
    dw_btn(110, 92, 32, 14, "Sav", 0);
    dw_btn(144, 92, 32, 14, "Wal", wall_on);
    dl_flush();
}

int main(void) {
    wall_on = 0;
    gen_preset(0);
    for (;;) {
        unsigned char fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 1) && my >= 92 && my < 106) {
            if (mx >= 8 && mx < 40) gen_preset(0);
            else if (mx >= 42 && mx < 74) gen_preset(1);
            else if (mx >= 76 && mx < 108) { set_cap("Net Img..."); host_io(MBOX_WALL, 4, 0, 0); }
            else if (mx >= 110 && mx < 142) { host_io(MBOX_WALL, 3, 0, 0); set_cap("Saved SD!"); }
            else if (mx >= 144 && mx < 176) { wall_on ^= 1; host_io(MBOX_WALL, 2, wall_on, 0); }
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
