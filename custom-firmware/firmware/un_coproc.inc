/* Opt-in Uzenet coprocessor mode (AT+COPROC=<mode>[,<baud>[,<arena_bytes>]]).
 * Zero static arena/framebuffer/RX DRAM while inactive: all large buffers are
 * lazily allocated on entry (or on first 0xA5 frame during PA7 mode) and freed
 * on COPROC_CMD_EXIT.
 * Reuses existing UzeNet PA7 networking via idle-boundary 0x7E/0xA5 UART muxing
 * (no duplicate raw UDP stack). */
#ifdef CONFIG_UN_COPROC
#include "uzenet_coproc.h"
#include <stdlib.h>
#if defined(CONFIG_IDF_TARGET_ESP8266) && !defined(CONFIG_ESPTOOLPY_FLASHSIZE_1MB)
#include "esp_spi_flash.h"
#define UN_COPROC_FLASH_CACHE_ESP8266 1
#endif

#ifndef UN_COPROC_ARENA_BYTES
#define UN_COPROC_ARENA_BYTES 16384u
#endif
#ifndef UN_COPROC_ONLINE_ARENA_BYTES
#define UN_COPROC_ONLINE_ARENA_BYTES 12288u
#endif

static volatile bool ucp_active;   /* true only in standalone AT+COPROC mode */
static coproc_ctx_t *ucp_ctx;
static coproc_rx_t  *ucp_rx;
static uint32_t      ucp_saved_baud;
static uint32_t      ucp_last_rx_ms;
static uint8_t       ucp_reply_flags;
static int           ucp_pa7_prev = 1;
static bool          ucp_pa7_driving_low;
static bool          ucp_borrowed_client;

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
    if (ucp_rx && ucp_rx->hdr.magic == COPROC_SYNC_SHORT && len <= 255u) {
        uint8_t shdr[COPROC_SHORT_HDR_SIZE];
        shdr[0] = COPROC_SYNC_SHORT;
        shdr[1] = opcode;
        shdr[2] = (uint8_t)len;
        ucp_send_raw(shdr, sizeof(shdr));
        if (len && data) ucp_send_raw((const uint8_t *)data, len);
        return;
    }
    uint8_t flags = (uint8_t)(ucp_reply_flags & COPROC_FLAG_NO_CRC);
    uint8_t hdr[COPROC_HDR_SIZE];
    hdr[0] = COPROC_SYNC_MAGIC;
    hdr[1] = opcode;
    hdr[2] = seq;
    hdr[3] = flags;
    hdr[4] = (uint8_t)(len & 0xFFu);
    hdr[5] = (uint8_t)(len >> 8);
    if (flags & COPROC_FLAG_NO_CRC) {
        ucp_send_raw(hdr, sizeof(hdr));
        if (len && data) ucp_send_raw((const uint8_t *)data, len);
        return;
    }
    uint8_t crc = coproc_crc8(hdr, sizeof(hdr));
    if (len && data) {
        const uint8_t *p = (const uint8_t *)data;
        for (uint16_t i = 0; i < len; i++) crc = coproc_crc8_update(crc, p[i]);
    }
    ucp_send_raw(hdr, sizeof(hdr));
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

