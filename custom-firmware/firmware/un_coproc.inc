/* Opt-in Uzenet coprocessor mode (AT+COPROC=<mode>[,<baud>[,<arena_bytes>]]).
 * Zero static arena/framebuffer/RX DRAM while inactive: all large buffers are
 * lazily allocated on entry (or on first 0xA5 frame during PA7 mode) and freed
 * on COPROC_CMD_EXIT.
 * Reuses existing UzeNet PA7 networking via idle-boundary 0x7E/0xA5 UART muxing
 * (no duplicate raw UDP stack). */
#ifdef CONFIG_UN_COPROC
#include "uzenet_coproc.h"
#include <stdlib.h>
#include "esp_timer.h"
#include "esp_heap_caps.h"
#if defined(CONFIG_IDF_TARGET_ESP8266)
#include "esp_clk.h"
#include "esp_wifi.h"
#if !defined(CONFIG_ESPTOOLPY_FLASHSIZE_1MB)
#include "esp_spi_flash.h"
#include "esp_http_client.h"
extern uint32_t spi_flash_get_id(void);
#define UN_COPROC_FLASH_CACHE_ESP8266 1
#endif
#endif

#ifndef UN_COPROC_ARENA_BYTES
#define UN_COPROC_ARENA_BYTES 16384u
#endif
#ifndef UN_COPROC_ONLINE_ARENA_BYTES
#define UN_COPROC_ONLINE_ARENA_BYTES 12288u
#endif

/* 4 x 256 B (1 KiB) lazily allocated RAM block cache for upper-flash reads.
 * Eliminates repeated spi_flash_read() critical sections & cache flushes on
 * sequential/tiled FLASH_SLOT and CPU FLASH_RO reads (~35 us aligned miss). */
#define UCP_FCACHE_LINES 4u
#define UCP_FCACHE_BSIZE 256u
typedef struct {
    uint32_t tag[UCP_FCACHE_LINES];   /* block_index = abs_off >> 8, 0xFFFFFFFF = empty */
    uint8_t  data[UCP_FCACHE_LINES][UCP_FCACHE_BSIZE];
    uint8_t  next_rr;
} ucp_fcache_t;

static volatile bool ucp_active;   /* true only in standalone AT+COPROC mode */
static coproc_ctx_t *ucp_ctx;
static coproc_rx_t  *ucp_rx;
static uint32_t      ucp_saved_baud;
static uint32_t      ucp_last_rx_ms;
static uint8_t       ucp_reply_flags;
static int           ucp_pa7_prev = 1;
static bool          ucp_pa7_driving_low;
static bool          ucp_borrowed_client;
static bool          ucp_turbo_active;
static bool          ucp_stopped_wifi;
static ucp_fcache_t *ucp_fcache;
static uint16_t      ucp_uart_rx_hwm;
static uint16_t      ucp_uart_rx_ovf;
static uint16_t      ucp_flash_hits;
static uint16_t      ucp_flash_misses;

static uint32_t ucp_us(void *user) {
    (void)user;
    return (uint32_t)esp_timer_get_time();
}

static void ucp_sample_uart_hw(void) {
#ifdef CONFIG_IDF_TARGET_ESP8266
    uint32_t st = READ_PERI_REG(UART_STATUS(esp_at_uart_port));
    uint16_t cnt = (uint16_t)((st >> UART_RXFIFO_CNT_S) & UART_RXFIFO_CNT);
    if (cnt > ucp_uart_rx_hwm) ucp_uart_rx_hwm = cnt;
    uint32_t raw = READ_PERI_REG(UART_INT_RAW(esp_at_uart_port));
    if (raw & UART_RXFIFO_OVF_INT_RAW) {
        WRITE_PERI_REG(UART_INT_CLR(esp_at_uart_port), UART_RXFIFO_OVF_INT_CLR);
        if (ucp_uart_rx_ovf < 0xFFFFu) ucp_uart_rx_ovf++;
    }
#endif
}

static void ucp_perf(void *user, void *out_perf, uint8_t reset) {
    (void)user;
    coproc_rsp_perf_t *p = (coproc_rsp_perf_t *)out_perf;
    ucp_sample_uart_hw();
    p->heap_free_8bit  = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_8BIT);
    p->heap_free_32bit = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_32BIT);
#ifdef CONFIG_IDF_TARGET_ESP8266
    p->cpu_mhz         = (uint16_t)(esp_clk_cpu_freq() / 1000000);
#endif
    p->uart_rx_hwm     = ucp_uart_rx_hwm;
    p->uart_rx_ovf     = ucp_uart_rx_ovf;
    p->flash_hits      = ucp_flash_hits;
    p->flash_misses    = ucp_flash_misses;
    p->wifi_stopped    = ucp_stopped_wifi ? 1u : 0u;
    p->turbo_160       = ucp_turbo_active ? 1u : 0u;
    if (reset) {
        ucp_uart_rx_hwm = 0u;
        ucp_uart_rx_ovf = 0u;
        ucp_flash_hits = 0u;
        ucp_flash_misses = 0u;
    }
}

/* Tiny zero-heap non-blocking 48-byte UDP SNTP clock + NVS timezone & boot-UTC cache.
 * Polls Cloudflare/Google anycast NTP as soon as Wi-Fi gets an IP (before SSL),
 * sets system wall clock via settimeofday() for mbedTLS, and caches UTC in NVS at
 * most once every 6 hours so mbedTLS has a valid clock at t=0 ms after reset/reboot. */
#include <sys/time.h>
static int           ucp_ntp_fd = -1;
static uint32_t      ucp_ntp_utc;
static uint32_t      ucp_ntp_mono_s;
static uint32_t      ucp_ntp_last_try_ms;
static uint32_t      ucp_ntp_saved_utc;
static int16_t       ucp_ntp_tz_min;
static uint8_t       ucp_ntp_tz_loaded;
static uint8_t       ucp_ntp_alt;
static uint8_t       ucp_ntp_live;

