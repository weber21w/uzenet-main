/* UNOS Spotlight-Style Quick Launcher (LAUNCH.UAP, kind=5)
 * Hotkey: Ctrl+Space or Win+R. Fuzzy-searches all embedded apps + SD .UZE ROMs,
 * plus smart prefixes: "wx <zip>" -> Weather, "p100" -> Teletext, "shot" -> PNG! */
#include "unos_app.h"

static const char kCatalog[] =
    "ARCADE:Arc|"
    "PUZZLE:Puz|"
    "WEPACK:Ent|"
    "SOUND:Wav|"
    "VNC:VNC|"
    "AGENT:AI|"
    "BOOKS:Book|"
    "PODCAST:Pod|"
    "PYTHON:Py3|"
    "UZEIDE:UzeC|"
    "TICKER:Mkt|"
    "FREEDOS:DOS|"
    "PHONE:Phn|"
    "WEBSDR:SDR|"
    "NETDIAG:Diag|"
    "WEATHER:Wx|"
    "CLOCK:Clk|"
    "TELETEXT:Txt|"
    "UZEMAIL:Mail|"
    "JUKEBOX:Mod|"
    "ZFICTION:IF|"
    "BBS:BBS|"
    "SETTINGS:Set|"
    "EDIT:Editor|"
    "PAINT:Paint|"
    "SHEET:Sheet|"
    "CALC:Calc|"
    "IMG:ImgView|"
    "MAC128:MacPlus|"
    "LICHESS:Chess|"
    "PORTAL:Portal|"
    "IDE80:C IDE|"
    "WBOARD:Board|"
    "WEB:Web|"
    "CHAT:Chat|"
    "IRC:IRC|"
    "UZESPY:UzeSpy|"
    "TELNET:Telnet|"
    "YMODEM:YModem|"
    "XMODEM:XModem|"
    "STORE:Store|"
    "SAVES:Saves|"
    "GAMES:Games|"
    "LIVE:Live|"
    "FNLOBBY:Lobby|"
    "BSHIP:Bship|"
    "FUJITZEE:Yahtzee|"
    "5CARD:5Card|"
    "HOLDEM:Holdem|"
    "FUJIRKLE:Farkle|"
    "BARRAGE:Barrage|"
    "BGAMMON:Bgammn|"
    "CCHECK:Checkrs|"
    "SOLITAIR:Solit|"
    "MINES:Mines|"
    "SNAKE:Snake|"
    "SOKOBAN:Soko|"
    "SAVER:Pipes|"
    "MON:SysMon|"
    "HEXVIEW:Hex|";

static char query[20];
static int qlen;
static int cat_off[60];
static int ncat;
static int matches[16]; /* >=0: built-in idx; <0: -(sd_idx+1) */
static int nmatch, sel;
static char sd_roms[12][13];
static int n_sd;
static char st_msg[26];

static char upc(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }

static void parse_cat(void) {
    int i = 0;
    ncat = 0;
    while (kCatalog[i] && ncat < 60) {
        cat_off[ncat++] = i;
        while (kCatalog[i] && kCatalog[i] != '|') i++;
        if (kCatalog[i] == '|') i++;
    }
}

static void cat_get(int idx, char *nm, char *ds) {
    int p = cat_off[idx], k = 0;
    while (kCatalog[p] && kCatalog[p] != ':' && kCatalog[p] != '|' && k < 10) nm[k++] = kCatalog[p++];
    nm[k] = 0;
    if (kCatalog[p] == ':') p++;
    k = 0;
    while (kCatalog[p] && kCatalog[p] != '|' && k < 14) ds[k++] = kCatalog[p++];
    ds[k] = 0;
}

static int submatch(const char *hay, const char *needle) {
    int i, j;
    if (!needle[0]) return 1;
    for (i = 0; hay[i]; i++) {
        j = 0;
        while (needle[j] && hay[i + j] && upc(hay[i + j]) == upc(needle[j])) j++;
        if (!needle[j]) return 1;
    }
    return 0;
}

static void scan_sd(void) {
    int cnt, i, j;
    n_sd = 0;
    host_io(MBOX_SD_LIST, 0, 0, 0);
    cnt = (int)g_io_aux;
    for (i = 0; i < cnt && n_sd < 12; i++) {
        if (host_io(MBOX_SD_LIST, 0, i, 0) >= 14 && input.buf[13] == 3) {
            for (j = 0; j < 12 && input.buf[j]; j++) sd_roms[n_sd][j] = (char)input.buf[j];
            sd_roms[n_sd][j] = 0;
            n_sd++;
        }
    }
}

