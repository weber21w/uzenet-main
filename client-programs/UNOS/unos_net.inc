/*
 * UNOS — Multi-Stream UMX1 Network Services Client
 *   Stream 1 (UMX_SVC_AUDIO=5): Real UzeNet Radio + SomaFM stations (7 presets)
 *   Stream 2 (UMX_SVC_CHAT =6): Live Multi-User Chat Lobby + Real-Time NTP Clock
 *   Stream 3 (UMX_SVC_WEB  =7): Retro Web / Gopher Browser + Dithered Image Fetch
 *
 * All bulk scrollback / page buffers live in SPI RAM Bank 1 (0 B AVR SRAM).
 */

#define RADIO_STREAM_ID   1u
#define CHAT_STREAM_ID    2u
#define WEB_STREAM_ID     3u

#define UMX_SVC_AUDIO     5u
#define UMX_SVC_CHAT      6u
#define UMX_SVC_WEB       7u

#define RADIO_NUM_STATIONS 7u

/* NTP Real-time clock (updated automatically via Stream 2 'T' packet) */
static uint8_t clk_hour = 18u;
static uint8_t clk_synced = 0u;

/* Chat state (64 lines x 32 B in SPI RAM Bank 1 at CHAT_SPI_ADDR) */
static uint8_t chat_stream_ok = 0u; /* 0=closed, 1=opening, 2=open */
static uint8_t chat_line_cnt  = 0u;
static uint8_t chat_scroll    = 0u;
static uint8_t chat_users     = 1u;
static uint8_t chat_dirty     = 0u;
static char    chat_in[24];
static uint8_t chat_in_len    = 0u;

/* Web/Gopher Browser state (128 lines x 32 B in SPI RAM Bank 1 at WEB_SPI_ADDR) */
static uint8_t web_stream_ok  = 0u;
static uint8_t web_line_cnt   = 0u;
static uint8_t web_scroll     = 0u;
static uint8_t web_loading    = 0u;
static uint8_t web_dirty      = 0u;
static uint8_t web_img_dirty  = 0u;
static char    web_url[24]    = "home";
static uint8_t web_url_len    = 4u;
static char    web_title[22]  = "UzeNet Portal";

static void chat_push_line(const char *s) {
    log_push_line(CHAT_SPI_ADDR, CHAT_MAX_LINES, 8u, &chat_line_cnt, &chat_scroll, s);
    chat_dirty = 1u;
}
static void chat_push_line_P(PGM_P s) {
    log_push_line_P(CHAT_SPI_ADDR, CHAT_MAX_LINES, 8u, &chat_line_cnt, &chat_scroll, s);
    chat_dirty = 1u;
}

static void web_push_line(const char *s) {
    if (web_line_cnt >= WEB_MAX_LINES) return;
    char tmp[WEB_LINE_STRIDE];
    memset(tmp, 0, sizeof(tmp));
    strncpy(tmp, s, WEB_LINE_STRIDE - 1u);
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(WEB_SPI_ADDR + (uint16_t)web_line_cnt * WEB_LINE_STRIDE),
                tmp, WEB_LINE_STRIDE);
    web_line_cnt++;
    web_dirty = 1u;
}

static void web_push_line_P(PGM_P s) {
    char tmp[WEB_LINE_STRIDE];
    memset(tmp, 0, sizeof(tmp));
    strncpy_P(tmp, s, WEB_LINE_STRIDE - 1u);
    web_push_line(tmp);
}

static void net_init_defaults(void) {
    chat_line_cnt = 0u; chat_scroll = 0u;
    chat_push_line_P(PSTR("== UzeNet Chat (UMX1) =="));
    chat_dirty = 0u;
    web_line_cnt = 0u; web_scroll = 0u;
    web_push_line_P(PSTR("== UzeNet Retro Web =="));
    web_push_line_P(PSTR("Click Home/News/Wx/Goph"));
    web_dirty = 0u;
}

/* Forward decl for coproc_umx_io */
static uint8_t coproc_umx_io(uint8_t op, uint8_t sid, uint8_t arg0,
                             const void *data, uint16_t len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len);

static void net_open_chat_stream(void) {
    if (chat_stream_ok) return;
    coproc_rsp_umx_io_t rsp;
    char tgt[5];
    strcpy_P(tgt, PSTR("chat"));
    if (coproc_umx_io(COPROC_UMX_OP_OPEN, CHAT_STREAM_ID, UMX_SVC_CHAT,
                      tgt, 4u, &rsp, NULL, NULL)) {
        chat_stream_ok = 1u;
    }
}

static void net_chat_send(const char *msg) {
    if (!msg[0]) return;
    if (!chat_stream_ok) net_open_chat_stream();
    char pkt[32];
    pkt[0] = 'C';
    uint8_t n = (uint8_t)strlen(msg);
    if (n > 28u) n = 28u;
    memcpy(pkt + 1, msg, n);
    coproc_rsp_umx_io_t rsp;
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, CHAT_STREAM_ID, UMX_FLAG_UNREL,
                        pkt, (uint16_t)(n + 1u), &rsp, NULL, NULL);
    /* Local echo if offline */
    if (!radio_connected) {
        char loc[32];
        strcpy_P(loc, PSTR("<you> "));
        strncat(loc, msg, 24);
        chat_push_line(loc);
    }
}

