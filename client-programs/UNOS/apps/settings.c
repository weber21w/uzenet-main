/* UNOS Unified Console, Bootloader 6 & Regional/Locale Settings Hub (SETTINGS.UAP, kind=5)
 * Tab 0 (System): Boot Shell, Presence Privacy, Flash Warn, UI SFX, Saver, Theme, Wall, Shot, FW, BL6
 * Tab 1 (Locale): Keyboard (US/UK ISO-102), Clock (24h/12h), Temp (F/C), Date (MDY/DMY), TZ, Save SD */
#include "unos_app.h"

static unsigned char pref[18];
static unsigned char tab;
static char status[26];

static void read_prefs(void) {
    int i;
    host_io(MBOX_BL6_PREF, 0, 0, 0);
    for (i = 0; i < 18; i++) pref[i] = input.buf[i];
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
    unsigned char loc = pref[10];
    dw_begin();

    /* Top Tabs + Instant Screenshot button */
    dw_btn(6,   17, 56, 12, "System", tab == 0);
    dw_btn(65,  17, 56, 12, "Locale", tab == 1);
    dw_btn(124, 17, 56, 12, "Shot!",  0);

    if (tab == 0) {
        dw_btn(6,  32, 84, 12,
               pref[2] == 2 ? "Boot: UNOS" : (pref[2] ? "Boot: 1xRet" : "Boot: BL6"), pref[2] == 2);
        dw_btn(94, 32, 86, 12,
               pref[4] ? "Online: HIDE" : "Online: SHOW", !pref[4]);

        dw_btn(6,  47, 84, 12, pref[3] ? "Warn: OFF" : "Warn: ON", !pref[3]);
        dw_btn(94, 47, 86, 12, pref[5] ? "UI SFX: ON" : "UI SFX: OFF", pref[5]);

        dw_btn(6,  62, 84, 12,
               pref[6] == 0 ? "Saver: OFF" : (pref[6] == 1 ? "Saver: 1m" : (pref[6] == 2 ? "Saver: 3m" : "Saver: 5m")),
               pref[6] != 0);
        th[0] = 'T'; th[1] = 'h'; th[2] = 'm'; th[3] = ' '; th[4] = '#';
        fmt_int(th + 5, (int)pref[0] + 1);
        dw_btn(94, 62, 86, 12, th, 0);

        th[0] = 'W'; th[1] = 'a'; th[2] = 'l'; th[3] = 'l'; th[4] = ' '; th[5] = '#';
        fmt_int(th + 6, (int)pref[1]);
        dw_btn(6,  77, 84, 12, th, 0);
        dw_btn(94, 77, 86, 12, "FW Check", 0);

        dw_btn(6,   93, 56, 12, pref[8] ? "Save SD" : "No SD", 1);
        dw_btn(65,  93, 56, 12, "BL6 Menu", 0);
        dw_btn(124, 93, 56, 12, "Store", 0);
    } else {
        /* Regional & Locale Controls */
        dw_btn(6,  32, 84, 12, (loc & 1) ? "Kbd: UK ISO" : "Kbd: US", (loc & 1) != 0);
        dw_btn(94, 32, 86, 12, (loc & 2) ? "Clk: 12-Hr"  : "Clk: 24-Hr", (loc & 2) != 0);

        dw_btn(6,  47, 84, 12, (loc & 4) ? "Temp: C" : "Temp: F", (loc & 4) != 0);
        dw_btn(94, 47, 86, 12, (loc & 8) ? "Date: D/M" : "Date: M/D", (loc & 8) != 0);

        tz[0] = 'T'; tz[1] = 'Z'; tz[2] = ':';
        if (tz_v == 127) { tz[3] = 'A'; tz[4] = 'u'; tz[5] = 't'; tz[6] = 'o'; tz[7] = 0; }
        else {
            int p = 3;
            if (tz_v >= 0) tz[p++] = '+';
            fmt_int(tz + p, tz_v);
        }
        dw_btn(6,  62, 84, 12, tz, 0);
        dw_btn(94, 62, 86, 12, "Weather ZIP", 0);

        dw_btn(6,   77, 56, 12, "Clock", 0);
        dw_btn(65,  77, 56, 12, "Mail", 0);
        dw_btn(124, 77, 56, 12, "Jukebox", 0);

        dw_btn(6,   93, 56, 12, pref[8] ? "Save SD" : "No SD", 1);
        dw_btn(65,  93, 56, 12, "Saves", 0);
        dw_btn(124, 93, 56, 12, "Live", 0);
    }

    dw_text(6, 111, status, 3);
    dl_flush();
}

