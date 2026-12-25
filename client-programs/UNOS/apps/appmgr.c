/*
 * UNOS apt-style .UAP Package Manager (APPMGR.UAP, kind=5, compiled w/ vmcc)
 * Connects to "pkgstore" server backend (PkgStoreSession) to browse third-party
 * & community .UAP apps, install them directly into U:/ UNOSFS, pin them onto
 * the Desktop (MBOX_BL6_PREF case 23), launch them live, or uninstall them!
 */
#include "unos_app.h"

#define MAX_P 10
static char p_nm[MAX_P * 13];
static unsigned short p_sz[MAX_P];
static unsigned char p_inst[MAX_P];
static unsigned char rx[192];
static char st[25];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, pcnt, sel, scr, dl_on, dl_idx;
static unsigned short dl_off, dl_tot;

static char *nm(int i) { return p_nm + i * 13; }
static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 24) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[8]; fmt_int(nb, v); scat(d, nb); }
static int u16(const unsigned char *p) { return (int)p[0] | ((int)p[1] << 8); }

static void notify(const char *msg) {
    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
    host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, msg, 19));
}

static void ps_send(const char *s) {
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "pkgstore", 9)); nopen = 1; }
    rxs = 1; rxl = 0; inf = 1;
    host_io(MBOX_NET_SEND, 0, 0, scpy((char *)input.buf, s, 44));
}

static void scan_inst(void) {
    int i, j;
    for (j = 0; j < pcnt; j++) p_inst[j] = 0;
    for (i = 0; i < 48; i++) {
        host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0);
        if (!input.buf[0] || !input.buf[13]) continue;
        for (j = 0; j < pcnt; j++) {
            int k = 0, eq = 1;
            const char *a = nm(j), *b = (const char *)input.buf;
            for (; k < 12; k++) {
                char ca = a[k], cb = b[k];
                if (ca >= 'a' && ca <= 'z') ca -= 32;
                if (cb >= 'a' && cb <= 'z') cb -= 32;
                if (ca != cb) { eq = 0; break; }
                if (!ca) break;
            }
            if (eq) p_inst[j] = 1;
        }
    }
}

static void req_chunk(void) {
    char cmd[28];
    cmd[0] = 'G'; cmd[1] = ' '; cmd[2] = 0;
    scati(cmd, dl_off); scat(cmd, " "); scat(cmd, nm(dl_idx)); scat(cmd, "\n");
    ps_send(cmd);
}

static void poll_net(void) {
    int t, i;
    if (!inf) return;
    for (t = 0; t < 14; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0); if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rxs == 1) rxs = (b == 0xFE) ? 2 : 1;
            else if (rxs == 2) rxs = (b == 0xCA) ? 3 : 1;
            else if (rxs == 3) { rlo = b; rxs = 4; }
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 190) rxw = 190; rxl = 0; rxs = 5; }
            else if (rxs == 5) {
                rx[rxl++] = b;
                if (rxl >= rxw) {
                    rxs = 0; inf = 0;
                    if (rx[0] == 1 && rxl >= 2) {
                        int k; pcnt = rx[1]; if (pcnt > MAX_P) pcnt = MAX_P;
                        sel = 0; scr = 0;
                        for (k = 0; k < pcnt && 2 + k * 15 + 15 <= rxl; k++) {
                            int o = 2 + k * 15;
                            scpy(nm(k), (const char *)(rx + o), 12);
                            p_sz[k] = (unsigned short)u16(rx + o + 13);
                        }
                        scan_inst();
                        scpy(st, "Select .UAP to Install", 24);
                    } else if (rx[0] == 2 && rxl >= 4 && dl_on) {
                        int cl = (int)rx[1], k;
                        dl_tot = (unsigned short)u16(rx + 2);
                        if (cl > 0) {
                            /* Write 48B subchunks to U:/ staging buffer */
                            int o2 = 0;
                            while (o2 < cl) {
                                int c2 = (cl - o2 > 48) ? 48 : (cl - o2);
                                for (k = 0; k < c2; k++) input.buf[k] = rx[4 + o2 + k];
                                host_io(MBOX_FILE_WRITE, c2, dl_off + o2, c2);
                                o2 += c2;
                            }
                            dl_off = (unsigned short)(dl_off + cl);
                        }
                        if (cl == 0 || dl_off >= dl_tot || dl_off >= 4096) {
                            dl_on = 0;
                            host_io(MBOX_FILE_WRITE, 0, dl_off, scpy((char *)input.buf, nm(dl_idx), 12));
                            scan_inst();
                            st[0] = 0; scat(st, "Installed "); scat(st, nm(dl_idx));
                            notify(st);
                        } else {
                            st[0] = 0; scat(st, "DL "); scati(st, dl_off); scat(st, "/"); scati(st, dl_tot);
                            req_chunk();
                        }
                    }
                    return;
                }
            }
        }
    }
}