static int ucp_flash_read(void *user, uint32_t off, uint8_t *dst, uint16_t len) {
    (void)user;
    uint32_t sz = ucp_flash_region_bytes();
    if (sz == 0u || off > sz || len > sz - off) return -1;
    uint32_t abs_off = UCP_FLASH_BASE_ADDR + off;
    uint32_t buf[16]; /* 64 B, 4-byte aligned for ESP8266 spi_flash_read */
    uint8_t *b8 = (uint8_t *)buf;
    while (len > 0u) {
        uint32_t aoff = abs_off & ~3u;
        uint32_t lead = abs_off & 3u;
        uint32_t take = 64u - lead;
        if (take > len) take = len;
        uint32_t rlen = (lead + take + 3u) & ~3u;
        if (spi_flash_read(aoff, buf, rlen) != ESP_OK) return -1;
        memcpy(dst, b8 + lead, take);
        dst += take;
        abs_off += take;
        len = (uint16_t)(len - take);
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

static bool ucp_ensure_ctx(uint32_t arena_bytes, uint8_t mode, bool borrow_net) {
    if (ucp_ctx && ucp_rx) return true;
    coproc_ctx_t *ctx = (coproc_ctx_t *)calloc(1, sizeof(*ctx));
    coproc_rx_t  *rx  = (coproc_rx_t *)calloc(1, sizeof(*rx));
    uint8_t *arena = NULL;
    uint8_t owns_arena = 1;
#ifndef CONFIG_UN_LAZY_CLIENT
    if (borrow_net && !un_session.active) {
        memset(&un_client, 0, sizeof(un_client));
        arena = (uint8_t *)&un_client;
        arena_bytes = (uint32_t)sizeof(un_client);
        owns_arena = 0;
        ucp_borrowed_client = true;
    } else
#else
    (void)borrow_net;
#endif
    {
        if (arena_bytes < 1024u) arena_bytes = 1024u;
        if (arena_bytes > 32768u) arena_bytes = 32768u;
        arena = (uint8_t *)malloc(arena_bytes);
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
        return false;
    }
    coproc_platform_t plat;
    memset(&plat, 0, sizeof(plat));
    plat.trng_fn = ucp_trng;
    plat.set_baud_fn = ucp_set_baud;
#ifdef UN_COPROC_FLASH_CACHE_ESP8266
    if (ucp_flash_region_bytes() >= UCP_FLASH_SECTOR_SZ * 3u) {
        plat.flash_info_fn = ucp_flash_info;
        plat.flash_read_fn = ucp_flash_read;
        plat.flash_write_fn = ucp_flash_write;
    }
#endif
#ifdef CONFIG_UN_MUX
    plat.umx_io_fn = ucp_umx_io;
#endif
    plat.clock_io_fn = ucp_clock_io;
    plat.fw_info_fn = ucp_fw_info;
    plat.diag_page_fn = ucp_diag_page;
    plat.sys_ctl_fn = ucp_sys_ctl;
#ifdef CONFIG_ESP8266_DEFAULT_CPU_FREQ_MHZ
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
    ucp_active = false;
    ucp_pa7_prev = 1;
    if (ucp_saved_baud) {
        (void)un_uart_switch_baud(ucp_saved_baud);
        ucp_saved_baud = 0;
    }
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
            if (!ucp_ensure_ctx(1024u, COPROC_XPORT_UART, false)) return false;
        } else if (!ucp_ensure_ctx(UN_COPROC_ONLINE_ARENA_BYTES, COPROC_XPORT_UART, false) &&
            !(UN_COPROC_ONLINE_ARENA_BYTES > 8192u &&
              ucp_ensure_ctx(8192u, COPROC_XPORT_UART, false)) &&
            !ucp_ensure_ctx(1024u, COPROC_XPORT_UART, false)) return false;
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
    uint8_t byte;
    unsigned budget = 256;
    uint32_t now_ms = (uint32_t)xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (ucp_rx->pos > 0 && (uint32_t)(now_ms - ucp_last_rx_ms) > 60u) {
        coproc_rx_reset(ucp_rx);
    }
    if (ucp_ctx && ucp_rx && ucp_ctx->pa7_mode != COPROC_PA7_FLOW) ucp_pa7_poll_locked();
    while (ucp_active && budget-- && at_port_get_data_length() > 0) {
        if (at_port_read_data(&byte, 1) != 1) break;
        ucp_last_rx_ms = now_ms;
        if (coproc_rx_feed(ucp_rx, byte)) {
            ucp_reply_flags = ucp_rx->hdr.flags;
            coproc_handle_packet(ucp_ctx, &ucp_rx->hdr,
                                 ucp_rx->buf + COPROC_HDR_SIZE, ucp_send_frame);
            if (ucp_ctx->exit_requested) {
                ucp_exit_locked();
                break;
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
    bool borrow_net  = (oflags & COPROC_OPEN_FLAG_BORROW_NET) != 0u;
    bool auto_borrow = (oflags & COPROC_OPEN_FLAG_AUTO_BORROW) != 0u;
    bool short_ack   = (oflags & COPROC_OPEN_FLAG_SHORT_ACK) != 0u;
    bool ok = false;

    if (oflags & COPROC_OPEN_FLAG_ARENA_RANGE) {
        uint32_t min_b = (uint32_t)(raw_arena & 0xFFu) * 1024u;
        uint32_t max_b = (uint32_t)((raw_arena >> 8) & 0xFFu) * 1024u;
        if (min_b < 1024u) min_b = 1024u;
        if (max_b < min_b) max_b = min_b;
        if (borrow_net) {
            ok = ucp_ensure_ctx(min_b, COPROC_XPORT_UART, true);
        } else {
            uint32_t try_b = max_b > 30720u ? 30720u : max_b;
            for (;;) {
                if (ucp_ensure_ctx(try_b, COPROC_XPORT_UART, false)) { ok = true; break; }
                if (try_b <= min_b) break;
                try_b = (try_b > min_b + 2048u) ? (try_b - 2048u) : min_b;
            }
            if (!ok && auto_borrow) {
                ok = ucp_ensure_ctx(min_b, COPROC_XPORT_UART, true);
            }
        }
    } else {
        uint32_t arena_req = UN_COPROC_ARENA_BYTES;
        if (raw_arena == 0xFFFFu) arena_req = 65536u;
        else if (raw_arena > 0u) arena_req = raw_arena;
        if (arena_req < 1024u) arena_req = 1024u;
        if (borrow_net) {
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, true);
        } else if (arena_req <= 32768u) {
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, false);
            if (!ok && auto_borrow) ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, true);
        } else if (auto_borrow) {
            ok = ucp_ensure_ctx(arena_req, COPROC_XPORT_UART, true);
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
