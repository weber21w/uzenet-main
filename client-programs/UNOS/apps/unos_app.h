/*
 * unos_app.h — Shared UNOS Embedded VM GUI App Header (kind=5)
 *
 * All UNOS desktop VM apps include this header and compile with vmcc.py -> pack_uapp.py.
 * Renders directly onto the ESP8266 288x216 framebuffer via SYS 0x02 (__fb_draw)
 * and uses the unified UNOS host mailbox (status = 0x8B -> T80_IO) for clipboard,
 * U:/ UNOSFS files, SD docs, wallpaper/canvas, sysinfo, and UMX1 network streams.
 */
#ifndef UNOS_APP_H
#define UNOS_APP_H

#include "vmcc.h"

#define UOS_KEY_UP    0x81
#define UOS_KEY_DOWN  0x82
#define UOS_KEY_LEFT  0x83
#define UOS_KEY_RIGHT 0x84
#define UOS_KEY_ENTER 0x0D
#define UOS_KEY_BKSP  0x08
#define UOS_KEY_ESC   0x1B
#define UOS_KEY_DEL   0x7F

#define APP_ST_DIRTY     0x01
#define APP_ST_WANT_TICK 0x02
#define APP_ST_HOST_IO   0x8B /* 0x80|0x03|0x08: T80_IO + continue step */

/* Host mailbox commands (ctl[0]) */
#define MBOX_NET_OPEN   1
#define MBOX_NET_SEND   2
#define MBOX_NET_RECV   3
#define MBOX_NET_CLOSE  4
#define MBOX_FILE_READ  5
#define MBOX_FILE_WRITE 6
#define MBOX_LAUNCH_UZE 7
#define MBOX_CLIP       8   /* ctl[1]: 0=get, 1=set (len in ctl[7], data in buf) */
#define MBOX_SYSINFO    9   /* returns 12B telemetry in buf */
#define MBOX_UMX_SEND   10  /* ctl[1]=sid(2=Chat,3=Web), ctl[2]=op, buf[0..ctl[7]-1] */
#define MBOX_UMX_RECV   11  /* ctl[1]=0(Chat)/1(Web), pops 1 packet into buf, res=len */
#define MBOX_WALL       12  /* ctl[1]: 0=rd,1=wr(foff,rl),2=set_wall,3=save_sd,4=fetch_net */
#define MBOX_CLI_PUSH   13  /* push NUL-terminated line in buf to Cmd scrollback */
#define MBOX_DOC        14  /* ctl[1]: 0=info(name),1=rd(foff,n),2=wr(foff,rl),3=save */
#define MBOX_LAUNCH_UAP 15  /* buf[0..len-1]: embedded UNPK app name to chain-launch */
#define MBOX_SD_LIST    16  /* ctl[1]=0: foff=idx -> 18B FsEntry (aux=cnt); ctl[1]=1: 48B .UZE hdr */
#define MBOX_EEPROM     17  /* ctl[1]=0: rd blk foff(32B); 1: wr blk foff(2..63); 2: scan 24 IDs */
#define MBOX_BL6_PREF   18  /* ctl[1]=0: rd 10B prefs; ctl[1]=1: set key=foff val=buf[0] */

/* Must be FIRST global in every kind=5 app (VM_DATA offset 4)! */
struct UnosAppInput {
    short win_x;           /* +0: window X on screen (or IO return res) */
    short win_y;           /* +2: window Y on screen (or IO return aux) */
    unsigned char key;     /* +4: ASCII or UOS_KEY_* */
    unsigned char pad;     /* +5: joypad bits */
    unsigned char flags;   /* +6: bit0=redraw, bit2=mouse, bit3=tick */
    unsigned char status;  /* +7: out status */
    unsigned char ctl[8];  /* +8: in: [0]=mx,[1]=my,[2]=mbtn(1=L,2=R,4=Drag),[3]=tick | out: IO args */
    unsigned char buf[80]; /* +16: IO payload buffer */
};

struct UnosAppInput input;

/* Display-list batcher (ESP8266 COPROC_FB_OP_*) */
static unsigned char dl[128];
static unsigned short dl_pos;
static short g_wx, g_wy;

static void dl_flush(void) {
    if (dl_pos) {
        __fb_draw(dl, dl_pos);
        dl_pos = 0;
    }
}

