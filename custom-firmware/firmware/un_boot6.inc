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
#include <stdarg.h>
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
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
static volatile bool un_boot6_enter_pending;
#ifndef CONFIG_UN_DEFERRED_LINK
extern int at_get_transmission_mode(void);
extern void esp_at_transmit_terminal(void);
extern void at_socket_client_cleanup_all_task(void);
#endif
#endif
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
static bool un_boot6_turbo_active;
static bool un_boot6_need_pace_gap;
static uint32_t un_boot6_tick_us;
static bool un_boot6_tick_valid;
static uint32_t un_boot6_last_nudge_ms;
static uint32_t un_boot6_nudge_cnt;

static void un_boot6_io_tx(void *ctx, const uint8_t *data, size_t len);
static uint32_t __attribute__((noinline)) un_boot6_largest_free_block(void)
{
    uint32_t lo = 0u, hi = esp_get_free_heap_size() & ~63u;
    while (lo + 64u <= hi) {
        uint32_t mid = ((lo + hi + 64u) >> 1) & ~63u;
        void *p = malloc(mid);
        if (p) {
            free(p);
            lo = mid;
        } else {
            hi = (mid >= 64u) ? (mid - 64u) : 0u;
        }
    }
    return lo;
}

/* Hardware 32-bit 1.000 MHz monotonic microsecond counter (WDEV_COUNT_REG). */
static inline uint32_t un_boot6_now_us(void)
{
    return REG_READ(WDEV_COUNT_REG);
}

/* Bus-free pure-CPU microsecond delay (zero WDEV/APB peripheral polling):
 * reads Xtensa's core-internal CCOUNT register instead of spinning on
 * WDEV_COUNT_REG while handling 1 kHz SysTick CCOUNT->0 resets cleanly. */
static void __attribute__((noinline)) un_boot6_delay_us(uint32_t us)
{
    if (us == 0u) return;
#if defined(__XTENSA__) && !defined(UN_DIAG_HOST_TEST)
    uint32_t cpm = (esp_clk_cpu_freq() >= 120000000u) ? 160u : 80u;
    uint32_t target = us * cpm;
    uint32_t elapsed = 0u;
    uint32_t prev;
    __asm__ volatile ("rsr.ccount %0" : "=a"(prev));
    while (elapsed < target) {
        __asm__ volatile ("nop; nop; nop; nop");
        uint32_t now;
        __asm__ volatile ("rsr.ccount %0" : "=a"(now));
        uint32_t delta = (now >= prev) ? (now - prev) : (now + 32u);
        elapsed += delta;
        prev = now;
    }
#else
    uint32_t t0 = un_boot6_now_us();
    while ((uint32_t)(un_boot6_now_us() - t0) < us) {
    }
#endif
}
#else
static inline uint32_t un_boot6_largest_free_block(void)
{
    return 0u;
}
#endif
static UnBoot6DeltaCache *un_boot6_delta_cache;
#if defined(CONFIG_UN_COPROC) || !defined(UN_NET_HOST_TEST)
static void un_boot6_free_delta_cache(void)
{
    if (un_boot6_delta_cache) {
        free(un_boot6_delta_cache);
        un_boot6_delta_cache = NULL;
        if (un_boot6_ctx) un_boot6_ctx->io.delta_cache = NULL;
    }
}
#endif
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
#include <fcntl.h>
#ifndef CONFIG_UN_BOOT6_UPDATER_URL
#define CONFIG_UN_BOOT6_UPDATER_URL "http://uzenet.us/api/roms/updater/"
#endif

/* Minimal sequential lwIP HTTP/1.1 + esp_tls HTTPS Range stream for public
 * RUCAT3 downloads, with automatic HTTPS JSON fallback to /api/roms when
 * /api/roms/updater/catalog.rum returns 404 on uzenet.us.
 * Zero extra heap allocation for catalog parsing (streams directly into the
 * already-allocated un_boot6_ctx->online[] array, keeping mbedTLS heap free). */
/* Lean 328 B mbedTLS 1.2 client wrapper (replaces 1940 B esp_tls_t with its
 * unused 2x408 B X.509 cert structs, 420 B entropy, and 320 B ctr_drbg ->
 * saves +1612 B heap during 16 KiB TLS RX records for catalog + ROM downloads!). */
typedef struct {
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config  conf;
    mbedtls_net_context fd;
} un_b6_tls_t;

static int un_boot6_http_fd = -1;
static un_b6_tls_t *un_boot6_http_tls;
static char un_boot6_http_path[24];
static uint32_t un_boot6_http_pos;
static uint32_t un_boot6_http_end;
static bool un_boot6_http_open;
/* Single-threaded under un_rx_lock + un_tx_lock; keep off un_worker stack! */
static char un_boot6_http_req[224];
static char un_boot6_http_host[64];
static char un_boot6_http_port[8];
static uint16_t un_boot6_api_ids[BL6_MAX_ONLINE];
static uint8_t un_boot6_api_count;

static int un_b6_tls_rng(void *ctx, unsigned char *buf, size_t len)
{
    (void)ctx;
    esp_fill_random(buf, len);
    return 0;
}

static void __attribute__((noinline)) un_b6_tls_close(un_b6_tls_t *t)
{
    if (!t) return;
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
    if (un_http_pinned_ssl == &t->ssl) un_http_pinned_ssl = NULL;
#endif
    int fd = t->fd.fd;
    mbedtls_ssl_free(&t->ssl);
    mbedtls_ssl_config_free(&t->conf);
    if (fd >= 0) {
        /* Drain peer FIN on Connection: close so remote server takes TIME_WAIT
         * instead of pinning a 120 s 216 B lwIP tcp_pcb island in ESP8266 DRAM! */
        int fl = lwip_fcntl(fd, F_GETFL, 0);
        if (fl >= 0 && (fl & O_NONBLOCK)) {
            (void)lwip_fcntl(fd, F_SETFL, fl & ~O_NONBLOCK);
        }
        struct timeval tv = { 0, 120000 };
        (void)lwip_setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        char drain[32];
        for (uint8_t k = 0u; k < 4u; ++k) {
            if (lwip_recv(fd, drain, sizeof(drain), 0) <= 0) break;
        }
    }
    mbedtls_net_free(&t->fd);
    free(t);
    un_net_buf_set_auto(0u);
}

static void un_boot6_esp_http_close(bool free_handle)
{
    (void)free_handle;
    if (un_boot6_http_tls) {
        un_b6_tls_close(un_boot6_http_tls);
        un_boot6_http_tls = NULL;
    }
    if (un_boot6_http_fd >= 0) {
        lwip_close(un_boot6_http_fd);
        un_boot6_http_fd = -1;
    }
    un_boot6_http_open = false;
    un_boot6_http_path[0] = '\0';
    un_boot6_http_pos = 0u;
    un_boot6_http_end = 0u;
}

static unsigned char __attribute__((noinline)) un_b6_83_char(unsigned char c)
{
    if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 32u);
    return ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') ? c : 0u;
}

static bool un_boot6_is_valid_83_uze(const char *src, char out[13])
{
    const char *dot = strchr(src, '.');
    if (!dot || dot == src) return false;
    size_t slen = (size_t)(dot - src);
    if (slen == 0u || slen > 8u || strchr(dot + 1, '.') != NULL) return false;
    if (!un_strncaseeq(dot + 1, "UZE", 3u) || dot[4] != '\0') return false;
    for (size_t i = 0u; i < slen; ++i) {
        unsigned char c = un_b6_83_char((unsigned char)src[i]);
        if (!c) return false;
        out[i] = (char)c;
    }
    memcpy(out + slen, ".UZE", 5u);
    return true;
}

static void un_boot6_make_83_uze(const char *file_name, const char *room_id, uint16_t api_id,
                                 const UnBoot6OnlineEntry *existing, uint8_t count, char out[13])
{
    if (!un_boot6_is_valid_83_uze(file_name, out)) {
        size_t n = 0u;
        for (size_t i = 0u; room_id[i] != '\0' && n < 8u; ++i) {
            unsigned char c = un_b6_83_char((unsigned char)room_id[i]);
            if (c) out[n++] = (char)c;
        }
        if (n == 0u) {
            n = (size_t)snprintf(out, 9u, "ROM%u", (unsigned)api_id);
        }
        memcpy(out + n, ".UZE", 5u);
    }
    /* Ensure unique 8.3 name across catalog entries */
    for (uint8_t i = 0u; i < count; ++i) {
        if (strcmp(existing[i].filename, out) == 0) {
            size_t n = (size_t)snprintf(out, 9u, "R%u", (unsigned)api_id);
            memcpy(out + n, ".UZE", 5u);
            break;
        }
    }
}

/* Streaming zero-heap JSON parser for GET https://<host>/api/roms -> un_boot6_ctx->online[].
 * During catalog fetch (offset==0), parser state (<=128 B) + 256 B RX scratch share
 * un_boot6_ctx->sec_u.net_dl_buf (512 B) -> 0 B permanent BSS, 0 B extra heap! */
typedef struct {
    uint8_t depth;
    uint8_t arr_depth;
    uint8_t in_roms;
    uint8_t in_str;
    uint8_t esc;
    uint8_t str_mode;      /* 0=key, 1=val, 2=skip */
    uint8_t expect_val;
    uint8_t key_id;
    uint8_t num_active;
    uint8_t str_len;
    char    str_buf[44];
    uint32_t num_val;
    /* Current ROM object accumulator */
    uint16_t id;
    uint32_t build;
    uint32_t file_size;
    uint32_t rom_crc;
    uint8_t  published;
    uint8_t  is_official;
    uint8_t  cat;          /* 0=games, 1=apps, 2=emulators */
    char     room_id[9];
    char     title[41];
    char     file_name[24];
} un_boot6_api_json_t;

typedef struct {
    const char *host;
    uint16_t    port;
    int         timeout_ms;
    un_b6_tls_t *tls;
    int         tls_err;
    volatile uint8_t done;
} un_boot6_tls_job_t;

#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
extern int esp_mbedtls_add_tx_buffer(mbedtls_ssl_context *ssl, size_t buffer_len);
extern int esp_mbedtls_free_tx_buffer(mbedtls_ssl_context *ssl);
extern int esp_mbedtls_reset_add_rx_buffer(mbedtls_ssl_context *ssl);
/* Reclaim the 2389..2714 B TLS TX buffer down to 37 B on unidirectional HTTP GET
 * RX streams while preserving out_ctr, out_iv, and out_msg offset cleanly. */
static void __attribute__((noinline)) un_boot6_tls_shrink_tx(mbedtls_ssl_context *ssl)
{
    if (!ssl) return;
    int saved = ssl->MBEDTLS_PRIVATE(state);
    if (saved == MBEDTLS_SSL_HANDSHAKE_OVER) {
        ssl->MBEDTLS_PRIVATE(state) = MBEDTLS_SSL_FLUSH_BUFFERS;
        (void)esp_mbedtls_free_tx_buffer(ssl);
        ssl->MBEDTLS_PRIVATE(state) = saved;
    }
}

/* Pre-allocate and pin the full 16 KiB mbedTLS RX buffer ONCE before any TCP
 * response packets arrive (0 B lwIP RX pbufs, 100% unfragmented heap!) while
 * preserving in_ctr/in_iv/in_msg, then bypass __wrap_mbedtls_ssl_read via
 * __real_mbedtls_ssl_read so per-record free/realloc can never split the heap! */
static int __attribute__((noinline)) un_boot6_tls_pin_rx(mbedtls_ssl_context *ssl)
{
    if (!ssl) return -1;
    uint8_t saved[16];
    bool had = (ssl->MBEDTLS_PRIVATE(in_buf) != NULL);
    ptrdiff_t msg_off = had ? (ssl->MBEDTLS_PRIVATE(in_msg) - ssl->MBEDTLS_PRIVATE(in_buf)) : 13;
    if (had) {
        memcpy(saved, ssl->MBEDTLS_PRIVATE(in_buf), 16u);
    }
    int rc = esp_mbedtls_reset_add_rx_buffer(ssl);
    if (rc != 0) return rc;
    if (had) {
        memcpy(ssl->MBEDTLS_PRIVATE(in_ctr), saved, 8u);
        memcpy(ssl->MBEDTLS_PRIVATE(in_iv), saved + 8u, 8u);
        ssl->MBEDTLS_PRIVATE(in_msg) = ssl->MBEDTLS_PRIVATE(in_buf) + msg_off;
    }
    un_http_pinned_ssl = ssl;
    return 0;
}
#endif

static volatile uint8_t un_b6_tls_step;

static un_b6_tls_t * __attribute__((noinline)) un_boot6_tls_open_core(
    const char *host, uint16_t port, int timeout_ms, int *err_out)
{
    un_b6_tls_step = 1u;
    un_net_buf_set_auto(2880u);
    char pbuf[8];
    snprintf(pbuf, sizeof(pbuf), "%u", (unsigned)port);
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (lwip_getaddrinfo(host, pbuf, &hints, &res) != 0 || !res) {
        un_b6_tls_step = 11u;
        un_net_buf_set_auto(0u);
        if (err_out) *err_out = -1;
        return NULL;
    }
    un_b6_tls_step = 2u;
    int fd = lwip_socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) {
        lwip_freeaddrinfo(res);
        un_b6_tls_step = 12u;
        un_net_buf_set_auto(0u);
        if (err_out) *err_out = -1;
        return NULL;
    }
    struct timeval tv;
    tv.tv_sec = (timeout_ms + 999) / 1000;
    tv.tv_usec = 0;
    (void)lwip_setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    (void)lwip_setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    int cr = lwip_connect(fd, res->ai_addr, res->ai_addrlen);
    lwip_freeaddrinfo(res);
    if (cr != 0) {
        lwip_close(fd);
        un_b6_tls_step = 13u;
        un_net_buf_set_auto(0u);
        if (err_out) *err_out = -1;
        return NULL;
    }
    un_b6_tls_step = 3u;
    un_b6_tls_t *t = (un_b6_tls_t *)calloc(1u, sizeof(*t));
    if (!t) {
        lwip_close(fd);
        un_b6_tls_step = 14u;
        un_net_buf_set_auto(0u);
        if (err_out) *err_out = -0x7F00;
        return NULL;
    }
    t->fd.fd = fd;
    mbedtls_ssl_init(&t->ssl);
    mbedtls_ssl_config_init(&t->conf);
    int rc = mbedtls_ssl_config_defaults(&t->conf, MBEDTLS_SSL_IS_CLIENT,
                                         MBEDTLS_SSL_TRANSPORT_STREAM,
                                         MBEDTLS_SSL_PRESET_DEFAULT);
    if (rc == 0) {
        mbedtls_ssl_conf_authmode(&t->conf, MBEDTLS_SSL_VERIFY_NONE);
        mbedtls_ssl_conf_rng(&t->conf, un_b6_tls_rng, NULL);
        rc = mbedtls_ssl_setup(&t->ssl, &t->conf);
    }
    if (rc == 0) {
        rc = mbedtls_ssl_set_hostname(&t->ssl, host);
    }
    if (rc == 0) {
        mbedtls_ssl_set_bio(&t->ssl, &t->fd, mbedtls_net_send, mbedtls_net_recv, NULL);
#if defined(CONFIG_UN_DEFERRED_LINK) && defined(CONFIG_IDF_TARGET_ESP8266)
        un_tls_aux_owner = t;
        un_tls_session_restore(t, &t->ssl);
#endif
        un_b6_tls_step = 4u;
        TickType_t hs_t0 = xTaskGetTickCount();
        TickType_t hs_lim = pdMS_TO_TICKS(timeout_ms);
        if (hs_lim == 0u) hs_lim = 1200u;
        while ((rc = mbedtls_ssl_handshake(&t->ssl)) == MBEDTLS_ERR_SSL_WANT_READ ||
               rc == MBEDTLS_ERR_SSL_WANT_WRITE) {
            if ((TickType_t)(xTaskGetTickCount() - hs_t0) >= hs_lim) {
                rc = -0x6800; /* MBEDTLS_ERR_SSL_TIMEOUT */
                break;
            }
            vTaskDelay(1);
        }
        un_b6_tls_step = (rc == 0) ? 5u : 15u;
#if defined(CONFIG_UN_DEFERRED_LINK) && defined(CONFIG_IDF_TARGET_ESP8266)
        if (rc == 0) {
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
            /* Reclaim 2714 B ClientFinished TX buffer BEFORE saving session ticket so the
             * persistent ticket packs inside the low cushion below b6-cat's 4768 B stack! */
            un_boot6_tls_shrink_tx(&t->ssl);
#endif
            un_tls_session_save(t, &t->ssl);
        } else {
            un_tls_session_fail(t);
        }
        un_tls_aux_owner = NULL;
#elif defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
        if (rc == 0) {
            un_boot6_tls_shrink_tx(&t->ssl);
        }
#endif
    }
    if (rc == 0) {
        un_b6_tls_step = 6u;
        return t;
    }
    if (err_out) *err_out = rc;
    un_b6_tls_close(t);
    return NULL;
}

static void un_boot6_tls_open_worker(void *arg)
{
    un_boot6_tls_job_t *j = (un_boot6_tls_job_t *)arg;
    j->tls = un_boot6_tls_open_core(j->host, j->port, j->timeout_ms, &j->tls_err);
    j->done = 1u;
    vTaskDelete(NULL);
}