int main(void) {
    read_prefs();
    set_st("Settings (F12=Shot)");
    for (;;) {
        unsigned char fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 64) { tab = 0; set_st("System & BL6 Prefs"); }
                else if (mx < 123) { tab = 1; set_st("Locale & Regional"); }
                else { set_pref(14, 1); set_st("PNG Shot -> H:/SHOTS"); }
            } else if (tab == 0) {
                if (my >= 32 && my < 44) {
                    if (mx < 92) {
                        int nv = ((int)pref[2] + 1) % 3;
                        set_pref(2, nv);
                        set_st(nv == 2 ? "Boot Shell: UNOS.UZE" : (nv ? "1x return ON" : "Boot to BL6 Menu"));
                    } else {
                        int nv = !pref[4];
                        set_pref(4, nv);
                        set_st(nv ? "Presence: HIDE" : "Presence: SHOW");
                    }
                } else if (my >= 47 && my < 59) {
                    if (mx < 92) { set_pref(3, !pref[3]); set_st("Flash warn toggled"); }
                    else { set_pref(5, !pref[5]); set_st("UI SFX toggled"); }
                } else if (my >= 62 && my < 74) {
                    if (mx < 92) { set_pref(6, ((int)pref[6] + 1) & 3); set_st("Saver timer set"); }
                    else { set_pref(0, ((int)pref[0] + 1) % 24); set_st("Theme synced BL6"); }
                } else if (my >= 77 && my < 89) {
                    if (mx < 92) { set_pref(1, ((int)pref[1] + 1) % 6); set_st("Wallpaper changed"); }
                    else { set_pref(10, 1); set_st("Checked FW in Cmd"); }
                } else if (my >= 93 && my < 105) {
                    if (mx < 64) { set_pref(8, 1); set_st("Saved prefs to SD!"); }
                    else if (mx < 123) { set_pref(9, 1); }
                    else chain_app("STORE");
                }
            } else {
                unsigned char loc = pref[10];
                if (my >= 32 && my < 44) {
                    if (mx < 92) { set_pref(12, loc ^ 1); set_st((pref[10] & 1) ? "UK ISO-102 Keyboard" : "US ANSI Keyboard"); }
                    else { set_pref(12, loc ^ 2); set_st((pref[10] & 2) ? "12-Hour Clock" : "24-Hour Clock"); }
                } else if (my >= 47 && my < 59) {
                    if (mx < 92) { set_pref(12, loc ^ 4); set_st((pref[10] & 4) ? "Celsius (C)" : "Fahrenheit (F)"); }
                    else { set_pref(12, loc ^ 8); set_st((pref[10] & 8) ? "Date: DD/MM/YYYY" : "Date: MM/DD/YYYY"); }
                } else if (my >= 62 && my < 74) {
                    if (mx < 92) {
                        int tz = (signed char)pref[7];
                        if (tz == 127) tz = -12;
                        else if (++tz > 14) tz = 127;
                        set_pref(7, tz & 255);
                        set_st("Timezone synced");
                    } else chain_app("WEATHER");
                } else if (my >= 77 && my < 89) {
                    if (mx < 64) chain_app("CLOCK");
                    else if (mx < 123) chain_app("UZEMAIL");
                    else chain_app("JUKEBOX");
                } else if (my >= 93 && my < 105) {
                    if (mx < 64) { set_pref(8, 1); set_st("Saved locale to SD!"); }
                    else if (mx < 123) chain_app("SAVES");
                    else chain_app("LIVE");
                }
            }
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