static void fb_box(int op, int c, int x, int y, int w, int h) {
    unsigned char *p;
    if (dl_pos > 114) dl_flush();
    p = dl + dl_pos;
    p[0] = (unsigned char)op;
    p[1] = (unsigned char)c;
    *(unsigned short *)(p + 2) = (unsigned short)x;
    *(unsigned short *)(p + 4) = (unsigned short)y;
    *(unsigned short *)(p + 6) = (unsigned short)w;
    *(unsigned short *)(p + 8) = (unsigned short)h;
    dl_pos = (unsigned short)(dl_pos + 10);
}

#define fb_clip(x,y,w,h)   fb_box(0x0D, 0, (x), (y), (w), (h))
#define fb_rect(x,y,w,h,c) fb_box(0x02, (c), (x), (y), (w), (h))

static void dw_rect(int rx, int ry, int w, int h, int c) {
    fb_rect(g_wx + rx, g_wy + ry, w, h, c);
}

static void dw_line(int x0, int y0, int x1, int y1, int c) {
    fb_box(0x03, c, g_wx + x0, g_wy + y0, g_wx + x1, g_wy + y1);
}

static void dw_circle(int cx, int cy, int r, int c, int outline) {
    unsigned char *p;
    if (dl_pos > 116) dl_flush();
    p = dl + dl_pos;
    p[0] = 0x09; p[1] = (unsigned char)c; p[2] = (unsigned char)(outline ? 1 : 0); p[3] = (unsigned char)r;
    *(unsigned short *)(p + 4) = (unsigned short)(g_wx + cx);
    *(unsigned short *)(p + 6) = (unsigned short)(g_wy + cy);
    dl_pos = (unsigned short)(dl_pos + 8);
}

static void dw_bevel(int rx, int ry, int w, int h, int fill, int raised) {
    int tl = raised ? 1 : 0;
    int br = raised ? 0 : 1;
    dw_rect(rx, ry, w, h, fill);
    dw_rect(rx, ry, w, 1, tl);
    dw_rect(rx, ry, 1, h, tl);
    dw_rect(rx, ry + h - 1, w, 1, br);
    dw_rect(rx + w - 1, ry, 1, h, br);
}

static void dw_text(int rx, int ry, const char *s, int fg) {
    int n = 0, i;
    unsigned char *p;
    while (s[n] && n < 28) n++;
    if (!n) return;
    if (dl_pos + 15 + n > 126) dl_flush();
    p = dl + dl_pos;
    p[0] = 0x0F; p[1] = 0; p[2] = (unsigned char)fg; p[3] = 0;
    p[4] = 5; p[5] = 7; p[6] = 6; p[7] = 32; p[8] = 5; p[9] = 2;
    *(unsigned short *)(p + 10) = (unsigned short)(g_wx + rx);
    *(unsigned short *)(p + 12) = (unsigned short)(g_wy + ry);
    p[14] = (unsigned char)n;
    p += 15;
    for (i = 0; i < n; i++) p[i] = (unsigned char)s[i];
    dl_pos = (unsigned short)(dl_pos + 15 + n);
}

static void dw_btn(int rx, int ry, int w, int h, const char *s, int act) {
    dw_bevel(rx, ry, w, h, act ? 3 : 2, !act);
    dw_text(rx + 3, ry + 3, s, act ? 1 : 0);
}

static void dw_begin(void) {
    g_wx = input.win_x;
    g_wy = input.win_y;
    dl_pos = 0;
    fb_clip(g_wx + 4, g_wy + 16, 178, 108);
    dw_rect(4, 16, 178, 108, 1);
}

static short g_io_aux;

static int host_io(int cmd, int arg1, int foff, int len) {
    short sx = input.win_x, sy = input.win_y;
    int r;
    input.ctl[0] = (unsigned char)cmd;
    input.ctl[1] = (unsigned char)arg1;
    input.ctl[2] = (unsigned char)(foff & 255);
    input.ctl[3] = (unsigned char)((foff >> 8) & 255);
    input.ctl[7] = (unsigned char)len;
    input.status = APP_ST_HOST_IO;
    __yield();
    r = (int)input.win_x;
    g_io_aux = input.win_y;
    input.win_x = sx;
    input.win_y = sy;
    return r;
}

static void fmt_int(char *dst, int v) {
    char tmp[12];
    int n = 0, p = 0;
    if (v < 0) { dst[p++] = '-'; v = -v; }
    if (v == 0) { dst[p++] = '0'; dst[p] = 0; return; }
    while (v > 0 && n < 11) { tmp[n++] = (char)('0' + (v % 10)); v = v / 10; }
    while (n > 0) dst[p++] = tmp[--n];
    dst[p] = 0;
}

#endif
