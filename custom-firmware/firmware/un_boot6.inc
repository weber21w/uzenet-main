/*
 * ESP8266 Firmware Integration Hook for Bootloader 6 Thin-Client (BL6-RPC v1).
 *
 * Included when CONFIG_UN_BOOT6_HOST is enabled.
 * Zero static DRAM when idle: allocates UnBoot6Host lazily upon detecting the
 * 4-byte 9600-baud AVR probe (1B 'B' 'L' '6') outside active AT/game sessions,
 * fences AT output, switches UART0 to 1,789,772 baud, and releases all heap
 * memory + restores 9600 baud cleanly upon OP_BOOT_APP or OP_BOOT_SD.
 */
#ifdef CONFIG_UN_BOOT6_HOST
#include <stdlib.h>
#include "un_boot6_host.h"

static UnBoot6Host *un_boot6_ctx;
#ifdef __XTENSA__
static UnBoot6RomEntry *un_boot6_roms;
static UnBoot6OnlineEntry *un_boot6_online;
#endif
static uint8_t un_boot6_probe_match;
static uint8_t un_boot6_pass[4];
static uint8_t un_boot6_pass_len, un_boot6_pass_pos;
static bool un_boot6_released;
static bool un_boot6_pa7_gate;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
static bool un_boot6_turbo_active;
static uint32_t un_boot6_vblank_t0;
static bool un_boot6_phase_valid;
static bool un_boot6_need_pace_gap;
#endif
static UnBoot6DeltaCache *un_boot6_delta_cache;
#define UN_BOOT6_IDLE_TIMEOUT_MS 15000u
static uint32_t un_boot6_last_rx_ms;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
static uint32_t un_boot6_rx_tout_saved;
static bool un_boot6_rx_tout_active;
#ifdef CONFIG_UN_RELAY
static bool un_boot6_ps_active;
#endif
#endif

/* Optional external/SDK network transports (RUCAT3 HTTPS + Room Tunnel 5). */
static int (*un_boot6_http_hook)(void *ctx, const char *path, uint32_t offset,
                                 uint8_t *dst, size_t len, uint32_t *out_total);
static int (*un_boot6_t5_send_hook)(void *ctx, const uint8_t *payload, size_t len);
static int (*un_boot6_t5_recv_hook)(void *ctx, uint8_t *dst, size_t cap);
static void *un_boot6_net_ctx;

#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
#include "tcpip_adapter.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#ifndef CONFIG_UN_BOOT6_UPDATER_URL
#define CONFIG_UN_BOOT6_UPDATER_URL "http://uzenet.us/api/roms/updater/"
#endif

/* Minimal sequential lwIP HTTP/1.1 Range stream for public RUCAT3 downloads.
 * Avoids linking esp_http_client / http_parser (~22 KiB flash on 1 MiB) and
 * uses zero heap buffers while keeping one open TCP stream per file. */
static int un_boot6_http_fd = -1;
static char un_boot6_http_path[24];
static uint32_t un_boot6_http_pos;
static uint32_t un_boot6_http_end;
static bool un_boot6_http_open;
/* Single-threaded under un_rx_lock + un_tx_lock; keep off un_worker stack! */
static char un_boot6_http_req[224];

static void un_boot6_esp_http_close(bool free_handle)
{
    (void)free_handle;
    if (un_boot6_http_fd >= 0) {
        lwip_close(un_boot6_http_fd);
        un_boot6_http_fd = -1;
    }
    un_boot6_http_open = false;
    un_boot6_http_path[0] = '\0';
    un_boot6_http_pos = 0u;
    un_boot6_http_end = 0u;
}

static bool un_boot6_esp_http_open_at(const char *path, uint32_t offset, uint32_t *out_total)
{
    tcpip_adapter_ip_info_t ip;
    memset(&ip, 0, sizeof(ip));
    if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ip) != ESP_OK || ip.ip.addr == 0u) {
        return false;
    }
    un_boot6_esp_http_close(true);

    bool is_https = false;
    char host[64], port[8];
    const char *prefix = NULL;
    if (!un_http_parse_url(CONFIG_UN_BOOT6_UPDATER_URL, &is_https, host, port, &prefix) || is_https) {
        return false;
    }
    size_t pre_len = strlen(prefix);
    const char *sep = (pre_len > 0u && prefix[pre_len - 1u] == '/') ? "" : "/";

    int fd = un_http_tcp_connect(host, port, 5);
    if (fd < 0) {
        return false;
    }

    int rlen;
    if (offset > 0u) {
        rlen = snprintf(un_boot6_http_req, sizeof(un_boot6_http_req),
                        "GET %s%s%s HTTP/1.1\r\nHost: %s\r\nRange: bytes=%lu-\r\nConnection: close\r\n\r\n",
                        prefix, sep, path, host, (unsigned long)offset);
    } else {
        rlen = snprintf(un_boot6_http_req, sizeof(un_boot6_http_req),
                        "GET %s%s%s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",
                        prefix, sep, path, host);
    }
    int st = 0;
    uint32_t clen = 0u;
    bool have_clen = false;
    if (rlen <= 0 || (size_t)rlen >= sizeof(un_boot6_http_req) ||
        !un_http_io_write_all(fd, NULL, un_boot6_http_req, (size_t)rlen) ||
        !un_http_read_resp_hdrs(fd, NULL, &st, &clen, &have_clen) ||
        (offset == 0u && st != 200 && st != 206) || (offset > 0u && st != 206)) {
        lwip_close(fd);
        return false;
    }
    if (out_total && have_clen && clen > 0u) {
        *out_total = offset + clen;
    }

    un_boot6_http_fd = fd;
    strncpy(un_boot6_http_path, path, sizeof(un_boot6_http_path) - 1u);
    un_boot6_http_path[sizeof(un_boot6_http_path) - 1u] = '\0';
    un_boot6_http_pos = offset;
    un_boot6_http_end = (have_clen && clen > 0u) ? (offset + clen) : 0xFFFFFFFFu;
    un_boot6_http_open = true;
    return true;
}

static int un_boot6_esp_http_range(void *ctx, const char *path, uint32_t offset,
                                   uint8_t *dst, size_t len, uint32_t *out_total)
{
    (void)ctx;
    if (!path || !dst || len == 0u) {
        return -1;
    }
#if defined(CONFIG_IDF_TARGET_ESP8266)
    /* Blocking network I/O spans multiple NTSC frames -> invalidate VBlank phase */
    un_boot6_phase_valid = false;
#endif

    for (uint8_t attempt = 0u; attempt < 2u; ++attempt) {
        bool stream_match = un_boot6_http_open && un_boot6_http_fd >= 0 &&
                            strcmp(un_boot6_http_path, path) == 0 &&
                            un_boot6_http_pos == offset;
        if (!stream_match) {
            if (!un_boot6_esp_http_open_at(path, offset, out_total)) {
                return -1;
            }
        } else if (out_total && un_boot6_http_end != 0xFFFFFFFFu) {
            *out_total = un_boot6_http_end;
        }

        size_t have = 0u;
        while (have < len && un_boot6_http_pos < un_boot6_http_end) {
            size_t want = len - have;
            if (un_boot6_http_end != 0xFFFFFFFFu) {
                uint32_t rem = un_boot6_http_end - un_boot6_http_pos;
                if (want > (size_t)rem) {
                    want = (size_t)rem;
                }
            }
            int r = lwip_recv(un_boot6_http_fd, dst + have, want, 0);
            if (r <= 0) {
                break;
            }
            have += (size_t)r;
            un_boot6_http_pos += (uint32_t)r;
        }

        if (have > 0u) {
            if (un_boot6_http_end != 0xFFFFFFFFu && un_boot6_http_pos >= un_boot6_http_end) {
                un_boot6_esp_http_close(true);
            }
            return (int)have;
        }

        un_boot6_esp_http_close(true);
    }
    return -1;
}
#endif