static void net_web_fetch(const char *url) {
    strncpy(web_url, url, sizeof(web_url) - 1u);
    web_url[sizeof(web_url) - 1u] = 0;
    web_url_len = (uint8_t)strlen(web_url);
    web_line_cnt = 0u;
    web_scroll = 0u;
    web_loading = 1u;
    web_push_line_P(PSTR("Fetching over UMX1..."));
    coproc_rsp_umx_io_t rsp;
    if (!web_stream_ok) {
        char tgt[4];
        strcpy_P(tgt, PSTR("web"));
        if (coproc_umx_io(COPROC_UMX_OP_OPEN, WEB_STREAM_ID, UMX_SVC_WEB,
                          tgt, 3u, &rsp, NULL, NULL)) {
            web_stream_ok = 1u;
        }
    }
    char pkt[32];
    pkt[0] = 'G';
    uint8_t n = web_url_len;
    if (n > 28u) n = 28u;
    memcpy(pkt + 1, web_url, n);
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, UMX_FLAG_UNREL,
                        pkt, (uint16_t)(n + 1u), &rsp, NULL, NULL);
}

static void net_img_fetch(const char *preset) {
    coproc_rsp_umx_io_t rsp;
    if (!web_stream_ok) {
        char tgt[4];
        strcpy_P(tgt, PSTR("web"));
        if (coproc_umx_io(COPROC_UMX_OP_OPEN, WEB_STREAM_ID, UMX_SVC_WEB,
                          tgt, 3u, &rsp, NULL, NULL)) {
            web_stream_ok = 1u;
        }
    }
    char pkt[16];
    pkt[0] = 'I';
    uint8_t n = (uint8_t)strlen(preset);
    if (n > 14u) n = 14u;
    memcpy(pkt + 1, preset, n);
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, UMX_FLAG_UNREL,
                        pkt, (uint16_t)(n + 1u), &rsp, NULL, NULL);
    strcpy_P(img_caption, PSTR("Loading Net Img..."));
}

static void net_on_chat_packet(const uint8_t *p, uint16_t n) __attribute__((noinline));
static void net_on_chat_packet(const uint8_t *p, uint16_t n) {
    if (!n) return;
    if (p[0] == 'T' && n >= 5u) {
        /* Real-time NTP clock sync + online user count */
        if (p[1] < 24u && p[2] < 60u && p[3] < 60u) {
            clk_hour = p[1];
            clk_min  = p[2];
            clk_sec  = p[3];
            clk_synced = 1u;
        }
        chat_users = p[4] ? p[4] : 1u;
        chat_dirty = 1u;
    } else if (p[0] == 'M' && n > 1u) {
        char line[CHAT_LINE_STRIDE];
        uint8_t l = (n - 1u >= CHAT_LINE_STRIDE) ? (CHAT_LINE_STRIDE - 1u) : (uint8_t)(n - 1u);
        for (uint8_t i = 0; i < l; i++) {
            uint8_t c = p[1u + i];
            line[i] = (c >= 32u && c <= 126u) ? (char)c : ' ';
        }
        line[l] = 0;
        chat_push_line(line);
    }
}

/* Package / VCC File Receive Staging (into SPI RAM UNFS_DATA_SPI) */
static char     net_rx_fname[13];
static uint8_t  net_rx_ftype = 0u;
static uint8_t  net_rx_active = 0u;
static uint8_t  net_cmd_dirty = 0u;
static uint8_t  net_rx_ack_cnt = 0u;

static void net_ensure_web_stream(void) {
    if (web_stream_ok) return;
    coproc_rsp_umx_io_t rsp;
    char tgt[4]; strcpy_P(tgt, PSTR("web"));
    if (coproc_umx_io(COPROC_UMX_OP_OPEN, WEB_STREAM_ID, UMX_SVC_WEB,
                      tgt, 3u, &rsp, NULL, NULL)) {
        web_stream_ok = 1u;
    }
}

static void net_pkg_list(void) {
    net_ensure_web_stream();
    uint8_t pkt = 'K';
    coproc_rsp_umx_io_t rsp;
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, UMX_FLAG_UNREL, &pkt, 1u, &rsp, NULL, NULL);
    web_loading = 1u;
}

static void net_pkg_install(const char *pkg) {
    net_ensure_web_stream();
    char pkt[24];
    pkt[0] = 'D';
    uint8_t n = (uint8_t)strlen(pkg);
    if (n > 20u) n = 20u;
    memcpy(pkt + 1, pkg, n);
    coproc_rsp_umx_io_t rsp;
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, UMX_FLAG_UNREL, pkt, (uint16_t)(n + 1u), &rsp, NULL, NULL);
    web_loading = 1u;
}

