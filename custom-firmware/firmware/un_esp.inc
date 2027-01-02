/* UART ownership bridge for the pinned ESP-AT targets. Included after upstream UART
 * definitions. No network socket, credential, reconnect or baud configuration
 * is changed. Legacy output is buffered/backpressured while custom mode owns
 * the UART; its original byte order is restored on EXIT. */
#if defined(CONFIG_UN_ENABLE) && (defined(CONFIG_IDF_TARGET_ESP8266) || defined(CONFIG_IDF_TARGET_ESP32C3))
#include "freertos/semphr.h"
#include "freertos/timers.h"
#include "un_session.h"
#include "un_rx_filter.h"
#include "un_saved_link.h"
#include "tcpip_adapter.h"
#ifdef CONFIG_IDF_TARGET_ESP32C3
#define UN_ENTRY_GPIO GPIO_NUM_9
#define UN_WORKER_STACK 4096
#else
#define UN_ENTRY_GPIO GPIO_NUM_0
/* BL6/Coproc HTTP/lwIP + snprintf + ISR frames fit cleanly in 4096 B on ESP8266;
 * BL6 HTTPS TLS handshakes run on a dedicated ephemeral 3840 B b6-tls task. */
#if defined(CONFIG_UN_BOOT6_HOST) || defined(CONFIG_UN_COPROC)
#define UN_WORKER_STACK 4096
#else
#define UN_WORKER_STACK 3072
#endif
#endif
#if defined(CONFIG_UN_UART0_FAST) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
#include "un_uart0_fast.h"
#endif

static UnSession un_session;
static UnTrigger un_trigger;
static TimerHandle_t un_gpio_timer;
#define UN_PIN_RETRY_MS 1500u
static volatile bool un_pin_requested;
#ifdef CONFIG_UN_COPROC
static UnLinkPulse un_coproc_pulse;
static volatile bool un_pin_no_link;
static bool un_session_no_link;
#endif
static uint32_t un_pin_requested_at;
static uint8_t un_pin_retry_armed,un_pin_link_ready,un_enter_fail_mask;
static SemaphoreHandle_t un_rx_lock,un_tx_lock,un_writer_lock;
static TaskHandle_t un_task_handle;
static volatile bool un_ready;
#ifdef CONFIG_UN_BOOT_STREAM
static bool un_legacy_writer;
#endif
static uint8_t un_tx[UN_ENCODED_MAX],un_tx_used;
static uint8_t un_tx_pos;
/* One complete control packet may wait behind a paused streaming output.
 * State uploads need no TX slot and continue in the opposite direction. */
static uint8_t un_rx_pending[UN_BODY_MAX],un_rx_pending_n;
static bool un_exiting,un_ack_low;
static uint32_t un_ack_at,un_last_rx;
static volatile bool un_io_failed;
static uint32_t un_io_failed_at;
#define UN_IO_FAIL_EXIT_MS 2000u
#ifdef CONFIG_IDF_TARGET_ESP8266
/* Short binary requests should not spend ten character times in the RX FIFO.
 * Change only custom ownership; restore the actual stock fields, including a
 * disabled timeout. Preserve RX/TX thresholds and flow-control bits even if
 * their values changed while active. Uses the existing driver ISR; no new
 * per-byte bridge work. Shorter gaps can cause more RX notifications. */
static uint32_t un_rx_timeout_saved;
static uint32_t un_rx_timeout_swap(uint32_t value) {
    const uint32_t mask=UART_RX_TOUT_EN | (UART_RX_TOUT_THRHD<<UART_RX_TOUT_THRHD_S);
    taskENTER_CRITICAL();
    uint32_t previous=READ_PERI_REG(UART_CONF1(esp_at_uart_port));
    WRITE_PERI_REG(UART_CONF1(esp_at_uart_port),(previous&~mask)|(value&mask));
    taskEXIT_CRITICAL();
    return previous&mask;
}
#endif
#ifdef CONFIG_UN_RADIO_PACING
static void un_radio_pace_connection_reset(void);
#endif
#ifdef CONFIG_UN_DEFERRED_LINK
static void un_link_on_got_ip(void);
#ifdef CONFIG_UN_RELAY
static bool un_link_connecting(void);
#endif
#endif
#if defined(CONFIG_UN_COPROC) && defined(CONFIG_UN_VOICE)
static void ucp_voice_reset(void);
#endif
#if defined(CONFIG_UN_RELAY) && !defined(UN_NET_HOST_TEST)
static void un_udp_wake_ensure(void);
#endif
#ifdef CONFIG_UN_RX_PATH_TRACE
#include "un_rx_path.inc"
#endif
#include "un_diagnostics.inc"
#include "un_net.inc"
#ifdef CONFIG_UN_BOOT6_HOST
static bool un_boot6_owned(void);
static bool un_boot6_eligible(void);
static void un_boot6_service(void);
#ifdef CONFIG_UN_COPROC
static void un_boot6_free_delta_cache(void);
#endif
#endif
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
#include "esp_clk.h"
static uint8_t un_turbo_refs;
static bool un_turbo_was_160;
static void un_turbo_acquire(void) {
    if (un_turbo_refs == 0u) {
        /* Preserve baseline 160 MHz builds (CONFIG_ESP8266_DEFAULT_CPU_FREQ_160=y):
         * only downclock back to 80 MHz on release if the chip was actually at 80 MHz. */
        un_turbo_was_160 = (esp_clk_cpu_freq() >= 160000000u);
        if (!un_turbo_was_160) {
            esp_set_cpu_freq(ESP_CPU_FREQ_160M);
        }
    }
    if (un_turbo_refs < 255u) un_turbo_refs++;
}
static void un_turbo_release(void) {
    if (un_turbo_refs > 0u) {
        un_turbo_refs--;
        if (un_turbo_refs == 0u && !un_turbo_was_160) {
            esp_set_cpu_freq(ESP_CPU_FREQ_80M);
        }
    }
}
#else
static inline void un_turbo_acquire(void) {}
static inline void un_turbo_release(void) {}
#endif
/* Shared UART TX helper with optional hardware PA7 VBlank flow-pause gating
 * (active-LOW READY, open-drain HIGH = PAUSE). Used by both coprocessor and BL6. */
static void __attribute__((unused)) un_uart_tx_bytes(const uint8_t *bytes, size_t len, bool pa7_gate) {
    if (!pa7_gate) {
        while (len) {
            int32_t n = at_port_write_data((uint8_t *)bytes, (int32_t)len);
            if (n <= 0) break;
            bytes += n;
            len -= (size_t)n;
        }
        return;
    }
    while (len) {
        uint32_t wait_us = 0u;
        bool yielded = false;
        while (gpio_get_level(UN_ENTRY_GPIO) && wait_us < 40000u) {
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
            ets_delay_us(8u);
#endif
            wait_us += 8u;
            /* Yield once if AVR stays paused beyond a full 16.7 ms NTSC frame so
             * normal 12.2 ms active video never sleeps a 10 ms tick past VBlank. */
            if (!yielded && wait_us >= 20000u) {
                yielded = true;
                vTaskDelay(1);
            }
        }
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
        uint32_t fwait = 0u;
        while (((READ_PERI_REG(UART_STATUS(esp_at_uart_port)) >> UART_TXFIFO_CNT_S) & UART_TXFIFO_CNT) > 4u &&
               fwait < 20000u) {
            ets_delay_us(2u);
            fwait += 2u;
        }
        if (gpio_get_level(UN_ENTRY_GPIO)) continue;
#endif
        size_t chunk = (len > 8u) ? 8u : len;
        int32_t n = uart_tx_chars(esp_at_uart_port, (const char *)bytes, (uint32_t)chunk);
        if (n <= 0) n = at_port_write_data((uint8_t *)bytes, (int32_t)chunk);
        if (n <= 0) break;
        bytes += n;
        len -= (size_t)n;
    }
}
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST) && \
    (defined(CONFIG_UN_BOOT6_HTTP) || (defined(CONFIG_UN_COPROC) && !defined(CONFIG_ESPTOOLPY_FLASHSIZE_1MB)))
