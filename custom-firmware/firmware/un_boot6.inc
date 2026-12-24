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

static bool un_boot6_http_read_line(int fd, char *buf, size_t cap)
{
    size_t n = 0u;
    while (1) {
        char c = 0;
        int r = lwip_recv(fd, &c, 1, 0);
        if (r <= 0) {
            return false;
        }
        if (c == '\n') {
            if (n > 0u && buf[n - 1u] == '\r') {
                --n;
            }
            buf[n] = '\0';
            return true;
        }
        if (n + 1u < cap) {
            buf[n++] = c;
        }
    }
}

static bool un_boot6_hdr_ci_prefix(const char *s, const char *p)
{
    while (*p) {
        char a = *s++;
        if (a >= 'A' && a <= 'Z') {
            a = (char)(a + 32);
        }
        if (a != *p++) {
            return false;
        }
    }
    return true;
}

static bool un_boot6_esp_http_open_at(const char *path, uint32_t offset, uint32_t *out_total)
{
    tcpip_adapter_ip_info_t ip;
    memset(&ip, 0, sizeof(ip));
    if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ip) != ESP_OK || ip.ip.addr == 0u) {
        return false;
    }
    un_boot6_esp_http_close(true);

    const char *base = CONFIG_UN_BOOT6_UPDATER_URL;
    if (strncmp(base, "http://", 7u) == 0) {
        base += 7u;
    }
    char host[64];
    char port[8] = "80";
    const char *slash = strchr(base, '/');
    const char *host_end = slash ? slash : (base + strlen(base));
    const char *colon = strchr(base, ':');
    if (colon && colon < host_end) {
        size_t hlen = (size_t)(colon - base);
        size_t plen = (size_t)(host_end - (colon + 1));
        if (hlen == 0u || hlen >= sizeof(host) || plen == 0u || plen >= sizeof(port)) {
            return false;
        }
        memcpy(host, base, hlen);
        host[hlen] = '\0';
        memcpy(port, colon + 1, plen);
        port[plen] = '\0';
    } else {
        size_t hlen = (size_t)(host_end - base);
        if (hlen == 0u || hlen >= sizeof(host)) {
            return false;
        }
        memcpy(host, base, hlen);
        host[hlen] = '\0';
    }
    const char *prefix = slash ? slash : "/";
    size_t pre_len = strlen(prefix);
    const char *sep = (pre_len > 0u && prefix[pre_len - 1u] == '/') ? "" : "/";

    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (lwip_getaddrinfo(host, port, &hints, &res) != 0 || !res) {
        return false;
    }
    int fd = lwip_socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) {
        lwip_freeaddrinfo(res);
        return false;
    }
    struct timeval tv;
    tv.tv_sec = 5;
    tv.tv_usec = 0;
    (void)lwip_setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    (void)lwip_setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    int cr = lwip_connect(fd, res->ai_addr, res->ai_addrlen);
    lwip_freeaddrinfo(res);
    if (cr != 0) {
        lwip_close(fd);
        return false;
    }

    char req[256];
    int rlen;
    if (offset > 0u) {
        rlen = snprintf(req, sizeof(req),
                        "GET %s%s%s HTTP/1.1\r\nHost: %s\r\nRange: bytes=%lu-\r\nConnection: close\r\n\r\n",
                        prefix, sep, path, host, (unsigned long)offset);
    } else {
        rlen = snprintf(req, sizeof(req),
                        "GET %s%s%s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",
                        prefix, sep, path, host);
    }
    if (rlen <= 0 || (size_t)rlen >= sizeof(req)) {
        lwip_close(fd);
        return false;
    }
    int sent = 0;
    while (sent < rlen) {
        int w = lwip_send(fd, req + sent, (size_t)(rlen - sent), 0);
        if (w <= 0) {
            lwip_close(fd);
            return false;
        }
        sent += w;
    }

    char line[160];
    if (!un_boot6_http_read_line(fd, line, sizeof(line))) {
        lwip_close(fd);
        return false;
    }
    const char *sp = strchr(line, ' ');
    int st = sp ? atoi(sp + 1) : 0;
    uint32_t clen = 0u;
    bool have_clen = false;
    while (un_boot6_http_read_line(fd, line, sizeof(line))) {
        if (line[0] == '\0') {
            break;
        }
        if (un_boot6_hdr_ci_prefix(line, "content-length:")) {
            const char *v = line + 15;
            while (*v == ' ' || *v == '\t') {
                ++v;
            }
            clen = (uint32_t)strtoul(v, NULL, 10);
            have_clen = true;
        }
    }
    if ((offset == 0u && st != 200 && st != 206) || (offset > 0u && st != 206)) {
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

/* AT+UNRETURN? -> +UNRETURN:"<rom>",<sticky> */
static uint8_t un_return_query(uint8_t *cmd_name)
{
    (void)cmd_name;
    char reply[48];
    int n;
    if (un_boot6_ram_return[0] != '\0') {
        n = snprintf(reply, sizeof(reply), "+UNRETURN:\"%s\",0\r\n", un_boot6_ram_return);
    } else {
        UnBoot6Prefs p;
        un_boot6_load_or_default(&p);
        n = snprintf(reply, sizeof(reply), "+UNRETURN:\"%s\",%u\r\n",
                     p.return_rom, (unsigned)(p.return_sticky ? 1u : 0u));
    }
    if (n > 0) {
        esp_at_port_write_data((uint8_t *)reply, n);
    }
    return ESP_AT_RESULT_CODE_OK;
}

/* AT+UNRETURN="UNOS.UZE"[,<0|1>]  or  AT+UNRETURN="" to clear
 * sticky=0 (default one-shot) is RAM-only (0 ESP8266 flash writes!). */
static uint8_t un_return_setup(uint8_t para_num)
{
    if (para_num < 1u || para_num > 2u) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    uint8_t *rom_str = NULL;
    if (esp_at_get_para_as_str(0, &rom_str) != ESP_AT_PARA_PARSE_RESULT_OK || !rom_str) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    int32_t sticky = 0;
    if (para_num == 2u) {
        if (esp_at_get_para_as_digit(1, &sticky) != ESP_AT_PARA_PARSE_RESULT_OK ||
            (sticky != 0 && sticky != 1)) {
            return ESP_AT_RESULT_CODE_ERROR;
        }
    }
    char clean[13];
    if (!un_boot6_sanitize_83((const char *)rom_str, clean)) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    if (clean[0] != '\0' && sticky == 0) {
        /* Transient one-shot return: store purely in ESP8266 DRAM (0 flash writes!) */
        memcpy(un_boot6_ram_return, clean, sizeof(un_boot6_ram_return));
        return ESP_AT_RESULT_CODE_OK;
    }
    un_boot6_ram_return[0] = '\0';
    UnBoot6Prefs p;
    un_boot6_load_or_default(&p);
    if (clean[0] == '\0' && p.return_rom[0] == '\0' && p.return_sticky == 0u) {
        return ESP_AT_RESULT_CODE_OK;
    }
    memcpy(p.return_rom, clean, sizeof(p.return_rom));
    p.return_sticky = (clean[0] != '\0' && sticky != 0) ? 1u : 0u;
    return un_boot6_nvs_save_prefs(NULL, &p) ? ESP_AT_RESULT_CODE_OK : ESP_AT_RESULT_CODE_ERROR;
}

/* AT+UNBOOT? / AT+UNBOOT="<target>" (RAM-only one-shot launch handoff, 0 flash writes) */
static uint8_t un_boot6_cmd_boot_query(uint8_t *cmd_name)
{
    (void)cmd_name;
    char reply[48];
    int n = snprintf(reply, sizeof(reply), "+UNBOOT:\"%s\"\r\n", un_boot6_ram_boot);
    if (n > 0) {
        esp_at_port_write_data((uint8_t *)reply, n);
    }
    return ESP_AT_RESULT_CODE_OK;
}

static uint8_t un_boot6_cmd_boot_setup(uint8_t para_num)
{
    if (para_num != 1u) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    uint8_t *tgt = NULL;
    if (esp_at_get_para_as_str(0, &tgt) != ESP_AT_PARA_PARSE_RESULT_OK || !tgt) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    char clean[24];
    if (!un_boot6_sanitize_target((const char *)tgt, clean)) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    memcpy(un_boot6_ram_boot, clean, sizeof(un_boot6_ram_boot));
    return ESP_AT_RESULT_CODE_OK;
}

/* AT+UNPRESENCE? / AT+UNPRESENCE=<0|1> (1=SHOW default ON, 0=HIDE) */
static uint8_t un_boot6_cmd_presence_query(uint8_t *cmd_name)
{
    (void)cmd_name;
    UnBoot6Prefs p;
    un_boot6_load_or_default(&p);
    char reply[32];
    int n = snprintf(reply, sizeof(reply), "+UNPRESENCE:%u\r\n",
                     (unsigned)(p.hide_presence ? 0u : 1u));
    if (n > 0) {
        esp_at_port_write_data((uint8_t *)reply, n);
    }
    return ESP_AT_RESULT_CODE_OK;
}

static uint8_t un_boot6_cmd_presence_setup(uint8_t para_num)
{
    if (para_num != 1u) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    int32_t vis = 1;
    if (esp_at_get_para_as_digit(0, &vis) != ESP_AT_PARA_PARSE_RESULT_OK ||
        (vis != 0 && vis != 1)) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    UnBoot6Prefs p;
    un_boot6_load_or_default(&p);
    p.hide_presence = (vis == 0) ? 1u : 0u;
    return un_boot6_nvs_save_prefs(NULL, &p) ? ESP_AT_RESULT_CODE_OK : ESP_AT_RESULT_CODE_ERROR;
}

/* AT+UNTHEME? / AT+UNTHEME=<fg>,<bg>,<accent> (RGB332 custom theme sync, change-checked) */
static uint8_t un_boot6_cmd_theme_query(uint8_t *cmd_name)
{
    (void)cmd_name;
    UnBoot6Prefs p;
    un_boot6_load_or_default(&p);
    char reply[40];
    int n = snprintf(reply, sizeof(reply), "+UNTHEME:%u,%u,%u\r\n",
                     (unsigned)p.custom_fg, (unsigned)p.custom_bg, (unsigned)p.custom_accent);
    if (n > 0) {
        esp_at_port_write_data((uint8_t *)reply, n);
    }
    return ESP_AT_RESULT_CODE_OK;
}

static uint8_t un_boot6_cmd_theme_setup(uint8_t para_num)
{
    if (para_num != 3u) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    int32_t fg = 0, bg = 0, acc = 0;
    if (esp_at_get_para_as_digit(0, &fg) != ESP_AT_PARA_PARSE_RESULT_OK ||
        esp_at_get_para_as_digit(1, &bg) != ESP_AT_PARA_PARSE_RESULT_OK ||
        esp_at_get_para_as_digit(2, &acc) != ESP_AT_PARA_PARSE_RESULT_OK ||
        fg < 0 || fg > 255 || bg < 0 || bg > 255 || acc < 0 || acc > 255) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    UnBoot6Prefs p;
    un_boot6_load_or_default(&p);
    p.theme_preset = BL6_THEME_CUSTOM;
    p.custom_fg = (uint8_t)fg;
    p.custom_bg = (uint8_t)bg;
    p.custom_accent = (uint8_t)acc;
    return un_boot6_nvs_save_prefs(NULL, &p) ? ESP_AT_RESULT_CODE_OK : ESP_AT_RESULT_CODE_ERROR;
}

/* AT+UNPUSH? -> +UNPUSH:<0|1> */
static uint8_t un_push_query(uint8_t *cmd_name)
{
    (void)cmd_name;
    UnBoot6Prefs p;
    un_boot6_load_or_default(&p);
    char reply[20];
    int n = snprintf(reply, sizeof(reply), "+UNPUSH:%u\r\n", (unsigned)(p.lan_push ? 1u : 0u));
    if (n > 0) {
        esp_at_port_write_data((uint8_t *)reply, n);
    }
    return ESP_AT_RESULT_CODE_OK;
}

/* AT+UNPUSH=<0|1> (persistently enable/disable LAN Dev Push :6060 in NVS) */
static uint8_t un_push_setup(uint8_t para_num)
{
    if (para_num != 1u) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    int32_t en = 0;
    if (esp_at_get_para_as_digit(0, &en) != ESP_AT_PARA_PARSE_RESULT_OK || (en != 0 && en != 1)) {
        return ESP_AT_RESULT_CODE_ERROR;
    }
    UnBoot6Prefs p;
    un_boot6_load_or_default(&p);
    p.lan_push = en ? 1u : 0u;
    return un_boot6_nvs_save_prefs(NULL, &p) ? ESP_AT_RESULT_CODE_OK : ESP_AT_RESULT_CODE_ERROR;
}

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

static bool un_boot6_strncaseeq(const char *a, const char *b, size_t n)
{
    for (size_t i = 0u; i < n; ++i) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + 32u);
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + 32u);
        if (ca != cb) {
            return false;
        }
        if (ca == 0u) {
            break;
        }
    }
    return true;
}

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
                 "{\"ok\":1,\"sd\":%u,\"ip\":\"%s\"}\n",
                 un_boot6_ctx->sd_ok ? 1u : 0u, un_boot6_ctx->lan_ip);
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

    /* Parse Content-Length, optional C:<hex_crc32>, optional T:<title> */
    uint32_t clen = 0u;
    char *line = strstr(hdr, "\r\n");
    while (line && (size_t)(line - hdr) + 2u < hdr_end) {
        line += 2u;
        char *eol = strstr(line, "\r\n");
        if (!eol || eol == line) {
            break;
        }
        size_t llen = (size_t)(eol - line);
        if (llen > 15u && un_boot6_strncaseeq(line, "Content-Length:", 15u)) {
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
        } else if (llen >= 7u && un_boot6_strncaseeq(line, "Expect:", 7u)) {
            un_boot6_lan_send_str(cli, "HTTP/1.1 100 Continue\r\n\r\n");
        }
        line = eol;
    }

    if (clen == 0u) {
        un_boot6_lan_send_str(cli,
            "HTTP/1.1 400 Bad Request\r\nConnection: close\r\n\r\n"
            "{\"ok\":0,\"e\":\"no len\"}\n");
        close(cli);
        un_boot6_lan_close_client();
        return false;
    }

    out_req->size = clen;
    un_boot6_lan_cli = cli;
    un_boot6_lan_pre_pos = (uint16_t)hdr_end;
    un_boot6_lan_pre_len = (uint16_t)got;
    return true;
}