static void refilter(void) {
    int i;
    char nm[12], ds[16];
    nmatch = 0;
    for (i = 0; i < ncat && nmatch < 16; i++) {
        cat_get(i, nm, ds);
        if (submatch(nm, query) || submatch(ds, query)) matches[nmatch++] = i;
    }
    for (i = 0; i < n_sd && nmatch < 16; i++) {
        if (submatch(sd_roms[i], query)) matches[nmatch++] = -(i + 1);
    }
    if (sel >= nmatch) sel = (nmatch > 0) ? (nmatch - 1) : 0;
}

static void chain_uap(const char *nm) {
    int i = 0;
    while (nm[i] && i < 10) { input.buf[i] = (unsigned char)nm[i]; i++; }
    input.buf[i] = 0;
    host_io(MBOX_LAUNCH_UAP, 0, 0, i);
}

static void set_clip(const char *s) {
    int i = 0;
    while (s[i] && i < 40) { input.buf[i] = (unsigned char)s[i]; i++; }
    input.buf[i] = 0;
    host_io(MBOX_CLIP, 1, 0, i);
}

static void run_sel(void) {
    int i;
    char nm[12], ds[16];
    if (qlen >= 3 && upc(query[0]) == 'W' && upc(query[1]) == 'X' && query[2] == ' ') {
        set_clip(query + 3);
        chain_uap("WEATHER");
        return;
    }
    if (qlen == 4 && upc(query[0]) == 'S' && upc(query[1]) == 'H' && upc(query[2]) == 'O' && upc(query[3]) == 'T') {
        input.buf[0] = 1;
        host_io(MBOX_BL6_PREF, 1, 14, 1);
        i = 0; while ("Saved PNG -> H:/SHOTS"[i]) { st_msg[i] = "Saved PNG -> H:/SHOTS"[i]; i++; } st_msg[i] = 0;
        return;
    }
    if (qlen >= 4 && upc(query[0]) == 'P' && query[1] >= '1' && query[1] <= '9') {
        set_clip(query + 1);
        chain_uap("TELETEXT");
        return;
    }
    if (!nmatch) return;
    if (matches[sel] >= 0) {
        cat_get(matches[sel], nm, ds);
        chain_uap(nm);
    } else {
        const char *rn = sd_roms[-(matches[sel] + 1)];
        i = 0;
        while (rn[i] && i < 12) { input.buf[i] = (unsigned char)rn[i]; i++; }
        input.buf[i] = 0;
        host_io(MBOX_LAUNCH_UZE, 0, 0, i);
    }
}

static void render(void) {
    int i, y;
    char line[30], nm[12], ds[16];
    dw_begin();

    dw_bevel(6, 18, 134, 13, 1, 0);
    line[0] = '>'; line[1] = ' ';
    for (i = 0; i < qlen && i < 18; i++) line[2 + i] = query[i];
    line[2 + i] = '_'; line[3 + i] = 0;
    dw_text(9, 21, line, 0);
    dw_btn(143, 18, 37, 13, "Go", 1);

    for (i = 0; i < 6 && i < nmatch; i++) {
        int m = matches[i];
        int hi = (i == sel);
        y = 34 + i * 12;
        dw_rect(6, y, 174, 11, hi ? 3 : ((i & 1) ? 2 : 1));
        if (m >= 0) {
            cat_get(m, nm, ds);
            dw_text(9,  y + 2, nm, hi ? 1 : 0);
            dw_text(68, y + 2, ds, hi ? 1 : 3);
        } else {
            dw_text(9,  y + 2, sd_roms[-(m + 1)], hi ? 1 : 0);
            dw_text(94, y + 2, "SD .UZE ROM", hi ? 1 : 3);
        }
    }
    if (!nmatch) dw_text(10, 44, "No match (try wx 90210)", 3);

    dw_text(6, 110, st_msg[0] ? st_msg : "App/ROM, wx ZIP, p100, shot", 3);
    dl_flush();
}

int main(void) {
    qlen = 0; query[0] = 0; sel = 0; st_msg[0] = 0;
    parse_cat();
    scan_sd();
    refilter();
    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (k) {
            if (k == UOS_KEY_UP && sel > 0) sel--;
            else if (k == UOS_KEY_DOWN && sel + 1 < nmatch && sel < 5) sel++;
            else if (k == UOS_KEY_ENTER) run_sel();
            else if (k == UOS_KEY_BKSP) {
                if (qlen > 0) { query[--qlen] = 0; sel = 0; refilter(); }
            } else if (k >= 32 && k < 127 && qlen < 18) {
                query[qlen++] = (char)k; query[qlen] = 0; sel = 0; refilter();
            }
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 18 && my < 31 && mx >= 143) run_sel();
            else if (my >= 34 && my < 106) {
                int idx = (my - 34) / 12;
                if (idx >= 0 && idx < nmatch) { sel = idx; run_sel(); }
            }
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