static bool un_strncaseeq(const char *a, const char *b, size_t n) {
    for (size_t i = 0u; i < n; ++i) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + 32u);
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + 32u);
        if (ca != cb) return false;
        if (ca == 0u) break;
    }
    return true;
}
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "esp_tls.h"
static bool un_http_parse_url(const char *url, bool *is_https, char host[64], char port[8], const char **out_path) {
    if (!url || !is_https || !host || !port || !out_path) return false;
    *is_https = false;
    if (strncmp(url, "https://", 8u) == 0) { *is_https = true; url += 8u; strcpy(port, "443"); }
    else if (strncmp(url, "http://", 7u) == 0) { url += 7u; strcpy(port, "80"); }
    else { strcpy(port, "80"); }
    const char *slash = strchr(url, '/');
    const char *host_end = slash ? slash : (url + strlen(url));
    const char *colon = strchr(url, ':');
    size_t hlen;
    if (colon && colon < host_end) {
        hlen = (size_t)(colon - url);
        size_t plen = (size_t)(host_end - (colon + 1));
        if (!hlen || hlen >= 64u || !plen || plen >= 8u) return false;
        memcpy(port, colon + 1, plen);
        port[plen] = '\0';
    } else {
        hlen = (size_t)(host_end - url);
        if (!hlen || hlen >= 64u) return false;
    }
    memcpy(host, url, hlen);
    host[hlen] = '\0';
    *out_path = slash ? slash : "/";
    return true;
}
static int un_http_tcp_connect(const char *host, const char *port, int timeout_s) {
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (lwip_getaddrinfo(host, port, &hints, &res) != 0 || !res) return -1;
    int fd = lwip_socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) { lwip_freeaddrinfo(res); return -1; }
    struct timeval tv; tv.tv_sec = timeout_s; tv.tv_usec = 0;
    (void)lwip_setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    (void)lwip_setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    int cr = lwip_connect(fd, res->ai_addr, res->ai_addrlen);
    lwip_freeaddrinfo(res);
    if (cr != 0) { lwip_close(fd); return -1; }
    return fd;
}
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
extern int __real_mbedtls_ssl_read(mbedtls_ssl_context *ssl, unsigned char *buf, size_t len);
static const mbedtls_ssl_context *un_http_pinned_ssl;
#endif
static int un_http_io_read(int fd, mbedtls_ssl_context *ssl, void *dst, size_t len) {
    if (!ssl) return lwip_recv(fd, dst, len, 0);
    /* Use wall-clock ticks (CONFIG_FREERTOS_HZ may be 1000 Hz -> 1 ms/tick!) */
    TickType_t t0 = xTaskGetTickCount();
    const TickType_t limit = pdMS_TO_TICKS(12000) ? pdMS_TO_TICKS(12000) : 1200u;
    for (;;) {
        int r =
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
            (un_http_pinned_ssl && ssl == un_http_pinned_ssl)
                ? __real_mbedtls_ssl_read(ssl, (unsigned char *)dst, len)
                :
#endif
            mbedtls_ssl_read(ssl, (unsigned char *)dst, len);
        if (r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
        if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) {
            if ((TickType_t)(xTaskGetTickCount() - t0) >= limit) return -1;
            vTaskDelay(1);
            continue;
        }
        return r;
    }
}
static bool un_http_io_write_all(int fd, mbedtls_ssl_context *ssl, const void *src, size_t len) {
    const uint8_t *p = (const uint8_t *)src;
    size_t sent = 0u;
    TickType_t t0 = xTaskGetTickCount();
    const TickType_t limit = pdMS_TO_TICKS(12000) ? pdMS_TO_TICKS(12000) : 1200u;
    while (sent < len) {
        size_t chunk = len - sent;
        if (ssl && chunk > MBEDTLS_SSL_OUT_CONTENT_LEN) chunk = MBEDTLS_SSL_OUT_CONTENT_LEN;
        int w = ssl ? mbedtls_ssl_write(ssl, p + sent, chunk)
                    : (int)lwip_send(fd, p + sent, chunk, 0);
        if (ssl && (w == MBEDTLS_ERR_SSL_WANT_READ || w == MBEDTLS_ERR_SSL_WANT_WRITE)) {
            if ((TickType_t)(xTaskGetTickCount() - t0) >= limit) return false;
            vTaskDelay(1);
            continue;
        }
        if (w <= 0) return false;
        sent += (size_t)w;
    }
    return true;
}
static bool un_http_read_line(int fd, mbedtls_ssl_context *ssl, char *buf, size_t cap) {
    size_t n = 0u;
    while (1) {
        char c = 0;
        if (un_http_io_read(fd, ssl, &c, 1u) <= 0) return false;
        if (c == '\n') {
            if (n > 0u && buf[n - 1u] == '\r') --n;
            buf[n] = '\0';
            return true;
        }
        if (n + 1u < cap) buf[n++] = c;
    }
}
static bool un_http_read_resp_hdrs(int fd, mbedtls_ssl_context *ssl, int *status_out, uint32_t *clen_out, bool *have_clen_out) {
    char line[128];
    if (!un_http_read_line(fd, ssl, line, sizeof(line))) return false;
    const char *sp = strchr(line, ' ');
    *status_out = sp ? atoi(sp + 1) : 0;
    *clen_out = 0u;
    *have_clen_out = false;
    while (un_http_read_line(fd, ssl, line, sizeof(line))) {
        if (line[0] == '\0') return true;
        if (un_strncaseeq(line, "content-length:", 15u)) {
            const char *v = line + 15;
            while (*v == ' ' || *v == '\t') ++v;
            *clen_out = (uint32_t)strtoul(v, NULL, 10);
            *have_clen_out = true;
        }
    }
    return false;
}
#endif
static void un_fast_sync_owned(void);
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
static uint32_t un_brk_false_cnt;
#endif
/* Runtime lwIP TCP receive window & AT+USEROTA timeout controller (zero Wi-Fi drop).
 * Strong implementations override weak hooks in lwIP tcp.c & at_user_cmd.c. */
#ifndef CONFIG_LWIP_TCP_WND_DEFAULT
#define CONFIG_LWIP_TCP_WND_DEFAULT 4320u
#endif
#ifndef CONFIG_ESP8266_WIFI_RX_PKT_NUM
#define CONFIG_ESP8266_WIFI_RX_PKT_NUM 6u
#endif
static volatile uint8_t  un_net_buf_profile;
static volatile uint16_t un_net_buf_tcp_wnd = (uint16_t)CONFIG_LWIP_TCP_WND_DEFAULT;
static volatile uint16_t un_net_buf_auto_wnd;
static volatile uint16_t un_net_buf_ota_ms = 20000u;
static volatile uint8_t  un_net_buf_ota_active;

static uint16_t un_net_buf_clamp_wnd(uint16_t w) {
    if (w < 1440u) return 1440u;
    if (w > 8640u) return 8640u;
    return w;
}

uint16_t un_lwip_tcp_wnd_override(void) {
    if (un_net_buf_ota_active) return 2880u;
    if (un_net_buf_profile == 0u && un_net_buf_auto_wnd) return un_net_buf_auto_wnd;
    return un_net_buf_tcp_wnd;
}

uint16_t un_user_ota_timeout_ms(void) {
    return un_net_buf_ota_ms ? un_net_buf_ota_ms : 20000u;
}

void un_user_ota_net_guard(int enter) {
    un_net_buf_ota_active = enter ? 1u : 0u;
}

#if defined(CONFIG_AT_OTA_SUPPORT) && defined(CONFIG_UN_COPROC) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
#include "esp_ota_ops.h"
static uint32_t un_ota_crc32_update(uint32_t crc, const uint8_t *buf, size_t len) {
    for (size_t i = 0u; i < len; ++i) {
        crc ^= (uint32_t)buf[i];
        for (uint8_t b = 0u; b < 8u; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
        }
    }
    return crc;
}
/* Lean HTTP/HTTPS OTA streamer for AT+USEROTA & binary COPROC_OTA_OP_FETCH_URL: reuses
 * un_http_* + esp_tls_conn_new + esp_ota_* directly, dropping libhttp_parser,
 * libesp_http_client, libtcp_transport, and libesp_https_ota (~23 KiB flash!).
 * Runs on a dedicated 4 KiB worker task with heap-allocated scratch buffers so
 * AT_PROCESS_TASK's 2 KiB stack never overflows during esp_ota_end(),
 * esp_ota_set_boot_partition(), or mbedTLS HTTPS handshakes. */
typedef struct {
    const char *url;
    SemaphoreHandle_t done;
    esp_err_t result;
    char host[64];
    char port[8];
    char req[256];
    uint8_t buf[512];
} un_ota_work_t;

static esp_err_t __attribute__((noinline)) un_user_ota_run(un_ota_work_t *w) {
    bool is_https = false;
    const char *path = NULL;
    if (!w->url || !un_http_parse_url(w->url, &is_https, w->host, w->port, &path))
        return ESP_ERR_INVALID_ARG;
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    if (!part) return ESP_FAIL;

    uint16_t tms = un_user_ota_timeout_ms();
    int timeout_s = (int)((tms + 999u) / 1000u);
    if (timeout_s < 5) timeout_s = 5;
    int fd = -1;
    esp_tls_t *tls = NULL;
    if (is_https) {
        esp_tls_cfg_t tcfg;
        memset(&tcfg, 0, sizeof(tcfg));
        tcfg.timeout_ms = (int)tms;
        tls = esp_tls_conn_new(w->host, (int)strlen(w->host), atoi(w->port), &tcfg);
        if (!tls) return ESP_FAIL;
    } else {
        fd = un_http_tcp_connect(w->host, w->port, timeout_s);
        if (fd < 0) return ESP_FAIL;
    }

    int rlen = snprintf(w->req, sizeof(w->req),
                        "GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n",
                        path, w->host);
    int st = 0;
    uint32_t clen = 0u;
    bool have_clen = false;
    mbedtls_ssl_context *ssl = tls ? &tls->ssl : NULL;
    if (rlen <= 0 || (size_t)rlen >= sizeof(w->req) ||
        !un_http_io_write_all(fd, ssl, w->req, (size_t)rlen) ||
        !un_http_read_resp_hdrs(fd, ssl, &st, &clen, &have_clen) ||
        st != 200 || (have_clen && (clen == 0u || clen > part->size))) {
        if (tls) esp_tls_conn_delete(tls); else lwip_close(fd);
        return ESP_FAIL;
    }

    esp_ota_handle_t hdl = 0;
    esp_err_t err = esp_ota_begin(part, OTA_SIZE_UNKNOWN, &hdl);
    if (err != ESP_OK) {
        if (tls) esp_tls_conn_delete(tls); else lwip_close(fd);
        return err;
    }

    uint32_t total = 0u;
    esp_err_t werr = ESP_OK;
    while (!have_clen || total < clen) {
        size_t want = sizeof(w->buf);
        if (have_clen && (clen - total) < want) want = (size_t)(clen - total);
        int r = un_http_io_read(fd, ssl, w->buf, want);
        if (r < 0) { werr = ESP_FAIL; break; }
        if (r == 0) break;
        werr = esp_ota_write(hdl, w->buf, (size_t)r);
        if (werr != ESP_OK) break;
        total += (uint32_t)r;
    }
    if (tls) esp_tls_conn_delete(tls); else lwip_close(fd);

    esp_err_t eerr = esp_ota_end(hdl);
    if (werr != ESP_OK) return werr;
    if (total < 4096u || (have_clen && total != clen)) return ESP_FAIL;
    if (eerr != ESP_OK) return eerr;
    return esp_ota_set_boot_partition(part);
}

static void un_user_ota_task(void *arg) {
    un_ota_work_t *w = (un_ota_work_t *)arg;
    SemaphoreHandle_t done = w->done;
    w->result = un_user_ota_run(w);
    xSemaphoreGive(done);
    vTaskDelete(NULL);
}