static uint32_t ucp_tick_ms(void) {
    return (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
}

static void ucp_ntp_apply_sys_clock(uint32_t utc) {
    struct timeval tv;
    tv.tv_sec = (time_t)utc;
    tv.tv_usec = 0;
    (void)settimeofday(&tv, NULL);
}

static void ucp_ntp_load_tz(void) {
    if (ucp_ntp_tz_loaded) return;
    ucp_ntp_tz_loaded = 1u;
#ifdef CONFIG_UN_RELAY
    UnNvsHandle h;
    if (nvs_open("uzenet", NVS_READONLY, &h) == ESP_OK) {
        int16_t v = 0;
        if (nvs_get_i16(h, "tz_min", &v) == ESP_OK && v >= -720 && v <= 840) ucp_ntp_tz_min = v;
        uint32_t cached = 0u;
        if (nvs_get_u32(h, "ntp_utc", &cached) == ESP_OK && cached >= 1700000000u) {
            ucp_ntp_saved_utc = cached;
            if (!ucp_ntp_utc) {
                ucp_ntp_utc = cached;
                ucp_ntp_mono_s = ucp_tick_ms() / 1000u;
                ucp_ntp_apply_sys_clock(cached);
            }
        }
        nvs_close(h);
    }
#endif
}

static void ucp_ntp_tick(void) {
#ifdef CONFIG_UN_RELAY
    uint32_t now_ms = ucp_tick_ms();
    uint32_t now_s  = now_ms / 1000u;
    if (ucp_ntp_fd >= 0) {
        uint8_t pkt[48];
        int n = recv(ucp_ntp_fd, pkt, sizeof(pkt), 0);
        if (n >= 48) {
            uint32_t sec = ((uint32_t)pkt[40] << 24) | ((uint32_t)pkt[41] << 16) |
                           ((uint32_t)pkt[42] << 8)  |  (uint32_t)pkt[43];
            if (sec > 2208988800u) {
                uint32_t utc = sec - 2208988800u;
                ucp_ntp_utc = utc;
                ucp_ntp_mono_s = now_s;
                ucp_ntp_live = 1u;
                ucp_ntp_apply_sys_clock(utc);
                /* Persist coarse UTC to NVS at most once per 6 hours (zero wear) so
                 * mbedTLS has a valid clock at t=0 ms after soft reset or power cycle. */
                if (!ucp_ntp_saved_utc || utc > ucp_ntp_saved_utc + 21600u ||
                    utc + 21600u < ucp_ntp_saved_utc) {
                    UnNvsHandle h;
                    if (nvs_open("uzenet", NVS_READWRITE, &h) == ESP_OK) {
                        if (nvs_set_u32(h, "ntp_utc", utc) == ESP_OK && nvs_commit(h) == ESP_OK) {
                            ucp_ntp_saved_utc = utc;
                        }
                        nvs_close(h);
                    }
                }
            }
            close(ucp_ntp_fd); ucp_ntp_fd = -1;
            return;
        }
        if ((uint32_t)(now_ms - ucp_ntp_last_try_ms) >= 2500u) {
            close(ucp_ntp_fd); ucp_ntp_fd = -1;
        }
        return;
    }
    uint32_t interval_ms = ucp_ntp_live ? 21600000u : 15000u; /* 6h once live-synced, 15s until synced */
    if (ucp_ntp_last_try_ms && (uint32_t)(now_ms - ucp_ntp_last_try_ms) < interval_ms) return;
    tcpip_adapter_ip_info_t ip;
    if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ip) != ESP_OK || ip.ip.addr == 0u) return;
    ucp_ntp_last_try_ms = now_ms ? now_ms : 1u;
    int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) return;
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) (void)fcntl(fd, F_SETFL, fl | O_NONBLOCK);
    struct sockaddr_in dst;
    memset(&dst, 0, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(123);
    /* Cloudflare anycast NTP (162.159.200.1) / Google NTP (216.239.35.0): zero DNS delay */
    dst.sin_addr.s_addr = htonl((ucp_ntp_alt++ & 1u) ? 0xD8EF2300u : 0xA29FC801u);
    uint8_t req[48];
    memset(req, 0, sizeof(req));
    req[0] = 0x1Bu; /* LI=0, VN=3, Mode=3 (client) */
    if (sendto(fd, req, sizeof(req), 0, (struct sockaddr *)&dst, sizeof(dst)) == (int)sizeof(req)) {
        ucp_ntp_fd = fd;
    } else {
        close(fd);
    }
#endif
}

static int ucp_clock_io(void *user, const coproc_cmd_clock_t *cmd, coproc_rsp_clock_t *out) {
    (void)user;
    ucp_ntp_load_tz();
    if (cmd && (cmd->flags & COPROC_CLK_FLAG_SET_TZ)) {
        int16_t tz = cmd->tz_min;
        if (tz < -720) tz = -720;
        if (tz > 840)  tz = 840;
        ucp_ntp_tz_min = tz;
#ifdef CONFIG_UN_RELAY
        UnNvsHandle h;
        if (nvs_open("uzenet", NVS_READWRITE, &h) == ESP_OK) {
            (void)nvs_set_i16(h, "tz_min", tz);
            (void)nvs_commit(h);
            nvs_close(h);
        }
#endif
    }
    if (cmd && (cmd->flags & COPROC_CLK_FLAG_RESYNC)) ucp_ntp_last_try_ms = 0u;
    ucp_ntp_tick();
    uint32_t mono_s = ucp_tick_ms() / 1000u;
    memset(out, 0, sizeof(*out));
    out->tz_min = ucp_ntp_tz_min;
    out->uptime_min = (uint16_t)(mono_s / 60u);
    if (ucp_ntp_utc) {
        uint32_t utc = ucp_ntp_utc + (uint32_t)(mono_s - ucp_ntp_mono_s);
        int32_t loc = (int32_t)(utc % 86400u) + (int32_t)ucp_ntp_tz_min * 60;
        while (loc < 0) loc += 86400;
        loc %= 86400;
        out->unix_utc = utc;
        out->hour   = (uint8_t)(loc / 3600);
        out->minute = (uint8_t)((loc % 3600) / 60);
        out->second = (uint8_t)(loc % 60);
        out->flags  = COPROC_CLK_FLAG_SYNCED;
    }
    return 0;
}

static int ucp_fw_info(void *user, coproc_rsp_fw_info_t *out) {
    (void)user;
    memset(out, 0, sizeof(*out));
    out->build_id = UN_BUILD_ID;
#ifdef CONFIG_IDF_TARGET_ESP8266
    out->flash_bytes = (uint32_t)spi_flash_get_chip_size();
    out->ota_capable = (out->flash_bytes >= 2u * 1024u * 1024u) ? 1u : 0u;
#else
    out->flash_bytes = 4u * 1024u * 1024u;
    out->ota_capable = 1u;
#endif
    return 0;
}

static int ucp_diag_page(void *user, uint8_t page, uint8_t out[24], uint8_t *total_pages) {
    (void)user;
    if (total_pages) *total_pages = UN_DIAG_TOTAL_PAGES;
    return un_diag_page(page, out) ? 0 : -1;
}

/* Defined in un_sys_ctl.inc after all subsystem .inc files are included. */
static int ucp_sys_ctl(void *user, const coproc_cmd_sys_ctl_t *cmd,
                       const uint8_t *data, uint16_t data_len,
                       uint8_t *out_status, uint8_t *out_buf,
                       uint16_t out_cap, uint16_t *out_len);
static void ucp_run_post_exit_action(void);

static uint32_t ucp_trng(void *user) {
    (void)user;
#ifdef CONFIG_IDF_TARGET_ESP8266
    return *(volatile uint32_t *)0x3FF20E44u;
#else
    return esp_random();
#endif
}

