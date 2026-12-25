/*
 * UNOS FujiNet FujiBarrage Artillery Client (BARRAGE.UAP, kind=5)
 * Live multiplayer TCP COBS/Fletcher-16 via fujinet.online:9913 ("fujinet:barrage")
 * PLUS full offline Local AI Scorched-Earth artillery battle!
 */
#include "fujinet_app.h"

static unsigned char scr, loc, pdiv, sent_r, my_ang, my_pwr;
static unsigned char l_terr[80], l_tx[2], l_ty[2], l_hp[2], l_exp_t, l_ex, l_ey;
static signed char l_wind;
static short sx, sy, svx, svy;
static unsigned char s_act, s_turn;
static char msg[26];

/* 16-entry cos/sin LUT (0..180 deg in 12-deg steps, scaled x16) */
static const signed char ctab[16] = { 16, 16, 15, 13, 11, 8, 5, 2, -2, -5, -8, -11, -13, -15, -16, -16 };
static const signed char stab[16] = {  0,  3,  6,  9, 12, 14, 15, 16, 16, 15, 14, 12,  9,  6,  3,  0 };

static void send_cmd(const char *s) {
    char f[40];
    f[0] = 0; scat(f, s); scat(f, "\n");
    fn_send(f);
}

static void init_local(void) {
    int i, h = 44;
    loc = 1; scr = 2; my_ang = 55; my_pwr = 70;
    l_wind = (signed char)((rng() % 13) - 6);
    l_hp[0] = 100; l_hp[1] = 100; s_act = 0; l_exp_t = 0; s_turn = 0;
    for (i = 0; i < 80; i++) {
        h += ((i < 25 || (i >= 40 && i < 60)) ? -1 : 1) * (rng() & 1);
        if (h < 22) h = 22;
        if (h > 62) h = 62;
        l_terr[i] = (unsigned char)h;
    }
    l_tx[0] = 22; l_ty[0] = (unsigned char)(l_terr[11] - 2);
    l_tx[1] = 136; l_ty[1] = (unsigned char)(l_terr[68] - 2);
    scpy(msg, "Aim & FIRE!", 25);
}

static void loc_fire(int who, int ang, int pwr) {
    int idx = (ang * 15) / 180;
    if (idx < 0) idx = 0;
    if (idx > 15) idx = 15;
    sx = (short)((int)l_tx[who] << 4);
    sy = (short)(((int)l_ty[who] - 4) << 4);
    svx = (short)((ctab[idx] * pwr) / 28);
    svy = (short)(-(stab[idx] * pwr) / 28);
    s_act = 1; s_turn = (unsigned char)who;
}

static void step_shell(void) {
    int px, py, i;
    if (!s_act) return;
    sx = (short)(sx + svx);
    sy = (short)(sy + svy);
    svx = (short)(svx + (l_wind / 4));
    svy = (short)(svy + 2);
    px = sx >> 4; py = sy >> 4;
    if (px < 0 || px >= 160 || py >= 72) {
        s_act = 0;
        if (s_turn == 0 && l_hp[1] > 0) loc_fire(1, 125 + (rng() % 20) - 10, 62 + (rng() % 24));
        return;
    }
    if (py >= 0 && py >= (int)l_terr[px >> 1]) {
        s_act = 0; l_ex = (unsigned char)px; l_ey = (unsigned char)py; l_exp_t = 8;
        for (i = -3; i <= 3; i++) {
            int c = (px >> 1) + i;
            if (c >= 0 && c < 80) {
                int nh = (int)l_terr[c] + 4;
                l_terr[c] = (unsigned char)(nh > 70 ? 70 : nh);
            }
        }
        for (i = 0; i < 2; i++) {
            int dx = px - (int)l_tx[i], dy = py - (int)l_ty[i];
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            if (dx + dy < 22) {
                int dmg = 38 - (dx + dy);
                l_hp[i] = (unsigned char)((int)l_hp[i] > dmg ? (int)l_hp[i] - dmg : 0);
            }
            l_ty[i] = (unsigned char)(l_terr[l_tx[i] >> 1] - 2);
        }
        if (s_turn == 0 && l_hp[0] && l_hp[1]) loc_fire(1, 120 + (rng() % 18), 64 + (rng() % 20));
    }
}

static void draw_tank(int x, int y, int ang, int mine) {
    int idx = (ang * 15) / 180;
    int bx = 12 + x, by = 29 + y;
    if (idx < 0) idx = 0;
    if (idx > 15) idx = 15;
    dw_rect(bx - 3, by - 3, 7, 4, mine ? 3 : 0);
    dw_rect(bx - 2, by - 4, 5, 1, mine ? 3 : 0);
    dw_line(bx, by - 3, bx + (ctab[idx] >> 2), by - 3 - (stab[idx] >> 2), mine ? 3 : 0);
}