esp_err_t un_user_ota_exec(const char *url) {
    if (!url) return ESP_ERR_INVALID_ARG;
    un_ota_work_t *w = (un_ota_work_t *)calloc(1u, sizeof(*w));
    if (!w) return ESP_ERR_NO_MEM;
    w->url = url;
    w->result = ESP_FAIL;
    w->done = xSemaphoreCreateBinary();
    if (w->done && xTaskCreate(un_user_ota_task, "un_ota", 4096, w, 5, NULL) == pdPASS) {
        xSemaphoreTake(w->done, portMAX_DELAY);
    } else {
        w->result = un_user_ota_run(w);
    }
    esp_err_t res = w->result;
    if (w->done) vSemaphoreDelete(w->done);
    free(w);
    return res;
}
#endif

static __attribute__((unused)) bool un_net_buf_set(uint8_t profile, uint16_t custom_wnd, uint16_t ota_ms) {
    if (profile > 3u) return false;
    un_net_buf_profile = profile;
    if (profile == 0u) un_net_buf_tcp_wnd = (uint16_t)CONFIG_LWIP_TCP_WND_DEFAULT;
    else if (profile == 1u) un_net_buf_tcp_wnd = 2880u;
    else if (profile == 2u) un_net_buf_tcp_wnd = 7200u;
    else un_net_buf_tcp_wnd = un_net_buf_clamp_wnd(custom_wnd ? custom_wnd : (uint16_t)CONFIG_LWIP_TCP_WND_DEFAULT);
    if (ota_ms != 0u) {
        if (ota_ms < 5000u) ota_ms = 5000u;
        if (ota_ms > 60000u) ota_ms = 60000u;
        un_net_buf_ota_ms = ota_ms;
    }
    return true;
}

static __attribute__((unused)) void un_net_buf_set_auto(uint16_t wnd) {
    un_net_buf_auto_wnd = wnd ? un_net_buf_clamp_wnd(wnd) : 0u;
}
#include "un_boot.inc"
#include "un_coproc.inc"
#include "un_lan_room.inc"
#include "un_mux.inc"
#ifdef CONFIG_UN_DEFERRED_LINK
#include "un_saved_link.inc"
#ifdef CONFIG_IDF_TARGET_ESP8266
#include "un_tls_session.inc"
#include "un_crash.inc"
#endif
#endif
#include "un_boot6.inc"
#include "un_sys_ctl.inc"
static void un_fast_sync_owned(void) {
#if defined(CONFIG_UN_UART0_FAST) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
    bool owned = un_session.active != 0;
#ifdef CONFIG_UN_BOOT6_HOST
    if (un_boot6_owned()) owned = true;
#endif
#ifdef CONFIG_UN_COPROC
    if (ucp_active) owned = true;
#endif
    if (owned) {
        un_uart0_fast_set_wake_task(un_task_handle);
        un_uart0_fast_set_owned(1u);
    } else {
        un_uart0_fast_set_owned(0u);
        un_uart0_fast_set_wake_task(NULL);
    }
#endif
}
/* Keep the idle worker/backend linked for a useful callback comparison.
 * Volatile prevents the compiler from pruning their state after seeing the
 * diagnostic entry fence. The package records the extra byte separately. */
#ifdef CONFIG_UN_UART_DIRECT
static volatile bool un_uart_direct_comparison=true;
#else
#define un_uart_direct_comparison false
#endif
/* No application/protocol inspection. Custom entry is fenced for this entire
 * comparison, including AT/status transitions during an unlocked callback.
 * An owned BL6 transfer keeps its bridge. */
static inline bool un_uart_direct(void) {
#ifdef CONFIG_UN_UART_DIRECT
    uint32_t baud=0;
    return un_transparent && !un_session.active && !un_capture &&
        !un_boot_owned() && uart_get_baudrate(esp_at_uart_port,&baud)==ESP_OK && baud>9600;
#else
    return false;
#endif
}
#ifdef CONFIG_UN_RADIO_PACING
#include "un_radio_pace.inc"
#endif
static uint32_t un_saved_baud,un_pending_baud;
static uint16_t un_saved_features;
static uint8_t un_saved_features_valid,un_exit_mode,un_pending_batch,un_baud_changed;
static esp_err_t un_uart_switch_baud(uint32_t target){
    uint32_t prev=0;
    un_baud_changed=1u;
    (void)uart_get_baudrate(esp_at_uart_port,&prev);
    (void)uart_wait_tx_done(esp_at_uart_port,pdMS_TO_TICKS(20));
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    /* uart_wait_tx_done returns when TX FIFO empties while the final byte is
     * still in the hardware shift register (~1.04 ms @ 9600, ~100 us @ 115200). */
    ets_delay_us((prev<=19200u)?2000u:250u);
#endif
    esp_err_t err = uart_set_baudrate(esp_at_uart_port,target);
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
    WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_BRK_DET_INT_CLR | UART_FRM_ERR_INT_CLR);
#endif
    return err;
}
uint8_t un_session_set_baud(uint32_t baud,uint32_t *actual){
    uint32_t target=baud?baud:un_saved_baud;
    if(target<9600u || target>2000000u)return 0;
    if(actual)*actual=target;
    un_pending_baud=target;
    return 1;
}
uint8_t un_session_set_baud_cap(uint8_t max_batch){
    if(max_batch>UN_ENCODED_MAX)return 0;
    un_pending_batch=max_batch;
    return 1;
}
uint8_t un_session_set_features(uint16_t mask,uint16_t *actual){
    if(!un_rx_filter_set_mask(mask))return 0;
    if(actual)*actual=(uint16_t)un_rx_filter_get_mask();
    return 1;
}
uint8_t un_session_link_ctrl(uint8_t action,uint8_t out[8]){
    uint32_t build=UN_BUILD_ID;
    tcpip_adapter_ip_info_t ip;
    memset(out,0,8);
#ifdef CONFIG_UN_DEFERRED_LINK
    if(action==1u && un_link_state==UNSL_HELD && un_link_saved){
        un_link_requested=true;
        if(un_task_handle)xTaskNotifyGive(un_task_handle);
    }
    out[0]=un_link_saved?1u:0u;
    out[1]=(uint8_t)un_link_state;
#else
    (void)action;
    out[0]=0u;out[1]=0u;
#endif
    out[2]=(tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA,&ip)==ESP_OK && ip.ip.addr!=0u)?1u:0u;
#if defined(CONFIG_UN_RELAY) || defined(CONFIG_UN_RUNTIME_TRACE) || defined(CONFIG_UN_COPROC)
    out[3]=un_transparent?1u:0u;
#else
    out[3]=0u;
#endif
    out[4]=(uint8_t)build;out[5]=(uint8_t)(build>>8);
    out[6]=(uint8_t)(build>>16);out[7]=(uint8_t)(build>>24);
    return 1;
}
void un_session_set_exit_mode(uint8_t mode){
    un_exit_mode=mode?1u:0u;
}
uint8_t un_session_extension(uint8_t type,const uint8_t *p,uint8_t n){
    if(un_diag_control(type,p,n))return 1;
#ifdef CONFIG_UN_RELAY
    return un_net_extension(type,p,n);
#else
    return 0;
#endif
}

