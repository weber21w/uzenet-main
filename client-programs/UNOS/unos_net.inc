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
#define TELNET_STREAM_ID  4u

#define UMX_SVC_AUDIO     5u
#define UMX_SVC_CHAT      6u
#define UMX_SVC_WEB       7u
#define UMX_SVC_TELNET    8u

#define TNET_RX_SPI       0x8600u /* 256-byte raw TCP/Telnet RX ring in Bank 1 */

#define RADIO_NUM_STATIONS 7u

/* NTP Real-time clock (updated automatically via Stream 2 'T' packet) */
static uint8_t clk_hour = 18u;
static uint8_t clk_synced = 0u;

/* Stream state & 2-channel SPI RAM packet FIFOs (0=CHAT.UAP, 1=WEB.UAP) */
static uint8_t chat_stream_ok = 0u;
static uint8_t chat_line_cnt  = 0u;
static uint8_t web_stream_ok  = 0u;
static uint8_t web_line_cnt   = 0u;
static uint8_t web_loading    = 0u;
static uint8_t web_img_dirty  = 0u;
static uint8_t net_online_cnt = 0u;
static uint8_t net_unread     = 0u;
static uint8_t net_tb_dirty   = 0u;
static int8_t  wx_temp        = -128; /* -128 = hidden; else live taskbar temp */
static uint8_t mail_unread    = 0u;
static uint8_t net_pkt_rd[2];
static uint8_t net_pkt_wr[2];

static void net_pkt_push(uint8_t ch, const uint8_t *p, uint8_t n) __attribute__((noinline));
static void net_pkt_push(uint8_t ch, const uint8_t *p, uint8_t n) {
    if (!n) return;
    if (n > 48u) n = 48u;
    uint8_t used = (uint8_t)(net_pkt_wr[ch] - net_pkt_rd[ch]);
    if ((uint8_t)(255u - used) < (uint8_t)(n + 1u)) return;
    uint16_t base = ch ? WEB_RX_SPI : CHAT_RX_SPI;
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(base + net_pkt_wr[ch]), &n, 1u);
    net_pkt_wr[ch]++;
    for (uint8_t i = 0u; i < n; i++) {
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(base + net_pkt_wr[ch]), p + i, 1u);
        net_pkt_wr[ch]++;
    }
}

static uint8_t net_pkt_pop(uint8_t ch, uint8_t *dst, uint8_t max_n) __attribute__((noinline));
static uint8_t net_pkt_pop(uint8_t ch, uint8_t *dst, uint8_t max_n) {
    if (net_pkt_wr[ch] == net_pkt_rd[ch]) return 0u;
    uint16_t base = ch ? WEB_RX_SPI : CHAT_RX_SPI;
    uint8_t n = 0u;
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(base + net_pkt_rd[ch]), &n, 1u);
    net_pkt_rd[ch]++;
    uint8_t out_n = (n > max_n) ? max_n : n;
    for (uint8_t i = 0u; i < n; i++) {
        uint8_t b = 0u;
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(base + net_pkt_rd[ch]), &b, 1u);
        net_pkt_rd[ch]++;
        if (i < out_n) dst[i] = b;
    }
    return out_n;
}

/* Forward decls for coproc_umx_io / coproc_umx_pump */
static uint8_t coproc_umx_io(uint8_t op, uint8_t sid, uint8_t arg0,
                             const void *data, uint16_t len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len);
static void coproc_umx_pump(uint8_t max_iter, uint8_t radio_live);
static void busy_cursor_pump(void);
static uint8_t umx_pumping = 0u;

static void net_open_stream(uint8_t *ok, uint8_t sid, uint8_t svc, PGM_P tgt_p, uint8_t len) __attribute__((noinline));
static void net_open_stream(uint8_t *ok, uint8_t sid, uint8_t svc, PGM_P tgt_p, uint8_t len) {
    if (*ok >= 2u) return;
    if (!umx_started) (void)umx_connect_target(NULL);
    if (!*ok) {
        coproc_rsp_umx_io_t rsp;
        char tgt[6];
        strcpy_P(tgt, tgt_p);
        if (coproc_umx_io(COPROC_UMX_OP_OPEN, sid, svc, tgt, len, &rsp, NULL, NULL))
            *ok = 1u;
    }
    if (!umx_pumping && *ok == 1u) {
        for (uint8_t w = 0u; *ok == 1u && w < 30u; w++) {
            uint8_t fc = uos_audio_frame_counter;
            while (uos_audio_frame_counter == fc) busy_cursor_pump();
            UosAudioService();
            coproc_umx_pump(4u, 0u);
        }
        if (*ok == 1u) *ok = 3u;
    }
}
#define net_open_chat_stream()    net_open_stream(&chat_stream_ok, CHAT_STREAM_ID, UMX_SVC_CHAT, PSTR("chat"), 4u)
#define net_ensure_web_stream()   net_open_stream(&web_stream_ok, WEB_STREAM_ID, UMX_SVC_WEB, PSTR("web"), 3u)
#define net_ensure_tnet_stream()  net_open_stream(&tnet_stream_ok, TELNET_STREAM_ID, UMX_SVC_TELNET, PSTR("tnet"), 4u)

