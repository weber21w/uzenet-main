/* UNOS Unified Console & Bootloader 6 Settings Hub (SETTINGS.UAP, kind=5)
 * Controls BL6 Boot Shell (UNOS.UZE vs BL6 Menu), Presence Privacy (SHOW/HIDE),
 * Flash Warning, UI SFX, Auto-Saver, Timezone, Theme/Wallpaper (synced to BL6),
 * SD Persistence, Firmware Update Check, and Quick Jumps to Store & Saves! */
#include "unos_app.h"

static unsigned char pref[10];
static char status[26];

static void read_prefs(void) {
    int i;
    host_io(MBOX_BL6_PREF, 0, 0, 0);
    for (i = 0; i < 10; i++) pref[i] = input.buf[i];
}

static void set_pref(int k, int v) {
    input.buf[0] = (unsigned char)v;
    host_io(MBOX_BL6_PREF, 1, k, 1);
    read_prefs();
}

static void set_st(const char *s) {
    int i = 0;
    while (s[i] && i < 25) { status[i] = s[i]; i++; }
    status[i] = 0;
}

static void chain_app(const char *nm) {
    int i = 0;
    while (nm[i] && i < 10) { input.buf[i] = (unsigned char)nm[i]; i++; }
    input.buf[i] = 0;
    host_io(MBOX_LAUNCH_UAP, 0, 0, i);
}

static void render(void) {
    char tz[12], th[14];
    int tz_v = (signed char)pref[7];
    dw_begin();

    /* Row 1: Boot Shell & Presence Privacy */
    dw_btn(6,  18, 84, 13,
           pref[2] == 2 ? "Boot: UNOS" : (pref[2] ? "Boot: 1xRet" : "Boot: BL6"), pref[2] == 2);
    dw_btn(94, 18, 86, 13,
           pref[4] ? "Online: HIDE" : "Online: SHOW", !pref[4]);

    /* Row 2: Flash Warn & UI SFX */
    dw_btn(6,  34, 84, 13, pref[3] ? "Warn: OFF" : "Warn: ON", !pref[3]);
    dw_btn(94, 34, 86, 13, pref[5] ? "UI SFX: ON" : "UI SFX: OFF", pref[5]);

    /* Row 3: Screen Saver & Timezone */
    dw_btn(6, 50, 84, 13,
           pref[6] == 0 ? "Saver: OFF" : (pref[6] == 1 ? "Saver: 1m" : (pref[6] == 2 ? "Saver: 3m" : "Saver: 5m")),
           pref[6] != 0);
    tz[0] = 'T'; tz[1] = 'Z'; tz[2] = ':';
    if (tz_v == 127) { tz[3] = 'A'; tz[4] = 'u'; tz[5] = 't'; tz[6] = 'o'; tz[7] = 0; }
    else {
        int p = 3;
        if (tz_v >= 0) tz[p++] = '+';
        fmt_int(tz + p, tz_v);
    }
    dw_btn(94, 50, 86, 13, tz, 0);

    /* Row 4: Theme & Wallpaper cycle (auto-syncs BL6 loading bar) */
    th[0] = 'T'; th[1] = 'h'; th[2] = 'm'; th[3] = ' '; th[4] = '#';
    fmt_int(th + 5, (int)pref[0] + 1);
    dw_btn(6,  66, 84, 13, th, 0);
    th[0] = 'W'; th[1] = 'a'; th[2] = 'l'; th[3] = 'l'; th[4] = ' '; th[5] = '#';
    fmt_int(th + 6, (int)pref[1]);
    dw_btn(94, 66, 86, 13, th, 0);

    /* Row 5: Actions */
    dw_btn(6,   84, 56, 13, pref[8] ? "Save SD" : "No SD", 1);
    dw_btn(65,  84, 56, 13, "FW Check", 0);
    dw_btn(124, 84, 56, 13, "BL6 Menu", 0);

    /* Row 6: Hub Shortcuts + Status */
    dw_btn(6,   100, 56, 12, "Saves", 0);
    dw_btn(65,  100, 56, 12, "Store", 0);
    dw_btn(124, 100, 56, 12, "Live", 0);
    dw_text(8, 114, status, 3);
    dl_flush();
}

int main(void) {
    read_prefs();
    set_st("UNOS Console Settings");
    for (;;) {
        unsigned char fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 1)) {
            if (my >= 18 && my < 31) {
                if (mx < 92) {
                    int nv = ((int)pref[2] + 1) % 3;
                    set_pref(2, nv);
                    set_st(nv == 2 ? "Boot Shell: UNOS.UZE" : (nv ? "One-shot return ON" : "Boot to BL6 Menu"));
                } else {
                    int nv = !pref[4];
                    set_pref(4, nv);
                    set_st(nv ? "Presence: HIDE (priv)" : "Presence: SHOW (def)");
                }
            } else if (my >= 34 && my < 47) {
                if (mx < 92) { set_pref(3, !pref[3]); set_st("Flash warning toggled"); }
                else { set_pref(5, !pref[5]); set_st("UI SFX toggled"); }
            } else if (my >= 50 && my < 63) {
                if (mx < 92) { set_pref(6, ((int)pref[6] + 1) & 3); set_st("Saver timer updated"); }
                else {
                    int tz = (signed char)pref[7];
                    if (tz == 127) tz = -12;
                    else if (++tz > 14) tz = 127;
                    set_pref(7, tz & 255);
                    set_st("Timezone synced");
                }
            } else if (my >= 66 && my < 79) {
                if (mx < 92) { set_pref(0, ((int)pref[0] + 1) % 24); set_st("Theme synced to BL6"); }
                else { set_pref(1, ((int)pref[1] + 1) % 6); set_st("Wallpaper changed"); }
            } else if (my >= 84 && my < 97) {
                if (mx < 64) { set_pref(8, 1); set_st("Saved prefs to SD!"); }
                else if (mx < 123) { set_pref(10, 1); set_st("Checked FW in Cmd"); }
                else { set_pref(9, 1); }
            } else if (my >= 100 && my < 112) {
                if (mx < 64) chain_app("SAVES");
                else if (mx < 123) chain_app("STORE");
                else chain_app("LIVE");
            }
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
