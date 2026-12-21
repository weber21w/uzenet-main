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
static uint8_t un_boot6_probe_match;
static uint8_t un_boot6_pass[4];
static uint8_t un_boot6_pass_len, un_boot6_pass_pos;
static bool un_boot6_released;

/* Optional external/SDK network transports (RUCAT3 HTTPS + Room Tunnel 5). */
static int (*un_boot6_http_hook)(void *ctx, const char *path, uint32_t offset,
                                 uint8_t *dst, size_t len, uint32_t *out_total);
static int (*un_boot6_t5_send_hook)(void *ctx, const uint8_t *payload, size_t len);
static int (*un_boot6_t5_recv_hook)(void *ctx, uint8_t *dst, size_t cap);
static void *un_boot6_net_ctx;

#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
#include "esp_http_client.h"
#ifndef CONFIG_UN_BOOT6_UPDATER_URL
#define CONFIG_UN_BOOT6_UPDATER_URL "http://uzenet.us/api/roms/updater/"
#endif

/* Persistent sequential HTTP/1.1 stream state for public RUCAT3 ROM downloads.
 * Plain HTTP avoids ~20-32 KiB mbedTLS heap + TLS handshake latency on ESP8266,
 * and reusing one open stream per file avoids per-512B TCP connect/TIME_WAIT churn. */
static esp_http_client_handle_t un_boot6_http_cl;
static char un_boot6_http_path[24];
static uint32_t un_boot6_http_pos;
static uint32_t un_boot6_http_end;
static bool un_boot6_http_open;

static void un_boot6_esp_http_close(bool free_handle)
{
    if (un_boot6_http_cl) {
        if (un_boot6_http_open) {
            esp_http_client_close(un_boot6_http_cl);
        }
        if (free_handle) {
            esp_http_client_cleanup(un_boot6_http_cl);
            un_boot6_http_cl = NULL;
        }
    }
    un_boot6_http_open = false;
    un_boot6_http_path[0] = '\0';
    un_boot6_http_pos = 0u;
    un_boot6_http_end = 0u;
}

static bool un_boot6_esp_http_open_at(const char *path, uint32_t offset, uint32_t *out_total)
{
    char url[192];
    const char *base = CONFIG_UN_BOOT6_UPDATER_URL;
    size_t blen = strlen(base);
    int ulen = snprintf(url, sizeof(url), "%s%s%s",
                        base, (blen > 0u && base[blen - 1u] == '/') ? "" : "/", path);
    if (ulen <= 0 || (size_t)ulen >= sizeof(url)) {
        return false;
    }

    if (un_boot6_http_open) {
        esp_http_client_close(un_boot6_http_cl);
        un_boot6_http_open = false;
    }

    if (!un_boot6_http_cl) {
        esp_http_client_config_t cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.url = url;
        cfg.timeout_ms = 5000;
        cfg.buffer_size = 1024;
        cfg.buffer_size_tx = 512;
        un_boot6_http_cl = esp_http_client_init(&cfg);
        if (!un_boot6_http_cl) {
            return false;
        }
    } else if (esp_http_client_set_url(un_boot6_http_cl, url) != ESP_OK) {
        un_boot6_esp_http_close(true);
        return false;
    }

    if (offset > 0u) {
        char rng[32];
        snprintf(rng, sizeof(rng), "bytes=%lu-", (unsigned long)offset);
        esp_http_client_set_header(un_boot6_http_cl, "Range", rng);
    } else {
        esp_http_client_delete_header(un_boot6_http_cl, "Range");
    }

    if (esp_http_client_open(un_boot6_http_cl, 0) != ESP_OK) {
        un_boot6_esp_http_close(true);
        return false;
    }
    int clen = esp_http_client_fetch_headers(un_boot6_http_cl);
    int st = esp_http_client_get_status_code(un_boot6_http_cl);
    if ((offset == 0u && st != 200 && st != 206) || (offset > 0u && st != 206)) {
        esp_http_client_close(un_boot6_http_cl);
        return false;
    }
    if (out_total && clen > 0) {
        *out_total = offset + (uint32_t)clen;
    }

    strncpy(un_boot6_http_path, path, sizeof(un_boot6_http_path) - 1u);
    un_boot6_http_path[sizeof(un_boot6_http_path) - 1u] = '\0';
    un_boot6_http_pos = offset;
    un_boot6_http_end = (clen > 0) ? (offset + (uint32_t)clen) : 0xFFFFFFFFu;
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
        bool stream_match = un_boot6_http_open &&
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
            int r = esp_http_client_read(un_boot6_http_cl, (char *)(dst + have), (int)want);
            if (r <= 0) {
                break;
            }
            have += (size_t)r;
            un_boot6_http_pos += (uint32_t)r;
        }

        if (have > 0u) {
            if (un_boot6_http_end != 0xFFFFFFFFu && un_boot6_http_pos >= un_boot6_http_end) {
                /* Body fully drained: mark closed while keeping TCP Keep-Alive handle reusable. */
                un_boot6_http_open = false;
                un_boot6_http_path[0] = '\0';
            }
            return (int)have;
        }

        /* Stale keep-alive or mid-stream drop: tear down and retry once with Range resume. */
        un_boot6_esp_http_close(true);
    }
    return -1;
}
#endif