static void ucp_send_raw(const uint8_t *bytes, uint16_t len) {
    if (un_session.active && !ucp_active && un_tx_used > 0 &&
        len <= (uint16_t)(sizeof(un_tx) - un_tx_used)) {
        memcpy(un_tx + un_tx_used, bytes, len);
        un_tx_used = (uint8_t)(un_tx_used + len);
        return;
    }
    bool pa7_gate = (un_ready && ucp_ctx && ucp_ctx->pa7_mode == COPROC_PA7_FLOW &&
                     (un_session.active || (ucp_ctx->pa7_flags & COPROC_PA7_FLAG_TX_GATE)));
    if (!pa7_gate) {
        while (len) {
            int32_t n = at_port_write_data((uint8_t *)bytes, len);
            if (n <= 0) break;
            bytes += n;
            len = (uint16_t)(len - (uint16_t)n);
        }
        return;
    }
    /* Hardware PA7 VBlank flow-pause (active-LOW READY, open-drain HIGH = PAUSE):
     * Emit in <=8-byte bursts into a nearly-empty UART0 TX FIFO so whenever the
     * AVR releases PA7 HIGH entering active video, <=8-12 B (~45-67 us @ 1.79 Mbps,
     * < 1 scanline) remain in flight, preventing DOR0 overruns during scanout. */
    while (len) {
        uint32_t wait_us = 0u;
        while (gpio_get_level(UN_ENTRY_GPIO) && wait_us < 40000u) {
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
            ets_delay_us(50u);
#endif
            wait_us += 50u;
            if ((wait_us & 2047u) == 0u) vTaskDelay(1);
        }
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(UN_NET_HOST_TEST)
        uint32_t fwait = 0u;
        while (((READ_PERI_REG(UART_STATUS(esp_at_uart_port)) >> UART_TXFIFO_CNT_S) & UART_TXFIFO_CNT) > 4u &&
               fwait < 20000u) {
            ets_delay_us(20u);
            fwait += 20u;
        }
#endif
        uint16_t chunk = (len > 8u) ? 8u : len;
        int32_t n = uart_tx_chars(esp_at_uart_port, (const char *)bytes, chunk);
        if (n <= 0) n = at_port_write_data((uint8_t *)bytes, chunk);
        if (n <= 0) break;
        bytes += n;
        len = (uint16_t)(len - (uint16_t)n);
    }
}

static void ucp_send_frame(void *user, uint8_t opcode, uint8_t seq,
                           const void *data, uint16_t len) {
    (void)user;
    /* Coalesce header + small payload + optional CRC into a single UART write
     * to avoid 2-3 separate FreeRTOS ringbuffer lock acquisitions per packet. */
    uint8_t coal[COPROC_HDR_SIZE + 256u + 1u];
    if (ucp_rx && ucp_rx->hdr.magic == COPROC_SYNC_SHORT && len <= 255u) {
        coal[0] = COPROC_SYNC_SHORT;
        coal[1] = opcode;
        coal[2] = (uint8_t)len;
        if (len && data) memcpy(coal + COPROC_SHORT_HDR_SIZE, data, len);
        ucp_send_raw(coal, (uint16_t)(COPROC_SHORT_HDR_SIZE + len));
        return;
    }
    uint8_t flags = (uint8_t)(ucp_reply_flags & COPROC_FLAG_NO_CRC);
    coal[0] = COPROC_SYNC_MAGIC;
    coal[1] = opcode;
    coal[2] = seq;
    coal[3] = flags;
    coal[4] = (uint8_t)(len & 0xFFu);
    coal[5] = (uint8_t)(len >> 8);
    if (len <= 256u) {
        if (len && data) memcpy(coal + COPROC_HDR_SIZE, data, len);
        uint16_t tot = (uint16_t)(COPROC_HDR_SIZE + len);
        if (!(flags & COPROC_FLAG_NO_CRC)) {
            coal[tot] = coproc_crc8(coal, tot);
            tot++;
        }
        ucp_send_raw(coal, tot);
        return;
    }
    if (flags & COPROC_FLAG_NO_CRC) {
        ucp_send_raw(coal, COPROC_HDR_SIZE);
        if (len && data) ucp_send_raw((const uint8_t *)data, len);
        return;
    }
    uint8_t crc = coproc_crc8(coal, COPROC_HDR_SIZE);
    if (len && data) {
        const uint8_t *p = (const uint8_t *)data;
        for (uint16_t i = 0; i < len; i++) crc = coproc_crc8_update(crc, p[i]);
    }
    ucp_send_raw(coal, COPROC_HDR_SIZE);
    if (len && data) ucp_send_raw((const uint8_t *)data, len);
    ucp_send_raw(&crc, 1);
}

static esp_err_t un_uart_switch_baud(uint32_t target);
static int ucp_set_baud(void *user, uint32_t baud) {
    (void)user;
    if (baud == 0) {
        if (ucp_saved_baud) {
            (void)un_uart_switch_baud(ucp_saved_baud);
            ucp_saved_baud = 0;
        }
        return 0;
    }
    if (!ucp_saved_baud) {
        uint32_t cur = 0;
        if (uart_get_baudrate(esp_at_uart_port, &cur) == ESP_OK) ucp_saved_baud = cur;
    }
    return un_uart_switch_baud(baud) == ESP_OK ? 0 : -1;
}

#ifdef UN_COPROC_FLASH_CACHE_ESP8266
/* Reusable upper-flash asset cache on 4 MiB+ ESP8266 modules.
 * Strictly isolated to [0x200000, eff_chip_size - 0x10000):
 *  - Below 0x200000: bootloader, partition table, NVS, ota_0, ota_1, at_customize.
 *  - Top 64 KiB:     SDK RF-cal / phy_init / sys_param safety margin.
 *  - 4 MiB chip =>   1,984 KiB (496 x 4 KiB sectors; top 2 hold ping-pong UZFC dir). */
#define UCP_FLASH_BASE_ADDR   0x200000u
#define UCP_FLASH_TOP_MARGIN  0x10000u
#define UCP_FLASH_SECTOR_SZ   4096u

extern uint32_t spi_flash_get_id(void);

static uint32_t ucp_flash_region_bytes(void) {
    size_t cfg_sz = spi_flash_get_chip_size();
    uint32_t id = spi_flash_get_id();
    uint8_t cap = (uint8_t)((id >> 16) & 0xFFu);
    uint32_t phys_sz = (cap >= 0x14u && cap <= 0x18u) ? (1u << cap) : (uint32_t)cfg_sz;
    uint32_t eff_sz = ((uint32_t)cfg_sz < phys_sz) ? (uint32_t)cfg_sz : phys_sz;
    if (eff_sz < UCP_FLASH_BASE_ADDR + UCP_FLASH_TOP_MARGIN + UCP_FLASH_SECTOR_SZ * 3u)
        return 0u;
    return (eff_sz - UCP_FLASH_BASE_ADDR - UCP_FLASH_TOP_MARGIN) & ~(UCP_FLASH_SECTOR_SZ - 1u);
}

static int ucp_flash_info(void *user, coproc_rsp_flash_info_t *out) {
    (void)user;
    uint32_t sz = ucp_flash_region_bytes();
    out->total_bytes = sz;
    out->page_size = UCP_FLASH_SECTOR_SZ;
    out->writable = (sz >= UCP_FLASH_SECTOR_SZ * 3u) ? 1u : 0u;
    out->reserved[0] = out->reserved[1] = out->reserved[2] = 0u;
    return 0;
}

static void ucp_fcache_invalidate(void) {
    if (!ucp_fcache) return;
    for (uint8_t i = 0; i < UCP_FCACHE_LINES; i++) ucp_fcache->tag[i] = 0xFFFFFFFFu;
}

