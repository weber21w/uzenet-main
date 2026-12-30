/*
 * Host regression test for CONFIG_UN_COPROC + CONFIG_UN_BOOT6_HOST +
 * CONFIG_UN_BOOT_STREAM UART bridge ownership and passthrough:
 *   1. 9600-baud ucp_pass_buf notification (fixes permanent UART0 deadlock when
 *      ucp_at_available() > 0 while un_boot_up_count == 0).
 *   2. 9600-baud FIFO byte ordering across un_boot_up / un_boot6_pass / ucp_pass_buf
 *      and preventing ucp_probe_service() from racing un_boot6_service().
 *   3. Bypassing ucp_probe_service() during transparent TCP mode (!un_transparent),
 *      including raw 0xA5 and valid COPROC_CMD_PING frames in binary payload.
 *   4. Multi-byte non-9600 idle AT burst drain in ucp_probe_service() and
 *      ucp_pass_buf[64] headroom safety on trailing 15-byte failed 0xA5 probes.
 */
#define CONFIG_UN_ENABLE 1
#define CONFIG_IDF_TARGET_ESP8266 1
#define CONFIG_ESPTOOLPY_FLASHSIZE_1MB 1
#define CONFIG_UN_COPROC 1
#ifndef TEST_NO_BOOT6
#define CONFIG_UN_BOOT6_HOST 1
#endif
#define CONFIG_UN_LAZY_CLIENT 1
#define UN_NET_HOST_TEST 1
#define UN_DIAG_HOST_TEST 1
#define ESP_AT_STATUS_TRANSMIT 1

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

static int mock_settimeofday(const struct timeval *tv, const void *tz) { (void)tv; (void)tz; return 0; }
static int lwip_close(int fd) { (void)fd; return 0; }
#define settimeofday mock_settimeofday

#ifdef CONFIG_UN_RELAY
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <openssl/hmac.h>
#include "nvs_mock.h"
#include "un_snapshot.h"
#define lwip_socket socket
#define lwip_connect connect
#define lwip_send send
#define lwip_recv recv
#define lwip_getsockopt getsockopt
#define lwip_setsockopt setsockopt
#define lwip_fcntl fcntl
#define lwip_select select
#endif

#define ESP_OK 0
typedef int esp_err_t;
#define GPIO_NUM_0 0
#define GPIO_MODE_INPUT 1
#define GPIO_MODE_OUTPUT_OD 2
#define GPIO_PULLUP_ENABLE 1
#define GPIO_INTR_DISABLE 0
typedef struct { unsigned pin_bit_mask; int mode, pull_up_en, intr_type; } gpio_config_t;
static struct { int tx, rx, cts, rts; } s_at_uart_port_pin = { 1, 3, -1, -1 };

static uint8_t uart_out[4096], uart_in[1024];
static unsigned out_count, in_count, in_pos, notified;
static uint32_t mock_baud = 9600;
static unsigned mock_baud_changes;
static uint32_t mock_uart_conf1 = UINT32_C(0x8a123456);
static int mock_gpio_level = 1;
static int mock_gpio_direction = GPIO_MODE_INPUT;

static int uart_get_baudrate(int port, uint32_t *baud) { (void)port; *baud = mock_baud; return ESP_OK; }
static int uart_set_baudrate(int port, uint32_t baud) { (void)port; mock_baud = baud; mock_baud_changes++; return ESP_OK; }
static esp_err_t uart_wait_tx_done(int port, uint32_t ticks) { (void)port; (void)ticks; return ESP_OK; }
static size_t spi_flash_get_chip_size(void) { return 1024u * 1024u; }
static void ets_delay_us(unsigned us) { (void)us; }