static BaseType_t __attribute__((noinline)) un_boot6_spawn_cushioned(
    TaskFunction_t fn, const char *name, uint32_t stack, void *arg, UBaseType_t prio)
{
    /* Place ephemeral task TCB+stack at the TOP of the largest contiguous DRAM block
     * so every allocation made inside the task (TLS, PCB, session ticket) packs at
     * the bottom and 100% of remaining DRAM coalesces into one contiguous block! */
    size_t h = esp_get_free_heap_size();
    size_t need = (size_t)stack + 512u;
    for (size_t try_sz = (h > need) ? ((h - need) & ~(size_t)511u) : 0u; ;
         try_sz = (try_sz > 1024u) ? (try_sz - 1024u) : 0u) {
        void *cushion = try_sz ? malloc(try_sz) : NULL;
        if (!try_sz || cushion) {
            BaseType_t ok = xTaskCreate(fn, name, stack, arg, prio, NULL);
            if (cushion) free(cushion);
            if (ok == pdPASS || try_sz == 0u) return ok;
        }
        if (try_sz == 0u) return errCOULD_NOT_ALLOCATE_REQUIRED_MEMORY;
    }
}

static un_b6_tls_t *un_boot6_tls_connect(const char *host, uint16_t port, int timeout_ms, int *err_out)
{
    un_boot6_tls_job_t job;
    memset(&job, 0, sizeof(job));
    job.host = host;
    job.port = port;
    job.timeout_ms = timeout_ms;
    /* Run at tskIDLE_PRIORITY (0) so CPU-heavy ECC math round-robins with FreeRTOS
     * IDLE (zero ESP_TASK_WDT starvation) while un_worker (5) & tcpip (10) preempt cleanly. */
    if (un_boot6_spawn_cushioned(un_boot6_tls_open_worker, "b6-tls", 4608, &job, tskIDLE_PRIORITY) != pdPASS) {
        if (err_out) *err_out = -3;
        return NULL;
    }
    while (!job.done) {
        vTaskDelay(pdMS_TO_TICKS(10) ? pdMS_TO_TICKS(10) : 1);
    }
    /* Yield >=50 ms so FreeRTOS IDLE reaps b6-tls TCB+stack before 16 KiB TLS RX alloc */
    vTaskDelay(pdMS_TO_TICKS(50) ? pdMS_TO_TICKS(50) : 5);
    if (err_out) *err_out = job.tls_err;
    return job.tls;
}

static void un_boot6_jp_reset_obj(un_boot6_api_json_t *p)
{
    p->id = 0u;
    p->build = 0u;
    p->file_size = 0u;
    p->rom_crc = 0u;
    p->published = 1u;
    p->is_official = 0u;
    p->cat = 0u;
    p->room_id[0] = '\0';
    p->title[0] = '\0';
    p->file_name[0] = '\0';
}

static void __attribute__((noinline)) un_boot6_jp_commit_obj(un_boot6_api_json_t *p, UnBoot6OnlineEntry *arr, uint8_t cap, uint8_t *io_cnt)
{
    if (!p->published || p->id == 0u || p->file_size == 0u || !p->room_id[0] || cap == 0u) {
        return;
    }
    uint8_t slot = 0xFFu;
    if (*io_cnt < cap) {
        slot = (*io_cnt)++;
    } else if (p->is_official) {
        /* Guarantee all official ROMs fit by displacing the last experimental slot */
        for (int k = (int)cap - 1; k >= 0; --k) {
            if ((arr[k].meta & BL6_RUCAT_META_EXP) != 0u) {
                slot = (uint8_t)k;
                break;
            }
        }
    } else if (p->file_size <= 61952u) {
        /* Prefer standalone flashable experimental ROMs over multi-MB data ROMs */
        for (int k = (int)cap - 1; k >= 0; --k) {
            if ((arr[k].meta & BL6_RUCAT_META_EXP) != 0u && arr[k].size > 61952u) {
                slot = (uint8_t)k;
                break;
            }
        }
    }
    if (slot >= cap) return;

    char fn83[13];
    un_boot6_make_83_uze(p->file_name, p->room_id, p->id, arr, *io_cnt, fn83);
    UnBoot6OnlineEntry *oe = &arr[slot];
    memset(oe, 0, sizeof(*oe));
    size_t idl = strlen(p->room_id);
    if (idl >= sizeof(oe->id)) idl = sizeof(oe->id) - 1u;
    memcpy(oe->id, p->room_id, idl);
    oe->build = p->build;
    oe->crc32 = p->rom_crc; /* .UZE header CRC32 (@0x14E) when BL6_RUCAT_META_HDR_CRC is set */
    oe->size = p->file_size;
#ifndef __XTENSA__
    oe->flags = 0u;
#endif
    oe->meta = (uint8_t)(BL6_RUCAT_META_VALID |
                         (p->rom_crc != 0u ? BL6_RUCAT_META_HDR_CRC : 0u) |
                         (p->is_official ? 0u : BL6_RUCAT_META_EXP) |
                         ((p->cat & BL6_RUCAT_META_CAT_MSK) << BL6_RUCAT_META_CAT_SH));
    size_t fnl = strlen(fn83);
    if (fnl >= sizeof(oe->filename)) fnl = sizeof(oe->filename) - 1u;
    memcpy(oe->filename, fn83, fnl);
    size_t ttl = strlen(p->title);
    if (ttl >= sizeof(oe->title)) ttl = sizeof(oe->title) - 1u;
    memcpy(oe->title, p->title, ttl);
#ifndef __XTENSA__
    oe->source = BL6_NET_SRC_RUCAT3;
#endif
    oe->local_idx = 0xFFu;
    un_boot6_api_ids[slot] = p->id;
}

static void un_boot6_jp_finish_scalar(un_boot6_api_json_t *p)
{
    if (!p->num_active) return;
    p->num_active = 0u;
    if (p->depth == 2u && p->in_roms) {
        if (p->key_id == 1u) p->id = (uint16_t)p->num_val;
        else if (p->key_id == 3u) p->build = p->num_val;
        else if (p->key_id == 6u) p->file_size = p->num_val;
    }
}

static void __attribute__((noinline)) un_boot6_jp_feed(un_boot6_api_json_t *p, const uint8_t *buf, size_t n,
                             UnBoot6OnlineEntry *arr, uint8_t cap, uint8_t *io_cnt)
{
    for (size_t i = 0u; i < n; ++i) {
        char c = (char)buf[i];
        if (p->in_str) {
            if (p->esc) {
                p->esc = 0u;
                if (p->str_mode != 2u && p->str_len + 1u < sizeof(p->str_buf)) {
                    p->str_buf[p->str_len++] = (c == 'n' || c == 'r' || c == 't') ? ' ' : c;
                }
                continue;
            }
            if (c == '\\') {
                p->esc = 1u;
                continue;
            }
            if (c == '"') {
                p->in_str = 0u;
                p->str_buf[p->str_len] = '\0';
                if (p->str_mode == 0u) {
                    static const char *const k_keys[10] = {
                        "id", "room_rom_id", "build", "title", "file_name",
                        "file_size", "channel", "category", "published", "rom_crc"
                    };
                    p->key_id = 0u;
                    if (p->depth == 1u) {
                        if (strcmp(p->str_buf, "roms") == 0) p->key_id = 99u;
                    } else if (p->depth == 2u && p->in_roms) {
                        for (uint8_t k = 0u; k < 10u; ++k) {
                            if (strcmp(p->str_buf, k_keys[k]) == 0) {
                                p->key_id = (uint8_t)(k + 1u);
                                break;
                            }
                        }
                    }
                } else if (p->str_mode == 1u && p->depth == 2u && p->in_roms) {
                    if (p->key_id == 2u) {
                        strncpy(p->room_id, p->str_buf, sizeof(p->room_id) - 1u);
                        p->room_id[sizeof(p->room_id) - 1u] = '\0';
                    } else if (p->key_id == 4u) {
                        strncpy(p->title, p->str_buf, sizeof(p->title) - 1u);
                        p->title[sizeof(p->title) - 1u] = '\0';
                    } else if (p->key_id == 5u) {
                        strncpy(p->file_name, p->str_buf, sizeof(p->file_name) - 1u);
                        p->file_name[sizeof(p->file_name) - 1u] = '\0';
                    } else if (p->key_id == 7u) {
                        p->is_official = (strcmp(p->str_buf, "official") == 0) ? 1u : 0u;
                    } else if (p->key_id == 8u) {
                        if (strcmp(p->str_buf, "apps") == 0) p->cat = 1u;
                        else if (strcmp(p->str_buf, "emulators") == 0) p->cat = 2u;
                        else p->cat = 0u;
                    } else if (p->key_id == 10u) {
                        uint32_t v = 0u;
                        uint8_t digs = 0u;
                        for (const char *s = p->str_buf; *s; ++s) {
                            uint8_t nib;
                            if (*s >= '0' && *s <= '9') nib = (uint8_t)(*s - '0');
                            else if (*s >= 'A' && *s <= 'F') nib = (uint8_t)(*s - 'A' + 10);
                            else if (*s >= 'a' && *s <= 'f') nib = (uint8_t)(*s - 'a' + 10);
                            else { digs = 0u; break; }
                            v = (v << 4) | nib;
                            digs++;
                        }
                        if (digs >= 1u && digs <= 8u) {
                            p->rom_crc = v;
                        }
                    }
                }
                continue;
            }
            if (p->str_mode != 2u && p->str_len + 1u < sizeof(p->str_buf)) {
                p->str_buf[p->str_len++] = c;
            }
            continue;
        }

        if (c >= '0' && c <= '9') {
            if (p->expect_val && p->depth == 2u && p->in_roms &&
                (p->key_id == 1u || p->key_id == 3u || p->key_id == 6u)) {
                if (!p->num_active) { p->num_active = 1u; p->num_val = 0u; }
                p->num_val = p->num_val * 10u + (uint32_t)(c - '0');
            }
            continue;
        }
        if (p->num_active) {
            un_boot6_jp_finish_scalar(p);
        }
        if (c == 'f' && p->expect_val && p->depth == 2u && p->in_roms && p->key_id == 9u) {
            p->published = 0u;
            continue;
        }
        if (c == '"') {
            p->in_str = 1u;
            p->esc = 0u;
            p->str_len = 0u;
            if (!p->expect_val && (p->depth == 1u || (p->depth == 2u && p->in_roms))) {
                p->str_mode = 0u;
            } else if (p->expect_val && p->depth == 2u && p->in_roms &&
                       (p->key_id == 2u || p->key_id == 4u || p->key_id == 5u ||
                        p->key_id == 7u || p->key_id == 8u || p->key_id == 10u)) {
                p->str_mode = 1u;
            } else {
                p->str_mode = 2u; /* Stream-discard long description / release_notes */
            }
            continue;
        }
        if (c == '{') {
            p->depth++;
            p->expect_val = 0u;
            if (p->depth == 2u && p->in_roms) {
                un_boot6_jp_reset_obj(p);
            }
        } else if (c == '}') {
            if (p->depth == 2u && p->in_roms) {
                un_boot6_jp_commit_obj(p, arr, cap, io_cnt);
            }
            if (p->depth > 0u) p->depth--;
            p->expect_val = 0u;
            p->key_id = 0u;
        } else if (c == '[') {
            p->arr_depth++;
            if (p->depth == 1u && p->key_id == 99u && p->arr_depth == 1u) {
                p->in_roms = 1u;
            }
            p->expect_val = 0u;
        } else if (c == ']') {
            if (p->in_roms && p->arr_depth == 1u) {
                p->in_roms = 0u;
            }
            if (p->arr_depth > 0u) p->arr_depth--;
            p->expect_val = 0u;
        } else if (c == ':') {
            p->expect_val = 1u;
        } else if (c == ',') {
            p->expect_val = 0u;
            p->key_id = 0u;
        }
    }
}

/* Non-blocking 2-stage async HTTPS catalog state (keeps BL6 mouse/UI at 60 Hz!):
 *   Stage 1 (b6-cat prio-3 task, 4608 B stack): DNS + TLS handshake (with RFC 5077
 *            session ticket reuse) ONLY (0 HTTP bytes sent yet -> 0 lwIP RX pbufs!),
 *            allocated above a 3584 B low-end cushion so tls+ssl+ticket land below
 *            b6-cat's stack and b6-cat's 4768 B stack coalesces cleanly on reap!
 *   Stage 2 (zero-task O_NONBLOCK streaming inside post-frame un_boot6_cat_pump):
 *            saves +2176 B contiguous DRAM (no b6-rx task!), pins the 16 KiB RX
 *            buffer ONCE via un_boot6_tls_pin_rx() + __real_mbedtls_ssl_read()
 *            (bypassing ESP-IDF's O_NONBLOCK-unsafe dynamic wrapper!), sends GET
 *            with an rlen-sized (~205 B) TX buffer, and streams 140 KB JSON in
 *            <=4 ms slices during the 12.2 ms Active Video window at locked 60 Hz! */
enum {
    UN_B6_CAT_IDLE       = 0u,
    UN_B6_CAT_CONNECTING = 1u,
    UN_B6_CAT_REAPING    = 2u,
    UN_B6_CAT_STREAMING  = 3u,
    UN_B6_CAT_ERROR      = 4u
};
static volatile uint8_t un_boot6_cat_stage;
static volatile uint8_t un_boot6_cat_cancel;
static volatile uint8_t un_boot6_cat_task_alive;
static struct {
    un_b6_tls_t *tls;
    UnBoot6OnlineEntry *dst;
    uint32_t clen;
    uint32_t read;
    uint32_t prog_mark;
    uint32_t min_h;
    TickType_t last_rx;
    int      http_st;
    uint8_t  cap;
    uint8_t  have_clen;
    uint8_t  cnt;
    uint8_t  reap_ticks;
    uint8_t  hdr_done;
    uint8_t  hdr_len;
} un_b6_cat;
static char     un_boot6_cat_err[40];
static un_boot6_api_json_t un_boot6_cat_jp;
#define un_boot6_cat_buf  un_boot6_http_req
#define un_boot6_cat_host un_boot6_http_host
static void un_boot6_lan_close_all(void);

/* Non-blocking async HTTP/1.1 port-80 client for "live.bin" (RULIV1 <= 460 B):
 * defers politely while TLS catalog sync runs, then fetches on a prio-3 task
 * reusing un_http_tcp_connect + un_http_read_resp_hdrs -> 0 ms UI stall! */
enum {
    UN_B6_LIVE_IDLE     = 0u,
    UN_B6_LIVE_WAIT_CAT = 1u,
    UN_B6_LIVE_BUSY     = 2u,
    UN_B6_LIVE_DONE     = 3u,
    UN_B6_LIVE_ERR      = 4u
};
static struct {
    uint8_t *body;
    uint16_t body_len;
    volatile uint8_t stage;
    volatile uint8_t task_alive;
    volatile uint8_t cancel;
} un_b6_live;

static void un_boot6_live_abort(bool pause_for_cat)
{
    un_b6_live.cancel = 1u;
    if (!un_b6_live.task_alive) {
        if (un_b6_live.body) {
            free(un_b6_live.body);
            un_b6_live.body = NULL;
            un_b6_live.body_len = 0u;
        }
        if (pause_for_cat && un_b6_live.stage != UN_B6_LIVE_IDLE && un_b6_live.stage != UN_B6_LIVE_DONE) {
            un_b6_live.stage = UN_B6_LIVE_WAIT_CAT;
        } else {
            un_b6_live.stage = UN_B6_LIVE_IDLE;
        }
    }
}

static uint32_t __attribute__((noinline)) un_b6_sta_ip4(void)
{
    tcpip_adapter_ip_info_t ip;
    memset(&ip, 0, sizeof(ip));
    return (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ip) == ESP_OK) ? ip.ip.addr : 0u;
}

static int __attribute__((noinline)) un_b6_http_open_plain(
    const char *path, uint32_t offset, int timeout_s,
    int *out_st, uint32_t *out_clen, bool *out_have_clen)
{
    bool is_https = false;
    char host[64];
    char port[8];
    const char *prefix = NULL;
    if (!un_http_parse_url(CONFIG_UN_BOOT6_UPDATER_URL, &is_https, host, port, &prefix) || is_https) {
        return -1;
    }
    int fd = un_http_tcp_connect(host, port, timeout_s);
    if (fd < 0) return -1;
    char rng[32];
    rng[0] = '\0';
    if (offset > 0u) {
        snprintf(rng, sizeof(rng), "Range: bytes=%lu-\r\n", (unsigned long)offset);
    }
    char req[192];
    size_t plen = strlen(prefix);
    const char *sep = (plen > 0u && prefix[plen - 1u] == '/') ? "" : "/";
    int rlen = snprintf(req, sizeof(req),
                        "GET %s%s%s HTTP/1.1\r\nHost: %s\r\n%sConnection: close\r\n\r\n",
                        prefix, sep, path, host, rng);
    if (rlen > 0 && (size_t)rlen < sizeof(req) &&
        un_http_io_write_all(fd, NULL, req, (size_t)rlen) &&
        un_http_read_resp_hdrs(fd, NULL, out_st, out_clen, out_have_clen)) {
        return fd;
    }
    lwip_close(fd);
    return -1;
}

static void un_boot6_live_task(void *arg)
{
    (void)arg;
    bool ok = false;
    int st = 0;
    uint32_t clen = 0u;
    bool have_clen = false;
    int fd = un_b6_live.cancel ? -1 : un_b6_http_open_plain("live.bin", 0u, 4, &st, &clen, &have_clen);
    if (fd >= 0) {
        if (!un_b6_live.cancel && st == 200) {
            const uint16_t max_b = (uint16_t)(BL6_RULIV1_HEADER_LEN + BL6_MAX_LIVE * BL6_RULIV1_RECORD_LEN);
            uint16_t want = (have_clen && clen < max_b) ? (uint16_t)clen : max_b;
            uint16_t got = 0u;
            while (got < want && !un_b6_live.cancel) {
                int r = un_http_io_read(fd, NULL, un_b6_live.body + got, (size_t)(want - got));
                if (r <= 0) break;
                got = (uint16_t)(got + r);
            }
            if (got >= BL6_RULIV1_HEADER_LEN && !un_b6_live.cancel) {
                un_b6_live.body_len = got;
                ok = true;
            }
            /* Drain server FIN (Connection: close) so server takes TIME_WAIT instead of
             * pinning a 120 s lwIP tcp_pcb island inside ESP8266 DRAM! */
            char drain;
            while (!un_b6_live.cancel && lwip_recv(fd, &drain, 1u, 0) > 0) {}
        }
        lwip_close(fd);
    }
    un_b6_live.stage = ok ? UN_B6_LIVE_DONE : (un_b6_live.cancel ? UN_B6_LIVE_IDLE : UN_B6_LIVE_ERR);
    un_b6_live.task_alive = 0u;
    vTaskDelete(NULL);
}

