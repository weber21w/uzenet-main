/* UNOS ATmega644 EEPROM Save Manager & UzeNet Cloud Backup (SAVES.UAP, kind=5)
 * Scans all 62 Uzebox EEPROM save blocks (2..63) via MBOX_EEPROM, backs up /
 * restores to U:/S<XXXX>.SAV locally AND syncs to H:/SAVES/ over UMX1 Stream 3! */
#include "unos_app.h"

#define MAX_SL 62
static unsigned char sl_blk[MAX_SL];
static unsigned short sl_id[MAX_SL];
static int sl_cnt, sl_sel, sl_scr, del_arm;
static char msg[28];
static unsigned char cl_buf[32];
static int cl_have;

static char hx(int v) {
    v = v & 15;
    return (char)(v < 10 ? ('0' + v) : ('A' + v - 10));
}

static void fmt_id(char *d, unsigned short id) {
    d[0] = hx(id >> 12); d[1] = hx(id >> 8);
    d[2] = hx(id >> 4);  d[3] = hx(id);
    d[4] = 0;
}

static void set_msg(const char *s) {
    int i = 0;
    while (s[i] && i < 27) { msg[i] = s[i]; i++; }
    msg[i] = 0;
}

static void scan_eeprom(void) {
    int b, i;
    sl_cnt = 0; sl_sel = 0; sl_scr = 0; del_arm = 0;
    for (b = 2; b < 64; b += 24) {
        int n = host_io(MBOX_EEPROM, 2, b, 0);
        int cnt = n >> 1;
        for (i = 0; i < cnt && sl_cnt < MAX_SL; i++) {
            unsigned short id = (unsigned short)input.buf[i * 2] | ((unsigned short)input.buf[i * 2 + 1] << 8);
            if (id != 0xFFFF && id != 0x0000) {
                sl_blk[sl_cnt] = (unsigned char)(b + i);
                sl_id[sl_cnt] = id;
                sl_cnt++;
            }
        }
    }
    set_msg("62 EEPROM slots scanned");
}

static void make_sav_name(char *fn, unsigned short id) {
    fn[0] = 'S'; fmt_id(fn + 1, id);
    fn[5] = '.'; fn[6] = 'S'; fn[7] = 'A'; fn[8] = 'V'; fn[9] = 0;
}

static void backup_u(void) {
    char fn[12];
    int i;
    if (sl_sel < 0 || sl_sel >= sl_cnt) return;
    if (host_io(MBOX_EEPROM, 0, (int)sl_blk[sl_sel], 0) < 32) { set_msg("EEPROM read fail"); return; }
    host_io(MBOX_FILE_WRITE, 32, 0, 32);
    make_sav_name(fn, sl_id[sl_sel]);
    for (i = 0; fn[i]; i++) input.buf[i] = (unsigned char)fn[i];
    input.buf[i] = 0;
    if (host_io(MBOX_FILE_WRITE, 0, 32, i)) {
        msg[0] = 'U'; msg[1] = ':'; msg[2] = '/';
        for (i = 0; fn[i]; i++) msg[3 + i] = fn[i];
        msg[3 + i] = ' '; msg[4 + i] = 'O'; msg[5 + i] = 'K'; msg[6 + i] = 0;
    } else set_msg("U:/ write fail");
}

static void restore_u(void) {
    char fn[12];
    int i;
    if (sl_sel < 0 || sl_sel >= sl_cnt) return;
    make_sav_name(fn, sl_id[sl_sel]);
    for (i = 0; fn[i]; i++) input.buf[i] = (unsigned char)fn[i];
    input.buf[i] = 0;
    if (host_io(MBOX_FILE_READ, 0, 0, i) < 32) { set_msg("No U:/ backup found"); return; }
    host_io(MBOX_FILE_READ, 32, 0, 0);
    if (host_io(MBOX_EEPROM, 1, (int)sl_blk[sl_sel], 32) == 32) set_msg("Restored from U:/");
    else set_msg("EEPROM write fail");
}

static void cloud_up(void) {
    unsigned char blk[32];
    char idh[5];
    int i;
    if (sl_sel < 0 || sl_sel >= sl_cnt) return;
    if (host_io(MBOX_EEPROM, 0, (int)sl_blk[sl_sel], 0) < 32) return;
    for (i = 0; i < 32; i++) blk[i] = input.buf[i];
    fmt_id(idh, sl_id[sl_sel]);
    input.buf[0] = '0';
    for (i = 0; i < 4; i++) input.buf[1 + i] = (unsigned char)idh[i];
    for (i = 0; i < 16; i++) input.buf[5 + i] = blk[i];
    host_io(MBOX_UMX_SEND, 3, 'S', 21);
    input.buf[0] = '1';
    for (i = 0; i < 4; i++) input.buf[1 + i] = (unsigned char)idh[i];
    for (i = 0; i < 16; i++) input.buf[5 + i] = blk[16 + i];
    host_io(MBOX_UMX_SEND, 3, 'S', 21);
    set_msg("Uploading to H:/SAVES...");
}