void un_put(uint8_t b) {
    if(un_tx_used<sizeof(un_tx)) un_tx[un_tx_used++]=b;
    else un_io_failed=true;
#ifdef CONFIG_UN_RELAY
    if(un_client_ready() && un_tx_used>un_client.metrics.uart_peak)un_client.metrics.uart_peak=un_tx_used;
#endif
}
static bool un_raw_write(const uint8_t *data,uint16_t length) {
    while(length) {
        int32_t n=at_port_write_data((uint8_t *)data,length);
        if(n<=0 || n>length) {un_io_failed=true;return false;}
        data+=n;length-=(uint16_t)n;
    }
    return true;
}
static void un_flush_reply(void) {
    /* No SDK software TX queue in custom mode. With FIFO empty there is at
     * most one old byte in the shifter. Even if PA7 rises immediately after
     * the sample below, this single admission can add only tx_batch bytes.
     * Only this worker writes the FIFO while active; stock writers defer. */
    if(!un_tx_used || un_ack_low || un_io_failed ||
       (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS-un_ack_at<2*portTICK_PERIOD_MS ||
       ((READ_PERI_REG(UART_STATUS(esp_at_uart_port))>>UART_TXFIFO_CNT_S)&UART_TXFIFO_CNT) ||
       gpio_get_level(UN_ENTRY_GPIO)) return;
    uint32_t profile_at=un_profile_start();
    unsigned left=un_tx_used-un_tx_pos;
    if(left>un_session.tx_batch)left=un_session.tx_batch;
    int n=uart_tx_chars(esp_at_uart_port,(const char *)un_tx+un_tx_pos,left);
    if(n<0 || (unsigned)n>left){un_io_failed=true;return;}
    un_tx_pos+=(uint8_t)n;
#ifdef CONFIG_UN_RELAY
    if(un_client_ready())uc_uart_metrics(&un_client,(uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS,0,n,un_tx_used-un_tx_pos,0);
#endif
    if(un_tx_pos==un_tx_used)un_tx_pos=un_tx_used=0;
    un_profile_end(&un_profile.flush,profile_at);
}
static bool un_full_duplex(void){
#ifdef CONFIG_UN_RELAY
    return un_endpoint.snapshot_stream || un_endpoint.input_duplex ||
           un_endpoint.voice_stream ||
           (un_endpoint.start_opts & (UE_START_OPT_VOICE_STREAM | UE_START_OPT_NAME_PUSH |
                                      UE_START_OPT_INPUT_SLIM | UE_START_OPT_STATUS_PUSH |
                                      UE_START_OPT_JOIN_STREAM | UE_START_OPT_OOB_PUSH));
#else
    return false;
#endif
}
static void un_receive_byte(uint8_t byte){
#ifdef CONFIG_UN_RELAY
    if(un_client_ready())un_client.metrics.uart_rx++;
#endif
#ifdef CONFIG_UN_COPROC
    if(ucp_mux_byte(byte))return;
#endif
    if(!un_full_duplex()){un_exiting=un_session_byte(&un_session,byte)!=0;return;}
    uint8_t n=un_receive(&un_session.rx,byte);
    if(!n)return;
#ifdef CONFIG_UN_RELAY
    if(un_session.rx.data[0]==UN_SNAPSHOT_WRITE){
        ue_snapshot_write(&un_endpoint,&un_client,un_session.rx.data+1,n-1,un_now());return;
    }
    if(un_session.rx.data[0]==UN_INPUT_WRITE){ue_input_write(&un_endpoint,&un_client,un_session.rx.data+1,n-1,un_now());return;}
    if(un_session.rx.data[0]==UN_INPUT_SLIM_WRITE){ue_input_slim_write(&un_endpoint,&un_client,un_session.rx.data+1,n-1,un_now());return;}
    if(un_session.rx.data[0]==UN_JOIN_WRITE){ue_join_write(&un_endpoint,&un_client,un_session.rx.data+1,n-1,un_now());return;}
    if(un_session.rx.data[0]==UN_TIMED_WRITE){ue_timed_write(&un_endpoint,&un_client,un_session.rx.data+1,n-1,un_now());return;}
    if(un_session.rx.data[0]==UN_VOICE_WRITE){ue_voice_write(&un_endpoint,&un_client,un_session.rx.data+1,n-1,un_now());return;}
    if(un_session.rx.data[0]==UN_CHECK_WRITE){ue_check_write(&un_endpoint,&un_client,un_session.rx.data+1,n-1);return;}
#endif
    if(un_tx_used){memcpy(un_rx_pending,un_session.rx.data,n);un_rx_pending_n=n;}
    else un_exiting=un_session_dispatch(&un_session,n)!=0;
}
static int32_t un_at_read(uint8_t *buf,int32_t n) {
#ifdef CONFIG_UN_COPROC
    if(ucp_active)return 0;
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_boot6_owned())return 0;
#endif
    int32_t result;
    if(un_uart_direct())return at_port_read_data(buf,n);
    if(!un_rx_lock) return at_port_read_data(buf,n);
    UN_RT_CALL(UN_RT_READ);UN_RT_STAGE(UN_RT_READ,1);
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
    UN_RT_STAGE(UN_RT_READ,2);
#ifdef CONFIG_UN_RELAY
    if(un_inject_count && un_transparent){
        result=(n<0 || n>un_inject_count)?un_inject_count:n;
        if(buf)memcpy(buf,un_inject+un_inject_pos,result);
        un_inject_pos+=(uint8_t)result;un_inject_count-=(uint8_t)result;
        xSemaphoreGive(un_rx_lock);
        UN_RT_BYTES(UN_RT_READ,result);UN_RT_STAGE(UN_RT_READ,0);
        return result;
    }
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_boot6_eligible() && at_port_get_data_length()>0 && un_tx_lock){
        xSemaphoreTake(un_tx_lock,portMAX_DELAY);
        un_boot6_service();
        xSemaphoreGive(un_tx_lock);
    }
    if(un_boot6_owned()){xSemaphoreGive(un_rx_lock);UN_RT_STAGE(UN_RT_READ,0);return 0;}
#endif
#ifdef CONFIG_UN_COPROC
    if(ucp_probe_eligible() && (ucp_probe_pos>0u || at_port_get_data_length()>0) && un_tx_lock){
        xSemaphoreTake(un_tx_lock,portMAX_DELAY);
        ucp_probe_service();
        xSemaphoreGive(un_tx_lock);
    }
    if(ucp_active){xSemaphoreGive(un_rx_lock);UN_RT_STAGE(UN_RT_READ,0);return 0;}
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_boot6_at_available()>0){
        result=un_boot6_at_read(buf,n);
    }else
#endif
#ifdef CONFIG_UN_BOOT_STREAM
    if(un_boot_filtered() && (un_boot_idle(), un_boot_up_count>0 && un_boot_mode!=UNB_RESTORE)){
        result=un_boot_read(buf,n);
    }else
#endif
#ifdef CONFIG_UN_COPROC
    if(ucp_at_available()>0){
        result=ucp_at_read(buf,n);
    }else
#endif
#ifdef CONFIG_UN_BOOT_STREAM
    if(un_boot_filtered()){result=0;}
    else
#endif
    {UN_RT_STAGE(UN_RT_READ,3);result=un_session.active?0:at_port_read_data(buf,n);}
#ifdef CONFIG_UN_RADIO_PACING
    if(buf && result>0 && un_transparent && !un_session.active && !un_capture && !un_boot_owned())
        un_radio_arm_feed(&un_radio_arm,buf,(size_t)result);
#endif
    xSemaphoreGive(un_rx_lock);
    UN_RT_BYTES(UN_RT_READ,result);UN_RT_STAGE(UN_RT_READ,0);
    return result;
}
static int32_t un_at_available(void) {
#ifdef CONFIG_UN_COPROC
    if(ucp_active)return 0;
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_boot6_owned())return 0;
#endif
    int32_t result;
    if(un_uart_direct())return at_port_get_data_length();
    if(!un_rx_lock) return at_port_get_data_length();
    UN_RT_STAGE(UN_RT_AVAILABLE,1);
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
    UN_RT_STAGE(UN_RT_AVAILABLE,2);
#ifdef CONFIG_UN_RELAY
    if(un_inject_count && un_transparent){
        result=un_inject_count;
        xSemaphoreGive(un_rx_lock);
        UN_RT_STAGE(UN_RT_AVAILABLE,0);
        return result;
    }
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_boot6_eligible() && at_port_get_data_length()>0 && un_tx_lock){
        xSemaphoreTake(un_tx_lock,portMAX_DELAY);
        un_boot6_service();
        xSemaphoreGive(un_tx_lock);
    }
    if(un_boot6_owned()){xSemaphoreGive(un_rx_lock);UN_RT_STAGE(UN_RT_AVAILABLE,0);return 0;}
#endif
#ifdef CONFIG_UN_COPROC
    if(ucp_probe_eligible() && (ucp_probe_pos>0u || at_port_get_data_length()>0) && un_tx_lock){
        xSemaphoreTake(un_tx_lock,portMAX_DELAY);
        ucp_probe_service();
        xSemaphoreGive(un_tx_lock);
    }
    if(ucp_active){xSemaphoreGive(un_rx_lock);UN_RT_STAGE(UN_RT_AVAILABLE,0);return 0;}
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_boot6_at_available()>0){
        result=un_boot6_at_available();
        xSemaphoreGive(un_rx_lock);UN_RT_STAGE(UN_RT_AVAILABLE,0);return result;
    }
#endif
#ifdef CONFIG_UN_BOOT_STREAM
    if(un_boot_filtered()){
        un_boot_idle();
        if(un_boot_up_count>0 && un_boot_mode!=UNB_RESTORE){
            result=un_boot_up_count;
            xSemaphoreGive(un_rx_lock);UN_RT_STAGE(UN_RT_AVAILABLE,0);return result;
        }
    }
#endif
#ifdef CONFIG_UN_COPROC
    if(ucp_at_available()>0){
        result=ucp_at_available();
        xSemaphoreGive(un_rx_lock);UN_RT_STAGE(UN_RT_AVAILABLE,0);return result;
    }
#endif
#ifdef CONFIG_UN_BOOT_STREAM
    if(un_boot_filtered()){result=0;}
    else
#endif
    {UN_RT_STAGE(UN_RT_AVAILABLE,3);result=un_session.active?0:at_port_get_data_length();}
    xSemaphoreGive(un_rx_lock);
    UN_RT_STAGE(UN_RT_AVAILABLE,0);
    return result;
}
static int32_t un_at_write(uint8_t *data,int32_t n) {
#ifdef CONFIG_UN_COPROC
    if(ucp_active)return -1;
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_boot6_owned())return -1;
#endif
    int32_t done=0;
    uint32_t stream_at=un_stream_write_begin();
    if(un_uart_direct()){
        un_stream_enable();
        done=at_port_write_data(data,n);
        un_stream_write_end(n,done,stream_at);
        return done;
    }
    if(!un_writer_lock || !un_tx_lock) return at_port_write_data(data,n);
    /* Keep whole legacy calls ordered even if this producer must wait for
     * ring space. Never hold the UART TX lock while waiting for space. */
    xSemaphoreTake(un_writer_lock,portMAX_DELAY);
    UN_RT_CALL(UN_RT_WRITE);UN_RT_STAGE(UN_RT_WRITE,1);
#ifdef CONFIG_UN_BOOT_STREAM
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
    un_boot_writer=true;
    xSemaphoreGive(un_rx_lock);