static void __attribute__((noinline)) un_boot6_set_status(const char *s);
#if !defined(UN_NET_HOST_TEST)
static bool     un_app_dbg_enabled;
static char    *un_boot6_log_buf;
static uint16_t un_boot6_log_len;
#define UN_BOOT6_LOG_CAP 512u

static void un_boot6_log_free(void)
{
    if (un_boot6_log_buf) {
        free(un_boot6_log_buf);
        un_boot6_log_buf = NULL;
    }
    un_boot6_log_len = 0u;
}

static void __attribute__((noinline)) un_boot6_log_append(const char *msg)
{
    if (!msg || !msg[0] || (!un_app_dbg_enabled && (!un_boot6_ctx || !un_boot6_ctx->lan_push))) return;
    if (!un_boot6_log_buf) {
        un_boot6_log_buf = (char *)malloc(UN_BOOT6_LOG_CAP);
        if (!un_boot6_log_buf) return;
        un_boot6_log_len = 0u;
    }
    char line[76];
    uint32_t ms = ((uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS) % 100000u;
    int n = snprintf(line, sizeof(line), "[%05lu] %.64s\n", (unsigned long)ms, msg);
    if (n <= 0) return;
    size_t ln = ((size_t)n >= sizeof(line)) ? (sizeof(line) - 1u) : (size_t)n;
    if ((size_t)un_boot6_log_len + ln >= UN_BOOT6_LOG_CAP) {
        size_t cut = (size_t)un_boot6_log_len / 2u;
        while (cut < (size_t)un_boot6_log_len && un_boot6_log_buf[cut] != '\n') cut++;
        if (cut < (size_t)un_boot6_log_len) cut++;
        size_t rem = (cut < (size_t)un_boot6_log_len) ? ((size_t)un_boot6_log_len - cut) : 0u;
        if (rem) memmove(un_boot6_log_buf, un_boot6_log_buf + cut, rem);
        un_boot6_log_len = (uint16_t)rem;
    }
    memcpy(un_boot6_log_buf + un_boot6_log_len, line, ln);
    un_boot6_log_len = (uint16_t)(un_boot6_log_len + ln);
    un_boot6_log_buf[un_boot6_log_len] = '\0';
}

static void un_boot6_log_cb(void *ctx, const char *msg)
{
    (void)ctx;
    un_boot6_log_append(msg);
}
#else
static inline void un_boot6_log_free(void) {}
static inline void un_boot6_log_append(const char *msg) { (void)msg; }
#endif

static void __attribute__((noinline)) un_boot6_dl_err(const char *tag, int code)
{
    snprintf(un_boot6_cat_err, sizeof(un_boot6_cat_err), "DL %s %X H=%lu L=%lu",
             tag, (unsigned)(code < 0 ? -code : code),
             (unsigned long)esp_get_free_heap_size(),
             (unsigned long)un_boot6_largest_free_block());
    un_boot6_log_append(un_boot6_cat_err);
    un_boot6_set_status(un_boot6_cat_err);
}

static int __attribute__((noinline)) un_boot6_live_pump(uint32_t offset, uint8_t *dst, size_t len, uint32_t *out_total)
{
    if (offset > 0u) {
        if (un_b6_live.stage == UN_B6_LIVE_DONE && un_b6_live.body && offset < un_b6_live.body_len) {
            size_t avail = (size_t)(un_b6_live.body_len - offset);
            size_t cp = (len < avail) ? len : avail;
            memcpy(dst, un_b6_live.body + offset, cp);
            if (offset + cp >= un_b6_live.body_len) un_boot6_live_abort(false);
            return (int)cp;
        }
        un_boot6_live_abort(false);
        return -1;
    }
    uint8_t stg = un_b6_live.stage;
    if (stg == UN_B6_LIVE_IDLE || stg == UN_B6_LIVE_DONE) {
        if (un_b6_live.task_alive) return 0;
        if (stg == UN_B6_LIVE_DONE && un_b6_live.body) {
            if (len < BL6_RULIV1_HEADER_LEN) { un_boot6_live_abort(false); return -1; }
            if (out_total) *out_total = un_b6_live.body_len;
            memcpy(dst, un_b6_live.body, BL6_RULIV1_HEADER_LEN);
            if (un_b6_live.body_len <= BL6_RULIV1_HEADER_LEN) un_boot6_live_abort(false);
            return (int)BL6_RULIV1_HEADER_LEN;
        }
        if (un_b6_sta_ip4() == 0u) return -1;
        un_boot6_live_abort(false);
        un_b6_live.stage = stg = UN_B6_LIVE_WAIT_CAT;
    }
    if (stg == UN_B6_LIVE_WAIT_CAT) {
        if (un_boot6_cat_stage != UN_B6_CAT_IDLE || un_b6_live.task_alive) return 0;
        const uint16_t max_b = (uint16_t)(BL6_RULIV1_HEADER_LEN + BL6_MAX_LIVE * BL6_RULIV1_RECORD_LEN);
        un_b6_live.body = (uint8_t *)malloc(max_b);
        if (!un_b6_live.body) { un_b6_live.stage = UN_B6_LIVE_IDLE; return -1; }
        un_b6_live.body_len = 0u;
        un_b6_live.cancel = 0u;
        un_b6_live.stage = UN_B6_LIVE_BUSY;
        un_b6_live.task_alive = 1u;
        if (un_boot6_spawn_cushioned(un_boot6_live_task, "b6-liv", 2048, NULL, 3) != pdPASS) {
            un_b6_live.task_alive = 0u;
            un_boot6_live_abort(false);
            return -1;
        }
        return 0;
    }
    if (stg == UN_B6_LIVE_BUSY || un_b6_live.task_alive) return 0;
    un_boot6_live_abort(false);
    return -1;
}

static void __attribute__((noinline)) un_boot6_reclaim_tls_heap(bool deep)
{
    un_boot6_live_abort(true);
#ifdef CONFIG_UN_MUX
    un_mux_stop();
#endif
#ifdef __XTENSA__
    if (un_boot6_ctx && un_boot6_ctx->live) {
        free(un_boot6_ctx->live);
        un_boot6_ctx->live = NULL;
        un_boot6_ctx->live_count = 0u;
        un_boot6_ctx->live_sel_idx = 0u;
        un_boot6_ctx->live_scroll_top = 0u;
        un_boot6_ctx->live_synced = 0u;
    }
    un_boot6_free_delta_cache();
    if (deep) {
        un_boot6_log_free();
        if (un_boot6_ctx && un_boot6_ctx->ram_font) {
            free(un_boot6_ctx->ram_font);
            un_boot6_ctx->ram_font = NULL;
            un_boot6_ctx->font_is_custom = 0u;
        }
    }
#else
    (void)deep;
#endif
    if (!un_boot6_ctx || !un_boot6_ctx->lan_dl_active) {
        un_boot6_lan_close_all();
    }
}

#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
static int __attribute__((noinline)) un_boot6_tls_pin_rx_reclaim(mbedtls_ssl_context *ssl)
{
    int rc = un_boot6_tls_pin_rx(ssl);
#ifdef __XTENSA__
    if (rc == MBEDTLS_ERR_SSL_ALLOC_FAILED) {
        un_boot6_reclaim_tls_heap(true);
        vTaskDelay(pdMS_TO_TICKS(30) ? pdMS_TO_TICKS(30) : 3);
        rc = un_boot6_tls_pin_rx(ssl);
#if defined(CONFIG_UN_DEFERRED_LINK) && defined(CONFIG_IDF_TARGET_ESP8266)
        if (rc == MBEDTLS_ERR_SSL_ALLOC_FAILED) {
            un_tls_session_clear();
            rc = un_boot6_tls_pin_rx(ssl);
        }
#endif
    }
#endif
    return rc;
}
#endif

static void un_boot6_cat_abort(void)
{
    un_boot6_cat_cancel = 1u;
    if (!un_boot6_cat_task_alive) {
        if (un_b6_cat.tls) {
            un_b6_tls_close(un_b6_cat.tls);
            un_b6_cat.tls = NULL;
        }
        un_boot6_cat_stage = UN_B6_CAT_IDLE;
    }
}

static void un_boot6_cat_connect_task(void *arg)
{
    (void)arg;
    int te = 0;
    un_b6_tls_t *tls = un_boot6_tls_open_core(un_boot6_cat_host, 443u, 12000, &te);
    if (!tls) {
        snprintf(un_boot6_cat_err, sizeof(un_boot6_cat_err), "TLS E=%X H=%lu",
                 (unsigned)(te < 0 ? -te : (te ? te : 2)),
                 (unsigned long)esp_get_free_heap_size());
        un_b6_cat.reap_ticks = 0u;
        un_boot6_cat_stage = un_boot6_cat_cancel ? UN_B6_CAT_IDLE : UN_B6_CAT_ERROR;
        goto conn_done;
    }
    if (un_boot6_cat_cancel) {
        un_b6_tls_close(tls);
        un_boot6_cat_stage = UN_B6_CAT_IDLE;
        goto conn_done;
    }
    if (tls->fd.fd >= 0) {
        int fl = lwip_fcntl(tls->fd.fd, F_GETFL, 0);
        if (fl >= 0) {
            (void)lwip_fcntl(tls->fd.fd, F_SETFL, fl | O_NONBLOCK);
        }
    }
    un_b6_cat.reap_ticks = 0u;
    un_b6_cat.tls = tls;
    /* Exit BEFORE sending GET /api/roms so 0 lwIP RX pbufs arrive while IDLE reaps
     * b6-cat's 4768 B stack cleanly back into the contiguous heap block! */
    un_boot6_cat_stage = UN_B6_CAT_REAPING;
conn_done:
    un_boot6_cat_task_alive = 0u;
    vTaskDelete(NULL);
}

static void __attribute__((noinline)) un_boot6_set_status(const char *s)
{
    if (un_boot6_ctx) {
        strncpy(un_boot6_ctx->status_msg, s, sizeof(un_boot6_ctx->status_msg) - 1u);
        un_boot6_ctx->status_msg[sizeof(un_boot6_ctx->status_msg) - 1u] = '\0';
    }
}

static int __attribute__((noinline)) un_boot6_cat_fail_now(int st, int err_code, uint32_t bytes)
{
    (void)bytes;
    uint32_t heap_now = esp_get_free_heap_size();
    uint32_t contig_now = un_boot6_largest_free_block();
    if (un_b6_cat.tls) {
        un_b6_tls_close(un_b6_cat.tls);
        un_b6_cat.tls = NULL;
    }
    snprintf(un_boot6_cat_err, sizeof(un_boot6_cat_err), "API %d E=%X H=%lu L=%lu",
             st, (unsigned)(err_code < 0 ? -err_code : err_code),
             (unsigned long)heap_now, (unsigned long)contig_now);
    un_boot6_log_append(un_boot6_cat_err);
    un_boot6_set_status(un_boot6_cat_err);
    un_boot6_cat_stage = UN_B6_CAT_IDLE;
    return -1;
}

static int un_boot6_cat_start(const char *host)
{
    if (!un_boot6_ctx || !un_boot6_ctx->online || un_boot6_ctx->max_online == 0u) {
        return -1;
    }
    if (un_boot6_cat_task_alive || un_b6_live.task_alive) {
        un_b6_live.cancel = 1u;
        return 0; /* Previous task shutting down; retry next frame */
    }
    if (un_b6_sta_ip4() == 0u) {
        un_boot6_set_status("WIFI NOT CONNECTED");
        return -1;
    }
    un_boot6_esp_http_close(true);
    un_boot6_cat_abort();
    un_boot6_reclaim_tls_heap(false);
    if (un_boot6_ctx->lan_push) vTaskDelay(2);
    un_boot6_api_count = 0u;
    memset(&un_b6_cat, 0, sizeof(un_b6_cat));
    un_b6_cat.dst = un_boot6_ctx->online;
    un_b6_cat.cap = (un_boot6_ctx->max_online > BL6_MAX_ONLINE)
                        ? BL6_MAX_ONLINE : un_boot6_ctx->max_online;
    if (host != un_boot6_cat_host) {
        strncpy(un_boot6_cat_host, host, sizeof(un_boot6_cat_host) - 1u);
        un_boot6_cat_host[sizeof(un_boot6_cat_host) - 1u] = '\0';
    }
    un_boot6_cat_err[0] = '\0';
    un_boot6_cat_cancel = 0u;
    un_boot6_cat_stage = UN_B6_CAT_CONNECTING;
    un_boot6_cat_task_alive = 1u;
    /* tskIDLE_PRIORITY (0) < un_worker (5) so 60 Hz UI & mouse always preempt TLS AND
     * FreeRTOS IDLE always time-slices in (zero ESP_TASK_WDT panic during cold ECC!). */
    if (un_boot6_spawn_cushioned(un_boot6_cat_connect_task, "b6-cat", 4608, NULL, tskIDLE_PRIORITY) != pdPASS) {
        un_boot6_cat_task_alive = 0u;
        un_boot6_cat_stage = UN_B6_CAT_IDLE;
        un_boot6_set_status("TASK OOM");
        return -1;
    }
    un_boot6_set_status("CONNECTING UZENET.US...");
    return 0;
}

static int __attribute__((noinline)) un_boot6_cat_pump(uint8_t *dst, size_t len, uint32_t *out_total)
{
    uint8_t stg = un_boot6_cat_stage;
    if (stg == UN_B6_CAT_CONNECTING) {
        return 0;
    }
    if (stg == UN_B6_CAT_ERROR) {
        if (un_boot6_cat_task_alive || ++un_b6_cat.reap_ticks < 5u) {
            return 0;
        }
        if (un_boot6_cat_err[0]) {
            un_boot6_set_status(un_boot6_cat_err);
        }
        un_boot6_cat_stage = UN_B6_CAT_IDLE;
        return -1;
    }
    if (stg == UN_B6_CAT_REAPING) {
        /* Wait 3 frames (~50 ms) so FreeRTOS IDLE reaps b6-cat's 4768 B stack before pin_rx */
        if (un_b6_cat.reap_ticks == 0u) {
            un_boot6_set_status("READING CATALOG...");
        }
        if (un_boot6_cat_task_alive || ++un_b6_cat.reap_ticks < 5u) {
            return 0;
        }
        un_b6_tls_t *tls = un_b6_cat.tls;
        int rlen = snprintf(un_boot6_cat_buf, sizeof(un_boot6_cat_buf),
                            "GET /api/roms HTTP/1.1\r\nHost: %s\r\nAccept: application/json\r\n"
                            "Accept-Encoding: identity\r\nConnection: close\r\n\r\n",
                            un_boot6_cat_host);
        if (!tls || rlen <= 0 || (size_t)rlen >= sizeof(un_boot6_cat_buf)) {
            return un_boot6_cat_fail_now(-1, 1, 0u);
        }
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
        int pin_rc = un_boot6_tls_pin_rx_reclaim(&tls->ssl);
        if (pin_rc != 0) {
            return un_boot6_cat_fail_now(-2, pin_rc, 0u);
        }
        (void)esp_mbedtls_add_tx_buffer(&tls->ssl, (size_t)rlen);
#endif
        if (!un_http_io_write_all(-1, &tls->ssl, un_boot6_cat_buf, (size_t)rlen)) {
            return un_boot6_cat_fail_now(-1, 1, 0u);
        }
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
        un_boot6_tls_shrink_tx(&tls->ssl);
#endif
        un_b6_cat.min_h = esp_get_free_heap_size();
        memset(&un_boot6_cat_jp, 0, sizeof(un_boot6_cat_jp));
        un_b6_cat.last_rx = xTaskGetTickCount();
        un_boot6_cat_stage = UN_B6_CAT_STREAMING;
        return 0;
    }
    if (stg == UN_B6_CAT_STREAMING) {
        un_b6_tls_t *tls = un_b6_cat.tls;
        if (!tls) {
            un_boot6_cat_stage = UN_B6_CAT_IDLE;
            return -1;
        }
        const TickType_t idle_lim = pdMS_TO_TICKS(10000) ? pdMS_TO_TICKS(10000) : 1000u;
        uint32_t t0 = un_boot6_now_us();
        bool eof = false;
        int err_r = 0;

        /* Post-frame non-blocking slice (<=8.5 ms inside 11.7 ms Active Video, aborting
         * the instant an AVR TICK arrives -> locked 60 Hz mouse AND 3-4x faster sync!).
         * Reuses already-allocated 512 B sec_u.net_dl_buf for body reads (0 B extra RAM)
         * and yields 1 ms to tcpip_thread on WANT_READ so lwIP ACKs 4.3 KB TCP windows
         * immediately instead of stalling an entire 16.7 ms NTSC frame! */
        while ((uint32_t)(un_boot6_now_us() - t0) < 8500u && at_port_get_data_length() <= 0) {
            if (un_b6_cat.hdr_done && un_b6_cat.have_clen &&
                un_b6_cat.read >= un_b6_cat.clen) {
                break;
            }
            char *rbuf = (un_b6_cat.hdr_done && un_boot6_ctx)
                             ? (char *)un_boot6_ctx->sec_u.net_dl_buf
                             : (un_boot6_cat_buf + 128);
            size_t want = (un_b6_cat.hdr_done && un_boot6_ctx)
                              ? sizeof(un_boot6_ctx->sec_u.net_dl_buf)
                              : (sizeof(un_boot6_cat_buf) - 128u);
            if (un_b6_cat.hdr_done && un_b6_cat.have_clen &&
                (un_b6_cat.clen - un_b6_cat.read) < want) {
                want = (size_t)(un_b6_cat.clen - un_b6_cat.read);
            }
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
            int r = __real_mbedtls_ssl_read(&tls->ssl, (unsigned char *)rbuf, want);
#else
            int r = mbedtls_ssl_read(&tls->ssl, (unsigned char *)rbuf, want);
#endif
            if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) {
                if ((TickType_t)(xTaskGetTickCount() - un_b6_cat.last_rx) >= idle_lim) {
                    err_r = -9;
                    break;
                }
                if ((uint32_t)(un_boot6_now_us() - t0) >= 7000u || at_port_get_data_length() > 0) {
                    break;
                }
                vTaskDelay(1);
                continue;
            }
            if (r == 0 || r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
                eof = true;
                break;
            }
            if (r < 0) {
                err_r = r;
                break;
            }
            un_b6_cat.last_rx = xTaskGetTickCount();
            int pos = 0;
            while (!un_b6_cat.hdr_done && pos < r) {
                char c = rbuf[pos++];
                if (c == '\n') {
                    if (un_b6_cat.hdr_len > 0u &&
                        un_boot6_cat_buf[un_b6_cat.hdr_len - 1u] == '\r') {
                        --un_b6_cat.hdr_len;
                    }
                    un_boot6_cat_buf[un_b6_cat.hdr_len] = '\0';
                    if (un_b6_cat.http_st == 0) {
                        const char *sp = strchr(un_boot6_cat_buf, ' ');
                        un_b6_cat.http_st = sp ? atoi(sp + 1) : -1;
                        if (un_b6_cat.http_st != 200) {
                            return un_boot6_cat_fail_now(un_b6_cat.http_st, 2, 0u);
                        }
                    } else if (un_b6_cat.hdr_len == 0u) {
                        un_b6_cat.hdr_done = 1u;
                    } else if (un_strncaseeq(un_boot6_cat_buf, "content-length:", 15u)) {
                        const char *v = un_boot6_cat_buf + 15;
                        while (*v == ' ' || *v == '\t') ++v;
                        un_b6_cat.clen = (uint32_t)strtoul(v, NULL, 10);
                        un_b6_cat.have_clen = 1u;
                    }
                    un_b6_cat.hdr_len = 0u;
                } else if (un_b6_cat.hdr_len + 1u < 128u) {
                    un_boot6_cat_buf[un_b6_cat.hdr_len++] = c;
                }
            }
            if (un_b6_cat.hdr_done && pos < r) {
                size_t bn = (size_t)(r - pos);
                if (un_b6_cat.have_clen && un_b6_cat.read + bn > un_b6_cat.clen) {
                    bn = (size_t)(un_b6_cat.clen - un_b6_cat.read);
                }
                un_b6_cat.read += (uint32_t)bn;
                if (un_b6_cat.dst) {
                    un_boot6_jp_feed(&un_boot6_cat_jp, (const uint8_t *)(rbuf + pos), bn,
                                     un_b6_cat.dst, un_b6_cat.cap, &un_b6_cat.cnt);
                }
            }
        }

        if (err_r != 0) {
            return un_boot6_cat_fail_now(un_b6_cat.http_st, err_r, un_b6_cat.read);
        }
        bool done_body = un_b6_cat.hdr_done &&
                         ((un_b6_cat.have_clen && un_b6_cat.read >= un_b6_cat.clen) || eof);
        if (done_body || eof) {
            if (un_b6_cat.cnt == 0u) {
                return un_boot6_cat_fail_now(un_b6_cat.http_st, 2, un_b6_cat.read);
            }
            un_b6_tls_close(tls);
            un_b6_cat.tls = NULL;
            un_boot6_cat_stage = UN_B6_CAT_IDLE;
            un_boot6_api_count = un_b6_cat.cnt;
            snprintf(un_boot6_cat_err, sizeof(un_boot6_cat_err), "CAT OK %u %luB",
                     (unsigned)un_boot6_api_count, (unsigned long)un_b6_cat.read);
            un_boot6_log_append(un_boot6_cat_err);
            uint32_t tot = (uint32_t)BL6_RUCAT3_HEADER_LEN +
                           (uint32_t)un_boot6_api_count * (uint32_t)BL6_RUCAT3_RECORD_LEN;
            if (out_total) *out_total = tot;
            if (len < BL6_RUCAT3_HEADER_LEN) return -1;
            memcpy(dst, BL6_RUCAT3_MAGIC, 8u);
            dst[8] = (uint8_t)(un_boot6_api_count & 0xFFu);
            dst[9] = (uint8_t)((un_boot6_api_count >> 8) & 0xFFu);
            return (int)BL6_RUCAT3_HEADER_LEN;
        }
        if (un_boot6_ctx && un_b6_cat.read > 0u &&
            (un_b6_cat.read - un_b6_cat.prog_mark >= 24576u || un_b6_cat.prog_mark == 0u)) {
            un_b6_cat.prog_mark = un_b6_cat.read;
            snprintf(un_boot6_ctx->status_msg, sizeof(un_boot6_ctx->status_msg),
                     "SYNCING... %u ROMS (%luK)",
                     (unsigned)un_b6_cat.cnt, (unsigned long)(un_b6_cat.read / 1024u));
        }
        return 0;
    }
    return -1;
}