static uint8_t tnet_stream_ok = 0u;
static uint8_t tnet_conn      = 0u;
static uint8_t tnet_rx_rd     = 0u;
static uint8_t tnet_rx_wr     = 0u;
static uint8_t uapp_uses_tnet;

static uint8_t tnet_rx_avail(void) { return (uint8_t)(tnet_rx_wr - tnet_rx_rd); }

static void net_send_op_pkt(uint8_t sid, uint8_t op, const void *data, uint8_t len) __attribute__((noinline));
static void net_send_op_pkt(uint8_t sid, uint8_t op, const void *data, uint8_t len) {
    uint8_t pkt[32];
    pkt[0] = op;
    if (len > 30u) len = 30u;
    if (len && data) memcpy(pkt + 1u, data, len);
    coproc_rsp_umx_io_t rsp;
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, sid, UMX_FLAG_UNREL, pkt, (uint16_t)(1u + len), &rsp, NULL, NULL);
}

static void tnet_on_packet(const uint8_t *p, uint16_t n) __attribute__((noinline));
static void tnet_on_packet(const uint8_t *p, uint16_t n) {
    if (!n || !uapp_uses_tnet) return;
    if (p[0] == 'O') { tnet_conn = 1u; }
    else if (p[0] == 'X') { tnet_conn = 0u; }
    else if (p[0] == 'D' && n > 1u) {
        uint8_t cnt = (n - 1u > 64u) ? 64u : (uint8_t)(n - 1u);
        uint8_t free_sp = (uint8_t)(255u - tnet_rx_avail());
        if (cnt > free_sp) cnt = free_sp;
        for (uint8_t i = 0u; i < cnt; i++) {
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(TNET_RX_SPI + tnet_rx_wr), p + 1u + i, 1u);
            tnet_rx_wr++;
        }
        net_send_op_pkt(TELNET_STREAM_ID, 'A', NULL, 0u);
    }
}

static void tnet_send_pkt(uint8_t op, const void *data, uint8_t len) {
    net_ensure_tnet_stream();
    net_send_op_pkt(TELNET_STREAM_ID, op, data, len);
}

static uint8_t tnet_pop_rx(uint8_t *dst, uint8_t max_n) __attribute__((noinline));
static uint8_t tnet_pop_rx(uint8_t *dst, uint8_t max_n) {
    uint8_t n = tnet_rx_avail();
    if (n > max_n) n = max_n;
    for (uint8_t i = 0u; i < n; i++) {
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(TNET_RX_SPI + tnet_rx_rd), dst + i, 1u);
        tnet_rx_rd++;
    }
    return n;
}

static void net_web_send_cmd(uint8_t op, const char *arg, uint8_t max_len) __attribute__((noinline));
#define net_img_fetch(preset) net_web_send_cmd('I', (preset), 28u)

static void net_on_chat_packet(const uint8_t *p, uint16_t n) __attribute__((noinline));
static void net_on_chat_packet(const uint8_t *p, uint16_t n) {
    if (!n) return;
    if (p[0] == 'T' && n >= 5u) {
        if (p[1] < 24u && p[2] < 60u && p[3] < 60u) {
            clk_hour = p[1]; clk_min = p[2]; clk_sec = p[3]; clk_synced = 1u;
        }
        net_pkt_push(0u, p, (uint8_t)n);
    } else if (p[0] == 'N' && n >= 2u) {
        if (net_online_cnt != p[1] || (n >= 3u && p[2])) {
            net_online_cnt = p[1];
            if (n >= 3u && p[2]) { net_unread = 1u; sfx_play(SFX_PING); }
            net_tb_dirty = 1u;
        }
    } else if (p[0] == 'M' && n > 1u) {
        chat_line_cnt++;
        net_unread = 1u; net_tb_dirty = 1u;
        sfx_play(SFX_PING);
        net_pkt_push(0u, p, (uint8_t)n);
    } else if (p[0] == 'W' && n >= 2u) {
        wx_temp = (int8_t)p[1]; net_tb_dirty = 1u;
    } else if (p[0] == 'U' && n >= 2u) {
        mail_unread = p[1]; if (p[1]) net_unread = 1u;
        net_tb_dirty = 1u;
    }
}