#endif
    while(done<n) {
        int32_t part;
        bool deferred;
#ifdef CONFIG_UN_BOOT_STREAM
        xSemaphoreTake(un_rx_lock,portMAX_DELAY);
#endif
        xSemaphoreTake(un_tx_lock,portMAX_DELAY);
        UN_RT_STAGE(UN_RT_WRITE,2);
#ifdef CONFIG_UN_BOOT6_HOST
        if(un_boot6_owned()){
            xSemaphoreGive(un_tx_lock);
#ifdef CONFIG_UN_BOOT_STREAM
            xSemaphoreGive(un_rx_lock);
#endif
            break;
        }
#endif
        deferred=un_session.active!=0;
#ifdef CONFIG_UN_BOOT_STREAM
        if(deferred || un_capture || !un_transparent)un_boot_match=0;
        un_boot_browser_epoch();
#endif
#ifdef CONFIG_UN_RELAY
        if(un_capture){
            part=0;
            if(!deferred || UN_DEFERRED_BYTES-un_session.count>=4){
                (void)un_net_tap(data[done]);part=1;
            }
        }else
#endif
#ifdef CONFIG_UN_BOOT_STREAM
        if(un_boot_returning){
            /* A tunnel may connect during the local offline-return exchange.
             * Its beacons must not become bytes in the synthetic X frame. */
            part=n-done;
        }else if((un_boot_mode==UNB_BROWSER || un_boot_mode==UNB_DRAIN) && !deferred && un_transparent && !un_capture){
            un_boot_browser_server(data[done]);un_boot_local_flush();
            part=1;xTaskNotifyGive(un_task_handle);
        }else if(un_boot_owned() && un_boot_mode!=UNB_BROWSER){
            deferred=true;
            part=un_boot_mode==UNB_FAILED?-1:(int32_t)un_boot_stream_feed(&un_boot_stream,data+done,n-done);
            if(part>0){
                un_boot_at=un_now();un_boot_pump();
                /* Payload is already queued to the UART driver. Waking the
                 * higher-priority worker after every ring-sized piece can
                 * interrupt the producer before it replenishes TX. UART RX
                 * still wakes grants/replies; retain other phase wakeups and
                 * the worker's ordinary bounded service cadence. */
                if(un_boot_stream.state!=UB_PAYLOAD)xTaskNotifyGive(un_task_handle);
            }
        }else if(!deferred && un_transparent && !un_capture){
            uint32_t baud=0;
            bool known=uart_get_baudrate(esp_at_uart_port,&baud)==ESP_OK;
            if(known && baud==9600){
                un_boot_observe(data[done]);
                part=at_port_write_data(data+done,1);
                if(part!=1 && un_boot_owned())un_boot_fail();
                if(un_boot_owned())xTaskNotifyGive(un_task_handle);
            }else{
                un_boot_match=0;
                if(known){
                    un_stream_enable();
                    /* Stock TX can block on UART ring space. Let legacy RX
                     * and notifications run during that wait. Whole writes
                     * remain ordered by un_writer_lock; mode entry/drain is
                     * fenced until this producer returns. The9600 boot
                     * observer/owned paths retain their original locking. */
                    un_legacy_writer=true;
                    UN_RT_ENABLE();UN_RT_STAGE(UN_RT_WRITE,3);
#ifdef CONFIG_UN_RADIO_PACING
                    uint8_t radio_enabled=un_radio_arm.enabled;
                    uint32_t radio_epoch=un_radio_epoch;
#endif
                    xSemaphoreGive(un_tx_lock);xSemaphoreGive(un_rx_lock);
#ifdef CONFIG_UN_RADIO_PACING
                    part=un_radio_write(data+done,n-done,radio_enabled,radio_epoch);
#else
#ifdef CONFIG_UN_NETWORK_BENCH
                    uint32_t bench_at=un_nb_ms();
                    part=at_port_write_data(data+done,un_nb_uart_amount(n-done));
                    un_nb_uart_end(bench_at,part);
#else
                    part=at_port_write_data(data+done,n-done);
#endif
#endif
                    UN_RT_STAGE(UN_RT_WRITE,4);
                    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
                    xSemaphoreTake(un_tx_lock,portMAX_DELAY);
#ifdef CONFIG_UN_RADIO_PACING
                    /* A disconnect may occur during the unlocked write.
                     * Publish pending state only after locking the epoch. */
                    un_radio_partial_pending=radio_enabled && radio_epoch==un_radio_epoch && un_radio_pacer.used!=0u;
#endif
                    un_legacy_writer=false;
                }else part=at_port_write_data(data+done,n-done);
            }
        }else
#endif
        if(deferred) {
            uint16_t chunk=(n-done>UN_DEFERRED_BYTES)?UN_DEFERRED_BYTES:(uint16_t)(n-done);
            part=un_defer(&un_session,data+done,chunk);
        } else {
#if defined(CONFIG_UN_RUNTIME_TRACE) && !defined(CONFIG_UN_BOOT_STREAM)
            uint32_t baud=0;
            if(un_transparent && uart_get_baudrate(esp_at_uart_port,&baud)==ESP_OK && baud!=9600)
                UN_RT_ENABLE();
            UN_RT_STAGE(UN_RT_WRITE,3);
#endif
            part=at_port_write_data(data+done,n-done);
            UN_RT_STAGE(UN_RT_WRITE,4);
        }
        xSemaphoreGive(un_tx_lock);
#ifdef CONFIG_UN_BOOT_STREAM
        xSemaphoreGive(un_rx_lock);
#endif
        if(part<0 || (!part && !deferred)) break;
        if(!part) vTaskDelay(1);
        else done+=part;
    }
#ifdef CONFIG_UN_BOOT_STREAM
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
    un_boot_writer=false;
    xSemaphoreGive(un_rx_lock);
#endif
    un_stream_write_end(n,done,stream_at);
    UN_RT_BYTES(UN_RT_WRITE,done);UN_RT_STAGE(UN_RT_WRITE,0);
    xSemaphoreGive(un_writer_lock);
    return done;
}
static bool un_at_wait(int32_t timeout) {
    bool result;
    if(un_uart_direct())return at_port_wait_write_complete(timeout);
    if(!un_tx_lock) return at_port_wait_write_complete(timeout);
    UN_RT_STAGE(UN_RT_WAIT,1);
#ifdef CONFIG_UN_BOOT_STREAM
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
#endif
    xSemaphoreTake(un_tx_lock,portMAX_DELAY);
    UN_RT_STAGE(UN_RT_WAIT,2);
    /* Deferred bytes are not yet physically transmitted. Do not report them
     * drained, and do not wait for EXIT while holding a mutex it requires. */
    result=!un_session.active && !un_session.count &&
#ifdef CONFIG_UN_BOOT_STREAM
        !un_legacy_writer && (!un_boot_owned() || un_boot_mode==UNB_BROWSER) && !un_boot_local_n &&
#endif
        (UN_RT_STAGE(UN_RT_WAIT,3),at_port_wait_write_complete(timeout));
    xSemaphoreGive(un_tx_lock);
#ifdef CONFIG_UN_BOOT_STREAM
    xSemaphoreGive(un_rx_lock);
#endif
    UN_RT_STAGE(UN_RT_WAIT,0);
    return result;
}
static bool un_uart_notify(int32_t n,uint32_t timeout) {
#ifdef CONFIG_UN_COPROC
    if(ucp_active || un_bare){if(un_task_handle)xTaskNotifyGive(un_task_handle);return true;}
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_ready && un_task_handle && (un_boot6_owned() || un_boot6_eligible())){
        xTaskNotifyGive(un_task_handle);
        return true;
    }