static void un_boot6_api_pack_rucat3(const UnBoot6OnlineEntry *oe, uint8_t rec[BL6_RUCAT3_RECORD_LEN])
{
    memset(rec, 0, BL6_RUCAT3_RECORD_LEN);
    strncpy((char *)rec, oe->id, 8u);
    memcpy(rec + 8u, &oe->build, 4u);
    memcpy(rec + 12u, &oe->crc32, 4u);
    memcpy(rec + 16u, &oe->size, 4u);
#ifndef __XTENSA__
    rec[20] = oe->flags;
#endif
    rec[21] = oe->meta;
    strncpy((char *)rec + 22u, oe->filename, 12u);
    {
        size_t tl = strlen(oe->title);
        if (tl > 28u) tl = 28u;
        memcpy(rec + 35u, oe->title, tl);
    }
}

static uint16_t un_boot6_api_find_id(const char *filename)
{
    if (!un_boot6_ctx || !un_boot6_ctx->online || un_boot6_api_count == 0u || !filename) {
        return 0u;
    }
    uint8_t lim = un_boot6_ctx->online_count;
    if (lim > un_boot6_api_count) lim = un_boot6_api_count;
    for (uint8_t i = 0u; i < lim; ++i) {
        if (strcmp(un_boot6_ctx->online[i].filename, filename) == 0) {
            return un_boot6_api_ids[i];
        }
    }
    return 0u;
}

/* Enable aggressive 2s TCP keepalive on slow multi-MiB download sockets:
 * if a single lwIP Window-Update ACK drops on 2.4 GHz Wi-Fi while the peer is in
 * Linux Zero-Window Probe exponential backoff (12.8s -> 25.6s), lwIP automatically
 * emits a TCP ACK carrying the current open rcv_ann_wnd every 2s so the sender
 * wakes up in <5 ms instead of stalling until SO_RCVTIMEO (DL LANRX B / EAGAIN)! */
#if !defined(UN_NET_HOST_TEST)
static void __attribute__((noinline)) un_boot6_sock_keepalive(int fd)
{
    /* Emit open-window keepalive ACKs at 3s, 5s, 7s, 9s, 11s, 13s while keeping
     * total keepalive abort (3 + 8*2 = 19s) strictly above SO_RCVTIMEO (14s). */
    int ka = 1, idle = 3, intvl = 2, cnt = 8;
    (void)lwip_setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &ka, sizeof(ka));
    (void)lwip_setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
    (void)lwip_setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &intvl, sizeof(intvl));
    (void)lwip_setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &cnt, sizeof(cnt));
}
#endif

static bool __attribute__((noinline)) un_boot6_esp_http_open_at(const char *path, uint32_t offset, uint32_t *out_total)
{
    if (un_b6_sta_ip4() == 0u) {
        return false;
    }
    un_boot6_esp_http_close(true);

    /* Check if this filename came from the HTTPS /api/roms fallback catalog */
    uint16_t api_id = un_boot6_api_find_id(path);
    int fd = -1;
    un_b6_tls_t *tls = NULL;
    int st = 0;
    uint32_t clen = 0u;
    bool have_clen = false;
    bool ok_st = false;
    if (api_id > 0u) {
        bool is_https = false;
        const char *prefix = NULL;
        if (!un_http_parse_url(CONFIG_UN_BOOT6_UPDATER_URL, &is_https,
                               un_boot6_http_host, un_boot6_http_port, &prefix)) {
            return false;
        }
        un_boot6_cat_abort();
        un_b6_live.cancel = 1u;
        for (int w = 0; w < 200 && (un_b6_live.task_alive || un_boot6_cat_task_alive); ++w) {
            vTaskDelay(pdMS_TO_TICKS(10) ? pdMS_TO_TICKS(10) : 1);
        }
        un_boot6_reclaim_tls_heap(false);
        vTaskDelay(pdMS_TO_TICKS(30) ? pdMS_TO_TICKS(30) : 3);
        int te = 0;
        tls = un_boot6_tls_connect(un_boot6_http_host, 443u, 10000, &te);
        if (!tls) {
            un_boot6_reclaim_tls_heap(true);
            vTaskDelay(pdMS_TO_TICKS(40) ? pdMS_TO_TICKS(40) : 4);
            tls = un_boot6_tls_connect(un_boot6_http_host, 443u, 10000, &te);
        }
        if (!tls) {
            un_boot6_dl_err("TLS", te ? te : 1);
            return false;
        }
        char rng[32];
        rng[0] = '\0';
        if (offset > 0u) {
            snprintf(rng, sizeof(rng), "Range: bytes=%lu-\r\n", (unsigned long)offset);
        }
        int rlen = snprintf(un_boot6_http_req, sizeof(un_boot6_http_req),
                            "GET /api/roms/%u/download HTTP/1.1\r\nHost: %s\r\n%sConnection: close\r\n\r\n",
                            (unsigned)api_id, un_boot6_http_host, rng);
        if (rlen > 0 && (size_t)rlen < sizeof(un_boot6_http_req)) {
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
            int prc = un_boot6_tls_pin_rx_reclaim(&tls->ssl);
            if (prc != 0) {
                un_boot6_dl_err("PIN", prc);
                un_b6_tls_close(tls);
                return false;
            }
            (void)esp_mbedtls_add_tx_buffer(&tls->ssl, (size_t)rlen);
#endif
            if (un_http_io_write_all(-1, &tls->ssl, un_boot6_http_req, (size_t)rlen)) {
#if defined(CONFIG_MBEDTLS_DYNAMIC_BUFFER)
                un_boot6_tls_shrink_tx(&tls->ssl);
#endif
                if (un_http_read_resp_hdrs(-1, &tls->ssl, &st, &clen, &have_clen)) {
                    ok_st = (st == 200 || (offset > 0u && st == 206));
                }
            }
        }
        if (!ok_st) {
            un_boot6_dl_err("HTTP", st);
            un_b6_tls_close(tls);
            return false;
        }
    } else {
        fd = un_b6_http_open_plain(path, offset, 5, &st, &clen, &have_clen);
        if (fd < 0) return false;
        ok_st = (offset == 0u && (st == 200 || st == 206)) || (offset > 0u && st == 206);
        if (!ok_st) {
            lwip_close(fd);
            return false;
        }
    }
    /* Keep body receive timeout at 12s (< AVR's 17.1s bl6_uart_rx watchdog) so a
     * mid-burst stall triggers a clean ~0.5s HTTP 206 Range resume before AVR resets. */
    {
        int sfd = (tls != NULL) ? tls->fd.fd : fd;
        if (sfd >= 0) {
            struct timeval rtv = { 12, 0 };
            (void)lwip_setsockopt(sfd, SOL_SOCKET, SO_RCVTIMEO, &rtv, sizeof(rtv));
            un_boot6_sock_keepalive(sfd);
        }
    }
    /* If server ignored Range: on /api/roms/<id>/download (returned 200), discard prefix
     * bytes using already-sent un_boot6_http_req as scratch (0 B stack). If it returned
     * 206 Partial Content, cur_pos jumps straight to offset with 0 discarded bytes! */
    bool full_200 = (api_id > 0u && st != 206);
    uint32_t cur_pos = full_200 ? 0u : offset;
    if (full_200 && offset > 0u) {
        uint32_t next_yield = 16384u;
        while (cur_pos < offset) {
            size_t skip = (offset - cur_pos > sizeof(un_boot6_http_req))
                              ? sizeof(un_boot6_http_req) : (size_t)(offset - cur_pos);
            int r = un_http_io_read(-1, &tls->ssl, un_boot6_http_req, skip);
            if (r <= 0) {
                un_b6_tls_close(tls);
                return false;
            }
            cur_pos += (uint32_t)r;
            if (cur_pos >= next_yield) {
                vTaskDelay(1);
                next_yield = cur_pos + 16384u;
            }
        }
    }
    uint32_t total_end = (have_clen && clen > 0u)
                             ? (full_200 ? clen : (offset + clen))
                             : 0xFFFFFFFFu;
    if (out_total && total_end != 0xFFFFFFFFu) {
        *out_total = total_end;
    }

    un_boot6_http_fd = fd;
    un_boot6_http_tls = tls;
    strncpy(un_boot6_http_path, path, sizeof(un_boot6_http_path) - 1u);
    un_boot6_http_path[sizeof(un_boot6_http_path) - 1u] = '\0';
    un_boot6_http_pos = cur_pos;
    un_boot6_http_end = total_end;
    un_boot6_http_open = true;
    un_boot6_last_rx_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
    snprintf(un_boot6_cat_err, sizeof(un_boot6_cat_err), "HTTP id=%u st=%d cl=%lu %s",
             (unsigned)api_id, st, (unsigned long)clen, path);
    un_boot6_log_append(un_boot6_cat_err);
    return true;
}

static int un_boot6_esp_http_range(void *ctx, const char *path, uint32_t offset,
                                   uint8_t *dst, size_t len, uint32_t *out_total)
{
    (void)ctx;
    if (!path || !dst || len == 0u) {
        return -1;
    }
    /* Non-blocking async HTTP/1.1 "live.bin" fetch (0 ms stall on boot, NET->LIVE, or refresh!) */
    if (strcmp(path, "live.bin") == 0) {
        return un_boot6_live_pump(offset, dst, len, out_total);
    }

    /* Non-blocking async HTTPS /api/roms catalog fetch (keeps 60 Hz mouse/UI alive!) */
    if (strcmp(path, "catalog.rum") == 0) {
        if (offset == 0u) {
            /* Keep cold boot instant (<0.3 s) with zero wasted TIME_WAIT sockets */
            if (!un_boot6_ctx || un_boot6_ctx->phase != BL6_PHASE_UI) {
                return -1;
            }
            if (un_boot6_cat_stage != UN_B6_CAT_IDLE) {
                return un_boot6_cat_pump(dst, len, out_total);
            }
            bool is_https = false;
            const char *prefix = NULL;
            if (!un_http_parse_url(CONFIG_UN_BOOT6_UPDATER_URL, &is_https,
                                   un_boot6_http_host, un_boot6_http_port, &prefix)) {
                return -1;
            }
            return un_boot6_cat_start(un_boot6_http_host);
        } else if (un_boot6_api_count > 0u && un_boot6_ctx && un_boot6_ctx->online) {
            if (offset < BL6_RUCAT3_HEADER_LEN || ((offset - BL6_RUCAT3_HEADER_LEN) % BL6_RUCAT3_RECORD_LEN) != 0u) {
                return -1;
            }
            uint32_t start = (offset - BL6_RUCAT3_HEADER_LEN) / BL6_RUCAT3_RECORD_LEN;
            size_t out_n = 0u;
            while (out_n + BL6_RUCAT3_RECORD_LEN <= len && start < (uint32_t)un_boot6_api_count) {
                un_boot6_api_pack_rucat3(&un_boot6_ctx->online[start], dst + out_n);
                out_n += BL6_RUCAT3_RECORD_LEN;
                start++;
            }
            return (out_n > 0u) ? (int)out_n : -1;
        }
    }

#if defined(CONFIG_IDF_TARGET_ESP8266)
    /* Blocking network I/O spans multiple NTSC frames -> invalidate VBlank CCOUNT phase */
    un_boot6_tick_valid = false;
#endif

    size_t have = 0u;
    int last_r = 0;
    for (uint8_t attempt = 0u; attempt < 3u; ++attempt) {
        uint32_t cur_off = offset + (uint32_t)have;
        bool stream_match = un_boot6_http_open &&
                            (un_boot6_http_fd >= 0 || un_boot6_http_tls != NULL) &&
                            strcmp(un_boot6_http_path, path) == 0 &&
                            un_boot6_http_pos == cur_off;
        if (!stream_match) {
            if (attempt > 0u) {
                vTaskDelay(pdMS_TO_TICKS(300) ? pdMS_TO_TICKS(300) : 30);
            }
            if (!un_boot6_esp_http_open_at(path, cur_off, out_total)) {
                continue;
            }
        } else if (out_total && un_boot6_http_end != 0xFFFFFFFFu) {
            *out_total = un_boot6_http_end;
        }

        last_r = 0;
        while (have < len && un_boot6_http_pos < un_boot6_http_end) {
            size_t want = len - have;
            if (un_boot6_http_end != 0xFFFFFFFFu) {
                uint32_t rem = un_boot6_http_end - un_boot6_http_pos;
                if (want > (size_t)rem) {
                    want = (size_t)rem;
                }
            }
            int r = un_http_io_read(un_boot6_http_fd,
                                    un_boot6_http_tls ? &un_boot6_http_tls->ssl : NULL,
                                    dst + have, want);
            if (r <= 0) {
                last_r = r;
                break;
            }
            have += (size_t)r;
            un_boot6_http_pos += (uint32_t)r;
        }

        if (have == len || (have > 0u && (un_boot6_http_pos >= un_boot6_http_end ||
                                          (un_boot6_http_end == 0xFFFFFFFFu && last_r == 0)))) {
            if (un_boot6_http_end != 0xFFFFFFFFu && un_boot6_http_pos >= un_boot6_http_end) {
                un_boot6_esp_http_close(true);
            }
            return (int)have;
        }

        un_boot6_esp_http_close(true);
    }
    un_boot6_dl_err("RX", last_r ? last_r : 1);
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
        if (n >= 12u) return false;
        unsigned char c = (unsigned char)src[n];
        unsigned char u = (c == '.') ? '.' : un_b6_83_char(c);
        if (!u) return false;
        dst[n++] = (char)u;
    }
    dst[n] = '\0';
    return true;
}