static void net_web_send_rel(const void *p, uint16_t len) __attribute__((noinline));
static void net_web_send_rel(const void *p, uint16_t len) {
    coproc_rsp_umx_io_t rsp;
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, WEB_STREAM_ID, 0u, p, len, &rsp, NULL, NULL);
}

/* Shared 288x216 2bpp framebuffer streamer (mode 1=RA view, 2=RA ctrl, 3=F12 Screenshot) */
static uint8_t ra_active = 0u, ra_y = 0u, ra_inj_ev = 0u;
static uint8_t ra_inj_xl, ra_inj_y, ra_inj_btn, ra_inj_prev, ra_inj_key, ra_inj_mod;

static void fb_send_rows(uint8_t op, uint8_t y0, uint8_t cnt) __attribute__((noinline));
static void fb_send_rows(uint8_t op, uint8_t y0, uint8_t cnt) {
    uint8_t pkt[2u + UZEOS_FB_STRIDE];
    if (!y0) {
        net_ensure_web_stream();
        pkt[0] = op;
        memcpy(pkt + 1u, custom_ws, 4u);
        memcpy(pkt + 5u, custom_tb, 4u);
        net_web_send_rel(pkt, 9u);
    }
    pkt[0] = (op == 'C') ? 'c' : 'r';
    while (cnt-- && y0 < UZEOS_SCREEN_H) {
        pkt[1] = y0;
        UosSpiRead(UZEOS_FB_BANK, (uint16_t)y0 * UZEOS_FB_STRIDE, pkt + 2u, UZEOS_FB_STRIDE);
        net_web_send_rel(pkt, (uint16_t)(2u + UZEOS_FB_STRIDE));
        y0++;
    }
    if (op == 'C') { net_send_op_pkt(WEB_STREAM_ID, 'c', NULL, 0u); sfx_play(SFX_PING); }
}
#define capture_screenshot() fb_send_rows('C', 0u, UZEOS_SCREEN_H)

static void ra_set_mode(uint8_t m) __attribute__((noinline));
static void ra_set_mode(uint8_t m) {
    ra_active = (m > 2u) ? 2u : m;
    ra_y = 0u; ra_inj_ev = 0u; ra_inj_prev = 0u;
    if (!ra_active) net_send_op_pkt(WEB_STREAM_ID, 'q', NULL, 0u);
    else fb_send_rows((uint8_t)('a' + ra_active - 1u), 0u, 0u);
}

/* Package / VCC / NetFS File Receive Staging (into SPI RAM UNFS_DATA_SPI) */
static char     net_rx_fname[13];
static uint8_t  net_rx_ftype = 0u;
static uint8_t  net_rx_active = 0u;
static uint8_t  net_rx_autorun = 0u;
static uint8_t  net_autorun_pending = 0u;
static uint8_t  net_cmd_dirty = 0u;
static uint8_t  net_rx_ack_cnt = 0u;
static char     net_x_buf[80];
static uint8_t  net_x_len = 0u;

static void net_web_send_cmd(uint8_t op, const char *arg, uint8_t max_len) __attribute__((noinline));
static void net_web_send_cmd(uint8_t op, const char *arg, uint8_t max_len) {
    net_ensure_web_stream();
    uint8_t n = arg ? (uint8_t)strlen(arg) : 0u;
    if (n > max_len) n = max_len;
    net_send_op_pkt(WEB_STREAM_ID, op, arg, n);
    web_loading = 1u;
}

#define net_pkg_list()         net_web_send_cmd('K', NULL, 0u)
#define net_pkg_install(pkg)   net_web_send_cmd('D', (pkg), 20u)
#define net_shell_cmd(cmdline) net_web_send_cmd('Q', (cmdline), 30u)