static int un_boot6_lan_read(void *ctx, uint32_t offset, uint8_t *dst, size_t len)
{
    (void)ctx;
    (void)offset;
    if (un_boot6_lan_cli < 0 || !dst || len == 0u) {
        return -1;
    }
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
    size_t off = 0;
    while (off < len) {
        int32_t w = at_port_write_data((uint8_t *)(data + off), (int32_t)(len - off));
        if (w <= 0) {
            break;
        }
        off += (size_t)w;
    }
}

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
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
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
}

static void un_boot6_io_release(void *ctx, uint8_t reason)
{
    (void)ctx;
    (void)reason;
    un_boot6_release_locked();
}

/* Intercept 1B 'B' 'L' '6' at 9600 baud without losing non-matching AT bytes. */
static void un_boot6_probe_byte(uint8_t b)
{
    static const uint8_t k_probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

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
            io.ctx = un_boot6_net_ctx;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
            un_boot6_init(un_boot6_ctx, &io, BL6_BAUD_CFG_99K);
#else
            un_boot6_init(un_boot6_ctx, &io, BL6_BAUD_CFG_1790K);
#endif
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
    uint8_t buf[64];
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
        if (un_boot6_ctx && !un_boot6_ctx->lan_push && un_boot6_lan_srv >= 0) {
            un_boot6_lan_close_all();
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