static bool un_boot6_sanitize_target(const char *src, char dst[24])
{
    size_t n = 0u;
    while (src[n] != '\0') {
        if (n >= 23u) return false;
        unsigned char c = (unsigned char)src[n];
        unsigned char u = un_b6_83_char(c);
        if (!u && c != '.' && c != '@' && c != ':' && c != '/') return false;
        dst[n++] = (char)(u ? u : c);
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
/* Software-controllable ESP8266 UART0 TX FIFO threshold & pace during BL6 blank_prog
 * (BL6_FLAG_FAST_SD): AVR rpc_rx_buf_crc_y + HSYNC averages ~5.93 us/B vs 5.59 us/B
 * @ 1.79 Mbps, so default txf=0, txp=7 (~7.5-8.0 us/B with zero-quantization polling)
 * delivers ~+35-63% higher throughput with 0 CRC retries, while /buf?f=&g= allows live tuning. */
static uint8_t un_boot6_tx_fifo_cap = 0u; /* 0..8 bytes allowed in UART_TXFIFO_CNT */
static uint8_t un_boot6_tx_pace_us  = 7u; /* 0..30 us extra inter-byte gap in blank_prog */

/* Opt-in :6060 App Debug mode (reuses BL6's HTTP listener outside BL6 for UNTool/UNOS/apps).
 * Off by default; 0 B heap used until an app or LAN client explicitly enables it, and the
 * lazily allocated screen buffer auto-frees after 15 s of screenshot inactivity. */
static uint8_t  un_app_dbg_cols = 86u;
static uint8_t  un_app_dbg_rows = 24u;
static uint8_t  un_app_dbg_scr_req;
static uint8_t  un_app_dbg_scr_ready;
static uint16_t un_app_dbg_btn;
static uint8_t  un_app_dbg_key;
static uint8_t *un_app_dbg_scr;
static uint16_t un_app_dbg_scr_cap;
static uint32_t un_app_dbg_scr_ms;
static uint32_t un_app_dbg_poll_ms;
static char     un_app_dbg_msg[48];

static bool un_boot6_lan_ensure_listen(void);

static uint32_t un_app_dbg_now_ms(void)
{
    return (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
}

static void un_app_dbg_free_scr(void)
{
    if (un_app_dbg_scr) {
        free(un_app_dbg_scr);
        un_app_dbg_scr = NULL;
    }
    un_app_dbg_scr_cap = 0u;
    un_app_dbg_scr_ready = 0u;
}

static void un_app_dbg_set(bool on, uint8_t cols, uint8_t rows)
{
    if (on) {
        un_app_dbg_enabled = true;
        if (cols != 0u && rows != 0u && (uint16_t)cols * (uint16_t)rows <= 2400u) {
            if (cols != un_app_dbg_cols || rows != un_app_dbg_rows) {
                un_app_dbg_free_scr();
                un_app_dbg_cols = cols;
                un_app_dbg_rows = rows;
            }
        }
        (void)un_boot6_lan_ensure_listen();
    } else {
        un_app_dbg_enabled = false;
        un_app_dbg_scr_req = 0u;
        un_app_dbg_btn = 0u;
        un_app_dbg_key = 0u;
        un_app_dbg_free_scr();
        if (!un_boot6_ctx) {
            un_boot6_lan_close_all();
        }
    }
}

#ifdef CONFIG_UN_COPROC
static void un_app_dbg_fill_info(coproc_sys_app_dbg_t *out, bool consume)
{
    memset(out, 0, sizeof(*out));
    out->enabled = un_app_dbg_enabled ? 1u : 0u;
    uint32_t a = un_b6_sta_ip4();
    out->ip[0] = (uint8_t)(a & 0xFFu);
    out->ip[1] = (uint8_t)((a >> 8) & 0xFFu);
    out->ip[2] = (uint8_t)((a >> 16) & 0xFFu);
    out->ip[3] = (uint8_t)((a >> 24) & 0xFFu);
    out->scr_req = un_app_dbg_scr_req;
    out->btn = un_app_dbg_btn;
    out->key = un_app_dbg_key;
    if (consume) {
        un_app_dbg_btn = 0u;
        un_app_dbg_key = 0u;
    }
}
#endif

static bool un_app_dbg_scr_chunk(uint16_t off, const uint8_t *data, uint16_t len)
{
    uint16_t total = (uint16_t)un_app_dbg_cols * (uint16_t)un_app_dbg_rows;
    if (!total || total > 2400u || off >= total || !len) return false;
    if (!un_app_dbg_scr || un_app_dbg_scr_cap != total) {
        un_app_dbg_free_scr();
        un_app_dbg_scr = (uint8_t *)malloc(total);
        if (!un_app_dbg_scr) return false;
        memset(un_app_dbg_scr, ' ', total);
        un_app_dbg_scr_cap = total;
    }
    uint16_t take = (uint16_t)(total - off);
    if (len < take) take = len;
    memcpy(un_app_dbg_scr + off, data, take);
    un_app_dbg_scr_ms = un_app_dbg_now_ms();
    if ((uint32_t)off + (uint32_t)take >= (uint32_t)total) {
        un_app_dbg_scr_ready = 1u;
        un_app_dbg_scr_req = 0u;
    }
    return true;
}

static void un_app_dbg_set_msg(const char *s, size_t len)
{
    size_t mo = 0u;
    for (size_t i = 0u; i < len && s[i] && mo + 1u < sizeof(un_app_dbg_msg); ++i) {
        char ch = s[i];
        if (ch == '"' || ch == '\\') ch = '\'';
        else if ((unsigned char)ch < 0x20u || (unsigned char)ch > 0x7Eu) ch = ' ';
        un_app_dbg_msg[mo++] = ch;
    }
    un_app_dbg_msg[mo] = '\0';
}

static void un_boot6_lan_refresh_ip(UnBoot6Host *h)
{
    if (!h) return;
    uint32_t a = un_b6_sta_ip4();
    if (a != 0u) {
        char ipbuf[16];
        snprintf(ipbuf, sizeof(ipbuf), "%u.%u.%u.%u",
                 (unsigned)(a & 0xFFu), (unsigned)((a >> 8) & 0xFFu),
                 (unsigned)((a >> 16) & 0xFFu), (unsigned)((a >> 24) & 0xFFu));
        un_boot6_set_lan_ip(h, ipbuf);
    }
}

static void un_boot6_lan_close_client(void)
{
    bool had_cli = (un_boot6_lan_cli >= 0);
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
    if (had_cli) un_net_buf_set_auto(0u);
}

#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
/* Override weak hook in tcpip_adapter_lwip.c: during active BL6 downloads
 * (LAN Push, POST /fw OTA, online HTTP/HTTPS ROM downloads), copy incoming STA
 * frames into plain heap DRAM and release Wi-Fi hardware eb RX buffers in <10 us.
 * With CONFIG_ESP8266_WIFI_LEFT_CONTINUOUS_RX_BUFFER_NUM=0 and RX_PKT_NUM=6,
 * holding an eb pinned inside lwIP recvmbox during slow SD writes (760-1500 ms
 * on high-ratio LZ4 runs, or 350+ ms per 16 KiB TLS record!) otherwise starves
 * Wi-Fi RX and causes 24-53% frame loss / DL stalls. Zero DRAM overhead when
 * idle or during TLS handshakes; once un_boot6_http_tls is set, mbedTLS's
 * 16 KiB RX buffer is already pinned and TCP_WND=2880 B (<=2 MSS), so a 2560 B
 * heap floor safely copies in-flight TLS segments without OOM risk. */
int un_rx_eb_release_copy(void)
{
    if (!un_boot6_ctx) {
        return 0;
    }
#if defined(CONFIG_UN_BOOT6_HTTP)
    if (un_boot6_http_tls != NULL) {
        return (esp_get_free_heap_size() >= 2560u) ? 1 : 0;
    }
    if (un_boot6_http_fd >= 0) {
        return (esp_get_free_heap_size() >= 8192u) ? 1 : 0;
    }
#endif
    return ((un_boot6_lan_cli >= 0 || un_boot6_lan_pre != NULL) &&
            esp_get_free_heap_size() >= 8192u) ? 1 : 0;
}
#endif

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

/* Uses shared un_strncaseeq from un_esp.inc */

static void __attribute__((noinline)) un_boot6_lan_send_hdr(int cli, const char *code, size_t len)
{
    char hbuf[80];
    int hlen = snprintf(hbuf, sizeof(hbuf),
                        "HTTP/1.1 %s\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
                        code, (unsigned)len);
    if (hlen > 0) (void)un_http_io_write_all(cli, NULL, hbuf, (size_t)hlen);
}

static void __attribute__((noinline)) un_boot6_lan_send_http(int cli, const char *code, const char *body)
{
    const char *b = body ? body : "";
    size_t blen = strlen(b);
    un_boot6_lan_send_hdr(cli, code, blen);
    if (blen > 0u) (void)un_http_io_write_all(cli, NULL, b, blen);
}

static void __attribute__((noinline)) un_boot6_lan_finish_cli(int cli)
{
    /* Let the HTTP client initiate TCP FIN first (after Content-Length body) so the
     * PC takes TIME_WAIT instead of pinning 216 B lwIP PCBs in ESP8266 DRAM! */
    struct timeval tv = { 0, 100000 };
    (void)setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    char drain[16];
    while (recv(cli, drain, sizeof(drain), 0) > 0) {}
    close(cli);
    un_boot6_lan_close_client();
}

static void __attribute__((noinline)) un_boot6_lan_reply_close(int cli, const char *code, const char *err)
{
    char body[64];
    body[0] = '\0';
    if (err) snprintf(body, sizeof(body), "{\"ok\":0,\"e\":\"%.40s\"}\n", err);
    un_boot6_lan_send_http(cli, code, body);
    un_boot6_lan_finish_cli(cli);
}

static bool un_boot6_lan_poll(void *ctx, UnBoot6LanReq *out_req)
{
    (void)ctx;
    if (un_boot6_ctx) {
        if (!out_req || (!un_boot6_ctx->lan_push && !un_app_dbg_enabled)) {
            return false;
        }
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
        if (un_boot6_cat_stage != UN_B6_CAT_IDLE || un_boot6_http_tls != NULL) {
            return false;
        }
#endif
        if (!un_boot6_ctx->lan_ip[0]) {
            un_boot6_lan_refresh_ip(un_boot6_ctx);
        }
    } else if (!un_app_dbg_enabled) {
        return false;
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
        un_boot6_lan_reply_close(cli, "400 Bad Request", NULL);
        return false;
    }

    char *hdr = (char *)un_boot6_lan_pre;
    /* Opt-in sticky :6060 App Debug toggle: GET /dbg[?on=0|1&c=86&r=24] */
    if (strncmp(hdr, "GET /dbg", 8u) == 0 && (hdr[8] == ' ' || hdr[8] == '?')) {
        if (hdr[8] == '?') {
            bool on = un_app_dbg_enabled;
            uint8_t cols = 0u, rows = 0u;
            char *sp = strchr(hdr + 9u, ' ');
            char *q = hdr + 9u;
            while (sp && q < sp) {
                char *amp = q;
                while (amp < sp && *amp != '&') amp++;
                if ((size_t)(amp - q) > 3u && q[0] == 'o' && q[1] == 'n' && q[2] == '=') {
                    on = (q[3] != '0');
                } else if ((size_t)(amp - q) > 2u && q[1] == '=') {
                    unsigned long v = strtoul(q + 2u, NULL, 10);
                    if (q[0] == 'c' && v > 0u && v <= 100u) cols = (uint8_t)v;
                    else if (q[0] == 'r' && v > 0u && v <= 40u) rows = (uint8_t)v;
                }
                q = (amp < sp) ? (amp + 1u) : sp;
            }
            un_app_dbg_set(on, cols, rows);
        }
        char body[96];
        snprintf(body, sizeof(body),
                 "{\"ok\":1,\"dbg\":%u,\"cols\":%u,\"rows\":%u}\n",
                 un_app_dbg_enabled ? 1u : 0u,
                 (unsigned)un_app_dbg_cols, (unsigned)un_app_dbg_rows);
        un_boot6_lan_send_http(cli, "200 OK", body);
        un_boot6_lan_finish_cli(cli);
        return false;
    }

    /* Terse status endpoint: GET /s (BL6 state or App Debug telemetry JSON) */
    if (strncmp(hdr, "GET /s", 6u) == 0 && (hdr[6] == ' ' || hdr[6] == '?')) {
        if (!un_boot6_ctx) {
            uint32_t a = un_b6_sta_ip4();
            char ipbuf[16];
            snprintf(ipbuf, sizeof(ipbuf), "%u.%u.%u.%u",
                     (unsigned)(a & 0xFFu), (unsigned)((a >> 8) & 0xFFu),
                     (unsigned)((a >> 16) & 0xFFu), (unsigned)((a >> 24) & 0xFFu));
            char body[320];
            snprintf(body, sizeof(body),
                     "{\"ok\":1,\"mode\":\"app\",\"dbg\":1,\"ip\":\"%s\",\"fw\":\"%08lX\",\"h\":%lu,\"l\":%lu"
#if defined(CONFIG_UN_UART0_FAST) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
                     ",\"ovf\":%lu,\"ferr\":%lu,\"drp\":%lu,\"bf\":%lu"
#endif
                     ",\"wnd\":%u,\"nbp\":%u,\"otams\":%u,\"cols\":%u,\"rows\":%u,\"scr\":%u,\"sreq\":%u,\"msg\":\"%s\"}\n",
                     ipbuf, (unsigned long)UN_BUILD_ID,
                     (unsigned long)esp_get_free_heap_size(),
                     (unsigned long)un_boot6_largest_free_block(),
#if defined(CONFIG_UN_UART0_FAST) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
                     (unsigned long)un_uart0_fast_stats.hw_ovf_cnt,
                     (unsigned long)un_uart0_fast_stats.hw_ferr_cnt,
                     (unsigned long)un_uart0_fast_stats.rx_ring_drops,
                     (unsigned long)un_brk_false_cnt,
#endif
                     (unsigned)un_lwip_tcp_wnd_override(),
                     (unsigned)un_net_buf_profile,
                     (unsigned)un_user_ota_timeout_ms(),
                     (unsigned)un_app_dbg_cols, (unsigned)un_app_dbg_rows,
                     (un_app_dbg_scr_ready && un_app_dbg_scr) ? 1u : 0u,
                     (unsigned)un_app_dbg_scr_req,
                     un_app_dbg_msg);
            un_boot6_lan_send_http(cli, "200 OK", body);
            un_boot6_lan_finish_cli(cli);
            return false;
        }
        UnBoot6Host *bh = un_boot6_ctx;
        uint8_t cur_sel = (bh->view_mode == BL6_VIEW_ONLINE) ? bh->online_sel_idx
                          : (bh->view_mode == BL6_VIEW_SETTINGS ? bh->settings_sel
                             : (bh->view_mode == BL6_VIEW_LIVE ? bh->live_sel_idx : bh->sel_idx));
        uint8_t cur_top = (bh->view_mode == BL6_VIEW_ONLINE) ? bh->online_scroll_top
                          : (bh->view_mode == BL6_VIEW_LIVE ? bh->live_scroll_top : bh->scroll_top);
        char smsg[48];
        size_t mo = 0u;
        for (size_t i = 0u; bh->status_msg[i] && mo + 1u < sizeof(smsg); ++i) {
            char ch = bh->status_msg[i];
            if (ch == '"' || ch == '\\') ch = '\'';
            else if ((unsigned char)ch < 0x20u || (unsigned char)ch > 0x7Eu) ch = ' ';
            smsg[mo++] = ch;
        }
        smsg[mo] = '\0';
        char body[432];
        snprintf(body, sizeof(body),
                 "{\"ok\":1,\"sd\":%u,\"ip\":\"%s\",\"lz4\":%u,\"fw\":\"%08lX\",\"h\":%lu,\"l\":%lu"
#if defined(CONFIG_UN_UART0_FAST) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
                 ",\"ovf\":%lu,\"ferr\":%lu,\"drp\":%lu,\"bf\":%lu"
#endif
                 ",\"v\":%u,\"ph\":%u,\"st\":%u,\"sel\":%u,\"top\":%u,\"roms\":%u,\"net\":%u,"
                 "\"mx\":%d,\"my\":%d,\"cat\":%u,\"ts\":%u,\"wnd\":%u,\"nbp\":%u,\"otams\":%u,"
                 "\"sp\":%u,\"sph\":%u,\"spm\":%u,\"bj\":%u,\"af\":%u,\"ndg\":%lu,\"dbg\":%u,\"txf\":%u,\"txp\":%u,\"sdr\":%u,\"msg\":\"%s\"}\n",
                 bh->sd_ok ? 1u : 0u, bh->lan_ip,
#ifdef CONFIG_UN_COPROC
                 1u,
#else
                 0u,
#endif
                 (unsigned long)UN_BUILD_ID,
                 (unsigned long)esp_get_free_heap_size(),
                 (unsigned long)un_boot6_largest_free_block(),
#if defined(CONFIG_UN_UART0_FAST) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
                 (unsigned long)un_uart0_fast_stats.hw_ovf_cnt,
                 (unsigned long)un_uart0_fast_stats.hw_ferr_cnt,
                 (unsigned long)un_uart0_fast_stats.rx_ring_drops,
                 (unsigned long)un_brk_false_cnt,
#endif
                 (unsigned)bh->view_mode, (unsigned)bh->phase, (unsigned)bh->state,
                 (unsigned)cur_sel, (unsigned)cur_top,
                 (unsigned)bh->rom_count, (unsigned)bh->online_count,
                 (int)bh->mouse_x, (int)bh->mouse_y,
#if defined(CONFIG_UN_BOOT6_HTTP)
                 (unsigned)un_boot6_cat_stage,
                 (unsigned)un_b6_tls_step,
#else
                 0u, 0u,
#endif
                 (unsigned)un_lwip_tcp_wnd_override(),
                 (unsigned)un_net_buf_profile,
                 (unsigned)un_user_ota_timeout_ms(),
                 (unsigned)bh->spiram_ok,
                 (unsigned)bh->sp_cache_hits,
                 (unsigned)bh->sp_cache_misses,
                 (unsigned)bh->bjmb_status,
                 (unsigned)bh->avr_flags,
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
                 (unsigned long)un_boot6_nudge_cnt,
#else
                 0UL,
#endif
                 un_app_dbg_enabled ? 1u : 0u,
                 (unsigned)un_boot6_tx_fifo_cap,
                 (unsigned)un_boot6_tx_pace_us,
                 (unsigned)bh->sd_retry_total,
                 smsg);
        un_boot6_lan_send_http(cli, "200 OK", body);
        un_boot6_lan_finish_cli(cli);
        return false;
    }

    /* Pixel-exact binary display snapshot: GET /scr (BL6S in BL6 mode, BL6A text dump in App Debug mode) */
    if (strncmp(hdr, "GET /scr", 8u) == 0 && (hdr[8] == ' ' || hdr[8] == '?')) {
        if (!un_boot6_ctx) {
            bool want_fresh = (hdr[8] == '?' && strstr(hdr + 9, "fresh=1") != NULL);
            if (want_fresh || !un_app_dbg_scr_ready || !un_app_dbg_scr) {
                un_app_dbg_scr_req = 1u;
                un_app_dbg_scr_ready = 0u;
                un_app_dbg_scr_ms = un_app_dbg_now_ms();
                un_boot6_lan_send_http(cli, "202 Accepted", "{\"ok\":0,\"pending\":1}\n");
                un_boot6_lan_finish_cli(cli);
                return false;
            }
            uint16_t total = (uint16_t)un_app_dbg_cols * (uint16_t)un_app_dbg_rows;
            uint8_t ahdr[8] = { 'B', 'L', '6', 'A', un_app_dbg_cols, un_app_dbg_rows, 0u, 0u };
            un_boot6_lan_send_hdr(cli, "200 OK", sizeof(ahdr) + total);
            (void)un_http_io_write_all(cli, NULL, ahdr, sizeof(ahdr));
            (void)un_http_io_write_all(cli, NULL, un_app_dbg_scr, total);
            un_app_dbg_scr_ms = un_app_dbg_now_ms();
            if (!(hdr[8] == '?' && strstr(hdr + 9, "cached=1") != NULL)) {
                un_app_dbg_scr_ready = 0u;
            }
            un_boot6_lan_finish_cli(cli);
            return false;
        }
        UnBoot6Host *bh = un_boot6_ctx;
        un_boot6_notify_lan_ctl(bh);
#ifdef __XTENSA__
        const uint8_t *cfont = (bh->font_is_custom && bh->ram_font) ? bh->ram_font : NULL;
#else
        const uint8_t *cfont = bh->font_is_custom ? bh->ram_font : NULL;
#endif
        uint8_t shdr[16] = {
            'B', 'L', '6', 'S', BL6_COLS, BL6_VISIBLE_ROWS, cfont ? 1u : 0u, bh->view_mode,
            (uint8_t)((uint16_t)bh->mouse_x & 0xFFu), (uint8_t)(((uint16_t)bh->mouse_x >> 8) & 0xFFu),
            (uint8_t)((uint16_t)bh->mouse_y & 0xFFu), (uint8_t)(((uint16_t)bh->mouse_y >> 8) & 0xFFu),
            (bh->view_mode == BL6_VIEW_ONLINE) ? bh->online_sel_idx : bh->sel_idx,
            bh->rom_count, bh->online_count, bh->phase
        };
        const struct { const void *p; uint16_t n; } parts[9] = {
            { shdr, sizeof(shdr) },
            { bh->vram, BL6_COLS * BL6_VISIBLE_ROWS },
            { bh->pal_fg, 16u },
            { bh->pal_bg, 16u },
            { bh->linecol, BL6_VISIBLE_LINES },
            { bh->ui_ctrl, sizeof(bh->ui_ctrl) },
            { bh->icon_u.icons.icon_buf, 256u },
            { bh->cur_buf, sizeof(bh->cur_buf) },
            { cfont, cfont ? BL6_RAM_FONT_SIZE : 0u }
        };
        size_t pay_len = 0u;
        for (unsigned i = 0u; i < 9u; ++i) pay_len += parts[i].n;
        un_boot6_lan_send_hdr(cli, "200 OK", pay_len);
        for (unsigned i = 0u; i < 9u; ++i) {
            if (parts[i].n) (void)un_http_io_write_all(cli, NULL, parts[i].p, parts[i].n);
        }
        un_boot6_lan_finish_cli(cli);
        return false;
    }

    /* Circular debug log: GET /log (optional ?clr=1 to clear after read) */
    if (strncmp(hdr, "GET /log", 8u) == 0 && (hdr[8] == ' ' || hdr[8] == '?')) {
        bool do_clr = (hdr[8] == '?' && strstr(hdr + 9, "clr=1") != NULL);
        const char *lbuf = (un_boot6_log_buf && un_boot6_log_len > 0u) ? un_boot6_log_buf : "";
        size_t llen = (un_boot6_log_buf && un_boot6_log_len > 0u) ? (size_t)un_boot6_log_len : 0u;
        un_boot6_lan_send_hdr(cli, "200 OK", llen);
        if (llen > 0u) (void)un_http_io_write_all(cli, NULL, lbuf, llen);
        if (do_clr) un_boot6_log_len = 0u;
        un_boot6_lan_finish_cli(cli);
        return false;
    }

    /* Runtime TCP_WND, OTA timeout & UART TXFIFO/pace control:
     * GET /buf[?p=0..3&w=1440..8640&t=5000..60000&f=0..8&g=0..30] */
    if (strncmp(hdr, "GET /buf", 8u) == 0 && (hdr[8] == ' ' || hdr[8] == '?')) {
        if (un_boot6_ctx) un_boot6_notify_lan_ctl(un_boot6_ctx);
        if (hdr[8] == '?') {
            uint8_t prof = un_net_buf_profile;
            uint16_t cw = 0u, om = 0u;
            bool has_p = false, has_buf = false;
            char *sp = strchr(hdr + 9u, ' ');
            char *q = hdr + 9u;
            while (sp && q < sp) {
                char *amp = q;
                while (amp < sp && *amp != '&') amp++;
                if ((size_t)(amp - q) > 2u && q[1] == '=') {
                    unsigned long v = strtoul(q + 2u, NULL, 10);
                    if (q[0] == 'p') { prof = (uint8_t)v; has_p = true; has_buf = true; }
                    else if (q[0] == 'w') { cw = (uint16_t)v; if (!has_p) prof = 3u; has_buf = true; }
                    else if (q[0] == 't') { om = (uint16_t)v; has_buf = true; }
                    else if (q[0] == 'f') { un_boot6_tx_fifo_cap = (v > 8u) ? 8u : (uint8_t)v; }
                    else if (q[0] == 'g') { un_boot6_tx_pace_us = (v > 30u) ? 30u : (uint8_t)v; }
                }
                q = (amp < sp) ? (amp + 1u) : sp;
            }
            if (has_buf) {
                (void)un_net_buf_set(prof, cw, om);
            }
        }
        char body[192];
        snprintf(body, sizeof(body),
                 "{\"ok\":1,\"p\":%u,\"wnd\":%u,\"def\":%u,\"rxcap\":%u,\"otams\":%u,\"txf\":%u,\"txp\":%u,\"sdr\":%u,\"h\":%lu,\"l\":%lu}\n",
                 (unsigned)un_net_buf_profile, (unsigned)un_lwip_tcp_wnd_override(),
                 (unsigned)CONFIG_LWIP_TCP_WND_DEFAULT, (unsigned)CONFIG_ESP8266_WIFI_RX_PKT_NUM,
                 (unsigned)un_user_ota_timeout_ms(),
                 (unsigned)un_boot6_tx_fifo_cap, (unsigned)un_boot6_tx_pace_us,
                 un_boot6_ctx ? (unsigned)un_boot6_ctx->sd_retry_total : 0u,
                 (unsigned long)esp_get_free_heap_size(),
                 (unsigned long)un_boot6_largest_free_block());
        un_boot6_lan_send_http(cli, "200 OK", body);
        un_boot6_lan_finish_cli(cli);
        return false;
    }

    /* Remote input injection: GET /in?m=<hex>&n=2 or /in?x=110&y=4&c=L&n=2 */
    if (strncmp(hdr, "GET /in", 7u) == 0 && (hdr[7] == ' ' || hdr[7] == '?')) {
        uint16_t mask = 0u;
        bool is_mouse = false;
        uint8_t mx = un_boot6_ctx ? (uint8_t)(un_boot6_ctx->mouse_x < 0 ? 0 : (un_boot6_ctx->mouse_x > 227 ? 227 : un_boot6_ctx->mouse_x)) : 0u;
        uint8_t my = un_boot6_ctx ? (uint8_t)(un_boot6_ctx->mouse_y < 0 ? 0 : (un_boot6_ctx->mouse_y >= (int16_t)BL6_VISIBLE_LINES ? (BL6_VISIBLE_LINES - 1u) : un_boot6_ctx->mouse_y)) : 0u;
        uint8_t kb = 0u;
        uint8_t hold = 2u;
        if (hdr[7] == '?') {
            char *sp = strchr(hdr + 8u, ' ');
            char *q = hdr + 8u;
            while (sp && q < sp) {
                char *amp = q;
                while (amp < sp && *amp != '&') amp++;
                if ((size_t)(amp - q) > 2u && q[1] == '=') {
                    unsigned long v = strtoul(q + 2u, NULL, (q[0] == 'm' || q[0] == 'k') ? 16 : 10);
                    if (q[0] == 'm') mask |= (uint16_t)v;
                    else if (q[0] == 'k') kb = (uint8_t)v;
                    else if (q[0] == 'x') { mx = (uint8_t)(v > 227u ? 227u : v); is_mouse = true; }
                    else if (q[0] == 'y') { my = (uint8_t)(v >= BL6_VISIBLE_LINES ? (BL6_VISIBLE_LINES - 1u) : v); is_mouse = true; }
                    else if (q[0] == 'c') {
                        is_mouse = true;
                        if (q[2] == 'L' || q[2] == 'l') mask |= BL6_MOUSE_BTN_L;
                        if (q[2] == 'R' || q[2] == 'r') mask |= BL6_MOUSE_BTN_R;
                    } else if (q[0] == 'n') {
                        hold = (uint8_t)(v == 0u ? 1u : (v > 60u ? 60u : v));
                    }
                }
                q = (amp < sp) ? (amp + 1u) : sp;
            }
        }
        if (un_boot6_ctx) {
            un_boot6_inject_input(un_boot6_ctx, mask, is_mouse, mx, my, kb, hold);
            un_boot6_lan_send_http(cli, "200 OK", "{\"ok\":1}\n");
        } else {
            un_app_dbg_btn |= mask;
            if (kb) un_app_dbg_key = kb;
            un_boot6_lan_send_http(cli, "200 OK", "{\"ok\":1,\"mode\":\"app\"}\n");
        }
        un_boot6_lan_finish_cli(cli);
        return false;
    }

    /* Direct ESP8266 firmware OTA over :6060 (replaces bl6_ota_b31 + AT+USEROTA + ota_srv.py!):
     *   POST /fw with Content-Length, optional C:<CRC32>, optional Expect: 100-continue.
     *   Erases inactive OTA slot BEFORE sending 100 Continue so zero body bytes are in flight
     *   during flash erase, verifies CRC32 + image header, flips otadata, replies 200 OK, sends
     *   OP_RECONNECT (0x0F) to AVR, and reboots ESP8266 cleanly into the new firmware! */
#if defined(CONFIG_AT_OTA_SUPPORT) && defined(CONFIG_UN_COPROC) && defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
    if (strncmp(hdr, "POST /fw", 8u) == 0 && (hdr[8] == ' ' || hdr[8] == '?')) {
        if (un_boot6_ctx) un_boot6_notify_lan_ctl(un_boot6_ctx);
        uint32_t fw_len = 0u, fw_want_crc = 0u;
        bool has_expect = false;
        char *ln = strstr(hdr, "\r\n");
        while (ln && (size_t)(ln - hdr) + 2u < hdr_end) {
            ln += 2u;
            char *eol = strstr(ln, "\r\n");
            if (!eol || eol == ln) break;
            size_t llen = (size_t)(eol - ln);
            if (llen > 15u && un_strncaseeq(ln, "Content-Length:", 15u)) {
                fw_len = (uint32_t)strtoul(ln + 15u, NULL, 10);
            } else if (llen > 2u && ln[1] == ':' && ((ln[0] | 0x20) == 'c')) {
                const char *v = ln + 2u;
                while (v < eol && *v == ' ') v++;
                fw_want_crc = (uint32_t)strtoul(v, NULL, 16);
            } else if (llen >= 7u && un_strncaseeq(ln, "Expect:", 7u)) {
                has_expect = true;
            }
            ln = eol;
        }
        const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
        if (!part || fw_len < 4096u || fw_len > part->size) {
            un_boot6_lan_reply_close(cli, "400 Bad Request", "bad fw len");
            return false;
        }
#if defined(CONFIG_UN_BOOT6_HTTP)
        if (un_boot6_cat_stage != UN_B6_CAT_IDLE) {
            un_boot6_cat_abort();
            if (un_boot6_ctx) un_boot6_ctx->http_cat_pending = 0u;
        }
#endif
        un_net_buf_set_auto(2880u);
        /* Keep AVR's 17 s dead-link watchdog freshly reset before flash erase */
        if (un_boot6_ctx) {
            const uint8_t eof = BL6_OP_END_FRAME;
            un_boot6_io_tx(NULL, &eof, 1u);
        }
        esp_ota_handle_t hdl = 0;
        if (esp_ota_begin(part, fw_len, &hdl) != ESP_OK) {
            un_net_buf_set_auto(0u);
            un_boot6_lan_reply_close(cli, "500 Internal Server Error", "ota begin fail");
            return false;
        }
        if (has_expect) {
            (void)un_http_io_write_all(cli, NULL, "HTTP/1.1 100 Continue\r\n\r\n", 25u);
        }
        tv.tv_sec = 20; tv.tv_usec = 0;
        (void)setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        tv.tv_sec = 5; tv.tv_usec = 0;
        (void)setsockopt(cli, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        uint8_t *fbuf = (uint8_t *)malloc(512u);
        if (!fbuf) {
            (void)esp_ota_end(hdl);
            un_net_buf_set_auto(0u);
            un_boot6_lan_reply_close(cli, "503 Busy", "oom");
            return false;
        }
        uint32_t written = 0u, crc = 0xFFFFFFFFu, next_ka = 65536u;
        size_t pre_pos = hdr_end;
        bool ok = true;
        const char *ferr = "write fail";
        while (written < fw_len) {
            size_t want = fw_len - written;
            if (want > 512u) want = 512u;
            size_t have = 0u;
            if (pre_pos < (size_t)got) {
                size_t avail = (size_t)got - pre_pos;
                size_t take = avail < want ? avail : want;
                memcpy(fbuf, un_boot6_lan_pre + pre_pos, take);
                pre_pos += take;
                have = take;
            }
            while (have < want) {
                int r = recv(cli, (char *)fbuf + have, want - have, 0);
                if (r < 0 && errno == EINTR) continue;
                if (r <= 0) { ok = false; ferr = "short read"; break; }
                have += (size_t)r;
            }
            if (!ok) break;
            if (written == 0u && fbuf[0] != 0xE9u) { ok = false; ferr = "bad magic"; break; }
            if (esp_ota_write(hdl, fbuf, have) != ESP_OK) { ok = false; ferr = "ota write"; break; }
            crc = un_ota_crc32_update(crc, fbuf, have);
            written += (uint32_t)have;
            if (written >= next_ka) {
                if (un_boot6_ctx) {
                    const uint8_t eof = BL6_OP_END_FRAME;
                    un_boot6_io_tx(NULL, &eof, 1u);
                }
                next_ka += 65536u;
            }
        }
        free(fbuf);
        uint32_t got_crc = ~crc;
        if (ok && fw_want_crc != 0u && got_crc != fw_want_crc) {
            ok = false; ferr = "crc mismatch";
        }
        if (ok) {
            if (esp_ota_end(hdl) != ESP_OK) { ok = false; ferr = "ota end"; }
            else if (esp_ota_set_boot_partition(part) != ESP_OK) { ok = false; ferr = "set boot"; }
        } else {
            (void)esp_ota_end(hdl);
        }
        un_net_buf_set_auto(0u);
        if (!ok) {
            un_boot6_lan_reply_close(cli, "400 Bad Request", ferr);
            return false;
        }
        char body[96];
        snprintf(body, sizeof(body),
                 "{\"ok\":1,\"bytes\":%lu,\"crc\":\"%08lX\",\"reboot\":1}\n",
                 (unsigned long)written, (unsigned long)got_crc);
        un_boot6_lan_send_http(cli, "200 OK", body);
        un_boot6_lan_finish_cli(cli);
        if (un_boot6_ctx) {
            const uint8_t rec = BL6_OP_RECONNECT;
            un_boot6_io_tx(NULL, &rec, 1u);
        }
        vTaskDelay(pdMS_TO_TICKS(250) ? pdMS_TO_TICKS(250) : 25);
        esp_restart();
        return false;
    }
#endif

    /* Terse push endpoints:
     *   POST /p                    -> direct flash <=60 KiB .UZE + auto-boot (atomic via SPI RAM if present)
     *   POST /p?f=NAME.EXT[&boot=0|1] -> write SD root (+ boot unless boot=0)
     *   POST /sd?f=NAME.EXT[&boot=0|1] or POST /w?f=NAME.EXT -> write SD root (no boot by default)
     *   POST /bl[?boot=0|1]        -> stage 4 KiB AVR bootloader into SPI RAM BJMB @ 0x1A000 */
    bool is_sd_ep = (strncmp(hdr, "POST /sd", 8u) == 0 && (hdr[8] == ' ' || hdr[8] == '?'));
    bool is_w_ep  = (strncmp(hdr, "POST /w", 7u) == 0 && (hdr[7] == ' ' || hdr[7] == '?'));
    bool is_p_ep  = (strncmp(hdr, "POST /p", 7u) == 0 && (hdr[7] == ' ' || hdr[7] == '?'));
    bool is_bl_ep = (strncmp(hdr, "POST /bl", 8u) == 0 && (hdr[8] == ' ' || hdr[8] == '?'));
    if (!is_p_ep && !is_sd_ep && !is_w_ep && !is_bl_ep) {
        un_boot6_lan_reply_close(cli, "404 Not Found", NULL);
        return false;
    }
    if (!un_boot6_ctx) {
        un_boot6_lan_reply_close(cli, "503 Service Unavailable", "app_mode");
        return false;
    }
    un_boot6_notify_lan_ctl(un_boot6_ctx);

    memset(out_req, 0, sizeof(*out_req));
    if (is_sd_ep || is_w_ep || is_bl_ep) {
        out_req->no_boot = 1u;
    }
    if (is_bl_ep) {
        out_req->is_bl_update = 1u;
    }
    /* Optional query params in any order: f=NAME.EXT, boot=0|1 */
    size_t ep_end = (is_sd_ep || is_bl_ep) ? 8u : 7u;
    if (hdr[ep_end] == '?') {
        char *sp = strchr(hdr + ep_end + 1u, ' ');
        char *q = hdr + ep_end + 1u;
        while (sp && q < sp) {
            char *amp = q;
            while (amp < sp && *amp != '&') amp++;
            size_t qlen = (size_t)(amp - q);
            if (qlen >= 2u && q[0] == 'f' && q[1] == '=') {
                char raw[16];
                size_t rn = qlen - 2u;
                if (rn == 0u || rn >= sizeof(raw)) {
                    un_boot6_lan_reply_close(cli, "400 Bad Request", "bad name");
                    return false;
                }
                memcpy(raw, q + 2u, rn);
                raw[rn] = '\0';
                if (!un_boot6_sanitize_83(raw, out_req->save_name)) {
                    un_boot6_lan_reply_close(cli, "400 Bad Request", "bad name");
                    return false;
                }
            } else if (qlen == 6u && strncmp(q, "boot=", 5u) == 0 &&
                       (q[5] == '0' || q[5] == '1')) {
                out_req->no_boot = (q[5] == '0') ? 1u : 0u;
            }
            q = (amp < sp) ? (amp + 1u) : sp;
        }
    }
    if ((is_sd_ep || is_w_ep) && out_req->save_name[0] == '\0') {
        un_boot6_lan_reply_close(cli, "400 Bad Request", "need ?f=NAME");
        return false;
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
            clen = (uint32_t)strtoul(line + 15u, NULL, 10);
        } else if (llen > 2u && line[1] == ':') {
            const char *v = line + 2u;
            while (v < eol && *v == ' ') v++;
            char k = (char)(line[0] | 0x20);
            if (k == 'c') out_req->crc32 = (uint32_t)strtoul(v, NULL, 16);
            else if (k == 'z') use_lz4 = (v < eol && *v == '1');
            else if (k == 'u') ulen = (uint32_t)strtoul(v, NULL, 10);
            else if (k == 't') {
                size_t tn = (size_t)(eol - v);
                if (tn > 28u) tn = 28u;
                memcpy(out_req->title, v, tn);
                out_req->title[tn] = '\0';
            }
        } else if (llen >= 7u && un_strncaseeq(line, "Expect:", 7u)) {
            (void)un_http_io_write_all(cli, NULL, "HTTP/1.1 100 Continue\r\n\r\n", 25u);
        }
        line = eol;
    }

    if (clen == 0u || (use_lz4 && ulen == 0u)) {
        un_boot6_lan_reply_close(cli, "400 Bad Request", "no len");
        return false;
    }
#ifdef CONFIG_UN_COPROC
    if (use_lz4) {
        un_boot6_lan_lz4_buf = (uint8_t *)malloc(544u);
        if (!un_boot6_lan_lz4_buf) {
            un_boot6_lan_reply_close(cli, "503 Busy", "oom");
            return false;
        }
        un_boot6_lan_lz4 = true;
    }
#else
    if (use_lz4) {
        un_boot6_lan_reply_close(cli, "400 Bad Request", "no lz4");
        return false;
    }
#endif

    /* Keep body receive timeout at 14s (< AVR's 17.1s bl6_uart_rx watchdog) so
     * slow multi-MiB SD writes survive Linux TCP Zero-Window Probes without AVR reset. */
    tv.tv_sec = 14;
    tv.tv_usec = 0;
    (void)setsockopt(cli, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    tv.tv_sec = 5;
    (void)setsockopt(cli, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
    un_boot6_sock_keepalive(cli);
#endif

#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
    if (un_boot6_cat_stage != UN_B6_CAT_IDLE) {
        un_boot6_cat_abort();
        if (un_boot6_ctx) un_boot6_ctx->http_cat_pending = 0u;
    }
#endif
    out_req->size = use_lz4 ? ulen : clen;
    un_boot6_lan_cli = cli;
    un_boot6_lan_pre_pos = (uint16_t)hdr_end;
    un_boot6_lan_pre_len = (uint16_t)got;
#if defined(CONFIG_IDF_TARGET_ESP8266) && (CONFIG_ESP8266_WIFI_RX_PKT_NUM <= 6)
    /* With 6 Wi-Fi RX buffers, 5-MSS (7200 B) bursts during slow SD writes starve
     * WIFI_RX_PKT_NUM; use 3 MSS (4320 B) when BL6_FLAG_FAST_SD is active, 2 MSS legacy. */
    if (out_req->save_name[0] != '\0') {
        un_net_buf_set_auto((un_boot6_ctx && (un_boot6_ctx->avr_flags & BL6_FLAG_FAST_SD))
                                ? 4320u : 2880u);
    }
#else
    un_net_buf_set_auto(7200u);
#endif
    return true;
}

static int un_boot6_lan_read_raw(uint8_t *dst, size_t len)
{
    size_t have = 0u;
    while (have < len) {
        if (un_boot6_lan_pre && un_boot6_lan_pre_pos < un_boot6_lan_pre_len) {
            size_t avail = (size_t)(un_boot6_lan_pre_len - un_boot6_lan_pre_pos);
            size_t take = avail < (len - have) ? avail : (len - have);
            memcpy(dst + have, un_boot6_lan_pre + un_boot6_lan_pre_pos, take);
            un_boot6_lan_pre_pos = (uint16_t)(un_boot6_lan_pre_pos + (uint16_t)take);
            have += take;
            continue;
        }
        size_t rem = len - have;
        /* For small reads (LZ4 2 B header + 12..511 B blocks), batch-drain up to
         * 512 B into already-allocated un_boot6_lan_pre so lwIP returns Wi-Fi RX
         * eb pbufs immediately and avoids 30+ tiny tcpip IPC calls per KiB! */
        if (un_boot6_lan_pre && rem < 512u) {
            int r = recv(un_boot6_lan_cli, (char *)un_boot6_lan_pre, 512u, 0);
            if (r < 0 && errno == EINTR) {
                continue;
            }
            if (r <= 0) {
                int err = (r == 0) ? 0 : errno;
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
                un_boot6_dl_err("LANRX", err);
#else
                char lmsg[32];
                snprintf(lmsg, sizeof(lmsg), "DL LANRX %X", (unsigned)(err < 0 ? -err : err));
                un_boot6_log_append(lmsg);
#endif
                return -1;
            }
            un_boot6_lan_pre_pos = 0u;
            un_boot6_lan_pre_len = (uint16_t)r;
            continue;
        }
        int r = recv(un_boot6_lan_cli, (char *)dst + have, rem, 0);
        if (r < 0 && errno == EINTR) {
            continue;
        }
        if (r <= 0) {
            int err = (r == 0) ? 0 : errno;
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
            un_boot6_dl_err("LANRX", err);
#else
            char lmsg[32];
            snprintf(lmsg, sizeof(lmsg), "DL LANRX %X", (unsigned)(err < 0 ? -err : err));
            un_boot6_log_append(lmsg);
#endif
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
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
            un_boot6_dl_err("LANLZ", (int)flen);
#endif
            return -1;
        }
        if (un_boot6_lan_read_raw(un_boot6_lan_lz4_buf, flen) != (int)flen) {
            return -1;
        }
        int dec = coproc_lz4_decompress_block(un_boot6_lan_lz4_buf, flen, dst, (uint32_t)len);
        if (dec != (int)len) {
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
            un_boot6_dl_err("LANLZ", dec < 0 ? 0xFF : dec);
#endif
            return -1;
        }
        return dec;
    }
#endif
    return un_boot6_lan_read_raw(dst, len);
}

static void un_boot6_lan_finish(void *ctx, bool ok, uint16_t pages_written,
                                uint16_t pages_unchanged, const char *err_msg)
{
    (void)ctx;
    if (un_boot6_lan_cli >= 0) {
        char body[96];
        if (ok && un_boot6_ctx && un_boot6_ctx->net_dl_to_sd) {
            snprintf(body, sizeof(body),
                     "{\"ok\":1,\"sd\":\"%.12s\",\"bytes\":%lu,\"boot\":%u}\n",
                     un_boot6_ctx->lan_filename,
                     (unsigned long)un_boot6_ctx->net_dl_total,
                     (unsigned)un_boot6_ctx->net_dl_auto_boot);
        } else if (ok && un_boot6_ctx && un_boot6_ctx->phase == BL6_PHASE_BJMB_STAGE) {
            snprintf(body, sizeof(body), "{\"ok\":1,\"bjmb\":1,\"boot\":%u}\n",
                     (unsigned)un_boot6_ctx->net_dl_auto_boot);
        } else if (ok) {
            snprintf(body, sizeof(body), "{\"ok\":1,\"w\":%u,\"u\":%u,\"sp\":%u}\n",
                     (unsigned)pages_written, (unsigned)pages_unchanged,
                     un_boot6_ctx ? (unsigned)un_boot6_ctx->spiram_ok : 0u);
        } else {
            snprintf(body, sizeof(body), "{\"ok\":0,\"e\":\"%.40s\"}\n",
                     (err_msg && err_msg[0]) ? err_msg : "fail");
        }
        un_boot6_lan_send_http(un_boot6_lan_cli, ok ? "200 OK" : "400 Bad Request", body);
        if (!ok) {
            /* Half-close write side & briefly drain unread POST bytes so lwIP
             * delivers the HTTP 400 JSON error before closing (avoids TCP RST). */
            (void)shutdown(un_boot6_lan_cli, SHUT_WR);
            int fl = fcntl(un_boot6_lan_cli, F_GETFL, 0);
            if (fl >= 0) (void)fcntl(un_boot6_lan_cli, F_SETFL, fl | O_NONBLOCK);
            char sink[64];
            for (uint8_t i = 0u; i < 4u; ++i) {
                while (recv(un_boot6_lan_cli, sink, sizeof(sink), 0) > 0) {}
                vTaskDelay(pdMS_TO_TICKS(10) ? pdMS_TO_TICKS(10) : 1);
            }
        }
    }
    un_boot6_lan_close_client();
}
#endif

static bool un_boot6_owned(void)
{
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
    if (un_boot6_enter_pending) return true;
#endif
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
        /* Deterministic VBlank-phase monotonic hardware-us TX pacing for BL6 @ 1.79 Mbps
         * (23-row / 184-line active video: 40 pre-active + 184 active + 29 post-active + 9 VSYNC).
         *
         * thin-fit.hex clears stale GPIOR0.6 on entry to WaitVsync_One and reads
         * P1+P2 joypad/Hyperkin mouse in ~525 us, so TICK byte 8 arrives at exact
         * frame_end + 575..605 us (captured in IRAM ISR via WDEV_COUNT_REG, waking
         * un_worker directly via vTaskNotifyGiveFromISR in <100 us):
         *   - Pre-VSYNC VBlank  (dt < 1000 us): 16 us/B (~56 B, 233+ us guard before VSYNC)
         *   - VSYNC             (1000..1920 us): 80 us/B (~11 B, > 58.5 us VSYNC blind)
         *   - Post-VSYNC VBlank (1920..4100 us): 16 us/B (~132 B, 247+ us guard before Active)
         *   - Active Video      (dt >= 4100 us or !tick_valid): 122 us/B (<= 95 B < 127 B ring)
         *   - Blank progress    (BL6_VFLAG_BLANK_PROG): 80 us/B phase-independent.
         *
         * 16 us/B VBlank pacing (~32 us 2-byte AVR UDR0 headroom vs <= 11.2 us worst-case
         * OP_MEM_RLE max_run=12 + 7.25 us HSYNC stall) gives >2.5x DOR0 margin while
         * delivering >= 294 B/frame at locked 60.0 Hz with 0 DOR0 and 0 rx_ring overflow! */
        const uint8_t *p = data;
        bool blank_prog = (un_boot6_ctx != NULL) &&
            ((un_boot6_ctx->ui_ctrl[BL6_CTRL_VIDEO_FLAGS] & BL6_VFLAG_BLANK_PROG) != 0u);

        while (len > 0u) {
            uint32_t wait_us = 0u;
            uint32_t brk_low_us = 0u;
            bool saw_high = false;
            bool yielded = false;
            while (gpio_get_level(UN_ENTRY_GPIO) && wait_us < 40000u) {
                saw_high = true;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
                if (!(READ_PERI_REG(UART_STATUS(esp_at_uart_port)) & UART_RXD)) {
                    brk_low_us += 16u;
                    if (brk_low_us >= 500u) {
                        /* Live AVR soft-reset BREAK (>= 15 ms): abort PA7 wait immediately so
                         * un_check_uart_break() catches the remaining ~16 ms LOW and returns to 9600! */
                        return;
                    }
                } else {
                    brk_low_us = 0u;
                }
#else
                (void)brk_low_us;
#endif
                un_boot6_delay_us(16u);
                wait_us += 16u;
                if (!yielded && wait_us >= 20000u) {
                    yielded = true;
                    vTaskDelay(1);
                }
            }
            if (saw_high && !gpio_get_level(UN_ENTRY_GPIO)) {
                un_boot6_need_pace_gap = false;
            }
            uint8_t fifo_lim = 0u;
            uint32_t pace_us = 110u;
            if (un_boot6_ctx && (un_boot6_ctx->avr_flags & BL6_FLAG_FAST_SD)) {
                if (blank_prog) {
                    /* Universal hardware PA7 gating (58.5-63.5 us lead before VSYNC / 8-line bar):
                     * Allow up to un_boot6_tx_fifo_cap (0..8) bytes in UART_TXFIFO_CNT so 1.79 Mbps
                     * streams continuously (~5.59 us/B) while AVR rpc_rx_buf_crc_y drains at ~4.2 us/B. */
                    fifo_lim = un_boot6_tx_fifo_cap;
                    pace_us = (uint32_t)un_boot6_tx_pace_us;
                } else {
                    pace_us = 16u;
                }
            } else if (blank_prog) {
                pace_us = (un_boot6_ctx && (un_boot6_ctx->avr_flags & BL6_FLAG_FAST_PROG))
                              ? 52u : 80u;
            }
            uint32_t fpolls = 0u;
            while ((((READ_PERI_REG(UART_STATUS(esp_at_uart_port)) >> UART_TXFIFO_CNT_S) & UART_TXFIFO_CNT) > fifo_lim) &&
                   fpolls < 20000u) {
                un_boot6_delay_us(1u);
                fpolls++;
            }
            if (un_boot6_need_pace_gap && pace_us > 0u) {
                un_boot6_delay_us(pace_us);
            }
            int32_t n = uart_tx_chars(esp_at_uart_port, (const char *)p, 1u);
            if (n <= 0) n = at_port_write_data((uint8_t *)p, 1);
            if (n <= 0) break;
            p += n;
            len -= (size_t)n;
            un_boot6_need_pace_gap = true;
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
static bool __attribute__((noinline)) un_b6_sys_ctl(
    uint8_t op, uint8_t flags, const void *in, uint16_t ilen, void *out, uint16_t olen)
{
    coproc_cmd_sys_ctl_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.op = op;
    cmd.flags = flags;
    uint8_t st = 0u;
    uint16_t rlen = 0u;
    return ucp_sys_ctl(NULL, &cmd, (const uint8_t *)in, ilen, &st, (uint8_t *)out, olen, &rlen) == 0 &&
           (olen == 0u || rlen == olen);
}

static bool un_boot6_sys_info(void *ctx, bool check_pki, UnBoot6SysInfo *out)
{
    (void)ctx;
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->fw_build = UN_BUILD_ID;

    coproc_sys_wifi_info_t wi;
    if (un_b6_sys_ctl(COPROC_SYS_WIFI_INFO, 0u, NULL, 0u, &wi, sizeof(wi))) {
        out->wifi_connected = wi.connected;
        out->rssi = wi.rssi;
        out->ip4 = wi.ip4;
        uint8_t n = wi.ssid_len < 32u ? wi.ssid_len : 32u;
        memcpy(out->ssid, wi.ssid, n);
        out->ssid[n] = '\0';
    }

    coproc_rsp_clock_t clk;
    if (ucp_clock_io(NULL, NULL, &clk) == 0 && (clk.flags & COPROC_CLK_FLAG_SYNCED)) {
        out->time_valid = 1u;
        out->hour = clk.hour;
        out->minute = clk.minute;
    }

    coproc_sys_crash_t cr;
    if (un_b6_sys_ctl(COPROC_SYS_CRASH_GET, 0u, NULL, 0u, &cr, sizeof(cr))) {
        out->reset_reason = cr.reset_reason;
        if (cr.valid) {
            out->crash_present = 1u;
            snprintf(out->crash_summary, sizeof(out->crash_summary),
                     "C%u PC:%08lX", (unsigned)cr.exccause, (unsigned long)cr.pc);
        }
    }

    coproc_sys_room_info_t ri;
    if (un_b6_sys_ctl(COPROC_SYS_ROOM_CTL, 0xFFu, NULL, 0u, &ri, sizeof(ri))) {
        out->softap_room = ri.mode;
    }

    if (check_pki) {
        out->pki_checked = 1u;
        for (uint8_t s = 0u; s < 3u; ++s) {
            coproc_sys_pki_info_t pi;
            if (un_b6_sys_ctl(COPROC_SYS_PKI_INFO, s, NULL, 0u, &pi, sizeof(pi)) &&
                pi.valid_hdr && pi.valid_pem) {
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
    if (action == BL6_SYS_ACT_LINK_TEST) {
        coproc_sys_link_test_t lt;
        if (un_b6_sys_ctl(COPROC_SYS_LINK_TEST, 0u, NULL, 0u, &lt, sizeof(lt))) {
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
        (void)un_b6_sys_ctl(COPROC_SYS_CRASH_CLEAR, 0u, NULL, 0u, NULL, 0u);
        snprintf(out_msg, cap, "CRASH RECORD CLEARED");
        return true;
    }
    if (action == BL6_SYS_ACT_ROOM_TOGGLE) {
        coproc_sys_room_info_t ri;
        memset(&ri, 0, sizeof(ri));
        (void)un_b6_sys_ctl(COPROC_SYS_ROOM_CTL, 0xFFu, NULL, 0u, &ri, sizeof(ri));
        /* Cycle: OFF (0) -> AUTO (3) -> HOST (1) -> JOIN (2) -> OFF (0). */
        uint8_t next = (ri.mode == 0u) ? 3u
                     : (ri.mode == 3u) ? 1u
                     : (ri.mode == 1u) ? 2u
                     : 0u;
        uint8_t slot0 = 0u;
        if (un_b6_sys_ctl(COPROC_SYS_ROOM_CTL, next, &slot0, 1u, &ri, sizeof(ri))) {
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
        bool ok = un_b6_sys_ctl(COPROC_SYS_WIFI_JOIN, 1u, buf, (uint16_t)(2u + slen + plen), NULL, 0u);
        snprintf(out_msg, cap, ok ? "JOINING %.20s..." : "WIFI JOIN FAILED", arg1);
        return ok;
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
     * still in the hardware shift register (~1.04 ms @ 9600, ~100 us @ 99.4k).
     * Wait 3000 us when leaving 9600 baud (guarantees 1B 'U' 'N' <cfg> shifts
     * out cleanly after any boot banner) and 2000 us on 99.4k -> 1.79M upgrade
     * (guarantees AVR finishes 572 us VSYNC and switches UBRR0 before OP_SD_INIT). */
    un_boot6_delay_us((prev <= 19200u) ? 3000u : 2000u);
#endif
    (void)uart_set_baudrate(esp_at_uart_port, baud);
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_DIAG_HOST_TEST) && !defined(UN_NET_HOST_TEST)
    WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_BRK_DET_INT_CLR | UART_FRM_ERR_INT_CLR);
#endif
}

static void un_boot6_release_locked(void)
{
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
    un_boot6_enter_pending = false;
#endif
    un_boot6_pa7_gate = false;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    un_boot6_need_pace_gap = false;
    un_boot6_tick_valid = false;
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
    un_boot6_cat_abort();
    un_boot6_live_abort(false);
    un_boot6_esp_http_close(true);
    un_boot6_api_count = 0u;
#if defined(CONFIG_UN_DEFERRED_LINK) && defined(CONFIG_IDF_TARGET_ESP8266)
    un_tls_aux_clear();
#endif
#endif
#if !defined(UN_NET_HOST_TEST)
    if (!un_app_dbg_enabled) {
        un_boot6_lan_close_all();
        un_boot6_log_free();
    } else {
        un_boot6_lan_close_client();
        un_app_dbg_scr_ready = 0u;
        un_app_dbg_scr_req = 0u;
        un_app_dbg_btn = 0u;
        un_app_dbg_key = 0u;
    }
#endif
#ifdef __XTENSA__
    if (un_boot6_ctx) {
        free(un_boot6_ctx->ram_font);
        free(un_boot6_ctx->live);
        free(un_boot6_ctx->sd_prefetch_buf);
    }
    free(un_boot6_online); un_boot6_online = NULL;
    free(un_boot6_roms);   un_boot6_roms = NULL;
#endif
    free(un_boot6_ctx); un_boot6_ctx = NULL;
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

static const uint8_t un_boot6_k_probe[4] = { BL6_PROBE_ESC, 'B', 'L', '6' };

/* Allocate BL6 host state and reply 1B 'U' 'N' <cfg>. Caller holds un_rx_lock + un_tx_lock. */
static void un_boot6_begin_locked(void)
{
#ifdef CONFIG_UN_MUX
    un_mux_stop();
#endif
    un_boot6_ctx = (UnBoot6Host *)calloc(1u, sizeof(UnBoot6Host));
    if (!un_boot6_ctx) {
        return;
    }
#ifdef __XTENSA__
    static const uint8_t k_rcaps[4] = { BL6_MAX_ROMS, 128u, 64u, 32u };
    uint8_t rom_cap = 0u;
    for (uint8_t i = 0u; i < 4u && !un_boot6_roms; ++i) {
        rom_cap = k_rcaps[i];
        un_boot6_roms = (UnBoot6RomEntry *)calloc(rom_cap, sizeof(UnBoot6RomEntry));
    }
    if (!un_boot6_roms) {
        free(un_boot6_ctx);
        un_boot6_ctx = NULL;
        return;
    }
    static const uint8_t k_ocaps[3] = { BL6_MAX_ONLINE, 32u, 16u };
    uint8_t online_cap = 0u;
    for (uint8_t i = 0u; i < 3u && !un_boot6_online; ++i) {
        online_cap = k_ocaps[i];
        un_boot6_online = (UnBoot6OnlineEntry *)calloc(online_cap, sizeof(UnBoot6OnlineEntry));
    }
    if (!un_boot6_online) online_cap = 0u;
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
    io.log_event = un_boot6_log_cb;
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
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    un_boot6_last_nudge_ms = un_boot6_last_rx_ms;
    un_boot6_nudge_cnt = 0u;
#endif
    un_fast_sync_owned();
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
    /* Drain any cold-boot AT banner (ready/WIFI CONNECTED) before 1B 'U' 'N' <cfg> */
    (void)at_port_wait_write_complete(50);
#endif
    un_boot6_feed(un_boot6_ctx, un_boot6_k_probe, sizeof(un_boot6_k_probe));
}

#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
static bool un_boot6_at_link_active(bool check_transparent)
{
    if ((at_get_transmission_mode() & 2) != 0) return true;
#ifdef CONFIG_UN_DEFERRED_LINK
    if (un_link_state == UNSL_STARTED || un_link_state == UNSL_STARTING) return true;
#endif
#if defined(CONFIG_UN_RELAY) || defined(CONFIG_UN_RUNTIME_TRACE) || defined(CONFIG_UN_COPROC)
    if (check_transparent && un_transparent) return true;
#else
    (void)check_transparent;
#endif
    return false;
}

/* Close AT link 0 via registered +CIPCLOSE exe handler so SSL/SSLv6 links are
 * closed too (at_socket_client_cleanup_all_task() only cleans up TCP class==1). */
static void un_boot6_close_at_link0(void)
{
    typedef struct un_at_cmd_node {
        const esp_at_cmd_struct *cmds;
        uint32_t                 count;
        struct un_at_cmd_node   *next;
    } un_at_cmd_node_t;
    extern const un_at_cmd_node_t *esp_at_get_cmd_list(void);
    for (const un_at_cmd_node_t *n = esp_at_get_cmd_list(); n; n = n->next) {
        if (!n->cmds) continue;
        for (uint32_t i = 0u; i < n->count; ++i) {
            if (n->cmds[i].at_cmdName && strcmp(n->cmds[i].at_cmdName, "+CIPCLOSE") == 0) {
                if (n->cmds[i].at_exeCmd) {
                    (void)n->cmds[i].at_exeCmd((uint8_t *)"+CIPCLOSE");
                }
                return;
            }
        }
    }
}

/* Tear down any active ESP-AT transparent/TLS link (stock AT+SAVETRANSLINK
 * or UzeNet deferred link) in RAM only (never touch NVS) so BL6 recovers the
 * full ~11.7 KiB (2.9 KiB IRAM + 8.8 KiB DRAM) before allocating BL6 state.
 * Must run on un_worker with NO un_rx_lock/un_tx_lock held! */
static void __attribute__((noinline)) un_boot6_pause_at_link_unlocked(void)
{
    if ((at_get_transmission_mode() & 2) != 0) {
        esp_at_transmit_terminal();
    }
#ifdef CONFIG_UN_DEFERRED_LINK
    if (un_link_reconnect) {
        (void)xTimerStop(un_link_reconnect, pdMS_TO_TICKS(100));
    }
    if (un_link_state == UNSL_STARTED || un_link_state == UNSL_STARTING) {
        un_link_state = UNSL_HELD;
        un_link_tls_active = 0u;
        un_link_fast_backoff = 0u;
    }
    un_link_requested = false;
#endif
    un_boot6_close_at_link0();
    at_socket_client_cleanup_all_task();
    vTaskDelay(pdMS_TO_TICKS(20) ? pdMS_TO_TICKS(20) : 2);
}

/* Called at the top of un_service() on un_worker BEFORE acquiring un_rx_lock/un_tx_lock. */
static void un_boot6_prelock_service(void)
{
    if (un_boot6_enter_pending) {
        un_boot6_pause_at_link_unlocked();
        xSemaphoreTake(un_rx_lock, portMAX_DELAY);
        xSemaphoreTake(un_tx_lock, portMAX_DELAY);
        if (un_boot6_enter_pending) {
            un_boot6_enter_pending = false;
            if (!un_boot6_ctx) {
                un_boot6_begin_locked();
            }
        }
        xSemaphoreGive(un_tx_lock);
        xSemaphoreGive(un_rx_lock);
        return;
    }
    if (un_boot6_ctx != NULL && un_boot6_at_link_active(false)) {
        un_boot6_pause_at_link_unlocked();
    }
}
#else
static inline void un_boot6_prelock_service(void) {}
#endif

/* Intercept 1B 'B' 'L' '6' at 9600 baud without losing non-matching AT bytes. */
static void un_boot6_probe_byte(uint8_t b)
{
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

    if (b == un_boot6_k_probe[un_boot6_probe_match]) {
        un_boot6_probe_match++;
        if (un_boot6_probe_match == 4u) {
            un_boot6_probe_match = 0u;
            un_boot6_pass_len = un_boot6_pass_pos = 0u;
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
            if (un_boot6_at_link_active(true)) {
                /* Defer BL6 allocation to un_boot6_prelock_service() on un_worker so
                 * esp_at_transmit_terminal() + at_socket_client_cleanup_all_task() run
                 * unlocked (zero deadlock risk) and free ~11.7 KiB before calloc(). */
                un_boot6_enter_pending = true;
                if (un_task_handle) xTaskNotifyGive(un_task_handle);
                return;
            }
#endif
            un_boot6_begin_locked();
        }
        return;
    }

    /* Non-matching byte: preserve any buffered prefix bytes for AT / legacy boot passthrough */
#ifdef CONFIG_UN_BOOT_STREAM
    for (uint8_t i = 0; i < un_boot6_probe_match; ++i) {
        un_boot_browser_byte(un_boot6_k_probe[i]);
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
        un_boot6_pass[un_boot6_pass_len++] = un_boot6_k_probe[i];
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
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
    if (un_boot6_enter_pending) {
        return;
    }
#endif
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
            if (un_boot6_ctx->state == BL6_STATE_WAIT_TICK &&
                (size_t)un_boot6_ctx->rx_len + (size_t)got >= BL6_TICK_LEN) {
                uint32_t ts = un_uart0_fast_last_rx_us();
                un_boot6_tick_us = (ts != 0u) ? ts : un_boot6_now_us();
                un_boot6_tick_valid = true;
            } else if (un_boot6_ctx->state != BL6_STATE_WAIT_TICK) {
                un_boot6_tick_valid = false;
            }
#endif
            un_boot6_feed(un_boot6_ctx, buf, (size_t)got);
            un_boot6_last_rx_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
        }
        if (!un_boot6_owned()) {
            return;
        }
        uint32_t idle_limit_ms = (un_boot6_ctx->phase == BL6_PHASE_INIT &&
                                  un_boot6_ctx->state == BL6_STATE_WAIT_TICK &&
                                  !un_boot6_ctx->pa7_flow_active)
                                 ? 1800u : UN_BOOT6_IDLE_TIMEOUT_MS;
        if (!got_any &&
            (uint32_t)(now_ms - un_boot6_last_rx_ms) >= idle_limit_ms) {
#if !defined(UN_NET_HOST_TEST)
            if (un_boot6_ctx->lan_dl_active) {
                un_boot6_lan_finish(NULL, false, 0u, 0u, "avr timeout");
            }
#endif
            /* AVR missed initial 1B 'U' 'N' <cfg> on cold boot (350 ms) or stopped
             * ticking (15 s): release cleanly and restore 9600 baud for next probe! */
            un_boot6_io_set_baud(NULL, BL6_BAUD_PROBE);
            un_boot6_release_locked();
            return;
        }
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
        /* Self-healing anti-deadlock nudge: in normal idle UI (60 Hz AVR TICKs),
         * if a single dropped UART byte ever leaves AVR waiting for OP_END_FRAME
         * while ESP waits in BL6_STATE_WAIT_TICK (possibly with partial rx_len),
         * discard partial TICK bytes and send a 1-byte OP_END_FRAME (0x00) after
         * 250 ms of silence to immediately unblock AVR on the next frame! */
        if (!got_any &&
            un_boot6_ctx->phase == BL6_PHASE_UI &&
            un_boot6_ctx->state == BL6_STATE_WAIT_TICK &&
            !un_boot6_ctx->lan_dl_active &&
            (uint32_t)(now_ms - un_boot6_last_rx_ms) >= 250u &&
            (uint32_t)(now_ms - un_boot6_last_nudge_ms) >= 250u) {
            un_boot6_ctx->rx_len = 0u;
            const uint8_t eof = BL6_OP_END_FRAME;
            un_boot6_io_tx(NULL, &eof, 1u);
            un_boot6_last_nudge_ms = now_ms;
            un_boot6_nudge_cnt++;
            if (un_boot6_nudge_cnt <= 8u) {
                un_boot6_log_append("BL6 NUDGE");
            }
        }
#endif
#if defined(CONFIG_UN_BOOT6_HTTP) && !defined(UN_NET_HOST_TEST)
        if (un_boot6_ctx && un_boot6_ctx->phase == BL6_PHASE_UI && un_boot6_http_tls != NULL) {
            /* Free ~24 KiB mbedTLS RAM immediately once a download finishes or aborts back to UI */
            un_boot6_esp_http_close(true);
        }
#endif
#if !defined(UN_NET_HOST_TEST)
        if (un_boot6_ctx) {
            bool tls_busy = false;
#if defined(CONFIG_UN_BOOT6_HTTP)
            tls_busy = (un_boot6_cat_stage != UN_B6_CAT_IDLE || un_boot6_http_tls != NULL);
#endif
            if (un_boot6_ctx->lan_push && !un_boot6_delta_cache && !tls_busy) {
                un_boot6_delta_cache = (UnBoot6DeltaCache *)calloc(1u, sizeof(*un_boot6_delta_cache));
                un_boot6_ctx->io.delta_cache = un_boot6_delta_cache;
            } else if (!un_boot6_ctx->lan_push) {
                if (!un_app_dbg_enabled && un_boot6_lan_srv >= 0) un_boot6_lan_close_all();
                un_boot6_free_delta_cache();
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

static void un_boot6_app_dbg_tick(void)
{
#if !defined(UN_NET_HOST_TEST) && !defined(UN_DIAG_HOST_TEST)
    if (!un_app_dbg_enabled || un_boot6_ctx) return;
    uint32_t now = un_app_dbg_now_ms();
    if (un_app_dbg_scr && (uint32_t)(now - un_app_dbg_scr_ms) >= 15000u) {
        un_app_dbg_free_scr();
    }
    if ((uint32_t)(now - un_app_dbg_poll_ms) < 25u) return;
    un_app_dbg_poll_ms = now;
    (void)un_boot6_lan_poll(NULL, NULL);
#endif
}
#endif /* CONFIG_UN_BOOT6_HOST */