static int ucp_flash_read(void *user, uint32_t off, uint8_t *dst, uint16_t len) {
    (void)user;
    uint32_t sz = ucp_flash_region_bytes();
    if (sz == 0u || off > sz || len > sz - off) return -1;
    if (len == 0u) return 0;
    uint32_t abs_off = UCP_FLASH_BASE_ADDR + off;

    /* Lazily allocate 1 KiB (4 x 256 B) RAM block cache so repeated/sequential
     * tile/ROM reads hit pure DRAM with 0 us interrupt lockout, and misses do
     * one bounded 256 B aligned spi_flash_read() (~35 us @ 40 MHz QIO). */
    if (!ucp_fcache) {
        ucp_fcache = (ucp_fcache_t *)malloc(sizeof(*ucp_fcache));
        if (ucp_fcache) {
            ucp_fcache->next_rr = 0u;
            ucp_fcache_invalidate();
        }
    }
    if (ucp_fcache) {
        while (len > 0u) {
            uint32_t blk = abs_off >> 8;
            uint32_t boff = abs_off & (UCP_FCACHE_BSIZE - 1u);
            uint32_t take = UCP_FCACHE_BSIZE - boff;
            if (take > len) take = len;
            int hit = -1;
            for (uint8_t i = 0; i < UCP_FCACHE_LINES; i++) {
                if (ucp_fcache->tag[i] == blk) { hit = (int)i; break; }
            }
            if (hit < 0) {
                uint8_t slot = ucp_fcache->next_rr;
                ucp_fcache->next_rr = (uint8_t)((slot + 1u) & (UCP_FCACHE_LINES - 1u));
                if (spi_flash_read(blk << 8, ucp_fcache->data[slot], UCP_FCACHE_BSIZE) != ESP_OK) {
                    ucp_fcache->tag[slot] = 0xFFFFFFFFu;
                    return -1;
                }
                ucp_fcache->tag[slot] = blk;
                hit = (int)slot;
                ucp_flash_misses++;
            } else {
                ucp_flash_hits++;
            }
            memcpy(dst, ucp_fcache->data[hit] + boff, take);
            dst += take;
            abs_off += take;
            len = (uint16_t)(len - take);
        }
        return 0;
    }

    /* Fallback without cache: 256 B aligned chunks (4x fewer lockouts than 64 B) */
    uint32_t buf[64];
    uint8_t *b8 = (uint8_t *)buf;
    while (len > 0u) {
        uint32_t aoff = abs_off & ~3u;
        uint32_t lead = abs_off & 3u;
        uint32_t take = sizeof(buf) - lead;
        if (take > len) take = len;
        uint32_t rlen = (lead + take + 3u) & ~3u;
        if (spi_flash_read(aoff, buf, rlen) != ESP_OK) return -1;
        memcpy(dst, b8 + lead, take);
        dst += take;
        abs_off += take;
        len = (uint16_t)(len - take);
        ucp_flash_misses++;
    }
    return 0;
}

static int ucp_flash_sector_is_erased(uint32_t sec_addr) {
    uint32_t buf[16];
    for (uint32_t off = 0; off < UCP_FLASH_SECTOR_SZ; off += sizeof(buf)) {
        if (spi_flash_read(sec_addr + off, buf, sizeof(buf)) != ESP_OK) return 0;
        for (uint8_t i = 0; i < 16u; i++) {
            if (buf[i] != 0xFFFFFFFFu) return 0;
        }
    }
    return 1;
}

static int ucp_flash_write(void *user, uint32_t off, const uint8_t *src, uint16_t len) {
    (void)user;
    uint32_t sz = ucp_flash_region_bytes();
    if (sz == 0u || off > sz || len > sz - off) return -1;
    if (len == 0u) return 0;
    uint32_t abs_off = UCP_FLASH_BASE_ADDR + off;
    uint32_t abs_end = abs_off + len;
    /* Erase any 4 KiB sector whose boundary starts inside [abs_off, abs_end) */
    uint32_t first_sec = (abs_off + UCP_FLASH_SECTOR_SZ - 1u) & ~(UCP_FLASH_SECTOR_SZ - 1u);
    for (uint32_t sa = first_sec; sa < abs_end; sa += UCP_FLASH_SECTOR_SZ) {
        if (!ucp_flash_sector_is_erased(sa)) {
            if (spi_flash_erase_sector(sa / UCP_FLASH_SECTOR_SZ) != ESP_OK) return -1;
        }
    }
    /* Program in 4-byte aligned 64 B chunks (pad unaligned lead/tail with 0xFF) */
    uint32_t buf[16];
    uint8_t *b8 = (uint8_t *)buf;
    while (len > 0u) {
        uint32_t aoff = abs_off & ~3u;
        uint32_t lead = abs_off & 3u;
        uint32_t take = 64u - lead;
        if (take > len) take = len;
        uint32_t wlen = (lead + take + 3u) & ~3u;
        memset(b8, 0xFF, wlen);
        memcpy(b8 + lead, src, take);
        if (spi_flash_write(aoff, buf, wlen) != ESP_OK) return -1;
        src += take;
        abs_off += take;
        len = (uint16_t)(len - take);
    }
    ucp_fcache_invalidate();
    return 0;
}

/* Stream an HTTP/HTTPS URL directly into upper flash [flash_off, flash_off+max_bytes)
 * without crossing the ATmega644 UART. */
static int ucp_net_fetch(void *user, const void *cmd_fetch, const char *url,
                         uint32_t flash_off, uint32_t max_bytes, void *out_fetch) {
    (void)user;
    const coproc_cmd_net_fetch_t *cmd = (const coproc_cmd_net_fetch_t *)cmd_fetch;
    coproc_rsp_net_fetch_t *rsp = (coproc_rsp_net_fetch_t *)out_fetch;
    if (cmd->op == COPROC_NFETCH_OP_STATUS || cmd->op == COPROC_NFETCH_OP_ABORT) {
        rsp->state = COPROC_NFETCH_ST_IDLE;
        return 0;
    }
    if (ucp_stopped_wifi || !url || !url[0] || max_bytes == 0u) {
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 2u;
        return -1;
    }
    esp_http_client_config_t hcfg;
    memset(&hcfg, 0, sizeof(hcfg));
    hcfg.url = url;
    hcfg.timeout_ms = 6000;
    hcfg.buffer_size = 512;
    esp_http_client_handle_t cl = esp_http_client_init(&hcfg);
    if (!cl) {
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 2u;
        return -1;
    }
    if (esp_http_client_open(cl, 0) != ESP_OK) {
        esp_http_client_cleanup(cl);
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 2u;
        return -1;
    }
    int clen = esp_http_client_fetch_headers(cl);
    int st = esp_http_client_get_status_code(cl);
    rsp->http_status = (uint16_t)(st > 0 ? st : 0);
    if (st != 200) {
        esp_http_client_close(cl);
        esp_http_client_cleanup(cl);
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 3u;
        return -1;
    }
    if (clen > 0 && (uint32_t)clen > max_bytes) {
        esp_http_client_close(cl);
        esp_http_client_cleanup(cl);
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = 4u;
        rsp->bytes_total = (uint32_t)clen;
        return -1;
    }
    rsp->bytes_total = (clen > 0) ? (uint32_t)clen : cmd->expected_len;
    uint8_t buf[512];
    uint32_t done = 0u;
    int err = 0;
    for (;;) {
        int r = esp_http_client_read(cl, (char *)buf, (int)sizeof(buf));
        if (r < 0) { err = 2; break; }
        if (r == 0) break;
        if (done + (uint32_t)r > max_bytes) { err = 4; break; }
        if (ucp_flash_write(NULL, flash_off + done, buf, (uint16_t)r) != 0) {
            err = 6; break;
        }
        done += (uint32_t)r;
    }
    esp_http_client_close(cl);
    esp_http_client_cleanup(cl);
    rsp->bytes_done = done;
    if (err != 0 || done == 0u) {
        rsp->state = COPROC_NFETCH_ST_ERR;
        rsp->err_code = (uint8_t)(err ? err : 2);
        return -1;
    }
    if (rsp->bytes_total == 0u) rsp->bytes_total = done;
    rsp->state = COPROC_NFETCH_ST_DONE;
    return 0;
}
#endif /* UN_COPROC_FLASH_CACHE_ESP8266 */