#if !defined(UN_NET_HOST_TEST)
#include "nvs.h"
#include "tcpip_adapter.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include <fcntl.h>
#include <errno.h>

static void un_boot6_default_prefs(UnBoot6Prefs *p)
{
    memset(p, 0, sizeof(*p));
    p->magic = BL6_PREFS_MAGIC;
    p->version = BL6_PREFS_VERSION;
    p->theme_preset = BL6_THEME_DEFAULT;
    p->sfx_mode = BL6_SFX_MODE_SFX;
    p->custom_fg = 0xFFu;
    p->custom_bg = 0x00u;
    p->custom_accent = 0xF8u;
}

static bool un_boot6_nvs_load_prefs(void *ctx, UnBoot6Prefs *out)
{
    (void)ctx;
    if (!out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    nvs_handle_t nh = 0;
    if (nvs_open("un_boot6", NVS_READONLY, &nh) != ESP_OK) {
        return false;
    }
    size_t sz = sizeof(*out);
    esp_err_t err = nvs_get_blob(nh, "prefs", out, &sz);
    nvs_close(nh);
    return (err == ESP_OK && sz >= offsetof(UnBoot6Prefs, lan_push));
}

/* RAM-only one-shot handoff buffers (survive AVR reboot/reset with 0 flash writes!) */
static char un_boot6_ram_return[13];
static char un_boot6_ram_boot[24];

static bool un_boot6_nvs_save_prefs(void *ctx, const UnBoot6Prefs *in)
{
    (void)ctx;
    if (!in) {
        return false;
    }
    nvs_handle_t nh = 0;
    if (nvs_open("un_boot6", NVS_READWRITE, &nh) != ESP_OK) {
        return false;
    }
    /* Skip NVS flash write completely when prefs blob is unchanged! */
    UnBoot6Prefs cur;
    size_t sz = sizeof(cur);
    if (nvs_get_blob(nh, "prefs", &cur, &sz) == ESP_OK &&
        sz == sizeof(*in) && memcmp(&cur, in, sizeof(*in)) == 0) {
        nvs_close(nh);
        return true;
    }
    esp_err_t err = nvs_set_blob(nh, "prefs", in, sizeof(*in));
    if (err == ESP_OK) {
        err = nvs_commit(nh);
    }
    nvs_close(nh);
    return (err == ESP_OK);
}

static bool un_boot6_sanitize_83(const char *src, char dst[13])
{
    size_t n = 0u;
    while (src[n] != '\0') {
        unsigned char c = (unsigned char)src[n];
        if (n >= 12u) {
            return false;
        }
        if (c >= 'a' && c <= 'z') {
            c = (unsigned char)(c - 32u);
        }
        bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '.' || c == '_' || c == '-';
        if (!ok) {
            return false;
        }
        dst[n++] = (char)c;
    }
    dst[n] = '\0';
    return true;
}

static bool un_boot6_sanitize_target(const char *src, char dst[24])
{
    size_t n = 0u;
    while (src[n] != '\0') {
        unsigned char c = (unsigned char)src[n];
        if (n >= 23u) {
            return false;
        }
        if (c >= 'a' && c <= 'z') {
            c = (unsigned char)(c - 32u);
        }
        bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '.' || c == '_' || c == '-' || c == '@' || c == ':' || c == '/';
        if (!ok) {
            return false;
        }
        dst[n++] = (char)c;
    }
    dst[n] = '\0';
    return true;
}

static void un_boot6_load_or_default(UnBoot6Prefs *p)
{
    if (!un_boot6_nvs_load_prefs(NULL, p) || p->magic != BL6_PREFS_MAGIC ||
        p->version < 1u || p->version > BL6_PREFS_VERSION) {
        un_boot6_default_prefs(p);
    }
    p->magic = BL6_PREFS_MAGIC;
    p->version = BL6_PREFS_VERSION;
    p->return_rom[12] = '\0';
}

/* Bootloader 6 return/boot/presence/theme/push preferences are served via binary
 * COPROC_CMD_SYS_CTL (un_sys_ctl.inc). */

/* Opt-in LAN Dev Push TCP/HTTP listener on port 6060 (active only while BL6 open + lan_push=1).
 * Terse build-script endpoints:
 *   GET  /s                 -> 200 {"ok":1,"sd":<0|1>,"ip":"<ip>"}
 *   POST /p[?f=NAME.UZE]    -> Content-Length required, optional C:<crc32hex>, T:<title>
 *                              200 {"ok":1,"w":<written>,"u":<unchanged>}
 *                              400 {"ok":0,"e":"<err>"} */
static int un_boot6_lan_srv = -1;
static int un_boot6_lan_cli = -1;
static uint8_t *un_boot6_lan_pre;
static uint16_t un_boot6_lan_pre_pos;
static uint16_t un_boot6_lan_pre_len;
static bool un_boot6_lan_lz4;
static uint8_t *un_boot6_lan_lz4_buf;

static void un_boot6_lan_refresh_ip(UnBoot6Host *h)
{
    if (!h) {
        return;
    }
    tcpip_adapter_ip_info_t info;
    memset(&info, 0, sizeof(info));
    if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &info) == ESP_OK && info.ip.addr != 0u) {
        uint32_t a = info.ip.addr;
        char ipbuf[16];
        snprintf(ipbuf, sizeof(ipbuf), "%u.%u.%u.%u",
                 (unsigned)(a & 0xFFu), (unsigned)((a >> 8) & 0xFFu),
                 (unsigned)((a >> 16) & 0xFFu), (unsigned)((a >> 24) & 0xFFu));
        un_boot6_set_lan_ip(h, ipbuf);
    }
}

static void un_boot6_lan_close_client(void)
{
    if (un_boot6_lan_cli >= 0) {
        close(un_boot6_lan_cli);
        un_boot6_lan_cli = -1;
    }
    if (un_boot6_lan_pre) {
        free(un_boot6_lan_pre);
        un_boot6_lan_pre = NULL;
    }
    if (un_boot6_lan_lz4_buf) {
        free(un_boot6_lan_lz4_buf);
        un_boot6_lan_lz4_buf = NULL;
    }
    un_boot6_lan_lz4 = false;
    un_boot6_lan_pre_pos = 0u;
    un_boot6_lan_pre_len = 0u;
}

static void un_boot6_lan_close_all(void)
{
    un_boot6_lan_close_client();
    if (un_boot6_lan_srv >= 0) {
        close(un_boot6_lan_srv);
        un_boot6_lan_srv = -1;
    }
}

static bool un_boot6_lan_ensure_listen(void)
{
    if (un_boot6_lan_srv >= 0) {
        return true;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return false;
    }
    int one = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) {
        (void)fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(BL6_LAN_PUSH_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(fd, 1) != 0) {
        close(fd);
        return false;
    }
    un_boot6_lan_srv = fd;
    return true;
}