static void pin_sel(void) {
    char stem[10]; int k = 0;
    const char *s = nm(sel);
    if (!pcnt) return;
    while (s[k] && s[k] != '.' && k < 8) { stem[k] = s[k]; k++; }
    stem[k] = 0;
    input.buf[0] = 5; /* Desktop pin slot 6 (0-based 5) */
    scpy((char *)(input.buf + 1), stem, 9);
    host_io(MBOX_BL6_PREF, 1, 23, 10);
    st[0] = 0; scat(st, "Pinned "); scat(st, stem); scat(st, " -> Desk");
    notify(st);
}

void main(void) {
    scpy(st, "Fetching UAP Repo...", 24);
    ps_send("L\n");

    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], r;
        char szb[10];

        poll_net();

        if (k && !dl_on) {
            if (k == UOS_KEY_UP && sel) sel--;
            else if (k == UOS_KEY_DOWN && sel + 1 < pcnt) sel++;
            else if (k == 13 && pcnt) { dl_on = 1; dl_idx = sel; dl_off = 0; req_chunk(); }
        }
        if ((input.flags & 4) && (input.ctl[2] & 1) && !dl_on) {
            if (my >= 17 && my < 29) {
                if (mx < 46 && pcnt) { dl_on = 1; dl_idx = sel; dl_off = 0; req_chunk(); }
                else if (mx < 82 && pcnt) {
                    char stem[10]; int j = 0; const char *s = nm(sel);
                    while (s[j] && s[j] != '.' && j < 8) { stem[j] = s[j]; j++; }
                    stem[j] = 0;
                    host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, stem, 9));
                } else if (mx < 116 && pcnt) pin_sel();
                else if (mx < 148 && pcnt) {
                    host_io(MBOX_SD_LIST, 6, 0, scpy((char *)input.buf, nm(sel), 12));
                    scan_inst(); scpy(st, "Removed from U:/", 24);
                } else ps_send("L\n");
            } else if (my >= 33 && my < 96) {
                int vi = scr + (my - 35) / 10;
                if (vi >= 0 && vi < pcnt) sel = (unsigned char)vi;
            }
        }

        if (scr > sel) scr = sel;
        if (sel >= scr + 6) scr = (unsigned char)(sel - 5);
        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        dw_btn(6,   17, 38, 12, "Inst", 1);
        dw_btn(46,  17, 34, 12, "Run",  0);
        dw_btn(82,  17, 32, 12, "Pin",  0);
        dw_btn(116, 17, 30, 12, "Del",  0);
        dw_btn(148, 17, 32, 12, "Ref",  0);

        dw_bevel(6, 33, 174, 65, 1, 0);
        for (r = 0; r < 6 && scr + r < pcnt; r++) {
            int vi = scr + r, ry = 35 + r * 10, is_s = (vi == sel);
            if (is_s) dw_rect(8, ry - 1, 170, 10, 3);
            dw_text(10, ry, p_inst[vi] ? "*" : " ", is_s ? 1 : 3);
            dw_text(18, ry, nm(vi), is_s ? 1 : 0);
            fmt_int(szb, (int)p_sz[vi]); dw_text(122, ry, szb, is_s ? 1 : 0);
        }
        dw_text(8, 102, st, 3);
        dw_text(8, 112, "apt-style U:/ .UAP Repo", 0);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