#ifdef CONFIG_UN_MUX
static int un_mux_bridge_io(const coproc_cmd_umx_io_t *cmd,
                            const uint8_t *data, uint16_t data_len,
                            coproc_rsp_umx_io_t *out, uint8_t *out_data,
                            uint16_t out_cap, uint16_t *out_len);

static int ucp_umx_io(void *user, const coproc_cmd_umx_io_t *cmd,
                      const uint8_t *data, uint16_t data_len,
                      coproc_rsp_umx_io_t *out, uint8_t *out_data,
                      uint16_t out_cap, uint16_t *out_len) {
    (void)user;
    return un_mux_bridge_io(cmd, data, data_len, out, out_data, out_cap, out_len);
}
#endif

/* Direct Home-LAN TCP 9100/631 Printer Streaming (COPROC_CMD_LAN_PRINT = 0x5B) */
static int     ucp_lprt_fd    = -1;
static uint8_t ucp_lprt_flags = 0u;

static int ucp_lprt_send_all(int fd, const uint8_t *buf, uint16_t len) {
    uint16_t off = 0u;
    while (off < len) {
        int r = send(fd, buf + off, (size_t)(len - off), 0);
        if (r <= 0) return -1;
        off = (uint16_t)(off + (uint16_t)r);
    }
    return (int)off;
}

static int ucp_lan_print(void *user, const coproc_cmd_lan_print_t *cmd,
                         const uint8_t *data, uint16_t data_len,
                         coproc_rsp_lan_print_t *out) {
    (void)user;
    memset(out, 0, sizeof(*out));
    tcpip_adapter_ip_info_t ipi;
    if (tcpip_adapter_get_ip_info(TCPIP_ADAPTER_IF_STA, &ipi) == ESP_OK && ipi.ip.addr != 0u) {
        memcpy(out->my_ip, &ipi.ip.addr, 4u);
    } else {
        out->status = COPROC_LPRT_ST_NO_WIFI;
        return 0;
    }
    if (cmd->op == COPROC_LPRT_OP_PROBE && cmd->ip[0] == 0u) {
        out->status = COPROC_LPRT_ST_OK;
        return 0;
    }
    if (cmd->op == COPROC_LPRT_OP_BEGIN || cmd->op == COPROC_LPRT_OP_PROBE) {
        if (ucp_lprt_fd >= 0 && cmd->op == COPROC_LPRT_OP_BEGIN) {
            close(ucp_lprt_fd); ucp_lprt_fd = -1;
        }
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) { out->status = COPROC_LPRT_ST_CONN_ERR; out->err = (uint8_t)errno; return 0; }
        struct timeval tv = { 3, 0 };
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        struct sockaddr_in sa;
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons(cmd->port ? cmd->port : 9100u);
        memcpy(&sa.sin_addr.s_addr, cmd->ip, 4u);
        if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
            out->status = COPROC_LPRT_ST_CONN_ERR;
            out->err = (uint8_t)errno;
            close(fd);
            return 0;
        }
        if (cmd->op == COPROC_LPRT_OP_PROBE) {
            close(fd);
            out->status = COPROC_LPRT_ST_OK;
            return 0;
        }
        ucp_lprt_fd = fd;
        ucp_lprt_flags = cmd->flags;
        if (cmd->flags & COPROC_LPRT_FL_PCL) {
            static const uint8_t pcl_init[2] = { 0x1Bu, 'E' };
            (void)ucp_lprt_send_all(fd, pcl_init, 2u);
        } else if (cmd->flags & COPROC_LPRT_FL_PS) {
            static const char ps_hdr[] =
                "%!PS-Adobe-3.0\n/Courier findfont 10 scalefont setfont\n"
                "/y 740 def /nl { /y y 12 sub def 48 y moveto } def 48 y moveto\n";
            (void)ucp_lprt_send_all(fd, (const uint8_t *)ps_hdr, (uint16_t)(sizeof(ps_hdr) - 1u));
        }
        out->status = COPROC_LPRT_ST_OK;
        return 0;
    }
    if (cmd->op == COPROC_LPRT_OP_WRITE) {
        if (ucp_lprt_fd < 0) { out->status = COPROC_LPRT_ST_NOT_OPEN; return 0; }
        if (ucp_lprt_flags & COPROC_LPRT_FL_PS) {
            /* Wrap raw ASCII lines as PostScript (text) show nl commands */
            char ps_ln[120];
            uint16_t p = 0u;
            ps_ln[p++] = '(';
            for (uint16_t i = 0u; i < data_len; i++) {
                uint8_t c = data[i];
                if (c == '\r') continue;
                if (c == '\n' || p >= 96u) {
                    memcpy(ps_ln + p, ") show nl\n", 10u); p = (uint16_t)(p + 10u);
                    if (ucp_lprt_send_all(ucp_lprt_fd, (const uint8_t *)ps_ln, p) < 0) {
                        out->status = COPROC_LPRT_ST_SEND_ERR; out->err = (uint8_t)errno; return 0;
                    }
                    p = 0u; ps_ln[p++] = '(';
                    if (c == '\n') continue;
                }
                if (c == '(' || c == ')' || c == '\\') ps_ln[p++] = '\\';
                ps_ln[p++] = (c >= 32u && c <= 126u) ? (char)c : ' ';
            }
            if (p > 1u) {
                memcpy(ps_ln + p, ") show\n", 7u); p = (uint16_t)(p + 7u);
                if (ucp_lprt_send_all(ucp_lprt_fd, (const uint8_t *)ps_ln, p) < 0) {
                    out->status = COPROC_LPRT_ST_SEND_ERR; out->err = (uint8_t)errno; return 0;
                }
            }
            out->sent = data_len;
        } else {
            int s = ucp_lprt_send_all(ucp_lprt_fd, data, data_len);
            if (s < 0) { out->status = COPROC_LPRT_ST_SEND_ERR; out->err = (uint8_t)errno; return 0; }
            out->sent = (uint16_t)s;
        }
        out->status = COPROC_LPRT_ST_OK;
        return 0;
    }
    if (cmd->op == COPROC_LPRT_OP_END) {
        if (ucp_lprt_fd >= 0) {
            if (ucp_lprt_flags & COPROC_LPRT_FL_PS) {
                static const char ps_end[] = "showpage\n%%EOF\n";
                (void)ucp_lprt_send_all(ucp_lprt_fd, (const uint8_t *)ps_end, (uint16_t)(sizeof(ps_end) - 1u));
            } else if (ucp_lprt_flags & COPROC_LPRT_FL_PCL) {
                static const uint8_t pcl_end[3] = { '\f', 0x1Bu, 'E' };
                (void)ucp_lprt_send_all(ucp_lprt_fd, pcl_end, 3u);
            } else if (ucp_lprt_flags & COPROC_LPRT_FL_FF) {
                static const uint8_t ff[3] = { '\r', '\n', '\f' };
                (void)ucp_lprt_send_all(ucp_lprt_fd, ff, 3u);
            }
            close(ucp_lprt_fd);
            ucp_lprt_fd = -1;
        }
        out->status = COPROC_LPRT_ST_OK;
        return 0;
    }
    out->status = COPROC_LPRT_ST_NOT_OPEN;
    return 0;
}