static void un_boot6_lan_send_str(int fd, const char *s)
{
    size_t len = strlen(s);
    size_t off = 0u;
    while (off < len) {
        int w = send(fd, s + off, len - off, 0);
        if (w <= 0) {
            break;
        }
        off += (size_t)w;
    }
}

/* Uses shared un_strncaseeq from un_esp.inc */

static bool un_boot6_lan_poll(void *ctx, UnBoot6LanReq *out_req)
{
    (void)ctx;
    if (!out_req || !un_boot6_ctx || !un_boot6_ctx->lan_push) {
        return false;
    }
    if (!un_boot6_ctx->lan_ip[0]) {
        un_boot6_lan_refresh_ip(un_boot6_ctx);
    }
    if (!un_boot6_lan_ensure_listen()) {
        return false;
    }
    struct sockaddr_in peer;
    socklen_t plen = sizeof(peer);
    int cli = accept(un_boot6_lan_srv, (struct sockaddr *)&peer, &plen);
    if (cli < 0) {
        return false;
    }

    struct timeval tv;
    tv.tv_sec = 3;
    tv.tv_usec = 0;
    (void)setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    (void)setsockopt(cli, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    un_boot6_lan_close_client();
    un_boot6_lan_pre = (uint8_t *)malloc(512u);
    if (!un_boot6_lan_pre) {
        close(cli);
        return false;
    }

    size_t got = 0u;
    size_t hdr_end = 0u;
    while (got < 511u) {
        int r = recv(cli, (char *)un_boot6_lan_pre + got, 511u - got, 0);
        if (r <= 0) {
            break;
        }
        got += (size_t)r;
        un_boot6_lan_pre[got] = '\0';
        char *sep = strstr((char *)un_boot6_lan_pre, "\r\n\r\n");
        if (sep) {
            hdr_end = (size_t)(sep - (char *)un_boot6_lan_pre) + 4u;
            break;
        }
    }
    if (hdr_end == 0u) {
        un_boot6_lan_send_str(cli, "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n");
        close(cli);
        un_boot6_lan_close_client();
        return false;
    }

    char *hdr = (char *)un_boot6_lan_pre;
    /* Terse status endpoint: GET /s */
    if (hdr[0] == 'G' && hdr[1] == 'E' && hdr[2] == 'T' && hdr[3] == ' ' &&
        hdr[4] == '/' && hdr[5] == 's' && (hdr[6] == ' ' || hdr[6] == '?')) {
        /* Reuse heap-allocated un_boot6_lan_pre[512] to avoid stack bloat in un_worker */
        snprintf(hdr, 512u,
                 "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n"
                 "{\"ok\":1,\"sd\":%u,\"ip\":\"%s\",\"lz4\":%u}\n",
                 un_boot6_ctx->sd_ok ? 1u : 0u, un_boot6_ctx->lan_ip,
#ifdef CONFIG_UN_COPROC
                 1u
#else
                 0u
#endif
                 );
        un_boot6_lan_send_str(cli, hdr);
        close(cli);
        un_boot6_lan_close_client();
        return false;
    }

    /* Terse push endpoint: POST /p or POST /p?f=NAME.UZE */
    if (strncmp(hdr, "POST /p", 7u) != 0 || (hdr[7] != ' ' && hdr[7] != '?')) {
        un_boot6_lan_send_str(cli, "HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n");
        close(cli);
        un_boot6_lan_close_client();
        return false;
    }

    memset(out_req, 0, sizeof(*out_req));
    /* Optional ?f=NAME.UZE query param */
    if (hdr[7] == '?') {
        char *sp = strchr(hdr + 8, ' ');
        char *q = hdr + 8;
        if (sp && q[0] == 'f' && q[1] == '=') {
            q += 2u;
            char raw[16];
            size_t rn = 0u;
            while (q < sp && *q != '&' && rn + 1u < sizeof(raw)) {
                raw[rn++] = *q++;
            }
            raw[rn] = '\0';
            if (rn == 0u || !un_boot6_sanitize_83(raw, out_req->save_name)) {
                un_boot6_lan_send_str(cli,
                    "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n"
                    "{\"ok\":0,\"e\":\"bad name\"}\n");
                close(cli);
                un_boot6_lan_close_client();
                return false;
            }
        }
    }

    /* Parse Content-Length, optional C:<hex_crc32>, T:<title>, Z:1 (chunked LZ4), U:<raw_len> */
    uint32_t clen = 0u;
    uint32_t ulen = 0u;
    bool use_lz4 = false;
    char *line = strstr(hdr, "\r\n");
    while (line && (size_t)(line - hdr) + 2u < hdr_end) {
        line += 2u;
        char *eol = strstr(line, "\r\n");
        if (!eol || eol == line) {
            break;
        }
        size_t llen = (size_t)(eol - line);
        if (llen > 15u && un_strncaseeq(line, "Content-Length:", 15u)) {
            const char *v = line + 15u;
            while (v < eol && *v == ' ') v++;
            clen = (uint32_t)strtoul(v, NULL, 10);
        } else if (llen > 2u && (line[0] == 'C' || line[0] == 'c') && line[1] == ':') {
            const char *v = line + 2u;
            while (v < eol && *v == ' ') v++;
            out_req->crc32 = (uint32_t)strtoul(v, NULL, 16);
        } else if (llen > 2u && (line[0] == 'T' || line[0] == 't') && line[1] == ':') {
            const char *v = line + 2u;
            while (v < eol && *v == ' ') v++;
            size_t tn = (size_t)(eol - v);
            if (tn > 28u) tn = 28u;
            memcpy(out_req->title, v, tn);
            out_req->title[tn] = '\0';
        } else if (llen > 2u && (line[0] == 'Z' || line[0] == 'z') && line[1] == ':') {
            const char *v = line + 2u;
            while (v < eol && *v == ' ') v++;
            use_lz4 = (v < eol && *v == '1');
        } else if (llen > 2u && (line[0] == 'U' || line[0] == 'u') && line[1] == ':') {
            const char *v = line + 2u;
            while (v < eol && *v == ' ') v++;
            ulen = (uint32_t)strtoul(v, NULL, 10);
        } else if (llen >= 7u && un_strncaseeq(line, "Expect:", 7u)) {
            un_boot6_lan_send_str(cli, "HTTP/1.1 100 Continue\r\n\r\n");
        }
        line = eol;
    }

    if (clen == 0u || (use_lz4 && ulen == 0u)) {
        un_boot6_lan_send_str(cli,
            "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n"
            "{\"ok\":0,\"e\":\"no len\"}\n");
        close(cli);
        un_boot6_lan_close_client();
        return false;
    }
#ifdef CONFIG_UN_COPROC
    if (use_lz4) {
        un_boot6_lan_lz4_buf = (uint8_t *)malloc(544u);
        if (!un_boot6_lan_lz4_buf) {
            un_boot6_lan_send_str(cli,
                "HTTP/1.1 503 Busy\r\nConnection: close\r\n\r\n"
                "{\"ok\":0,\"e\":\"oom\"}\n");
            close(cli);
            un_boot6_lan_close_client();
            return false;
        }
        un_boot6_lan_lz4 = true;
    }
#else
    if (use_lz4) {
        un_boot6_lan_send_str(cli,
            "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n"
            "{\"ok\":0,\"e\":\"no lz4\"}\n");
        close(cli);
        un_boot6_lan_close_client();
        return false;
    }
#endif

    out_req->size = use_lz4 ? ulen : clen;
    un_boot6_lan_cli = cli;
    un_boot6_lan_pre_pos = (uint16_t)hdr_end;
    un_boot6_lan_pre_len = (uint16_t)got;
    return true;
}

static int un_boot6_lan_read_raw(uint8_t *dst, size_t len)
{
    size_t have = 0u;
    if (un_boot6_lan_pre && un_boot6_lan_pre_pos < un_boot6_lan_pre_len) {
        size_t avail = (size_t)(un_boot6_lan_pre_len - un_boot6_lan_pre_pos);
        size_t take = avail < len ? avail : len;
        memcpy(dst, un_boot6_lan_pre + un_boot6_lan_pre_pos, take);
        un_boot6_lan_pre_pos = (uint16_t)(un_boot6_lan_pre_pos + (uint16_t)take);
        have += take;
    }
    while (have < len) {
        int r = recv(un_boot6_lan_cli, (char *)dst + have, len - have, 0);
        if (r <= 0) {
            return -1;
        }
        have += (size_t)r;
    }
    return (int)have;
}

static int un_boot6_lan_read(void *ctx, uint32_t offset, uint8_t *dst, size_t len)
{
    (void)ctx;
    (void)offset;
    if (un_boot6_lan_cli < 0 || !dst || len == 0u) {
        return -1;
    }
#ifdef CONFIG_UN_COPROC
    if (un_boot6_lan_lz4) {
        uint8_t hdr2[2];
        if (!un_boot6_lan_lz4_buf || un_boot6_lan_read_raw(hdr2, 2u) != 2) {
            return -1;
        }
        uint16_t flen = (uint16_t)hdr2[0] | ((uint16_t)hdr2[1] << 8);
        if (flen == 0u || flen > 544u) {
            return -1;
        }
        if (un_boot6_lan_read_raw(un_boot6_lan_lz4_buf, flen) != (int)flen) {
            return -1;
        }
        int dec = coproc_lz4_decompress_block(un_boot6_lan_lz4_buf, flen, dst, (uint32_t)len);
        return (dec == (int)len) ? dec : -1;
    }
#endif
    return un_boot6_lan_read_raw(dst, len);
}

static void un_boot6_lan_finish(void *ctx, bool ok, uint16_t pages_written,
                                uint16_t pages_unchanged, const char *err_msg)
{
    (void)ctx;
    if (un_boot6_lan_cli >= 0) {
        char fallback[112];
        char *resp = un_boot6_lan_pre ? (char *)un_boot6_lan_pre : fallback;
        size_t rcap = un_boot6_lan_pre ? 512u : sizeof(fallback);
        if (ok) {
            snprintf(resp, rcap,
                     "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n"
                     "{\"ok\":1,\"w\":%u,\"u\":%u}\n",
                     (unsigned)pages_written, (unsigned)pages_unchanged);
        } else {
            snprintf(resp, rcap,
                     "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n"
                     "{\"ok\":0,\"e\":\"%.40s\"}\n",
                     (err_msg && err_msg[0]) ? err_msg : "fail");
        }
        un_boot6_lan_send_str(un_boot6_lan_cli, resp);
    }
    un_boot6_lan_close_client();
}
#endif

static bool un_boot6_owned(void)
{
    return un_boot6_ctx != NULL && un_boot6_ctx->state != BL6_STATE_RELEASED;
}

static bool un_boot6_eligible(void)
{
    uint32_t baud = 0;
    return
#ifdef CONFIG_UN_RELAY
        !un_capture &&
#endif
#ifdef CONFIG_UN_BOOT_STREAM
        !un_boot_owned() &&
#endif
        !un_session.active &&
        uart_get_baudrate(esp_at_uart_port, &baud) == ESP_OK &&
        baud >= 9200u && baud <= 10000u;
}

static void un_boot6_io_tx(void *ctx, const uint8_t *data, size_t len)
{
    (void)ctx;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    if (un_boot6_pa7_gate) {
        /* NTSC VBlank-aware 1.79 Mbps TX with automatic VSYNC hazard guard and
         * scanline-safe fallback pacing when phase is unknown (post-SD/HTTP).
         *
         * Bootloader 6 AVR raster timing from frame_end (WaitVsync return):
         *   0.00..0.40 ms: PA7=HIGH (ReadJoypad32 + 8 B TICK TX -> PA7 falls LOW)
         *   0.40..1.59 ms: Pre-VSYNC VBlank (6.3 us HSYNCs -> 100% 1.79M safe)
         *   1.59..2.16 ms: VSYNC (58.5 us blind + 18 x 31.8 us bl6_rx_poll -> HAZARD)
         *   2.16..4.45 ms: Post-VSYNC VBlank (6.3 us HSYNCs -> 100% 1.79M safe)
         *   4.45..16.65ms: Active Video (192 x 63.55 us bl6_rx_poll -> max 1 B/110 us)
         * During BL6_VFLAG_BLANK_PROG, active video is off except 8 lines of
         * Thin_Progress_Bar (49.1 us blind @ t=14.36..14.87 ms) + VSYNC. */
        const uint8_t *p = data;
        bool blank_prog = (un_boot6_ctx != NULL) &&
            ((un_boot6_ctx->ui_ctrl[BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG) != 0u);
        while (len > 0u) {
            uint32_t wait_us = 0u;
            bool saw_high = false;
            bool yielded = false;
            while (gpio_get_level(UN_ENTRY_GPIO) && wait_us < 40000u) {
                saw_high = true;
                ets_delay_us(16u);
                wait_us += 16u;
                if (!yielded && wait_us >= 20000u) {
                    yielded = true;
                    vTaskDelay(1);
                }
            }
            uint32_t now = (uint32_t)un_diag_time_us();
            if (saw_high && !gpio_get_level(UN_ENTRY_GPIO)) {
                un_boot6_vblank_t0 = now;
                un_boot6_phase_valid = true;
                un_boot6_need_pace_gap = false;
            }
            int32_t dt_s = (int32_t)(now - un_boot6_vblank_t0);
            bool fast_ok = false;

            if (!blank_prog) {
                if (un_boot6_phase_valid && dt_s >= 0 && dt_s < 3250) {
                    if (dt_s >= 650 && dt_s < 1900) {
                        uint32_t fw = 0u;
                        while (((READ_PERI_REG(UART_STATUS(esp_at_uart_port)) >> UART_TXFIFO_CNT_S) & UART_TXFIFO_CNT) > 0u &&
                               fw < 5000u) {
                            ets_delay_us(5u);
                            fw += 5u;
                        }
                        uint32_t gw = 0u;
                        while (gw < 1400u) {
                            int32_t cur = (int32_t)((uint32_t)un_diag_time_us() - un_boot6_vblank_t0);
                            if (cur >= 1900) break;
                            ets_delay_us(20u);
                            gw += 20u;
                        }
                    }
                    fast_ok = true;
                }
            } else if (un_boot6_phase_valid && dt_s >= 0 && dt_s < 120000) {
                uint32_t dt_mod = (uint32_t)dt_s % 16651u;
                if ((dt_mod >= 650u && dt_mod < 1900u) || (dt_mod >= 13650u && dt_mod < 14650u)) {
                    uint32_t fw = 0u;
                    while (((READ_PERI_REG(UART_STATUS(esp_at_uart_port)) >> UART_TXFIFO_CNT_S) & UART_TXFIFO_CNT) > 0u &&
                           fw < 5000u) {
                        ets_delay_us(5u);
                        fw += 5u;
                    }
                    uint32_t target = (dt_mod < 1900u) ? 1900u : 14650u;
                    uint32_t guard = 0u;
                    while (guard < 1400u) {
                        int32_t cur = (int32_t)((uint32_t)un_diag_time_us() - un_boot6_vblank_t0);
                        if (cur < 0 || ((uint32_t)cur % 16651u) >= target) break;
                        ets_delay_us(20u);
                        guard += 20u;
                    }
                }
                fast_ok = true;
            }

            if (fast_ok) {
                /* Keep >= 12 us byte spacing (~83 KB/s) at 1.79 Mbps wire baud so
                 * ATmega644 2-byte UDR0 holds ~24 us (>3x the 7.26 us BL6 VBlank
                 * HSYNC + bl6_rx_ring pop worst-case), guaranteeing 0 DOR0 at any
                 * HSYNC phase while AVR->ESP OP_SD_READ stays full 1.79 Mbps! */
                uint32_t fwait = 0u;
                while (((READ_PERI_REG(UART_STATUS(esp_at_uart_port)) >> UART_TXFIFO_CNT_S) & UART_TXFIFO_CNT) > 0u &&
                       fwait < 20000u) {
                    ets_delay_us(5u);
                    fwait += 5u;
                }
                if (un_boot6_need_pace_gap) {
                    ets_delay_us(12u);
                }
                int32_t n = uart_tx_chars(esp_at_uart_port, (const char *)p, 1u);
                if (n <= 0) n = at_port_write_data((uint8_t *)p, 1);
                if (n <= 0) break;
                p += n;
                len -= (size_t)n;
                un_boot6_need_pace_gap = true;
            } else {
                /* Active video or unknown NTSC phase: space single bytes with pure
                 * hardware CCOUNT ets_delay_us (immune to esp_timer tick rollovers):
                 * 110 us > 63.55 us scanline poll, > 58.5 us VSYNC blind, and
                 * <= 110 B per 12.2 ms active video (< 127 B bl6_rx_ring capacity). */
                uint32_t pace_us = blank_prog ? 72u : 110u;
                if (un_boot6_need_pace_gap) {
                    uint32_t fwait = 0u;
                    while (((READ_PERI_REG(UART_STATUS(esp_at_uart_port)) >> UART_TXFIFO_CNT_S) & UART_TXFIFO_CNT) > 0u &&
                           fwait < 20000u) {
                        ets_delay_us(5u);
                        fwait += 5u;
                    }
                    ets_delay_us(pace_us);
                }
                int32_t n = uart_tx_chars(esp_at_uart_port, (const char *)p, 1u);
                if (n <= 0) n = at_port_write_data((uint8_t *)p, 1);
                if (n <= 0) break;
                p += n;
                len -= (size_t)n;
                un_boot6_need_pace_gap = true;
            }
        }
        return;
    }
#endif
    un_uart_tx_bytes(data, len, un_boot6_pa7_gate);
}

#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
static void un_boot6_io_set_pa7_gate(void *ctx, bool enabled)
{
    (void)ctx;
    un_boot6_pa7_gate = enabled;
}
#endif

#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && defined(CONFIG_UN_COPROC)
static bool un_boot6_sys_info(void *ctx, bool check_pki, UnBoot6SysInfo *out)
{
    (void)ctx;
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->fw_build = UN_BUILD_ID;

    coproc_cmd_sys_ctl_t cmd;
    uint8_t st = 0u;
    uint16_t rlen = 0u;

    /* Wi-Fi status (reuses ucp_sys_ctl COPROC_SYS_WIFI_INFO) */
    coproc_sys_wifi_info_t wi;
    memset(&cmd, 0, sizeof(cmd));
    cmd.op = COPROC_SYS_WIFI_INFO;
    if (ucp_sys_ctl(NULL, &cmd, NULL, 0u, &st, (uint8_t *)&wi, sizeof(wi), &rlen) == 0 &&
        rlen == sizeof(wi)) {
        out->wifi_connected = wi.connected;
        out->rssi = wi.rssi;
        out->ip4 = wi.ip4;
        uint8_t n = wi.ssid_len < 32u ? wi.ssid_len : 32u;
        memcpy(out->ssid, wi.ssid, n);
        out->ssid[n] = '\0';
    }

    /* Boot-time NTP local clock (reuses ucp_clock_io) */
    coproc_rsp_clock_t clk;
    if (ucp_clock_io(NULL, NULL, &clk) == 0 && (clk.flags & COPROC_CLK_FLAG_SYNCED)) {
        out->time_valid = 1u;
        out->hour = clk.hour;
        out->minute = clk.minute;
    }

    /* Crash record (reuses COPROC_SYS_CRASH_GET) */
    coproc_sys_crash_t cr;
    cmd.op = COPROC_SYS_CRASH_GET;
    if (ucp_sys_ctl(NULL, &cmd, NULL, 0u, &st, (uint8_t *)&cr, sizeof(cr), &rlen) == 0 &&
        rlen == sizeof(cr)) {
        out->reset_reason = cr.reset_reason;
        if (cr.valid) {
            out->crash_present = 1u;
            snprintf(out->crash_summary, sizeof(out->crash_summary),
                     "C%u PC:%08lX", (unsigned)cr.exccause, (unsigned long)cr.pc);
        }
    }

    /* SoftAP LAN Room status (reuses COPROC_SYS_ROOM_CTL query) */
    coproc_sys_room_info_t ri;
    cmd.op = COPROC_SYS_ROOM_CTL;
    cmd.flags = 0xFFu;
    if (ucp_sys_ctl(NULL, &cmd, NULL, 0u, &st, (uint8_t *)&ri, sizeof(ri), &rlen) == 0 &&
        rlen == sizeof(ri)) {
        out->softap_room = ri.mode;
    }

    /* PKI partition verification (only when explicitly requested by Diagnostics view) */
    if (check_pki) {
        out->pki_checked = 1u;
        for (uint8_t s = 0u; s < 3u; ++s) {
            coproc_sys_pki_info_t pi;
            cmd.op = COPROC_SYS_PKI_INFO;
            cmd.flags = s;
            if (ucp_sys_ctl(NULL, &cmd, NULL, 0u, &st, (uint8_t *)&pi, sizeof(pi), &rlen) == 0 &&
                rlen == sizeof(pi) && pi.valid_hdr && pi.valid_pem) {
                out->pki_mask |= (uint8_t)(1u << s);
            }
        }
    }
    return true;
}

static bool un_boot6_sys_action(void *ctx, uint8_t action, const char *arg1, const char *arg2,
                                char *out_msg, size_t cap)
{
    (void)ctx;
    coproc_cmd_sys_ctl_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    uint8_t st = 0u;
    uint16_t rlen = 0u;

    if (action == BL6_SYS_ACT_LINK_TEST) {
        coproc_sys_link_test_t lt;
        cmd.op = COPROC_SYS_LINK_TEST;
        if (ucp_sys_ctl(NULL, &cmd, NULL, 0u, &st, (uint8_t *)&lt, sizeof(lt), &rlen) == 0 &&
            rlen == sizeof(lt)) {
            if (lt.stage == COPROC_LINK_TEST_OK) {
                snprintf(out_msg, cap, "LINK OK (%ums)", (unsigned)lt.elapsed_ms);
                return true;
            }
            snprintf(out_msg, cap, "LINK FAIL ST=%u E=%d", (unsigned)lt.stage, (int)lt.tls_err);
            return false;
        }
        snprintf(out_msg, cap, "LINK TEST BUSY/FAIL");
        return false;
    }
    if (action == BL6_SYS_ACT_CRASH_CLEAR) {
        cmd.op = COPROC_SYS_CRASH_CLEAR;
        (void)ucp_sys_ctl(NULL, &cmd, NULL, 0u, &st, NULL, 0u, &rlen);
        snprintf(out_msg, cap, "CRASH RECORD CLEARED");
        return true;
    }
    if (action == BL6_SYS_ACT_ROOM_TOGGLE) {
        coproc_sys_room_info_t ri;
        memset(&ri, 0, sizeof(ri));
        cmd.op = COPROC_SYS_ROOM_CTL;
        cmd.flags = 0xFFu;
        (void)ucp_sys_ctl(NULL, &cmd, NULL, 0u, &st, (uint8_t *)&ri, sizeof(ri), &rlen);
        /* Cycle: OFF (0) -> AUTO (3) -> HOST (1) -> JOIN (2) -> OFF (0). */
        uint8_t next = (ri.mode == 0u) ? 3u
                     : (ri.mode == 3u) ? 1u
                     : (ri.mode == 1u) ? 2u
                     : 0u;
        cmd.flags = next;
        uint8_t slot0 = 0u;
        int rc = ucp_sys_ctl(NULL, &cmd, &slot0, 1u, &st, (uint8_t *)&ri, sizeof(ri), &rlen);
        if (rc == 0) {
            snprintf(out_msg, cap, "LAN ROOM: %s",
                     next == 0u ? "OFF" : (next == 1u ? "HOST" : (next == 2u ? "JOIN" : "AUTO")));
            return true;
        }
        snprintf(out_msg, cap, "LAN ROOM UNSUPPORTED");
        return false;
    }
    if (action == BL6_SYS_ACT_WIFI_JOIN) {
        if (!arg1 || !arg1[0]) {
            snprintf(out_msg, cap, "SSID REQUIRED");
            return false;
        }
        size_t slen = strnlen(arg1, 32u);
        size_t plen = arg2 ? strnlen(arg2, 64u) : 0u;
        uint8_t buf[98];
        buf[0] = (uint8_t)slen;
        buf[1] = (uint8_t)plen;
        memcpy(buf + 2u, arg1, slen);
        if (plen) memcpy(buf + 2u + slen, arg2, plen);
        cmd.op = COPROC_SYS_WIFI_JOIN;
        cmd.flags = 1u; /* Persist to flash */
        int rc = ucp_sys_ctl(NULL, &cmd, buf, (uint16_t)(2u + slen + plen), &st, NULL, 0u, &rlen);
        snprintf(out_msg, cap, rc == 0 ? "JOINING %.20s..." : "WIFI JOIN FAILED", arg1);
        return (rc == 0);
    }
    return false;
}
#endif

#if defined(UN_COPROC_FLASH_CACHE_ESP8266) && !defined(UN_NET_HOST_TEST)
/* 2/4 MiB UZFC upper-flash [ONLINE] ROM cache (0 B compiled on 1 MiB builds) */
static uint32_t un_boot6_uzfc_rd_off;
static uint32_t un_boot6_uzfc_rd_size;
static uint32_t un_boot6_uzfc_wr_off;
static uint16_t un_boot6_uzfc_wr_sec;
static uint16_t un_boot6_uzfc_wr_cnt;
static uint32_t un_boot6_uzfc_wr_size;
static uint8_t  un_boot6_uzfc_wr_tag[8];
static bool     un_boot6_uzfc_wr_active;

static void un_boot6_uzfc_plat(coproc_platform_t *plat)
{
    memset(plat, 0, sizeof(*plat));
    plat->flash_info_fn  = ucp_flash_info;
    plat->flash_read_fn  = ucp_flash_read;
    plat->flash_write_fn = ucp_flash_write;
}

static bool un_boot6_cache_lookup(void *ctx, const uint8_t tag[8], uint32_t crc32, uint32_t size)
{
    (void)ctx;
    if (!tag || !crc32 || !size) return false;
    coproc_platform_t plat;
    un_boot6_uzfc_plat(&plat);
    uint32_t off = 0u;
    if (!coproc_uzfc_find(&plat, tag, size, crc32, &off)) return false;
    un_boot6_uzfc_rd_off = off;
    un_boot6_uzfc_rd_size = size;
    return true;
}

static int un_boot6_cache_read(void *ctx, uint32_t offset, uint8_t *dst, size_t len)
{
    (void)ctx;
    if (!dst || offset >= un_boot6_uzfc_rd_size || len > un_boot6_uzfc_rd_size - offset) return -1;
    if (ucp_flash_read(NULL, un_boot6_uzfc_rd_off + offset, dst, (uint16_t)len) != 0) return -1;
    return (int)len;
}

static bool un_boot6_cache_begin(void *ctx, const uint8_t tag[8], uint32_t size)
{
    (void)ctx;
    un_boot6_uzfc_wr_active = false;
    if (!tag || !size) return false;
    coproc_platform_t plat;
    un_boot6_uzfc_plat(&plat);
    if (!coproc_uzfc_alloc(&plat, size, &un_boot6_uzfc_wr_off,
                           &un_boot6_uzfc_wr_sec, &un_boot6_uzfc_wr_cnt)) {
        return false;
    }
    memcpy(un_boot6_uzfc_wr_tag, tag, 8u);
    un_boot6_uzfc_wr_size = size;
    un_boot6_uzfc_wr_active = true;
    return true;
}

static bool un_boot6_cache_write(void *ctx, uint32_t offset, const uint8_t *src, size_t len)
{
    (void)ctx;
    if (!un_boot6_uzfc_wr_active || !src || offset + len > un_boot6_uzfc_wr_size) return false;
    if (ucp_flash_write(NULL, un_boot6_uzfc_wr_off + offset, src, (uint16_t)len) != 0) {
        un_boot6_uzfc_wr_active = false;
        return false;
    }
    return true;
}

static bool un_boot6_cache_commit(void *ctx, uint32_t crc32)
{
    (void)ctx;
    if (!un_boot6_uzfc_wr_active) return false;
    un_boot6_uzfc_wr_active = false;
    coproc_platform_t plat;
    un_boot6_uzfc_plat(&plat);
    return coproc_uzfc_commit(&plat, un_boot6_uzfc_wr_tag, un_boot6_uzfc_wr_sec,
                              un_boot6_uzfc_wr_cnt, un_boot6_uzfc_wr_size, crc32) != 0;
}
#endif

static void un_boot6_io_set_baud(void *ctx, uint32_t baud)
{
    (void)ctx;
    uint32_t prev = 0;
    (void)uart_get_baudrate(esp_at_uart_port, &prev);
    (void)at_port_wait_write_complete(250);
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    /* uart_wait_tx_done returns when TX FIFO empties while the final byte is
     * still in the hardware shift register (~1.04 ms @ 9600, ~100 us @ 99.4k). */
    ets_delay_us((prev <= 19200u) ? 2000u : 250u);
#endif
    (void)uart_set_baudrate(esp_at_uart_port, baud);
}

static void un_boot6_release_locked(void)
{
    un_boot6_pa7_gate = false;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    un_boot6_phase_valid = false;
    un_boot6_need_pace_gap = false;
#endif
#if defined(UN_COPROC_FLASH_CACHE_ESP8266) && !defined(UN_NET_HOST_TEST)
    un_boot6_uzfc_wr_active = false;
#endif
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    if (un_boot6_turbo_active) {
        un_turbo_release();
        un_boot6_turbo_active = false;
    }
    if (un_boot6_rx_tout_active) {
        (void)un_rx_timeout_swap(un_boot6_rx_tout_saved);
        un_boot6_rx_tout_active = false;
    }
#ifdef CONFIG_UN_RELAY
    if (un_boot6_ps_active) {
        (void)un_power_end();
        un_boot6_ps_active = false;
    }
#endif
#endif
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
    un_boot6_esp_http_close(true);
#endif
#if !defined(UN_NET_HOST_TEST)
    un_boot6_lan_close_all();
#endif
#ifdef __XTENSA__
    if (un_boot6_online) {
        free(un_boot6_online);
        un_boot6_online = NULL;
    }
    if (un_boot6_roms) {
        free(un_boot6_roms);
        un_boot6_roms = NULL;
    }
#endif
    if (un_boot6_ctx) {
        free(un_boot6_ctx);
        un_boot6_ctx = NULL;
    }
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    {
        uint32_t cur_baud = 0u;
        if (uart_get_baudrate(esp_at_uart_port, &cur_baud) == ESP_OK && cur_baud != BL6_BAUD_PROBE) {
            un_boot6_io_set_baud(NULL, BL6_BAUD_PROBE);
        }
    }
#endif
    un_boot6_probe_match = 0u;
    un_boot6_released = true;
    un_fast_sync_owned();
#ifdef CONFIG_UN_DEFERRED_LINK
    /* Bootloader 6 -> Game warm-session handoff: pre-warm the saved Room TLS
     * tunnel while the AVR resets into the newly launched ROM (~100-300 ms). */
    if (un_link_saved && un_link_state == UNSL_HELD) {
        un_link_requested = true;
        if (un_task_handle) xTaskNotifyGive(un_task_handle);
    }
#endif
}

static void un_boot6_io_release(void *ctx, uint8_t reason)
{
    (void)ctx;
    /* SD boot overwrites AVR flash outside our delta digest -> invalidate delta cache */
    if (reason == BL6_RELEASE_BOOT_SD && un_boot6_delta_cache) {
        memset(un_boot6_delta_cache, 0, sizeof(*un_boot6_delta_cache));
    }
    un_boot6_release_locked();
}

/* Intercept 1B 'B' 'L' '6' at 9600 baud without losing non-matching AT bytes. */
static void un_boot6_probe_byte(uint8_t b)
{
    static const uint8_t k_probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

#ifdef CONFIG_UN_COPROC
    if (un_boot6_probe_match == 0u && ucp_probe_pos > 0u) {
        if (!ucp_probe_byte(b)) {
#ifdef CONFIG_UN_BOOT_STREAM
            un_boot_browser_byte(b);
#else
            if (un_boot6_pass_len < sizeof(un_boot6_pass)) {
                un_boot6_pass[un_boot6_pass_len++] = b;
            }
#endif
        }
        return;
    }
#endif

    if (b == k_probe[un_boot6_probe_match]) {
        un_boot6_probe_match++;
        if (un_boot6_probe_match == 4u) {
            un_boot6_probe_match = 0u;
            un_boot6_pass_len = un_boot6_pass_pos = 0u;
            un_boot6_ctx = (UnBoot6Host *)calloc(1u, sizeof(UnBoot6Host));
            if (!un_boot6_ctx) {
                return;
            }
#ifdef __XTENSA__
            uint8_t rom_cap = BL6_MAX_ROMS;
            un_boot6_roms = (UnBoot6RomEntry *)calloc(rom_cap, sizeof(UnBoot6RomEntry));
            if (!un_boot6_roms) {
                rom_cap = 16u;
                un_boot6_roms = (UnBoot6RomEntry *)calloc(rom_cap, sizeof(UnBoot6RomEntry));
            }
            if (!un_boot6_roms) {
                rom_cap = 8u;
                un_boot6_roms = (UnBoot6RomEntry *)calloc(rom_cap, sizeof(UnBoot6RomEntry));
            }
            if (!un_boot6_roms) {
                free(un_boot6_ctx);
                un_boot6_ctx = NULL;
                return;
            }
            uint8_t online_cap = BL6_MAX_ONLINE;
            un_boot6_online = (UnBoot6OnlineEntry *)calloc(online_cap, sizeof(UnBoot6OnlineEntry));
            if (!un_boot6_online) {
                online_cap = 0u;
            }
#endif
            UnBoot6Io io;
            memset(&io, 0, sizeof(io));
            io.tx = un_boot6_io_tx;
            io.set_baud = un_boot6_io_set_baud;
            io.on_release = un_boot6_io_release;
            io.http_get_range = un_boot6_http_hook;
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
            if (!io.http_get_range) {
                io.http_get_range = un_boot6_esp_http_range;
            }
#endif
            io.tunnel5_send = un_boot6_t5_send_hook;
            io.tunnel5_recv = un_boot6_t5_recv_hook;
#if !defined(UN_NET_HOST_TEST)
            io.load_prefs = un_boot6_nvs_load_prefs;
            io.save_prefs = un_boot6_nvs_save_prefs;
            io.lan_poll = un_boot6_lan_poll;
            io.lan_read = un_boot6_lan_read;
            io.lan_finish = un_boot6_lan_finish;
#endif
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
            io.set_pa7_gate = un_boot6_io_set_pa7_gate;
#ifdef CONFIG_UN_COPROC
            io.get_sys_info = un_boot6_sys_info;
            io.run_sys_action = un_boot6_sys_action;
#endif
#ifdef UN_COPROC_FLASH_CACHE_ESP8266
            io.cache_lookup = un_boot6_cache_lookup;
            io.cache_read   = un_boot6_cache_read;
            io.cache_begin  = un_boot6_cache_begin;
            io.cache_write  = un_boot6_cache_write;
            io.cache_commit = un_boot6_cache_commit;
#endif
#endif
            io.delta_cache = un_boot6_delta_cache;
            io.ctx = un_boot6_net_ctx;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
            un_boot6_init(un_boot6_ctx, &io, BL6_BAUD_CFG_99K);
#else
            un_boot6_init(un_boot6_ctx, &io, BL6_BAUD_CFG_1790K);
#endif
            /* Lazily allocate persistent 510 B delta-push cache only when LAN Push is enabled */
            if (un_boot6_ctx->lan_push && !un_boot6_delta_cache) {
                un_boot6_delta_cache = (UnBoot6DeltaCache *)calloc(1u, sizeof(*un_boot6_delta_cache));
                un_boot6_ctx->io.delta_cache = un_boot6_delta_cache;
            }
#ifdef __XTENSA__
            un_boot6_set_storage(un_boot6_ctx, un_boot6_roms, rom_cap, un_boot6_online, online_cap);
#endif
#if !defined(UN_NET_HOST_TEST)
            if (un_boot6_ram_boot[0] != '\0') {
                un_boot6_set_pending_boot(un_boot6_ctx, un_boot6_ram_boot);
                un_boot6_ram_boot[0] = '\0';
            } else if (un_boot6_ram_return[0] != '\0') {
                un_boot6_set_ram_return(un_boot6_ctx, un_boot6_ram_return);
                un_boot6_ram_return[0] = '\0';
            }
            un_boot6_lan_refresh_ip(un_boot6_ctx);
#endif
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
            /* Refcounted 160 MHz CPU turbo while BL6 is active (halves RLE/CRC/HTTP latency) */
            if (!un_boot6_turbo_active) {
                un_turbo_acquire();
                un_boot6_turbo_active = true;
            }
            /* Cut ESP8266 UART RX FIFO coalescing from 10 char times (~1.0 ms @ 99.4k) to 1 (~0.1 ms)
             * and hold WIFI_PS_NONE so LAN Push / HTTP streams never stall on DTIM modem sleep. */
            if (!un_boot6_rx_tout_active) {
                un_boot6_rx_tout_saved = un_rx_timeout_swap(
                    UART_RX_TOUT_EN | (1UL << UART_RX_TOUT_THRHD_S));
                un_boot6_rx_tout_active = true;
            }
#ifdef CONFIG_UN_RELAY
            if (!un_boot6_ps_active && un_power_begin()) {
                un_boot6_ps_active = true;
            }
#endif
#endif
            un_boot6_last_rx_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
            un_fast_sync_owned();
            un_boot6_feed(un_boot6_ctx, k_probe, sizeof(k_probe));
        }
        return;
    }

    /* Non-matching byte: preserve any buffered prefix bytes for AT / legacy boot passthrough */
#ifdef CONFIG_UN_BOOT_STREAM
    for (uint8_t i = 0; i < un_boot6_probe_match; ++i) {
        un_boot_browser_byte(k_probe[i]);
    }
    if (b == BL6_PROBE_ESC) {
        un_boot6_probe_match = 1u;
    } else {
        un_boot6_probe_match = 0u;
#ifdef CONFIG_UN_COPROC
        if (!ucp_probe_byte(b))
#endif
        un_boot_browser_byte(b);
    }
#else
    un_boot6_pass_pos = 0u;
    un_boot6_pass_len = 0u;
    for (uint8_t i = 0; i < un_boot6_probe_match && un_boot6_pass_len < sizeof(un_boot6_pass); ++i) {
        un_boot6_pass[un_boot6_pass_len++] = k_probe[i];
    }
    if (b == BL6_PROBE_ESC) {
        un_boot6_probe_match = 1u;
    } else {
        un_boot6_probe_match = 0u;
#ifdef CONFIG_UN_COPROC
        if (!ucp_probe_byte(b))
#endif
        if (un_boot6_pass_len < sizeof(un_boot6_pass)) {
            un_boot6_pass[un_boot6_pass_len++] = b;
        }
    }
#endif
}

static int32_t un_boot6_at_available(void)
{
    if (un_boot6_owned()) {
        return 0;
    }
    return (int32_t)(un_boot6_pass_len - un_boot6_pass_pos);
}

static int32_t un_boot6_at_read(uint8_t *buf, int32_t n)
{
    if (un_boot6_owned() || n <= 0) {
        return 0;
    }
    int32_t avail = (int32_t)(un_boot6_pass_len - un_boot6_pass_pos);
    if (avail <= 0) {
        return 0;
    }
    int32_t take = n < avail ? n : avail;
    if (buf) {
        memcpy(buf, un_boot6_pass + un_boot6_pass_pos, (size_t)take);
    }
    un_boot6_pass_pos = (uint8_t)(un_boot6_pass_pos + (uint8_t)take);
    if (un_boot6_pass_pos >= un_boot6_pass_len) {
        un_boot6_pass_pos = un_boot6_pass_len = 0u;
    }
    return take;
}

/* Called from un_service() under un_rx_lock + un_tx_lock. */
static void un_boot6_service(void)
{
    uint8_t buf[128];
    if (un_boot6_owned()) {
        uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
        bool got_any = false;
        for (unsigned iter = 0; iter < 16u && un_boot6_owned(); ++iter) {
            int32_t avail = at_port_get_data_length();
            if (avail <= 0) {
                break;
            }
            int32_t want = avail > (int32_t)sizeof(buf) ? (int32_t)sizeof(buf) : avail;
            int32_t got = at_port_read_data(buf, want);
            if (got <= 0) {
                break;
            }
            got_any = true;
            un_boot6_last_rx_ms = now_ms;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
            un_boot6_need_pace_gap = false;
            if (un_boot6_ctx && un_boot6_ctx->state == BL6_STATE_WAIT_TICK &&
                (size_t)un_boot6_ctx->rx_len + (size_t)got >= BL6_TICK_LEN) {
                un_boot6_vblank_t0 = (uint32_t)un_diag_time_us();
                un_boot6_phase_valid = true;
            }
#endif
            un_boot6_feed(un_boot6_ctx, buf, (size_t)got);
        }
        if (!got_any && un_boot6_owned() && !un_boot6_ctx->lan_dl_active &&
            (uint32_t)(now_ms - un_boot6_last_rx_ms) >= UN_BOOT6_IDLE_TIMEOUT_MS) {
            /* AVR stopped ticking (reset/desync): release cleanly and restore 9600 baud */
            un_boot6_io_set_baud(NULL, BL6_BAUD_PROBE);
            un_boot6_release_locked();
            return;
        }
#if !defined(UN_NET_HOST_TEST)
        if (un_boot6_ctx) {
            if (un_boot6_ctx->lan_push && !un_boot6_delta_cache) {
                un_boot6_delta_cache = (UnBoot6DeltaCache *)calloc(1u, sizeof(*un_boot6_delta_cache));
                un_boot6_ctx->io.delta_cache = un_boot6_delta_cache;
            } else if (!un_boot6_ctx->lan_push) {
                if (un_boot6_lan_srv >= 0) un_boot6_lan_close_all();
                if (un_boot6_delta_cache) {
                    free(un_boot6_delta_cache);
                    un_boot6_delta_cache = NULL;
                    un_boot6_ctx->io.delta_cache = NULL;
                }
            }
        }
#endif
        return;
    }
    if (!un_boot6_eligible() || un_boot6_pass_len > un_boot6_pass_pos) {
        return;
    }
#ifdef CONFIG_UN_BOOT_STREAM
    un_boot_browser_epoch();
#endif
    while (at_port_get_data_length() > 0 && un_boot6_pass_len == un_boot6_pass_pos &&
           !un_boot6_owned() && un_boot6_eligible()
#ifdef CONFIG_UN_COPROC
           && !ucp_active && ucp_at_available() == 0
#endif
#ifdef CONFIG_UN_BOOT_STREAM
           && un_boot_up_count < sizeof(un_boot_up) - 16u
#endif
          ) {
        uint8_t b = 0;
        if (at_port_read_data(&b, 1) != 1) {
            break;
        }
        un_boot6_probe_byte(b);
    }
}
#endif /* CONFIG_UN_BOOT6_HOST */