/* Stream a C source file from UNOSFS (UNFS_DATA_SPI, slen bytes) to UzeNet VCC compiler */
static void net_vcc_compile(const char *out_name, uint16_t slen) {
    net_ensure_web_stream();
    coproc_rsp_umx_io_t rsp;
    char pkt[32];
    /* 1. Start packet 'V' + out_name */
    pkt[0] = 'V';
    uint8_t nl = (uint8_t)strlen(out_name);
    if (nl > 12u) nl = 12u;
    memcpy(pkt + 1, out_name, nl);
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, UMX_FLAG_UNREL, pkt, (uint16_t)(nl + 1u), &rsp, NULL, NULL);
    /* 2. Source chunks 'W' + off_lo + off_hi + up to 28 bytes */
    for (uint16_t off = 0u; off < slen; ) {
        uint8_t n = ((slen - off) > 28u) ? 28u : (uint8_t)(slen - off);
        pkt[0] = 'W';
        pkt[1] = (char)(off & 0xFFu);
        pkt[2] = (char)(off >> 8);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(UNFS_DATA_SPI + off), pkt + 3, n);
        (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, UMX_FLAG_UNREL, pkt, (uint16_t)(3u + n), &rsp, NULL, NULL);
        off = (uint16_t)(off + n);
    }
    /* 3. Compile trigger 'R' */
    uint8_t go = 'R';
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, UMX_FLAG_UNREL, &go, 1u, &rsp, NULL, NULL);
    web_loading = 1u;
}

static void net_on_web_packet(const uint8_t *p, uint16_t n) __attribute__((noinline));
static void net_on_web_packet(const uint8_t *p, uint16_t n) {
    if (!n) return;
    if (p[0] == 'S') {
        web_line_cnt = 0u; web_scroll = 0u; web_loading = 1u;
        uint8_t l = (n > 1u) ? (uint8_t)(n - 1u) : 0u;
        if (l >= sizeof(web_title)) l = (uint8_t)(sizeof(web_title) - 1u);
        memcpy(web_title, p + 1, l); web_title[l] = 0;
        web_dirty = 1u;
    } else if (p[0] == 'L' && n > 1u) {
        char line[WEB_LINE_STRIDE];
        uint8_t l = (n - 1u >= WEB_LINE_STRIDE) ? (WEB_LINE_STRIDE - 1u) : (uint8_t)(n - 1u);
        for (uint8_t i = 0; i < l; i++) {
            uint8_t c = p[1u + i];
            line[i] = (c >= 32u && c <= 126u) ? (char)c : ' ';
        }
        line[l] = 0;
        web_push_line(line);
    } else if (p[0] == 'E') {
        web_loading = 0u; web_dirty = 1u; net_rx_ack_cnt = 0u;
    } else if (p[0] == 'X' && n > 1u) {
        char line[32];
        uint8_t l = (n - 1u >= 31u) ? 31u : (uint8_t)(n - 1u);
        memcpy(line, p + 1, l); line[l] = 0;
        cmd_push_line(line);
        net_cmd_dirty = 1u;
    } else if (p[0] == 'F' && n > 2u) {
        net_rx_ftype = p[1];
        uint8_t l = (uint8_t)(n - 2u);
        if (l > 12u) l = 12u;
        memcpy(net_rx_fname, p + 2, l);
        net_rx_fname[l] = 0;
        net_rx_active = 1u;
    } else if (p[0] == 'B' && n > 3u && net_rx_active) {
        uint16_t off = (uint16_t)p[1] | ((uint16_t)p[2] << 8);
        uint16_t dlen = (uint16_t)(n - 3u);
        if (off + dlen <= UNFS_BLK_SZ) {
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(UNFS_DATA_SPI + off), p + 3, dlen);
        }
    } else if (p[0] == 'Z' && n >= 3u && net_rx_active) {
        uint16_t flen = (uint16_t)p[1] | ((uint16_t)p[2] << 8);
        net_rx_active = 0u;
        if (flen > UNFS_BLK_SZ) flen = UNFS_BLK_SZ;
        char msg[32];
        if (unfs_write_file_spi(net_rx_fname, net_rx_ftype, UNFS_DATA_SPI, flen)) {
            strcpy_P(msg, PSTR("Saved U:/"));
            strncat(msg, net_rx_fname, 12);
        } else {
            strcpy_P(msg, PSTR("UNOSFS write full/err"));
        }
        cmd_push_line(msg);
        net_cmd_dirty = 1u;
        net_rx_ack_cnt = 3u; /* Force immediate window ACK after flash/SD write */
    } else if (p[0] == 'P' && n >= 2u + IMG_STRIDE) {
        uint8_t row = p[1];
        if (row < IMG_H) {
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(IMG_SPI_ADDR + (uint16_t)row * IMG_STRIDE),
                        p + 2, IMG_STRIDE);
            if (row == IMG_H - 1u) {
                strcpy_P(img_caption, PSTR("UzeNet Live Image"));
                img_dirty = 1u; web_img_dirty = 1u;
            }
        }
    }
    if (p[0] != 'E' && ++net_rx_ack_cnt >= 3u) {
        net_rx_ack_cnt = 0u;
        uint8_t ack = 'A';
        coproc_rsp_umx_io_t arsp;
        (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, UMX_FLAG_UNREL, &ack, 1u, &arsp, NULL, NULL);
    }
}