/* Stream SPI RAM UNFS_DATA_SPI (slen bytes) to Server (VCC compile or H:/ upload) */
static void net_stream_spi_upload(uint8_t start_op, const char *name, uint16_t slen, uint8_t end_op) __attribute__((noinline));
static void net_stream_spi_upload(uint8_t start_op, const char *name, uint16_t slen, uint8_t end_op) {
    net_web_send_cmd(start_op, name, 12u);
    char pkt[32];
    for (uint16_t off = 0u; off < slen; ) {
        uint8_t n = ((slen - off) > 28u) ? 28u : (uint8_t)(slen - off);
        pkt[0] = 'W';
        pkt[1] = (char)(off & 0xFFu);
        pkt[2] = (char)(off >> 8);
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(UNFS_DATA_SPI + off), pkt + 3, n);
        net_web_send_rel(pkt, (uint16_t)(3u + n));
        off = (uint16_t)(off + n);
    }
    net_send_op_pkt(WEB_STREAM_ID, end_op, NULL, 0u);
    web_loading = 1u;
}
#define net_vcc_compile(out_nm, slen) net_stream_spi_upload('V', (out_nm), (slen), 'R')
#define net_put_file(rem_nm, slen)    net_stream_spi_upload('U', (rem_nm), (slen), 'T')

static void net_on_web_packet(const uint8_t *p, uint16_t n) __attribute__((noinline));
static void net_on_web_packet(const uint8_t *p, uint16_t n) {
    if (!n) return;
    uint8_t op = p[0];
    switch (op) {
    case 'S':
        web_line_cnt = 0u; web_loading = 1u; net_rx_ack_cnt = 0u;
        net_pkt_push(1u, p, (uint8_t)n);
        break;
    case 'L':
        if (n > 1u) { web_line_cnt++; net_pkt_push(1u, p, (uint8_t)n); }
        break;
    case 'E':
        web_loading = 0u; net_rx_ack_cnt = 0u; net_x_len = 0u;
        return;
    case 'x': case 'X':
        if (n > 1u) {
            uint8_t l = (uint8_t)(n - 1u);
            if (net_x_len + l >= 79u) l = (uint8_t)(79u - net_x_len);
            if (l) { memcpy(net_x_buf + net_x_len, p + 1, l); net_x_len = (uint8_t)(net_x_len + l); }
            if (op == 'X') {
                net_x_buf[net_x_len] = 0;
                cmd_push_line(net_x_buf);
                net_x_len = 0u;
                net_cmd_dirty = 1u;
            }
        }
        break;
    case 'F':
        if (n > 2u) {
            net_rx_autorun = (uint8_t)(p[1] & 0x80u);
            net_rx_ftype = (uint8_t)(p[1] & 0x7Fu);
            uint8_t l = (uint8_t)(n - 2u);
            if (l > 12u) l = 12u;
            memcpy(net_rx_fname, p + 2, l);
            net_rx_fname[l] = 0;
            net_rx_active = 1u;
        }
        break;
    case 'B':
        if (n > 3u && net_rx_active) {
            uint16_t off = rd_u16_le(p + 1), dlen = (uint16_t)(n - 3u);
            if (off + dlen <= UNFS_BLK_SZ) UosSpiWrite(DOC_SPI_BANK, (uint16_t)(UNFS_DATA_SPI + off), p + 3, dlen);
        }
        break;
    case 'Z':
        if (n >= 3u && net_rx_active) {
            uint16_t flen = rd_u16_le(p + 1);
            net_rx_active = 0u;
            if (flen > UNFS_BLK_SZ) flen = UNFS_BLK_SZ;
            char msg[32];
            strcpy_P(msg, unfs_write_file_spi(net_rx_fname, net_rx_ftype, UNFS_DATA_SPI, flen) ? PSTR("Saved U:/") : PSTR("Staged "));
            strncat(msg, net_rx_fname, 12);
            cmd_push_line(msg);
            if (net_rx_autorun) { net_rx_autorun = 0u; net_autorun_pending = 1u; }
            net_cmd_dirty = 1u;
            net_rx_ack_cnt = 3u;
        }
        break;
    case 'P':
        if (n >= 2u + IMG_STRIDE && p[1] < IMG_H) {
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(IMG_SPI_ADDR + (uint16_t)p[1] * IMG_STRIDE), p + 2, IMG_STRIDE);
            if (p[1] == IMG_H - 1u) { img_dirty = 1u; web_img_dirty = 1u; }
        }
        break;
    case 'I':
        if (ra_active == 2u && n >= 3u) {
            if (p[1] == 1u && n >= 5u) {
                ra_inj_xl = p[2]; ra_inj_y = p[3]; ra_inj_btn = p[4];
                ra_inj_ev |= 1u;
            } else if (p[1] == 2u) {
                ra_inj_key = p[2]; ra_inj_mod = (n >= 4u) ? p[3] : 0u;
                ra_inj_ev |= 2u;
            }
        }
        return;
    }
    if (++net_rx_ack_cnt >= 3u) {
        net_rx_ack_cnt = 0u;
        net_send_op_pkt(WEB_STREAM_ID, 'A', NULL, 0u);
    }
}