#endif
    bool active=false;
    if(un_uart_direct())return esp_at_port_recv_data_notify(n,timeout);
    UN_RT_CALL(UN_RT_NOTIFY);UN_RT_BYTES(UN_RT_NOTIFY,n);UN_RT_STAGE(UN_RT_NOTIFY,1);
    if(un_ready) {
        xSemaphoreTake(un_rx_lock,portMAX_DELAY);
        UN_RT_STAGE(UN_RT_NOTIFY,2);
        active=un_session.active!=0;
#ifdef CONFIG_UN_BOOT_STREAM
        active=active || un_boot_filtered();
#endif
        xSemaphoreGive(un_rx_lock);
    }
    if(active) {
        xTaskNotifyGive(un_task_handle);
        UN_RT_STAGE(UN_RT_NOTIFY,0);
        return true;
    }
    UN_RT_STAGE(UN_RT_NOTIFY,3);
    bool result=esp_at_port_recv_data_notify(n,timeout);
    UN_RT_STAGE(UN_RT_NOTIFY,0);
    return result;
}
static void un_uart_overflow(void) {
    un_stream_fault(0);
    if(!un_rx_lock || !un_tx_lock) return;
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
    xSemaphoreTake(un_tx_lock,portMAX_DELAY);
    un_diagnostics.overflow++;un_diag_fault(0x06000100);
#ifdef CONFIG_UN_COPROC
    if(un_session.active && un_session_no_link) {if(ucp_rx)coproc_rx_reset(ucp_rx);}
    else
#endif
    if(un_session.active) {un_session_rx_reset(&un_session);un_io_failed=true;}
#ifdef CONFIG_UN_BOOT_STREAM
    if(un_boot_owned())un_boot_fail();
#endif
    xSemaphoreGive(un_tx_lock);xSemaphoreGive(un_rx_lock);
}
static bool un_enter(void) {
    bool entered=false;
    uint8_t fail=0;
    uint32_t baud;
    if(un_uart_direct_comparison)return false;
    if(!un_ready) return false;
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
    xSemaphoreTake(un_tx_lock,portMAX_DELAY);
    /* Do not steal bytes already submitted to an AT command/socket. Caller
     * retries only after the UART becomes idle. Nothing is flushed/discarded. */
    if(un_session.active)fail|=0x01u;
#ifdef CONFIG_UN_BOOT_STREAM
    if(un_legacy_writer || un_boot_owned() || un_boot_up_count)fail|=0x02u;
#endif
#ifdef CONFIG_UN_RADIO_PACING
    if(un_radio_partial_pending)fail|=0x04u;
#endif
    if(!gpio_get_level(UN_ENTRY_GPIO))fail|=0x08u;
    if(!fail){
        if(at_port_get_data_length()!=0)fail|=0x10u;
        else if(!at_port_wait_write_complete(250))fail|=0x20u;
        else if(uart_get_baudrate(esp_at_uart_port,&baud)!=ESP_OK || !baud)fail|=0x40u;
        else if(!un_net_acquire() ||
                gpio_set_level(UN_ENTRY_GPIO,0)!=ESP_OK ||
                gpio_set_direction(UN_ENTRY_GPIO,GPIO_MODE_OUTPUT_OD)!=ESP_OK)fail|=0x80u;
    }
    if(!fail) {
#ifdef CONFIG_IDF_TARGET_ESP8266
        un_rx_timeout_saved=un_rx_timeout_swap(UART_RX_TOUT_EN | (1UL<<UART_RX_TOUT_THRHD_S));
#endif
        un_tx_used=un_tx_pos=un_rx_pending_n=0;un_io_failed=un_exiting=false;un_io_failed_at=0u;
        /* Sample once per entry, before ENTERED. No baud negotiation, extra
         * wakeups or calculation in the pump; stock AT owns baud changes. */
        un_saved_baud=baud;un_pending_baud=0;un_pending_batch=0;un_exit_mode=0;un_baud_changed=0;
        un_saved_features=(uint16_t)un_rx_filter_get_mask();
        un_saved_features_valid=1u;
        un_session.tx_batch=UN_PA7_TX_BATCH_FOR_BAUD(baud);
        un_session_enter(&un_session);
        un_fast_sync_owned();
        un_ack_low=true;
        un_ack_at=(uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;
        un_enter_fail_mask=0u;
        entered=true;
    }else{
        un_enter_fail_mask|=fail;
    }
    xSemaphoreGive(un_tx_lock);
    xSemaphoreGive(un_rx_lock);
    return entered;
}
static void un_gpio_sample(TimerHandle_t timer) {
    (void)timer;
#ifdef CONFIG_UN_BOOT6_HOST
    if(un_boot6_owned())return;
#endif
    if(un_ready){un_failure_tick();un_stream_tick();UN_RT_TICK();}
    /* No UART locks or network operations in the timer service. Sampling
     * continues even while the UART worker waits for a stock TX to drain. */
    if(un_ready && !un_session.active && un_trigger_sample(&un_trigger,gpio_get_level(UN_ENTRY_GPIO)!=0,
            (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS)) {
#ifdef CONFIG_UN_COPROC
        un_pin_no_link=false;
#endif
        un_pin_requested=true;xTaskNotifyGive(un_task_handle);
    }
#ifdef CONFIG_UN_COPROC
    if(un_ready && !un_session.active && uncp_sample(&un_coproc_pulse,gpio_get_level(UN_ENTRY_GPIO)!=0,
            (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS)) {
        un_pin_no_link=true;un_pin_requested=true;xTaskNotifyGive(un_task_handle);
    }
#endif
#ifdef CONFIG_UN_DEFERRED_LINK
    if(un_ready && !un_session.active)
        un_link_sample(gpio_get_level(UN_ENTRY_GPIO)!=0,(uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS);
#endif
}
static void un_exit_locked(void) {
    uint8_t chunk[32],n;
    un_net_close();
#if defined(CONFIG_UN_MUX) && !defined(CONFIG_UN_COPROC)
    un_mux_stop();
#endif
#ifdef CONFIG_UN_COPROC
    ucp_exit_locked();
#endif
    un_pending_baud=0;un_pending_batch=0;
    if(!un_exit_mode){
        if(un_saved_baud && un_baud_changed){
            uint32_t cur=0;
            if(uart_get_baudrate(esp_at_uart_port,&cur)==ESP_OK && cur!=un_saved_baud){
                (void)un_uart_switch_baud(un_saved_baud);
            }
        }
        if(un_saved_features_valid)(void)un_rx_filter_set_mask(un_saved_features);
    }else{
#ifdef CONFIG_UN_DEFERRED_LINK
        if(un_link_state==UNSL_HELD && un_link_saved)un_link_requested=true;
#endif
    }
    un_saved_baud=0;un_saved_features_valid=0;un_exit_mode=0;un_baud_changed=0;
    /* Caller holds RX and TX locks; custom EXIT ACK has left the FIFO.
     * EXIT explicitly commits the AVR to receiving the unpaced stock stream.
     * Existing writer calls remain blocked until this old output is drained. */
    do {
        n=0;
        while(n<sizeof(chunk) && un_deferred_pop(&un_session,&chunk[n])) n++;
        if(n) un_raw_write(chunk,n);
    } while(n);
#ifdef CONFIG_IDF_TARGET_ESP8266
    (void)un_rx_timeout_swap(un_rx_timeout_saved);
#endif
    if(un_ack_low)(void)gpio_set_direction(UN_ENTRY_GPIO,GPIO_MODE_INPUT);
    un_session.active=0;un_session_rx_reset(&un_session);
    un_fast_sync_owned();
    un_exiting=un_ack_low=false;un_io_failed=false;un_io_failed_at=0u;un_tx_pos=un_tx_used=un_rx_pending_n=0;
    un_pin_requested=false;un_pin_retry_armed=un_pin_link_ready=un_enter_fail_mask=0u;
    un_pin_requested_at=0u;memset(&un_trigger,0,sizeof(un_trigger));
#ifdef CONFIG_UN_COPROC
    un_pin_no_link=false;un_session_no_link=false;
    memset(&un_coproc_pulse,0,sizeof(un_coproc_pulse));
#endif
#ifdef CONFIG_UN_DEFERRED_LINK
    memset(&un_link_pulse,0,sizeof(un_link_pulse)); /* the session used the pin as flow control */
#endif
}
static void un_service(void) {
        bool exit=false;
        uint32_t now;
        if(un_ready) {
            UN_RT_STAGE(UN_RT_WORKER,1);
#ifdef CONFIG_UN_BOOT6_HOST
            un_boot6_prelock_service();
#endif
            if(un_pin_requested){
#ifdef CONFIG_UN_DEFERRED_LINK
                /* 500..900 ms no-TLS coproc/UMX pulse skips starting the deferred TLS link. */
#ifdef CONFIG_UN_COPROC
                if(un_pin_no_link)un_pin_link_ready=1u;
#endif
                /* A held saved link starts before the session enters over it. */
                if(!un_pin_link_ready && un_link_entry_ready())un_pin_link_ready=1u;
                if(un_pin_link_ready){
#else
                {
#endif
                    if(un_enter()){
#ifdef CONFIG_UN_COPROC
                        un_session_no_link=un_pin_no_link;
                        un_pin_no_link=false;
#endif
                        un_pin_requested=false;
                        un_pin_retry_armed=un_pin_link_ready=un_enter_fail_mask=0u;
                        un_pin_requested_at=0u;
                    }else{
                        uint32_t retry_now=(uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;
                        if(!un_pin_retry_armed){
                            un_pin_retry_armed=1u;un_pin_requested_at=retry_now;
                        }else if((uint32_t)(retry_now-un_pin_requested_at)>=UN_PIN_RETRY_MS){
                            un_diag_fault(0x06000300u|(uint32_t)un_enter_fail_mask);
#ifdef CONFIG_UN_COPROC
                            un_pin_no_link=false;
#endif
                            un_pin_requested=false;
                            un_pin_retry_armed=un_pin_link_ready=un_enter_fail_mask=0u;
                            un_pin_requested_at=0u;
                        }
                    }
                }
            }
#ifdef CONFIG_UN_DEFERRED_LINK
            un_link_service();
#endif
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
            un_wifi_fast_service();
#endif
            uint32_t profile_at=un_profile_start();
            xSemaphoreTake(un_rx_lock,portMAX_DELAY);
            UN_RT_STAGE(UN_RT_WORKER,2);
            xSemaphoreTake(un_tx_lock,portMAX_DELAY);
            UN_RT_STAGE(UN_RT_WORKER,3);
            un_profile_end(&un_profile.lock_wait,profile_at);
            /* Entry may have waited for old stock TX; never compare an ACK
             * timestamp against the worker's earlier pre-entry clock. */
            now=(uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;
            uint32_t service_start=(uint32_t)un_diag_time_us();
            if(un_session.active){un_diag_service(&un_diagnostics,service_start);un_profile_sample();
                un_diag_pause(&un_diagnostics,service_start,!un_ack_low && gpio_get_level(UN_ENTRY_GPIO));
            }else{un_diag_pause(&un_diagnostics,service_start,0);un_diagnostics.service_valid=0;}
#ifdef CONFIG_UN_RELAY
            if(un_session.active && un_client_ready())uc_uart_metrics(&un_client,now,0,0,un_tx_used-un_tx_pos,
                un_tx_used && !un_ack_low && gpio_get_level(UN_ENTRY_GPIO));
#endif
            profile_at=un_profile_start();
            if(un_session.active) {
                uint8_t byte;unsigned budget=512;
                if(un_ack_low && now-un_ack_at>=UN_PA7_ACK_MS+portTICK_PERIOD_MS) {
                    if(gpio_set_direction(UN_ENTRY_GPIO,GPIO_MODE_INPUT)==ESP_OK) {
                        un_ack_low=false;un_ack_at=now;
                        /* Let the open-drain line rise before interpreting
                         * low as AVR READY; do not sample our own ACK tail. */
                    }
                    else un_io_failed=true;
                }
                un_flush_reply();
                if(!un_tx_used && un_rx_pending_n){
                    memcpy(un_session.rx.data,un_rx_pending,un_rx_pending_n);
                    un_exiting=un_session_dispatch(&un_session,un_rx_pending_n)!=0;
                    un_rx_pending_n=0;un_flush_reply();
                }
                /* Keep a complete pending reply until delivered. A pause
                 * never blocks network polling, nor permits a later response
                 * to overwrite/interleave with this one. One request at a time. */
                if(!un_tx_used && now-un_last_rx>250) un_session_rx_reset(&un_session);
#ifdef CONFIG_UN_COPROC
                if(ucp_rx && ucp_rx->pos>0 && now-un_last_rx>60) coproc_rx_reset(ucp_rx);
#endif
                while(!un_ack_low && (!un_tx_used || un_full_duplex()) && !un_rx_pending_n && !un_exiting && !un_io_failed &&
                      budget && at_port_get_data_length()>0) {
#ifdef CONFIG_UN_COPROC
                    if(ucp_rx && ucp_rx->pos>0u && ucp_rx->expected>ucp_rx->pos) {
                        uint16_t rem=(uint16_t)(ucp_rx->expected-ucp_rx->pos);
                        int32_t avail=at_port_get_data_length();
                        if(avail>(int32_t)rem) avail=(int32_t)rem;
                        if(avail>(int32_t)budget) avail=(int32_t)budget;
                        if(avail>64) avail=64;
                        if(avail>1) {
                            uint8_t rbuf[64];
                            int32_t got=at_port_read_data(rbuf,avail);
                            if(got<=0) break;
                            un_last_rx=now;
                            for(int32_t ri=0;ri<got;++ri) un_receive_byte(rbuf[ri]);
                            un_flush_reply();
                            budget-=(unsigned)got;
                            continue;
                        }
                    }
#endif
                    if(at_port_read_data(&byte,1)!=1) break;
                    budget--;
                    un_last_rx=now;
                    un_receive_byte(byte);
                    un_flush_reply();
                }
                if(un_pending_baud && !un_tx_used && !un_io_failed &&
                   !((READ_PERI_REG(UART_STATUS(esp_at_uart_port))>>UART_TXFIFO_CNT_S)&UART_TXFIFO_CNT)){
                    uint32_t target=un_pending_baud;uint8_t cap=un_pending_batch;
                    un_pending_baud=0;un_pending_batch=0;
                    if(un_uart_switch_baud(target)==ESP_OK){
                        uint8_t batch=UN_PA7_TX_BATCH_FOR_BAUD(target);
                        if(cap && cap<batch)batch=cap;
                        un_session.tx_batch=batch;
                    }
                }
                if(un_io_failed){
                    if(!un_io_failed_at)un_io_failed_at=now?now:1u;
                    if(un_exiting || (uint32_t)(now-un_io_failed_at)>=UN_IO_FAIL_EXIT_MS){
                        /* Recover from sticky I/O failure by cleanly exiting custom
                         * mode and restoring the saved baud rate after the fail-closed
                         * quiet window instead of wedging until ESP reset. */
                        un_diag_fault(0x06000200);
                        un_exit_locked();exit=true;
                    }
                }else{
                    un_io_failed_at=0u;
                }
                if(un_session.active && un_exiting && !un_tx_used && !un_io_failed &&
                   !((READ_PERI_REG(UART_STATUS(esp_at_uart_port))>>UART_TXFIFO_CNT_S)&UART_TXFIFO_CNT) &&
                   !gpio_get_level(UN_ENTRY_GPIO)) {
                    un_exit_locked();exit=true;
                }
            }
            un_profile_end(&un_profile.uart,profile_at);
            /* UART notification wakes this worker. Parse a new sample before
             * network scheduling, avoiding a further 5 ms wait to transmit.
             * Run Bootloader 6 probe/host BEFORE legacy boot stream so 9600-baud
             * 1B 'B' 'L' '6' probes are matched before forwarding other bytes. */
#ifdef CONFIG_UN_BOOT6_HOST
            un_boot6_service();
            if(un_boot6_released){un_boot6_released=false;exit=true;}
#endif
#ifdef CONFIG_UN_COPROC
            ucp_probe_service();
#endif
#ifdef CONFIG_UN_BOOT_STREAM
            if(
#ifdef CONFIG_UN_BOOT6_HOST
               !un_boot6_owned()
#else
               true
#endif
              ){
                profile_at=un_profile_start();
                UN_RT_STAGE(UN_RT_WORKER,4);
                un_boot_service();
                if(un_boot_released){un_boot_released=false;exit=true;}
                un_profile_end(&un_profile.boot,profile_at);
            }
#endif
            UN_RT_STAGE(UN_RT_WORKER,5);un_net_poll();
#if defined(CONFIG_UN_RELAY) && !defined(UN_NET_HOST_TEST)
            un_udp_wake_ensure();
#endif
#ifdef CONFIG_UN_COPROC
            if(un_session.active && ucp_ctx && ucp_ctx->pa7_mode!=COPROC_PA7_FLOW)ucp_pa7_poll_locked();
#endif
#ifdef CONFIG_UN_RELAY
            profile_at=un_profile_start();
            if(un_session.active && !un_ack_low && !un_exiting && !un_io_failed &&
               !un_tx_used && !un_rx_pending_n && !un_session.rx.count && !at_port_get_data_length()){
                /* Network polling may receive a packet on a later RTOS tick.
                 * Aging that new timestamp against the earlier UART snapshot
                 * wraps unsigned elapsed time and falsely expires the peer. */
                if(!ue_service(&un_endpoint,&un_game,&un_client,un_now()))
                    ug_push(&un_game,&un_client);
                un_flush_reply();
            }
            un_profile_end(&un_profile.endpoint,profile_at);
#endif
            int32_t internal_pending=0;
#ifdef CONFIG_UN_RELAY
            internal_pending=un_inject_count;
#ifdef CONFIG_UN_BOOT_STREAM
            if(un_boot_mode!=UNB_RESTORE)internal_pending+=un_boot_up_count;
#endif
#endif
#ifdef CONFIG_UN_BOOT6_HOST
            internal_pending+=un_boot6_at_available();
#endif
#ifdef CONFIG_UN_COPROC
            internal_pending+=ucp_at_available();
#endif
            uint32_t work=(uint32_t)un_diag_time_us()-service_start;
            if(work>un_diagnostics.service_work)un_diagnostics.service_work=work;
            if(un_io_failed)un_diag_fault(0x06000200);
#ifdef CONFIG_UN_RELAY
            if(un_client_ready() && un_client.failure.source)un_diag_fault(((uint32_t)un_client.failure.source<<24)|
                ((uint32_t)un_client.failure.stage<<16)|((uint32_t)un_client.failure.reason<<8)|un_client.failure.peers);
#endif
            xSemaphoreGive(un_tx_lock);
            xSemaphoreGive(un_rx_lock);
            UN_RT_STAGE(UN_RT_WORKER,6);
            if(internal_pending)esp_at_port_recv_data_notify(internal_pending,0);
            if(exit) {
                int32_t pending=at_port_get_data_length();
                if(pending>0) esp_at_port_recv_data_notify(pending,portMAX_DELAY);
            }
            UN_RT_STAGE(UN_RT_WORKER,0);
        }
}
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
/* The Wi-Fi hardware's counter; it need not run in the no-Wi-Fi mode. */
static uint32_t un_brk_us(void) {
#ifdef UN_BARE
    if (un_bare) return (uint32_t)esp_timer_get_time();
#endif
    return REG_READ(WDEV_COUNT_REG);
}
#endif
static void un_check_uart_break(void) {
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
    if (!un_ready || !un_rx_lock || !un_tx_lock) return;
    if (!(READ_PERI_REG(UART_INT_RAW(esp_at_uart_port)) & UART_BRK_DET_INT_RAW)) return;
    /* Qualify a genuine >=15 ms AVR soft-reset BREAK vs a 2.8-100 us high-baud
     * 0x00/framing-error BRK_DET glitch: RXD must stay continuously LOW for
     * >= 1,200 us (monotonic 1 MHz WDEV_COUNT_REG), then release HIGH within
     * 50 ms so a grounded wire cannot hang us and a 1-byte glitch NEVER kills
     * an active BL6 or 3.58M UNOS session! */
    uint32_t t0 = un_brk_us();
    uint32_t low_us = 0u;
    for (;;) {
        if (READ_PERI_REG(UART_STATUS(esp_at_uart_port)) & UART_RXD) {
            break;
        }
        low_us = un_brk_us() - t0;
        if (low_us >= 65000u) {
            WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_BRK_DET_INT_CLR);
            return;
        }
    }
    if (low_us < 1200u) {
        un_brk_false_cnt++;
        WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_BRK_DET_INT_CLR);
        return;
    }
    WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_BRK_DET_INT_CLR);
    xSemaphoreTake(un_rx_lock, portMAX_DELAY);
    xSemaphoreTake(un_tx_lock, portMAX_DELAY);
    if (un_session.active) un_exit_locked();
#ifdef CONFIG_UN_COPROC
    if (ucp_active) ucp_exit_locked();
    ucp_probe_pos = 0u;
    ucp_pass_pos = ucp_pass_len = 0u;
#endif
#ifdef CONFIG_UN_BOOT6_HOST
    if (un_boot6_owned()) un_boot6_release_locked();
    un_boot6_probe_match = 0u;
    un_boot6_pass_pos = un_boot6_pass_len = 0u;
#endif
#ifdef CONFIG_UN_BOOT_STREAM
    if (un_boot_owned()) un_boot_release();
#endif
    {
        uint32_t cur = 0u;
        if (uart_get_baudrate(esp_at_uart_port, &cur) != ESP_OK || cur != 9600u) {
            (void)uart_set_baudrate(esp_at_uart_port, 9600u);
        }
    }
    (void)uart_flush_input(esp_at_uart_port);
    {
        uint8_t trash[32];
        for (unsigned k = 0; k < 16u && at_port_get_data_length() > 0; ++k) {
            if (at_port_read_data(trash, sizeof(trash)) <= 0) break;
        }
    }
    WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_BRK_DET_INT_CLR | UART_FRM_ERR_INT_CLR);
    un_fast_sync_owned();
    xSemaphoreGive(un_tx_lock);
    xSemaphoreGive(un_rx_lock);
#endif
}
#ifdef UN_BARE
static void un_bare_worker(void) {
    TickType_t last=xTaskGetTickCount();
    for(;;) {
        un_check_uart_break();
        if(ucp_tick())last=xTaskGetTickCount();
        else {
            uint8_t b;
            xSemaphoreTake(un_rx_lock,portMAX_DELAY);
            xSemaphoreTake(un_tx_lock,portMAX_DELAY);
            while(!ucp_active && at_port_get_data_length()>0 && at_port_read_data(&b,1)==1) {
                if(b==0x1Bu && !ucp_probe_pos)esp_restart(); /* BL6 */
                ucp_probe_byte(b);
            }
            ucp_pass_pos=ucp_pass_len=0u;
            xSemaphoreGive(un_tx_lock);
            xSemaphoreGive(un_rx_lock);
            if(xTaskGetTickCount()-last>pdMS_TO_TICKS(2500))esp_restart();
        }
        ulTaskNotifyTake(pdTRUE,1);
    }
}
#endif
static void un_worker(void *unused) {
    (void)unused;
#ifdef UN_BARE
    if(un_bare)un_bare_worker();
#endif
    for(;;) {
        un_check_uart_break();
#ifdef CONFIG_UN_BOOT6_HOST
        /* Fast path when BL6 owns UART0: go straight into un_service() with zero
         * unrelated coproc/mux overhead so TICK replies start in <100 us! */
        if (un_boot6_owned()) {
            un_service();
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(UN_PA7_SERVICE_MS) ? pdMS_TO_TICKS(UN_PA7_SERVICE_MS) : 1);
            continue;
        }
#endif
#ifdef CONFIG_UN_COPROC
        /* Fast path when PA7 coprocessor (e.g. UNOS) owns UART0: skip unrelated
         * BL6/LAN-room/probe work while still pumping UMX1 sockets. */
        if (un_session.active && ucp_ctx) {
#ifdef CONFIG_UN_MUX
            un_mux_tick();
#endif
            un_service();
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(UN_PA7_SERVICE_MS) ? pdMS_TO_TICKS(UN_PA7_SERVICE_MS) : 1);
            continue;
        }
#endif
#ifdef CONFIG_UN_RX_PATH_TRACE
        un_rx_path_tick();
#endif
#ifdef CONFIG_UN_NETWORK_BENCH
        un_nb_tick();
#endif
#ifdef CONFIG_UN_LOW_LATENCY
        un_network_beacon_service();
#endif
#ifdef CONFIG_UN_COPROC
        ucp_ntp_tick();
        if(ucp_tick()){
#ifdef CONFIG_UN_BOOT6_HOST
            un_boot6_app_dbg_tick();
#endif
#ifdef CONFIG_UN_MUX
            un_mux_tick();
#endif
#ifdef CONFIG_UN_LAN_ROOM
            un_lan_room_tick();
#endif
            ulTaskNotifyTake(pdTRUE,1);continue;
        }
#endif
#ifdef CONFIG_UN_BOOT6_HOST
        un_boot6_app_dbg_tick();
#endif
#ifdef CONFIG_UN_LAN_ROOM
        un_lan_room_tick();
#endif
#ifdef CONFIG_UN_MUX
        un_mux_tick();
#endif
        un_service();
        /* A 1 ms active receive/pump cadence; stock mode keeps the old idle
         * budget. UART notifications still wake immediately. */
        TickType_t delay=pdMS_TO_TICKS((un_session.active || un_pin_requested
#ifdef CONFIG_UN_LAN_ROOM
            || un_lan_room_busy()
#endif
#ifdef CONFIG_UN_BOOT_STREAM
            || un_boot_owned()
#endif
#ifdef CONFIG_UN_BOOT6_HOST
            || un_boot6_owned()
#endif
            )?UN_PA7_SERVICE_MS:5);
        ulTaskNotifyTake(pdTRUE,delay?delay:1);
    }
}
#if defined(CONFIG_UN_RELAY) && !defined(UN_NET_HOST_TEST)
/* Lazily spawned only while a relay game session has an open un_socket so idle/BL6/UNOS
 * keep +1,184 B contiguous DRAM free for mbedTLS 16 KiB RX records! */
static volatile uint8_t un_udp_wake_running;
static void un_udp_wake_task(void *unused) {
    (void)unused;
    while (un_session.active && un_socket >= 0 && un_socket < FD_SETSIZE && un_task_handle) {
        int fd = un_socket;
        fd_set rfds;
        struct timeval tv = { 0, 20000 }; /* 20 ms re-check if socket closes */
        FD_ZERO(&rfds);
        FD_SET(fd, &rfds);
        if (select(fd + 1, &rfds, NULL, NULL, &tv) > 0 && un_task_handle) {
            xTaskNotifyGive(un_task_handle);
            taskYIELD();
        }
    }
    un_udp_wake_running = 0u;
    vTaskDelete(NULL);
}
static void un_udp_wake_ensure(void) {
    if (!un_udp_wake_running && un_session.active && un_socket >= 0 && un_task_handle) {
        un_udp_wake_running = 1u;
        if (xTaskCreate(un_udp_wake_task, "un-udp", 1024, NULL, 5, NULL) != pdPASS) {
            un_udp_wake_running = 0u;
        }
    }
}
#endif
static void un_platform_init(void) {
#if defined(CONFIG_UN_DEFERRED_LINK) && defined(CONFIG_IDF_TARGET_ESP8266)
    un_restore_baud();
#endif
#if defined(CONFIG_ESP_CONSOLE_UART_NUM) && CONFIG_ESP_CONSOLE_UART_NUM == CONFIG_AT_UART_PORT
    /* Console writes would bypass ownership and invalidate the tail bound. */
    return;
#endif
    un_rx_lock=xSemaphoreCreateMutex();un_tx_lock=xSemaphoreCreateMutex();
    un_writer_lock=xSemaphoreCreateMutex();
    if(!un_rx_lock || !un_tx_lock || !un_writer_lock) return;
    un_diag_init();
    un_session.capabilities=UN_CAP_CONTROL|UN_CAP_LEGACY_RX;
#ifdef CONFIG_UN_RELAY
    un_session.capabilities|=UN_CAP_RELAY|UN_CAP_DIRECT|UN_CAP_GAME|UN_CAP_OOB;
#endif
    /* Factory pin tables may reassign UART pins: reject an entry-pin collision. */
#ifdef CONFIG_IDF_TARGET_ESP32C3
    if(g_uart_port_pin.tx_pin==UN_ENTRY_GPIO || g_uart_port_pin.rx_pin==UN_ENTRY_GPIO ||
       g_uart_port_pin.cts_pin==UN_ENTRY_GPIO || g_uart_port_pin.rts_pin==UN_ENTRY_GPIO) return;
#else
    if(s_at_uart_port_pin.tx==UN_ENTRY_GPIO || s_at_uart_port_pin.rx==UN_ENTRY_GPIO ||
       s_at_uart_port_pin.cts==UN_ENTRY_GPIO || s_at_uart_port_pin.rts==UN_ENTRY_GPIO) return;
#endif
    {
        gpio_config_t cfg={0};
        cfg.pin_bit_mask=1UL<<UN_ENTRY_GPIO;cfg.mode=GPIO_MODE_INPUT;
        cfg.pull_up_en=GPIO_PULLUP_ENABLE;cfg.intr_type=GPIO_INTR_DISABLE;
        if(gpio_config(&cfg)!=ESP_OK) return;
    }
    un_gpio_timer=xTimerCreate("un-gpio",pdMS_TO_TICKS(5)?pdMS_TO_TICKS(5):1,
        pdTRUE,NULL,un_gpio_sample);
    if(!un_gpio_timer) return;
    if(xTaskCreate(un_worker,"uzenet",UN_WORKER_STACK,NULL,5,&un_task_handle)!=pdPASS)
        un_task_handle=NULL;
}
#ifdef UN_BARE
void __real_app_main(void);
void __wrap_app_main(void) {
    if(!un_crash_take_bare()){__real_app_main();return;}
    un_bare=true;
    nvs_flash_init(); /* the UART's settings */
    at_uart_init();
    (void)uart_set_baudrate(esp_at_uart_port,9600u);
    un_platform_init();
    un_ready=un_task_handle!=NULL;
    if(!un_ready)esp_restart();
}
#elif defined(CONFIG_IDF_TARGET_ESP8266) && defined(CONFIG_UN_DEFERRED_LINK) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
void __real_app_main(void);
void __wrap_app_main(void) { __real_app_main(); }
#endif
/* Read-only installer identity. This does not enter the binary UART mode. */
static uint8_t un_query_firmware(uint8_t *cmd_name) {
#ifdef CONFIG_IDF_TARGET_ESP32C3
    static const uint8_t reply[]="+UZFW:4,2\r\n";
#else
    static const uint8_t reply[]="+UZFW:4,1\r\n";
#endif
    (void)cmd_name;
    if(!un_ready) return ESP_AT_RESULT_CODE_ERROR;
    esp_at_port_write_data((uint8_t *)reply,sizeof(reply)-1);
    return ESP_AT_RESULT_CODE_OK;
}
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
#include "un_rx_filter.inc"
#endif
/* Only non-AT+UN* commands remain registered (stock AT is untouched; all UzeNet
 * admin/link/diag/BL6/LAN/room controls live under binary COPROC_CMD_SYS_CTL). */
static esp_at_cmd_struct un_identity_command[]={
    {"+UZFW",NULL,un_query_firmware,NULL,NULL}
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST)
    ,{"+F",un_test_rx_filter,un_query_rx_filter,un_setup_rx_filter,NULL}
    ,{"+FD",NULL,un_query_rx_filter_stats,NULL,NULL}
#endif
};
static void un_start(void) {
    /* Pin entry is the only entry path. Never advertise readiness without a
     * worker and a running sampler. The identity query cannot enter game mode. */
    un_net_init();
    un_ready=un_task_handle!=NULL && un_gpio_timer!=NULL &&
        xTimerStart(un_gpio_timer,0)==pdPASS;
    esp_at_custom_cmd_array_regist(un_identity_command,sizeof un_identity_command/sizeof *un_identity_command);
#ifdef CONFIG_UN_DEFERRED_LINK
    un_link_init();
#endif
#ifdef CONFIG_UN_COPROC
    ucp_ntp_load_tz();
#endif
    if(un_ready && !un_uart_direct_comparison) un_session.capabilities|=UN_CAP_GPIO_ENTRY|UN_CAP_PA7_FLOW;
    else
        un_session.capabilities&=(uint8_t)~(UN_CAP_GPIO_ENTRY|UN_CAP_PA7_FLOW);
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
    WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_BRK_DET_INT_CLR);
#endif
}
#endif