#ifdef CONFIG_UN_RELAY
static int nvs_get_i16(nvs_handle h, const char *k, int16_t *v) { (void)h; (void)k; (void)v; return -1; }
static int nvs_set_i16(nvs_handle h, const char *k, int16_t v) { (void)h; (void)k; (void)v; return 0; }
static int nvs_get_u32(nvs_handle h, const char *k, uint32_t *v) { (void)h; (void)k; (void)v; return -1; }
static int nvs_set_u32(nvs_handle h, const char *k, uint32_t v) { (void)h; (void)k; (void)v; return 0; }
static uint32_t esp_random(void) { return 0x12345678u; }
typedef int wifi_ps_type_t;
#define WIFI_PS_NONE 0
static int esp_wifi_get_ps(wifi_ps_type_t *mode) { *mode = 2; return 0; }
static int esp_wifi_set_ps(wifi_ps_type_t mode) { (void)mode; return 0; }
void esp_sleep_lock(void) {}
void esp_sleep_unlock(void) {}
#endif

#define UART_CONF1(port) ((port) + 0x100)
#define UART_STATUS(port) (port)
#define UART_INT_RAW(port) ((port) + 0x200)
#define UART_INT_CLR(port) ((port) + 0x300)
#define UART_RX_TOUT_EN UINT32_C(0x80000000)
#define UART_RX_TOUT_THRHD 127U
#define UART_RX_TOUT_THRHD_S 24
#define UART_RXFIFO_CNT_S 0
#define UART_RXFIFO_CNT 255
#define UART_TXFIFO_CNT_S 16
#define UART_TXFIFO_CNT 255
#define UART_RXFIFO_OVF_INT_RAW (1u << 4)
#define UART_RXFIFO_OVF_INT_CLR (1u << 4)
#define READ_PERI_REG(addr) ((addr) == UART_CONF1(0) ? mock_uart_conf1 : 0u)
#define WRITE_PERI_REG(addr, val) do { if ((addr) == UART_CONF1(0)) mock_uart_conf1 = (val); } while (0)

static const int esp_at_uart_port = 0;
static int uart_tx_chars(int port, const char *p, unsigned n) {
    (void)port;
    assert(out_count + n <= sizeof(uart_out));
    memcpy(uart_out + out_count, p, n);
    out_count += n;
    return (int)n;
}
static int gpio_config(const gpio_config_t *cfg) { (void)cfg; return ESP_OK; }
static int gpio_set_level(int pin, int level) { (void)pin; (void)level; return ESP_OK; }
static int gpio_set_direction(int pin, int mode) { (void)pin; mock_gpio_direction = mode; return ESP_OK; }
static int gpio_get_level(int pin) { (void)pin; return mock_gpio_level && mock_gpio_direction == GPIO_MODE_INPUT; }
static bool esp_at_port_recv_data_notify(int32_t n, uint32_t timeout) { (void)timeout; notified += (unsigned)n; return true; }
static int32_t at_port_read_data(uint8_t *p, int32_t n) {
    unsigned avail = in_count - in_pos;
    if (n < 0 || (unsigned)n > avail) n = (int32_t)avail;
    if (p && n > 0) memcpy(p, uart_in + in_pos, (unsigned)n);
    in_pos += (unsigned)n;
    return n;
}
static int32_t at_port_get_data_length(void) { return (int32_t)(in_count - in_pos); }
static int32_t at_port_write_data(uint8_t *p, int32_t n) {
    assert(n >= 0 && out_count + (unsigned)n <= sizeof(uart_out));
    if (n > 0) memcpy(uart_out + out_count, p, (unsigned)n);
    out_count += (unsigned)n;
    return n;
}
static bool at_port_wait_write_complete(int32_t timeout) { (void)timeout; return true; }

#include "freertos/semphr.h"
#include "freertos/timers.h"

#define ESP_AT_RESULT_CODE_ERROR 1
#define ESP_AT_RESULT_CODE_OK 0
#define esp_at_port_write_data at_port_write_data
typedef struct {
    const char *name;
    void *test;
    uint8_t (*query)(uint8_t *);
    void *setup, *execute;
} esp_at_cmd_struct;
static bool esp_at_custom_cmd_array_regist(esp_at_cmd_struct *commands, int count) {
    (void)commands; (void)count; return true;
}