static bool ucp_ensure_ctx(uint32_t arena_bytes, uint8_t mode, uint8_t mem_mode) {
    if (ucp_ctx && ucp_rx) return true;
#ifdef CONFIG_IDF_TARGET_ESP8266
    /* mem_mode == 2: offline max-DRAM mode — stop Wi-Fi radio to halt libpp/libphy
     * interrupt lockouts and free STA/AP/supplicant dynamic buffers for larger arena. */
    if (mem_mode == 2u && !ucp_stopped_wifi && !un_session.active) {
        if (esp_wifi_stop() == ESP_OK) ucp_stopped_wifi = true;
    }
#endif
    coproc_ctx_t *ctx = (coproc_ctx_t *)calloc(1, sizeof(*ctx));
    coproc_rx_t  *rx  = (coproc_rx_t *)calloc(1, sizeof(*rx));
    uint8_t *arena = NULL;
    uint8_t owns_arena = 1;
#ifndef CONFIG_UN_LAZY_CLIENT
    if (mem_mode == 1u && !un_session.active) {
        memset(&un_client, 0, sizeof(un_client));
        arena = (uint8_t *)&un_client;
        arena_bytes = (uint32_t)sizeof(un_client);
        owns_arena = 0;
        ucp_borrowed_client = true;
    } else
#endif
    {
        uint32_t max_arena = ucp_stopped_wifi ? 49152u : 32768u;
        if (arena_bytes < 1024u) arena_bytes = 1024u;
        if (arena_bytes > max_arena) arena_bytes = max_arena;
        arena = (uint8_t *)malloc(arena_bytes);
        if (!arena && ucp_stopped_wifi) {
            static const uint32_t ladder[] = { 32768u, 24576u, 16384u, 8192u };
            for (size_t i = 0; i < sizeof(ladder) / sizeof(ladder[0]); i++) {
                if (ladder[i] < arena_bytes) {
                    arena = (uint8_t *)malloc(ladder[i]);
                    if (arena) { arena_bytes = ladder[i]; break; }
                }
            }
        }
    }
    if (!ctx || !rx || !arena) {
        if (ucp_borrowed_client) {
#ifndef CONFIG_UN_LAZY_CLIENT
            uc_reset(&un_client);
#endif
            ucp_borrowed_client = false;
        } else {
            free(arena);
        }
        free(ctx); free(rx);
#ifdef CONFIG_IDF_TARGET_ESP8266
        if (ucp_stopped_wifi) {
            (void)esp_wifi_start();
            (void)esp_wifi_connect();
            ucp_stopped_wifi = false;
        }
#endif
        return false;
    }
#ifdef CONFIG_IDF_TARGET_ESP8266
    /* Refcounted 80 -> 160 MHz CPU turbo (UART0 uses fixed 80 MHz APB clock). */
    if (!ucp_turbo_active) {
        esp_set_cpu_freq(ESP_CPU_FREQ_160M);
        ucp_turbo_active = true;
    }
#endif
    coproc_platform_t plat;
    memset(&plat, 0, sizeof(plat));
    plat.trng_fn = ucp_trng;
    plat.set_baud_fn = ucp_set_baud;
    plat.us_fn = ucp_us;
    plat.perf_fn = ucp_perf;
#ifdef UN_COPROC_FLASH_CACHE_ESP8266
    if (ucp_flash_region_bytes() >= UCP_FLASH_SECTOR_SZ * 3u) {
        plat.flash_info_fn = ucp_flash_info;
        plat.flash_read_fn = ucp_flash_read;
        plat.flash_write_fn = ucp_flash_write;
        plat.net_fetch_fn = ucp_net_fetch;
    }
#endif
#ifdef CONFIG_UN_MUX
    plat.umx_io_fn = ucp_umx_io;
#endif
    plat.clock_io_fn = ucp_clock_io;
    plat.lan_print_fn = ucp_lan_print;
    plat.fw_info_fn = ucp_fw_info;
    plat.diag_page_fn = ucp_diag_page;
    plat.sys_ctl_fn = ucp_sys_ctl;
#ifdef CONFIG_IDF_TARGET_ESP8266
    plat.cpu_mhz = (uint16_t)(esp_clk_cpu_freq() / 1000000);
#elif defined(CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ)
    plat.cpu_mhz = (uint16_t)CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ;
#elif defined(CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ)
    plat.cpu_mhz = (uint16_t)CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
#endif
    coproc_ctx_init(ctx, &plat, arena, arena_bytes);
    ctx->owns_arena = owns_arena;
    ctx->xport_mode = mode;
    coproc_rx_reset(rx);
    ucp_ctx = ctx;
    ucp_rx = rx;
    return true;
}

static void ucp_send_raw_cb(void *user, const uint8_t *bytes, uint16_t len) {
    (void)user;
    ucp_send_raw(bytes, len);
}

static void ucp_pa7_release(void) {
    if (ucp_pa7_driving_low) {
        gpio_set_direction(UN_ENTRY_GPIO, GPIO_MODE_INPUT);
        ucp_pa7_driving_low = false;
    }
}

static void ucp_pa7_poll_locked(void) {
    if (!ucp_ctx || ucp_ctx->pa7_mode == COPROC_PA7_FLOW) {
        ucp_pa7_release();
        return;
    }
    if (ucp_ctx->pa7_mode == COPROC_PA7_IRQ_OUT) {
        if (ucp_ctx->pa7_irq_low && !ucp_pa7_driving_low) {
            gpio_set_level(UN_ENTRY_GPIO, 0);
            gpio_set_direction(UN_ENTRY_GPIO, GPIO_MODE_OUTPUT_OD);
            ucp_pa7_driving_low = true;
        } else if (!ucp_ctx->pa7_irq_low) {
            ucp_pa7_release();
        }
        return;
    }
    ucp_pa7_release();
    int cur = gpio_get_level(UN_ENTRY_GPIO);
    if (cur != ucp_pa7_prev) {
        int rising = (cur != 0);
        ucp_pa7_prev = cur;
        (void)coproc_pa7_edge(ucp_ctx, rising, ucp_send_raw_cb);
    }
}