#if !defined(UN_NET_HOST_TEST)
#include "nvs.h"

static bool un_boot6_nvs_load_prefs(void *ctx, UnBoot6Prefs *out)
{
    (void)ctx;
    if (!out) {
        return false;
    }
    nvs_handle_t nh = 0;
    if (nvs_open("un_boot6", NVS_READONLY, &nh) != ESP_OK) {
        return false;
    }
    size_t sz = sizeof(*out);
    esp_err_t err = nvs_get_blob(nh, "prefs", out, &sz);
    nvs_close(nh);
    return (err == ESP_OK && sz == sizeof(*out));
}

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
    esp_err_t err = nvs_set_blob(nh, "prefs", in, sizeof(*in));
    if (err == ESP_OK) {
        err = nvs_commit(nh);
    }
    nvs_close(nh);
    return (err == ESP_OK);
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
        !un_session.active &&
        uart_get_baudrate(esp_at_uart_port, &baud) == ESP_OK && baud == BL6_BAUD_PROBE;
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
    (void)at_port_wait_write_complete(50);
    (void)uart_set_baudrate(esp_at_uart_port, baud);
}

static void un_boot6_release_locked(void)
{
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
    un_boot6_esp_http_close(true);
#endif
    if (un_boot6_ctx) {
        free(un_boot6_ctx);
        un_boot6_ctx = NULL;
    }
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
#endif
            io.ctx = un_boot6_net_ctx;
            un_boot6_init(un_boot6_ctx, &io, BL6_BAUD_CFG_1790K);
            un_boot6_feed(un_boot6_ctx, k_probe, sizeof(k_probe));
        }
        return;
    }

    /* Non-matching byte: preserve any buffered prefix bytes for AT passthrough */
    un_boot6_pass_pos = 0u;
    un_boot6_pass_len = 0u;
    for (uint8_t i = 0; i < un_boot6_probe_match && un_boot6_pass_len < sizeof(un_boot6_pass); ++i) {
        un_boot6_pass[un_boot6_pass_len++] = k_probe[i];
    }
    if (b == BL6_PROBE_ESC) {
        un_boot6_probe_match = 1u;
    } else {
        un_boot6_probe_match = 0u;
        if (un_boot6_pass_len < sizeof(un_boot6_pass)) {
            un_boot6_pass[un_boot6_pass_len++] = b;
        }
    }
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
            un_boot6_feed(un_boot6_ctx, buf, (size_t)got);
        }
        return;
    }
    if (!un_boot6_eligible() || un_boot6_pass_len > un_boot6_pass_pos) {
        return;
    }
    while (at_port_get_data_length() > 0 && un_boot6_pass_len == un_boot6_pass_pos && !un_boot6_owned()) {
        uint8_t b = 0;
        if (at_port_read_data(&b, 1) != 1) {
            break;
        }
        un_boot6_probe_byte(b);
    }
}
#endif /* CONFIG_UN_BOOT6_HOST */