#include "diag_mock.h"
static uint32_t mock_rx_filter_mask;
bool un_rx_filter_set_mask(uint32_t mask) { mock_rx_filter_mask = mask; return true; }
uint32_t un_rx_filter_get_mask(void) { return mock_rx_filter_mask; }

#include "../firmware/un_esp.h"
#include "../firmware/un_esp.inc"

static void reset_uart(uint32_t baud) {
    in_pos = in_count = out_count = notified = 0;
    mock_baud = baud;
    un_at_status(0);
    ucp_probe_pos = 0;
    ucp_pass_pos = ucp_pass_len = 0;
#ifdef CONFIG_UN_BOOT6_HOST
    un_boot6_probe_match = 0;
    un_boot6_pass_pos = un_boot6_pass_len = 0;
#endif
#ifdef CONFIG_UN_BOOT_STREAM
    un_boot_up_head = un_boot_up_count = 0;
#endif
}

static void feed_in(const void *p, size_t n) {
    assert(in_count + n <= sizeof(uart_in));
    memcpy(uart_in + in_count, p, n);
    in_count += (unsigned)n;
}

static size_t drain_at(uint8_t *dst, size_t cap) {
    size_t total = 0;
    for (unsigned guard = 0; guard < 256u && total < cap; ++guard) {
        int32_t avail = un_at_available();
        if (avail <= 0) break;
        int32_t want = (int32_t)(cap - total);
        if (avail < want) want = avail;
        int32_t got = un_at_read(dst + total, want);
        assert(got > 0);
        total += (size_t)got;
    }
    return total;
}