static void ucp_exit_locked(void) {
    ucp_pa7_release();
    if (ucp_ctx) {
        coproc_ctx_free(ucp_ctx);
        free(ucp_ctx);
        ucp_ctx = NULL;
        if (ucp_lprt_fd >= 0) { close(ucp_lprt_fd); ucp_lprt_fd = -1; }
    }
    if (ucp_borrowed_client) {
#ifndef CONFIG_UN_LAZY_CLIENT
        uc_reset(&un_client);
#endif
        ucp_borrowed_client = false;
    }
    if (ucp_rx) {
        free(ucp_rx);
        ucp_rx = NULL;
    }
    if (ucp_fcache) {
        free(ucp_fcache);
        ucp_fcache = NULL;
    }
    ucp_active = false;
    ucp_pa7_prev = 1;
    if (ucp_saved_baud) {
        (void)un_uart_switch_baud(ucp_saved_baud);
        ucp_saved_baud = 0;
    }
#ifdef CONFIG_IDF_TARGET_ESP8266
    if (ucp_turbo_active) {
        esp_set_cpu_freq(ESP_CPU_FREQ_80M);
        ucp_turbo_active = false;
    }
    if (ucp_stopped_wifi) {
        (void)esp_wifi_start();
        (void)esp_wifi_connect();
        ucp_stopped_wifi = false;
    }
#endif
}

/* Idle-boundary 0x7E/0xA5 mux hook called from un_receive_byte in PA7 mode. */
static bool ucp_mux_byte(uint8_t byte) {
    if (ucp_rx && ucp_rx->pos > 0) {
        if (coproc_rx_feed(ucp_rx, byte)) {
            ucp_reply_flags = ucp_rx->hdr.flags;
            coproc_handle_packet(ucp_ctx, &ucp_rx->hdr,
                                 ucp_rx->buf + COPROC_HDR_SIZE, ucp_send_frame);
            if (ucp_ctx && ucp_ctx->exit_requested) ucp_exit_locked();
        }
        return true;
    }
    if ((byte == COPROC_SYNC_MAGIC || byte == COPROC_SYNC_SHORT) &&
        un_session.rx.count == 0 && !(un_session.rx.flags & 2u)) {
        if (un_session_no_link) {
            if (!ucp_ensure_ctx(1024u, COPROC_XPORT_UART, 0u)) return false;
        } else if (!ucp_ensure_ctx(UN_COPROC_ONLINE_ARENA_BYTES, COPROC_XPORT_UART, 0u) &&
            !(UN_COPROC_ONLINE_ARENA_BYTES > 8192u &&
              ucp_ensure_ctx(8192u, COPROC_XPORT_UART, 0u)) &&
            !ucp_ensure_ctx(1024u, COPROC_XPORT_UART, 0u)) return false;
        (void)coproc_rx_feed(ucp_rx, byte);
        return true;
    }
    return false;
}

static bool ucp_tick(void) {
    if (!ucp_active || !un_rx_lock || !un_tx_lock) return false;
    xSemaphoreTake(un_rx_lock, portMAX_DELAY);
    xSemaphoreTake(un_tx_lock, portMAX_DELAY);
    if (!ucp_active || !ucp_ctx || !ucp_rx) {
        xSemaphoreGive(un_tx_lock);
        xSemaphoreGive(un_rx_lock);
        return false;
    }
    uint8_t chunk[256];
    uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (ucp_rx->pos > 0 && (uint32_t)(now_ms - ucp_last_rx_ms) > 60u) {
        coproc_rx_reset(ucp_rx);
    }
    if (ucp_ctx && ucp_rx && ucp_ctx->pa7_mode != COPROC_PA7_FLOW) ucp_pa7_poll_locked();
    ucp_sample_uart_hw();
    for (unsigned burst = 0; ucp_active && burst < 4u; burst++) {
        int32_t avail = at_port_get_data_length();
        if (avail <= 0) break;
        int32_t take = avail > (int32_t)sizeof(chunk) ? (int32_t)sizeof(chunk) : avail;
        int32_t got = at_port_read_data(chunk, take);
        if (got <= 0) break;
        ucp_last_rx_ms = now_ms;
        for (int32_t i = 0; i < got && ucp_active; i++) {
            if (coproc_rx_feed(ucp_rx, chunk[i])) {
                ucp_reply_flags = ucp_rx->hdr.flags;
                coproc_handle_packet(ucp_ctx, &ucp_rx->hdr,
                                     ucp_rx->buf + COPROC_HDR_SIZE, ucp_send_frame);
                if (ucp_ctx->exit_requested) {
                    ucp_exit_locked();
                    break;
                }
            }
        }
    }
    bool still_active = ucp_active;
    xSemaphoreGive(un_tx_lock);
    xSemaphoreGive(un_rx_lock);
    if (!still_active) {
        ucp_run_post_exit_action();
        int32_t pending = at_port_get_data_length();
        if (pending > 0) esp_at_port_recv_data_notify(pending, portMAX_DELAY);
    }
    return still_active;
}

/* Binary Coprocessor entry sniffer (replaces legacy AT+COPROC).
 * Detects a CRC-8-verified COPROC_CMD_PING (0xA5 0x01) frame (len 0 or 8) in
 * idle UART mode, allocates the arena, replies COPROC_RSP_PONG at the current
 * baud, and then switches baud if requested. Non-matching bytes pass cleanly to AT. */
static uint8_t  ucp_probe_buf[16];
static uint8_t  ucp_probe_pos;
static uint32_t ucp_probe_last_ms;
static uint8_t  ucp_pass_buf[20];
static uint8_t  ucp_pass_pos;
static uint8_t  ucp_pass_len;

static bool ucp_probe_eligible(void) {
    return un_ready && !un_session.active && !ucp_active
#ifdef CONFIG_UN_RELAY
           && !un_capture
#endif
#ifdef CONFIG_UN_BOOT_STREAM
           && !un_boot_owned()
#endif
#ifdef CONFIG_UN_BOOT6_HOST
           && !un_boot6_owned()
#endif
           ;
}

static void ucp_pass_push(uint8_t b) {
    if (ucp_pass_pos >= ucp_pass_len) ucp_pass_pos = ucp_pass_len = 0u;
    if (ucp_pass_len < sizeof(ucp_pass_buf)) ucp_pass_buf[ucp_pass_len++] = b;
}

static void ucp_probe_flush_pass(void) {
    for (uint8_t i = 0u; i < ucp_probe_pos; ++i) ucp_pass_push(ucp_probe_buf[i]);
    ucp_probe_pos = 0u;
}

static int32_t ucp_at_available(void) {
    if (ucp_active) return 0;
    return (int32_t)(ucp_pass_len - ucp_pass_pos);
}

static int32_t ucp_at_read(uint8_t *buf, int32_t n) {
    if (ucp_active || n <= 0) return 0;
    int32_t avail = (int32_t)(ucp_pass_len - ucp_pass_pos);
    if (avail <= 0) return 0;
    int32_t take = n < avail ? n : avail;
    if (buf) memcpy(buf, ucp_pass_buf + ucp_pass_pos, (size_t)take);
    ucp_pass_pos = (uint8_t)(ucp_pass_pos + (uint8_t)take);
    if (ucp_pass_pos >= ucp_pass_len) ucp_pass_pos = ucp_pass_len = 0u;
    return take;
}