static void render(void) {
    int i;
    char ln[26], num[8];
    dw_begin();
    if (scr == 0) {
        dw_rect(6, 17, 174, 13, 3);
        dw_text(9, 20, "FujiBarrage", 1);
        dw_btn(112, 17, 32, 12, "Refr", 0);
        dw_btn(148, 17, 31, 12, "AI", 0);
        dw_text(8, 33, msg, 0);
        if (rx_len >= 2 && rx[0] == 1) {
            int cnt = (int)rx[1];
            if (cnt > 6) cnt = 6;
            for (i = 0; i < cnt; i++) {
                int o = 2 + i * 26, y = 43 + i * 13;
                dw_bevel(6, y, 174, 12, 2, 1);
                scpy(ln, (const char *)(rx + o + 8), 13);
                dw_text(10, y + 3, ln, 0);
                ln[0] = 0; fmt_int(num, (int)rx[o + 22]); scat(ln, num);
                scat(ln, "/"); fmt_int(num, (int)rx[o + 23]); scat(ln, num);
                dw_text(146, y + 3, ln, 0);
            }
        }
    } else if (scr == 1) {
        int ph = (rx_len >= 10) ? (int)rx[1] : 0;
        int tc = (rx_len >= 10) ? (int)rx[6] : 0;
        dw_rect(6, 17, 174, 13, 3);
        dw_text(9, 20, ph == 1 ? "Barrage Shop" : "Barrage Room", 1);
        dw_btn(148, 17, 31, 12, "Back", 0);
        dw_text(8, 33, ph == 1 ? "Shop done -> Battle!" : "Ready to start match?", 0);
        for (i = 0; i < tc && i < 4; i++) {
            int o = 90 + i * 14;
            scpy(ln, (const char *)(rx + o), 8);
            dw_bevel(8, 44 + i * 12, 170, 11, 2, 1);
            dw_text(12, 46 + i * 12, ln, 0);
        }
        dw_btn(46, 102, 88, 15, ph == 1 ? "Enter Battle!" : "Start Match!", 1);
    } else {
        int wind = loc ? (int)l_wind : (int)(signed char)rx[5];
        dw_rect(6, 17, 174, 11, 3);
        ln[0] = 'A'; ln[1] = ':'; ln[2] = 0; fmt_int(num, (int)my_ang); scat(ln, num);
        scat(ln, " P:"); fmt_int(num, (int)my_pwr); scat(ln, num);
        scat(ln, " W:"); fmt_int(num, wind); scat(ln, num);
        dw_text(8, 19, ln, 1);
        dw_btn(148, 17, 31, 11, "Back", 0);

        /* 160x72 Battlefield at rx=12..171, ry=29..100 */
        dw_rect(11, 28, 162, 74, 0);
        dw_rect(12, 29, 160, 72, 1);
        for (i = 0; i < 80; i++) {
            int th = loc ? (int)l_terr[i] : (int)rx[10 + i];
            if (th < 72) {
                dw_rect(12 + i * 2, 29 + th, 2, 72 - th, 2);
                dw_rect(12 + i * 2, 29 + th, 2, 1, 0);
            }
        }
        if (loc) {
            if (l_hp[0] > 0) draw_tank((int)l_tx[0], (int)l_ty[0], (int)my_ang, 1);
            if (l_hp[1] > 0) draw_tank((int)l_tx[1], (int)l_ty[1], 130, 0);
            if (s_act) dw_rect(12 + (sx >> 4), 29 + (sy >> 4), 2, 2, 0);
            if (l_exp_t > 0) {
                dw_circle(12 + (int)l_ex, 29 + (int)l_ey, 10 - (int)l_exp_t, 3, 0);
                dw_circle(12 + (int)l_ex, 29 + (int)l_ey, 11 - (int)l_exp_t, 0, 1);
            }
            ln[0] = 0; scat(ln, "HP:"); fmt_int(num, (int)l_hp[0]); scat(ln, num);
            scat(ln, " AI:"); fmt_int(num, (int)l_hp[1]); scat(ln, num);
            dw_text(14, 31, ln, 0);
        } else {
            int tc = (rx_len >= 90) ? (int)rx[6] : 0;
            for (i = 0; i < tc && i < 6; i++) {
                int o = 90 + i * 14;
                if (rx[o + 10] == 0) continue;
                draw_tank((int)rx[o + 8], (int)rx[o + 9], (i == (int)rx[4]) ? (int)my_ang : (int)rx[o + 11], i == (int)rx[4]);
            }
            if (rx[9] > 0) dw_circle(12 + (int)rx[7], 29 + (int)rx[8], (int)rx[9], 3, 1);
            dw_text(14, 31, rx[3] == rx[4] ? "YOUR TURN!" : "LIVE MATCH", 3);
        }

        dw_btn(6, 105, 23, 14, "-A", 0);
        dw_btn(31, 105, 23, 14, "+A", 0);
        dw_btn(58, 105, 23, 14, "-P", 0);
        dw_btn(83, 105, 23, 14, "+P", 0);
        dw_btn(109, 105, 38, 14, "FIRE", 1);
        dw_btn(150, 105, 30, 14, loc ? "New" : "Upd", 0);
    }
    dl_flush();
}