int main(void) {
    mock_timer_start_result = pdPASS;
    un_platform_init();
    un_start();
    assert(un_ready);
    (void)un_uart_overflow;
    (void)un_at_wait;
    (void)un_at_write;
    (void)un_uart_notify;
    (void)un_uart_error;
    (void)un_worker;

    /* 1. 9600-baud false 0xA5 prefix -> ucp_pass_buf must notify AT (no deadlock!) */
    reset_uart(9600);
    {
        const uint8_t seq[] = { 0xA5, 'X' };
        feed_in(seq, sizeof(seq));
        un_service();
        assert(ucp_at_available() == 2);
        assert(notified >= 2u); /* Bug #1 regression: previously notified == 0 -> deadlock */
        uint8_t got[16];
        size_t n = drain_at(got, sizeof(got));
        assert(n == sizeof(seq) && memcmp(got, seq, sizeof(seq)) == 0);
    }

    /* 1b. Lone 0xA5 timeout (> 40 ms) at 9600 baud must flush to ucp_pass_buf AND notify AT */
    reset_uart(9600);
    {
        const uint8_t lone = 0xA5;
        feed_in(&lone, 1);
        un_service();
        assert(ucp_probe_pos == 1u);
        notified = 0;
        mock_ticks += 50;
        un_service();
        assert(ucp_probe_pos == 0u);
        assert(ucp_at_available() == 1);
        assert(notified >= 1u);
        uint8_t b = 0;
        assert(un_at_read(&b, 1) == 1 && b == 0xA5);
    }

    /* 2. 9600-baud FIFO byte order with mixed AT + 0xA5 + 0x1B (no reordering!) */
    reset_uart(9600);
    {
        const uint8_t mixed[] = { 'A', 'T', 0xA5, 'X', 0x1B, 'Y', '\r', '\n' };
        feed_in(mixed, sizeof(mixed));
        un_service();
        uint8_t got[32];
        size_t n = drain_at(got, sizeof(got));
        assert(n == sizeof(mixed) && memcmp(got, mixed, sizeof(mixed)) == 0);
    }

    /* 2b. 35-byte 9600-baud AT+SYSREG command (the exact silicon deadlock repro!) */
    reset_uart(9600);
    {
        const char cmd[] = "AT+SYSREG=1,0x3ffe8804,0x00000000\r\n";
        feed_in(cmd, sizeof(cmd) - 1u);
        un_service();
        assert(notified > 0u);
        uint8_t got[64];
        size_t n = drain_at(got, sizeof(got));
        assert(n == sizeof(cmd) - 1u && memcmp(got, cmd, sizeof(cmd) - 1u) == 0);
    }

    /* 3. Transparent TCP mode at high baud must bypass ucp_probe completely! */
    reset_uart(921600);
    un_at_status(ESP_AT_STATUS_TRANSMIT);
    {
        uint8_t payload[128];
        for (size_t i = 0; i < sizeof(payload); ++i) payload[i] = (uint8_t)(i ^ 0x55u);
        /* Embed a valid CRC-8 COPROC_CMD_PING frame right inside TCP payload! */
        uint8_t ping[7] = { COPROC_SYNC_MAGIC, COPROC_CMD_PING, 0x01, 0x00, 0x00, 0x00, 0x00 };
        ping[6] = coproc_crc8(ping, 6);
        memcpy(payload + 10, ping, sizeof(ping));
        payload[sizeof(payload) - 1] = COPROC_SYNC_MAGIC; /* trailing raw 0xA5 */

        feed_in(payload, sizeof(payload));
        un_service();
        assert(!ucp_active);
        assert(ucp_probe_pos == 0u);
        assert(ucp_at_available() == 0);
        assert(un_at_available() == (int32_t)sizeof(payload));
        uint8_t got[128];
        assert(un_at_read(got, (int32_t)sizeof(got)) == (int32_t)sizeof(payload));
        assert(memcmp(got, payload, sizeof(payload)) == 0);
    }

    /* 4. Non-9600 idle AT burst drains multi-byte commands in ONE service pass */
    reset_uart(921600);
    {
        const char cmd[] = "AT+SYSREG=1,0x3ffe8804,0x00000000\r\n";
        const size_t len = sizeof(cmd) - 1u;
        feed_in(cmd, len);
        un_service();
        assert(ucp_at_available() == (int32_t)len);
        assert(notified >= len);
        uint8_t got[64];
        assert(un_at_read(got, (int32_t)sizeof(got)) == (int32_t)len);
        assert(memcmp(got, cmd, len) == 0);
    }

    /* 4b. Headroom safety: 48 ordinary bytes + 15-byte bad-CRC 0xA5 probe + 5 tail bytes */
    reset_uart(921600);
    {
        uint8_t stress[68];
        memset(stress, 'A', 48);
        /* 15-byte COPROC_CMD_PING with len=8 and intentionally wrong CRC */
        uint8_t bad_probe[15] = {
            COPROC_SYNC_MAGIC, COPROC_CMD_PING, 0x02, 0x00,
            (uint8_t)sizeof(coproc_cmd_ping_open_t), 0x00,
            0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x00
        };
        bad_probe[14] = (uint8_t)(coproc_crc8(bad_probe, 14) ^ 0xFFu);
        memcpy(stress + 48, bad_probe, sizeof(bad_probe));
        memset(stress + 63, 'Z', 5);

        feed_in(stress, sizeof(stress));
        un_service();
        assert(!ucp_active);
        /* All 48 + 15 = 63 bytes fit inside ucp_pass_buf[64] with zero drop! */
        assert(ucp_at_available() == 63);
        uint8_t got[80];
        size_t n = drain_at(got, sizeof(got));
        assert(n == sizeof(stress) && memcmp(got, stress, sizeof(stress)) == 0);
    }

    /* 5. Valid binary COPROC_CMD_PING still opens coprocessor mode when idle */
    reset_uart(115200);
    {
        uint8_t ping[7] = { COPROC_SYNC_MAGIC, COPROC_CMD_PING, 0x07, 0x00, 0x00, 0x00, 0x00 };
        ping[6] = coproc_crc8(ping, 6);
        feed_in(ping, sizeof(ping));
        un_service();
        assert(ucp_active);
#ifdef CONFIG_UN_VOICE
        /* 5b. Exercise COPROC_CMD_VOICE_* end-to-end over ucp_voice_io (LOOPBACK + DTMF + TICK + CLOSE) */
        assert(ucp_ctx && ucp_ctx->plat.voice_io_fn != NULL);
        {
            uint8_t out_op = 0;
            uint8_t out_buf[200];
            uint16_t out_len = 0;
            coproc_cmd_voice_open_t vo;
            memset(&vo, 0, sizeof(vo));
            vo.mode = UN_VOICE_MODE_LOOPBACK;
            vo.uart_codec = UN_VOICE_CODEC_PCM8;
            vo.net_codec = UN_VOICE_CODEC_PCM8;
            vo.sample_div = 4u;
            vo.cfg_flags = UN_VOICE_CFG_FULL_DUPLEX;
            assert(ucp_ctx->plat.voice_io_fn(NULL, COPROC_CMD_VOICE_OPEN,
                                             (const uint8_t *)&vo, (uint16_t)sizeof(vo),
                                             &out_op, out_buf, (uint16_t)sizeof(out_buf), &out_len) == 0);
            assert(out_op == COPROC_RSP_VOICE_STATUS && out_len == sizeof(coproc_rsp_voice_status_t));
            coproc_rsp_voice_status_t st;
            memcpy(&st, out_buf, sizeof(st));
            assert(st.err_code == 0u && ucp_voice_ctx && ucp_voice_ctx->active);

            coproc_cmd_voice_dtmf_t dt = { '5', UN_VOICE_DTMF_LOCAL, 100u };
            assert(ucp_ctx->plat.voice_io_fn(NULL, COPROC_CMD_VOICE_DTMF,
                                             (const uint8_t *)&dt, (uint16_t)sizeof(dt),
                                             &out_op, out_buf, (uint16_t)sizeof(out_buf), &out_len) == 0);
            assert(out_op == COPROC_RSP_VOICE_STATUS);

            coproc_cmd_voice_tick_t vt = { 0u, 32u };
            assert(ucp_ctx->plat.voice_io_fn(NULL, COPROC_CMD_VOICE_TICK,
                                             (const uint8_t *)&vt, (uint16_t)sizeof(vt),
                                             &out_op, out_buf, (uint16_t)sizeof(out_buf), &out_len) == 0);
            assert(out_op == COPROC_RSP_VOICE_TICK && out_len == sizeof(coproc_rsp_voice_tick_t) + 32u);
            assert((out_buf[0] & UN_VOICE_ST_RX_ACTIVE) != 0u);

            assert(ucp_ctx->plat.voice_io_fn(NULL, COPROC_CMD_VOICE_CLOSE,
                                             NULL, 0u,
                                             &out_op, out_buf, (uint16_t)sizeof(out_buf), &out_len) == 0);
            assert(out_op == COPROC_RSP_VOICE_STATUS && ucp_voice_ctx == NULL);
        }
#endif
        /* 5c. Exercise COPROC_SYS_NET_BUF_CTL (query, profiles, clamps, auto vs manual, OTA guard) */
        assert(ucp_ctx && ucp_ctx->plat.sys_ctl_fn != NULL);
        {
            coproc_cmd_sys_ctl_t sc;
            uint8_t st = 0xFFu;
            uint8_t buf[64];
            uint16_t len = 0u;
            coproc_sys_net_buf_t nb;

            /* Query default */
            memset(&sc, 0, sizeof(sc));
            sc.op = COPROC_SYS_NET_BUF_CTL;
            sc.flags = 0xFFu;
            assert(ucp_ctx->plat.sys_ctl_fn(NULL, &sc, NULL, 0u, &st, buf, sizeof(buf), &len) == 0);
            assert(st == COPROC_SYS_ST_OK && len == sizeof(nb));
            memcpy(&nb, buf, sizeof(nb));
            assert(nb.profile == COPROC_NET_BUF_DEFAULT && nb.tcp_wnd == 4320u && nb.ota_timeout_ms == 20000u);

            /* Automatic TLS/LAN hints apply under DEFAULT */
            un_net_buf_set_auto(2880u);
            assert(un_lwip_tcp_wnd_override() == 2880u);
            un_net_buf_set_auto(7200u);
            assert(un_lwip_tcp_wnd_override() == 7200u);
            un_net_buf_set_auto(0u);
            assert(un_lwip_tcp_wnd_override() == 4320u);

            /* HEAP_SAVER (1) pins 2880 and ignores auto hints */
            sc.flags = COPROC_NET_BUF_HEAP_SAVER;
            assert(ucp_ctx->plat.sys_ctl_fn(NULL, &sc, NULL, 0u, &st, buf, sizeof(buf), &len) == 0);
            memcpy(&nb, buf, sizeof(nb));
            assert(st == COPROC_SYS_ST_OK && nb.profile == 1u && nb.tcp_wnd == 2880u);
            un_net_buf_set_auto(7200u);
            assert(un_lwip_tcp_wnd_override() == 2880u);

            /* FAST_DL (2) pins 7200, but OTA guard still forces 2880 while active */
            sc.flags = COPROC_NET_BUF_FAST_DL;
            assert(ucp_ctx->plat.sys_ctl_fn(NULL, &sc, NULL, 0u, &st, buf, sizeof(buf), &len) == 0);
            memcpy(&nb, buf, sizeof(nb));
            assert(st == COPROC_SYS_ST_OK && nb.profile == 2u && nb.tcp_wnd == 7200u);
            un_user_ota_net_guard(1);
            assert(un_lwip_tcp_wnd_override() == 2880u);
            un_user_ota_net_guard(0);
            assert(un_lwip_tcp_wnd_override() == 7200u);

            /* CUSTOM (3) with explicit window + OTA timeout and clamp bounds */
            uint8_t args[4] = { 0xA0u, 0x05u, 0xA8u, 0x61u }; /* 1440 B, 25000 ms */
            sc.flags = COPROC_NET_BUF_CUSTOM;
            assert(ucp_ctx->plat.sys_ctl_fn(NULL, &sc, args, 4u, &st, buf, sizeof(buf), &len) == 0);
            memcpy(&nb, buf, sizeof(nb));
            assert(st == COPROC_SYS_ST_OK && nb.profile == 3u && nb.tcp_wnd == 1440u && nb.ota_timeout_ms == 25000u);

            uint8_t clamp_args[4] = { 0x50u, 0xC3u, 0xE7u, 0x03u }; /* 50000 -> 8640, 999 -> 5000 */
            assert(ucp_ctx->plat.sys_ctl_fn(NULL, &sc, clamp_args, 4u, &st, buf, sizeof(buf), &len) == 0);
            memcpy(&nb, buf, sizeof(nb));
            assert(st == COPROC_SYS_ST_OK && nb.tcp_wnd == 8640u && nb.ota_timeout_ms == 5000u);

            /* Invalid profile returns BAD_ARG */
            sc.flags = 4u;
            assert(ucp_ctx->plat.sys_ctl_fn(NULL, &sc, NULL, 0u, &st, buf, sizeof(buf), &len) == -1);
            assert(st == COPROC_SYS_ST_BAD_ARG);

            /* Restore DEFAULT + 20000 ms */
            uint8_t rst_args[4] = { 0x00u, 0x00u, 0x20u, 0x4Eu }; /* 20000 ms */
            sc.flags = COPROC_NET_BUF_DEFAULT;
            assert(ucp_ctx->plat.sys_ctl_fn(NULL, &sc, rst_args, 4u, &st, buf, sizeof(buf), &len) == 0);
            un_net_buf_set_auto(0u);
            assert(un_lwip_tcp_wnd_override() == 4320u && un_user_ota_timeout_ms() == 20000u);
        }
        ucp_exit_locked();
        assert(!ucp_active);
    }

    puts("PASS: coproc/boot6 UART bridge (9600 notify, FIFO order, transparent bypass, 64B burst headroom, ping open, NET_BUF_CTL)");
    return 0;
}