static void cloud_dn(void) {
    char idh[5];
    int i;
    if (sl_sel < 0 || sl_sel >= sl_cnt) return;
    fmt_id(idh, sl_id[sl_sel]);
    cl_have = 0;
    input.buf[0] = 'G';
    for (i = 0; i < 4; i++) input.buf[1 + i] = (unsigned char)idh[i];
    host_io(MBOX_UMX_SEND, 3, 'S', 5);
    set_msg("Fetching H:/SAVES...");
}

static void delete_slot(void) {
    int i;
    if (sl_sel < 0 || sl_sel >= sl_cnt) return;
    if (!del_arm) { del_arm = 1; set_msg("Click Del again to wipe"); return; }
    for (i = 0; i < 32; i++) input.buf[i] = 0xFF;
    host_io(MBOX_EEPROM, 1, (int)sl_blk[sl_sel], 32);
    scan_eeprom();
    set_msg("EEPROM slot freed!");
}

static void pump_rx(void) {
    int t, i;
    for (t = 0; t < 6; t++) {
        int n = host_io(MBOX_UMX_RECV, 1, 0, 48);
        if (n <= 0) break;
        if (input.buf[0] == 'L' && n > 1) {
            if (n >= 18 && (input.buf[1] == '0' || input.buf[1] == '1')) {
                int off = (input.buf[1] == '1') ? 16 : 0;
                for (i = 0; i < 16; i++) cl_buf[off + i] = input.buf[2 + i];
                cl_have |= (input.buf[1] == '1') ? 2 : 1;
                if (cl_have == 3 && sl_sel >= 0 && sl_sel < sl_cnt) {
                    for (i = 0; i < 32; i++) input.buf[i] = cl_buf[i];
                    host_io(MBOX_EEPROM, 1, (int)sl_blk[sl_sel], 32);
                    cl_have = 0;
                    set_msg("Cloud save restored!");
                }
            } else {
                int ln = n - 1; if (ln > 27) ln = 27;
                for (i = 0; i < ln; i++) msg[i] = (char)input.buf[1 + i];
                msg[ln] = 0;
            }
        }
    }
}

static void render(void) {
    int row;
    char ln[28], n1[8];
    if (sl_sel >= sl_cnt && sl_cnt > 0) sl_sel = sl_cnt - 1;
    if (sl_scr > sl_sel) sl_scr = sl_sel;
    if (sl_sel >= sl_scr + 5) sl_scr = sl_sel - 4;

    dw_begin();
    dw_btn(6,   18, 34, 12, "Bk U:", 0);
    dw_btn(42,  18, 34, 12, "Rs U:", 0);
    dw_btn(78,  18, 34, 12, "Cld^", 0);
    dw_btn(114, 18, 34, 12, "Cldv", 0);
    dw_btn(150, 18, 30, 12, del_arm ? "OK?" : "Del", del_arm);

    dw_bevel(6, 32, 174, 56, 1, 0);
    if (sl_cnt == 0) {
        dw_text(12, 54, "No EEPROM game saves", 0);
    } else {
        for (row = 0; row < 5; row++) {
            int idx = sl_scr + row;
            int ry = 34 + row * 10;
            int fg = (idx == sl_sel) ? 1 : 0;
            if (idx >= sl_cnt) break;
            if (idx == sl_sel) dw_rect(8, ry, 170, 10, 3);
            ln[0] = '#';
            ln[1] = (char)('0' + (sl_blk[idx] / 10));
            ln[2] = (char)('0' + (sl_blk[idx] % 10));
            ln[3] = ' '; ln[4] = 'I'; ln[5] = 'D'; ln[6] = ':';
            fmt_id(ln + 7, sl_id[idx]);
            dw_text(10, ry + 1, ln, fg);
        }
    }

    /* Usage meter + status */
    dw_rect(6, 91, 174, 6, 2);
    dw_rect(6, 91, (sl_cnt * 174) / 62, 6, 3);
    ln[0] = 'U'; ln[1] = 's'; ln[2] = 'e'; ln[3] = 'd'; ln[4] = ':';
    fmt_int(n1, sl_cnt);
    {
        int p = 5, i = 0;
        while (n1[i]) ln[p++] = n1[i++];
        ln[p++] = '/'; ln[p++] = '6'; ln[p++] = '2'; ln[p] = 0;
    }
    dw_text(8, 100, ln, 0);
    dw_text(8, 111, msg, 3);
    dl_flush();
}

int main(void) {
    scan_eeprom();
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        pump_rx();
        if ((fl & 4) && (mb & 1)) {
            if (my >= 18 && my < 30) {
                if (mx < 41) { del_arm = 0; backup_u(); }
                else if (mx < 77) { del_arm = 0; restore_u(); }
                else if (mx < 113) { del_arm = 0; cloud_up(); }
                else if (mx < 149) { del_arm = 0; cloud_dn(); }
                else delete_slot();
            } else if (my >= 34 && my < 84) {
                int r = (my - 34) / 10;
                if (sl_scr + r < sl_cnt) { sl_sel = sl_scr + r; del_arm = 0; }
            }
        } else if (k) {
            if (k == UOS_KEY_UP && sl_sel > 0) { sl_sel--; del_arm = 0; }
            else if (k == UOS_KEY_DOWN && sl_sel + 1 < sl_cnt) { sl_sel++; del_arm = 0; }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