static void on_click(int mx, int my) {
    int i;
    if (scr == 0) {
        if (hit(mx, my, 112, 17, 32, 12)) { send_cmd("rooms"); return; }
        if (hit(mx, my, 148, 17, 31, 12)) { init_local(); return; }
        if (rx_len >= 2 && rx[0] == 1) {
            int cnt = (int)rx[1];
            if (cnt > 6) cnt = 6;
            for (i = 0; i < cnt; i++) {
                if (hit(mx, my, 6, 43 + i * 13, 174, 12)) {
                    char c[20];
                    c[0]='j';c[1]='o';c[2]='i';c[3]='n';c[4]='/';c[5]=0;
                    scat(c, (const char *)(rx + 2 + i * 26));
                    loc = 0; scr = 1; send_cmd(c); return;
                }
            }
        }
        return;
    }
    if (hit(mx, my, 148, 17, 31, 12)) {
        if (!loc) send_cmd("leave");
        loc = 0; scr = 0; rx_len = 0; scpy(msg, "Select room or [AI]", 25); send_cmd("rooms"); return;
    }
    if (scr == 1) {
        if (hit(mx, my, 46, 102, 88, 15)) send_cmd((rx_len >= 2 && rx[1] == 1) ? "done" : "start");
        return;
    }
    if (my >= 105 && my < 119) {
        if (mx < 30 && my_ang > 5) my_ang -= 5;
        else if (mx < 55 && my_ang < 175) my_ang += 5;
        else if (mx < 82 && my_pwr > 10) my_pwr -= 8;
        else if (mx < 107 && my_pwr < 100) my_pwr += 8;
        else if (mx < 148) {
            if (loc) { if (!s_act && l_hp[0] && l_hp[1]) loc_fire(0, (int)my_ang, (int)my_pwr); }
            else {
                char c[20], num[8];
                c[0]='f';c[1]='i';c[2]='r';c[3]='e';c[4]='/';c[5]=0;
                fmt_int(num, (int)my_ang); scat(c, num); scat(c, ",");
                fmt_int(num, (int)my_pwr); scat(c, num);
                send_cmd(c);
            }
        } else {
            if (loc) init_local(); else send_cmd("ping");
        }
    }
}

void main(void) {
    scr = 0; loc = 0; pdiv = 0; sent_r = 0; inflight = 0; rx_st = 0; rx_len = 0;
    my_ang = 55; my_pwr = 70; rs = 37;
    scpy(msg, "Connecting FujiBarrage...", 25);
    fn_open("fujinet:barrage");
    for (;;) {
        int fl = (int)input.flags, ky = (int)input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (!loc && fn_poll()) {
            if (!rx_len) scpy(msg, "Offline? Click [AI]", 25);
            else if (rx[0] == 1) { scr = 0; scpy(msg, "Select room or [AI]", 25); }
            else if (rx[0] == 2) scr = (rx[1] >= 2) ? 2 : 1;
        }
        if (!loc && !sent_r && !inflight && g_io_aux) { sent_r = 1; send_cmd("rooms"); }
        if (fl & 8) {
            rs++;
            if (loc) {
                if (s_act) step_shell();
                if (l_exp_t > 0) l_exp_t--;
            } else if (++pdiv >= 24) {
                pdiv = 0;
                if (!sent_r) { sent_r = 1; send_cmd("rooms"); }
                else if (!inflight && scr >= 1) send_cmd("ping");
            }
        }
        if ((fl & 4) && (mb & 1)) on_click(mx, my);
        if (scr == 2 && ky) {
            if (ky == UOS_KEY_LEFT && my_ang < 175) my_ang += 5;
            else if (ky == UOS_KEY_RIGHT && my_ang > 5) my_ang -= 5;
            else if (ky == UOS_KEY_UP && my_pwr < 100) my_pwr += 5;
            else if (ky == UOS_KEY_DOWN && my_pwr > 10) my_pwr -= 5;
            else if (ky == ' ' || ky == UOS_KEY_ENTER) on_click(120, 110);
        }
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
}