static void ucp_send_open_oom(uint8_t seq, bool short_ack) {
    if (short_ack) {
        uint8_t sh[4] = { COPROC_SYNC_SHORT, COPROC_RSP_ERROR, 1u, COPROC_ERR_ARENA_OOM };
        ucp_send_raw(sh, sizeof(sh));
        return;
    }
    coproc_rsp_error_t err = { COPROC_ERR_ARENA_OOM, COPROC_CMD_PING, 0u };
    ucp_reply_flags = 0u;
    ucp_send_frame(NULL, COPROC_RSP_ERROR, seq, &err, (uint16_t)sizeof(err));
}

static void ucp_try_binary_open_locked(const uint8_t *frame) {
    coproc_hdr_t hdr;
    memcpy(&hdr, frame, COPROC_HDR_SIZE);
    uint32_t baud = 0u;
    uint8_t  oflags = 0u;
    uint16_t raw_arena = 0u;
    if (hdr.length == sizeof(coproc_cmd_ping_open_t)) {
        coproc_cmd_ping_open_t op;
        memcpy(&op, frame + COPROC_HDR_SIZE, sizeof(op));
        baud = op.baud;
        raw_arena = op.arena_bytes;
        oflags = op.flags;
    }
    bool offline_max = (oflags & COPROC_OPEN_FLAG_OFFLINE_MAX_DRAM) != 0u;
    bool borrow_net  = (oflags & COPROC_OPEN_FLAG_BORROW_NET) != 0u;
    bool auto_borrow = (oflags & COPROC_OPEN_FLAG_AUTO_BORROW) != 0u;
    bool short_ack   = (oflags & COPROC_OPEN_FLAG_SHORT_ACK) != 0u;
    uint8_t mem_req  = offline_max ? 2u : (borrow_net ? 1u : 0u);
    bool ok = false;

    if (oflags & COPROC_OPEN_FLAG_ARENA_RANGE) {
        uint32_t min_b = (uint32_t)(raw_arena & 0xFFu) * 1024u;
        uint32_t max_b = (uint32_t)((raw_arena >> 8) & 0xFFu) * 1024u;
        if (min_b < 1024u) min_b = 1024u;
        if (max_b < min_b) max_b = min_b;
        if (mem_req) {
            uint32_t cap = (mem_req == 2u) ? 49152u : 32768u;
            uint32_t try_b = (mem_req == 2u) ? (max_b > cap ? cap : max_b) : min_b;
            for (;;) {
                if (ucp_ensure_ctx(try_b, COPROC_XPORT_UART, mem_req)) { ok = true; break; }
                if (try_b <= min_b) break;
                try_b = (try_b > min_b + 2048u) ? (try_b - 2048u) : min_b;
            }
        } else {
            uint32_t try_b = max_b > 30720u ? 30720u : max_b;
            for (;;) {
                if (ucp_ensure_ctx(try_b, COPROC_XPORT_UART, 0u)) { ok = true; break; }
                if (try_b <= min_b) break;
                try_b = (try_b > min_b + 2048u) ? (try_b - 2048u) : min_b;
            }
            if (!ok && auto_borrow) {
                ok = ucp_ensure_ctx(min_b, COPROC_XPORT_UART, 1u);
            }
        }
    } else {
        uint32_t arena_req = UN_COPROC_ARENA_BYTES;
        if (raw_arena == 0xFFFFu) arena_req = 65536u;
        else if (raw_arena > 0u) arena_req = raw_arena;
        if (arena_req < 1024u) arena_req = 1024u;
        if (mem_req) {
            uint32_t cap = (mem_req == 2u) ? 49152u : 65536u;
            if (arena_req > cap) arena_req = cap;
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, mem_req);
        } else if (arena_req <= 32768u) {
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, 0u);
            if (!ok && auto_borrow) ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, 1u);
        } else if (auto_borrow) {
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, 1u);
        }
    }

    if (!ok) {
        ucp_send_open_oom(hdr.seq, short_ack);
        return;
    }
    ucp_active = true;
    ucp_reply_flags = hdr.flags;
    ucp_last_rx_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (short_ack) {
        uint8_t sh[3] = { COPROC_SYNC_SHORT, COPROC_RSP_PONG, 0u };
        ucp_send_raw(sh, sizeof(sh));
    } else {
        coproc_handle_packet(ucp_ctx, &hdr, frame + COPROC_HDR_SIZE, ucp_send_frame);
    }
    if (baud > 0u) {
        uint32_t cur = 0u;
        if (uart_get_baudrate(esp_at_uart_port, &cur) == ESP_OK) ucp_saved_baud = cur;
        (void)un_uart_switch_baud(baud);
    }
    if (un_task_handle) xTaskNotifyGive(un_task_handle);
}

/* Feed one idle UART byte into the binary PING open sniffer (under rx+tx locks).
 * Returns true if the byte was consumed by the sniffer (or opened coprocessor mode). */
static bool ucp_probe_byte(uint8_t b) {
    if (!ucp_probe_eligible()) {
        if (ucp_probe_pos) ucp_probe_flush_pass();
        return false;
    }
    uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (ucp_probe_pos == 0u) {
        if (b != COPROC_SYNC_MAGIC) return false;
        ucp_probe_buf[0] = b;
        ucp_probe_pos = 1u;
        ucp_probe_last_ms = now_ms;
        return true;
    }
    ucp_probe_last_ms = now_ms;
    bool ok = true;
    if (ucp_probe_pos == 1u && b != COPROC_CMD_PING) ok = false;
    else if (ucp_probe_pos == 3u && (b & COPROC_FLAG_NO_CRC) != 0u) ok = false;
    else if (ucp_probe_pos == 4u && b != 0u && b != sizeof(coproc_cmd_ping_open_t)) ok = false;
    else if (ucp_probe_pos == 5u && b != 0u) ok = false;

    if (!ok) {
        ucp_probe_flush_pass();
        if (b == COPROC_SYNC_MAGIC) {
            ucp_probe_buf[0] = b;
            ucp_probe_pos = 1u;
            return true;
        }
        ucp_pass_push(b);
        return true;
    }

    ucp_probe_buf[ucp_probe_pos++] = b;
    if (ucp_probe_pos >= 6u) {
        uint8_t need = (uint8_t)(7u + ucp_probe_buf[4]); /* 7 or 15 */
        if (ucp_probe_pos == need) {
            uint8_t want_crc = coproc_crc8(ucp_probe_buf, (size_t)(need - 1u));
            if (b == want_crc) {
                ucp_probe_pos = 0u;
                ucp_try_binary_open_locked(ucp_probe_buf);
            } else {
                ucp_probe_flush_pass();
            }
        }
    }
    return true;
}

static void ucp_probe_service(void) {
    if (ucp_probe_pos > 0u) {
        uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
        if (!ucp_probe_eligible() || (uint32_t)(now_ms - ucp_probe_last_ms) > 40u) {
            ucp_probe_flush_pass();
        }
    }
    if (!ucp_probe_eligible() || ucp_pass_len > ucp_pass_pos) return;
    while (at_port_get_data_length() > 0 && ucp_pass_len == ucp_pass_pos && ucp_probe_eligible()) {
        uint8_t b = 0u;
        if (at_port_read_data(&b, 1) != 1) break;
        if (!ucp_probe_byte(b)) ucp_pass_push(b);
    }
}
#endif
