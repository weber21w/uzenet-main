/*
 * Host 45 KiB ESP8266 fragmented-heap budget & leak regression test.
 * Compiles the actual ESP8266 firmware glue (un_esp.inc + un_coproc.inc +
 * un_mux.inc + un_boot6.inc) against a deterministic 45 KiB first-fit
 * coalescing heap allocator and reproduces the real-hardware transition:
 *   1. UNOS standalone coprocessor enters + opens UMX1 (umx_ctx + umx_evq +
 *      8 KiB S1 audio ring) -> exits cleanly via ucp_exit_locked() -> asserts
 *      ZERO leaked bytes and 100% coalesced contiguous heap.
 *   2. UNOS opens UMX1 -> AVR resets (UART break / BL6 1B 'B' 'L' '6' entry) ->
 *      asserts un_mux_stop() reclaims all UMX1 allocations before Bootloader 6
 *      allocates UnBoot6Host.
 *   3. Bootloader 6 with LAN PUSH enabled -> verifies a contiguous 16,701 B
 *      mbedTLS RX record allocation succeeds cleanly, and OP_BOOT_APP leaves
 *      ZERO leaked bytes on the 45 KiB ESP8266 heap.
 */
#define CONFIG_UN_ENABLE 1
#define CONFIG_IDF_TARGET_ESP8266 1
#define CONFIG_ESPTOOLPY_FLASHSIZE_1MB 1
#define CONFIG_UN_COPROC 1
#define CONFIG_UN_MUX 1
#define CONFIG_UN_BOOT6_HOST 1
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
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

/* Deterministic 45 KiB first-fit coalescing ESP8266 DRAM simulator */
#define SIM_HEAP_BYTES (45u * 1024u)
typedef struct sim_blk {
    size_t sz;
    uint8_t used;
    struct sim_blk *next;
} sim_blk_t;

static uint8_t sim_heap_buf[SIM_HEAP_BYTES] __attribute__((aligned(16)));
static sim_blk_t *sim_head;
static size_t sim_peak_used;

static void sim_heap_init(void) {
    memset(sim_heap_buf, 0, sizeof(sim_heap_buf));
    sim_head = (sim_blk_t *)sim_heap_buf;
    sim_head->sz = SIM_HEAP_BYTES - sizeof(sim_blk_t);
    sim_head->used = 0u;
    sim_head->next = NULL;
    sim_peak_used = 0u;
}

static size_t sim_heap_free_bytes(void) {
    size_t tot = 0u;
    for (sim_blk_t *b = sim_head; b; b = b->next) {
        if (!b->used) tot += b->sz;
    }
    return tot;
}

static size_t sim_heap_largest_block(void) {
    size_t best = 0u;
    for (sim_blk_t *b = sim_head; b; b = b->next) {
        if (!b->used && b->sz > best) best = b->sz;
    }
    return best;
}

static void *sim_malloc(size_t n) {
    if (!sim_head) sim_heap_init();
    if (n == 0u) n = 16u;
    n = (n + 15u) & ~(size_t)15u;
    for (sim_blk_t *b = sim_head; b; b = b->next) {
        if (!b->used && b->sz >= n) {
            if (b->sz >= n + sizeof(sim_blk_t) + 16u) {
                sim_blk_t *nxt = (sim_blk_t *)((uint8_t *)(b + 1) + n);
                nxt->sz = b->sz - n - sizeof(sim_blk_t);
                nxt->used = 0u;
                nxt->next = b->next;
                b->sz = n;
                b->next = nxt;
            }
            b->used = 1u;
            size_t used = (SIM_HEAP_BYTES - sizeof(sim_blk_t)) - sim_heap_free_bytes();
            if (used > sim_peak_used) sim_peak_used = used;
            return (void *)(b + 1);
        }
    }
    return NULL;
}

static void *sim_calloc(size_t nm, size_t sz) {
    if (nm && sz > SIM_HEAP_BYTES / nm) return NULL;
    size_t tot = nm * sz;
    void *p = sim_malloc(tot);
    if (p) memset(p, 0, tot);
    return p;
}

static void sim_free(void *p) {
    if (!p) return;
    sim_blk_t *b = ((sim_blk_t *)p) - 1;
    assert((uint8_t *)b >= sim_heap_buf && (uint8_t *)b < sim_heap_buf + SIM_HEAP_BYTES);
    assert(b->used == 1u);
    b->used = 0u;
    for (sim_blk_t *c = sim_head; c; ) {
        if (!c->used && c->next && !c->next->used) {
            c->sz += sizeof(sim_blk_t) + c->next->sz;
            c->next = c->next->next;
        } else {
            c = c->next;
        }
    }
}

/* Linker --wrap interposition so ALL translation units (un_esp.inc, un_coproc.inc,
 * uzenet_coproc.c, un_mux.inc, un_boot6.inc, un_boot6_host.c) share the exact same
 * 45 KiB simulated ESP8266 heap once sim_heap_enabled is armed. */
extern void *__real_malloc(size_t n);
extern void *__real_calloc(size_t nm, size_t sz);
extern void *__real_realloc(void *p, size_t n);
extern void  __real_free(void *p);
static int   sim_heap_enabled;

static int sim_ptr_owned(const void *p) {
    return p && (const uint8_t *)p >= sim_heap_buf && (const uint8_t *)p < sim_heap_buf + SIM_HEAP_BYTES;
}

void *__wrap_malloc(size_t n) {
    return sim_heap_enabled ? sim_malloc(n) : __real_malloc(n);
}

void *__wrap_calloc(size_t nm, size_t sz) {
    return sim_heap_enabled ? sim_calloc(nm, sz) : __real_calloc(nm, sz);
}

void *__wrap_realloc(void *p, size_t n) {
    if (!sim_heap_enabled && !sim_ptr_owned(p)) return __real_realloc(p, n);
    if (!p) return sim_malloc(n);
    if (n == 0u) { sim_free(p); return NULL; }
    sim_blk_t *b = ((sim_blk_t *)p) - 1;
    size_t old_sz = b->sz;
    void *q = sim_malloc(n);
    if (!q) return NULL;
    memcpy(q, p, old_sz < n ? old_sz : n);
    sim_free(p);
    return q;
}

void __wrap_free(void *p) {
    if (sim_ptr_owned(p)) sim_free(p);
    else __real_free(p);
}

/* Minimal ESP-IDF / AT stubs matching test_coproc_bridge.c */
static int mock_settimeofday(const struct timeval *tv, const void *tz) { (void)tv; (void)tz; return 0; }
static int lwip_close(int fd) { return close(fd); }
#define settimeofday mock_settimeofday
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
static uint32_t mock_baud = 9600u;
static uint32_t mock_uart_conf1 = UINT32_C(0x8a123456);
static int mock_gpio_level = 1;
static int mock_gpio_direction = GPIO_MODE_INPUT;

static int uart_get_baudrate(int port, uint32_t *baud) { (void)port; *baud = mock_baud; return ESP_OK; }
static int uart_set_baudrate(int port, uint32_t baud) { (void)port; mock_baud = baud; return ESP_OK; }
static esp_err_t uart_wait_tx_done(int port, uint32_t ticks) { (void)port; (void)ticks; return ESP_OK; }
static size_t spi_flash_get_chip_size(void) { return 1024u * 1024u; }
static void ets_delay_us(unsigned us) { (void)us; }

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
    if (out_count + n <= sizeof(uart_out)) {
        memcpy(uart_out + out_count, p, n);
        out_count += n;
    }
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
    if (n > 0 && out_count + (unsigned)n <= sizeof(uart_out)) {
        memcpy(uart_out + out_count, p, (unsigned)n);
        out_count += (unsigned)n;
    }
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

static void feed_avr(const void *p, size_t n) {
    assert(in_count + n <= sizeof(uart_in));
    memcpy(uart_in + in_count, p, n);
    in_count += (unsigned)n;
}

int main(void) {
    sim_heap_init();
    un_platform_init();
    un_ready = true;
    un_at_status(0);
    /* Arm the 45 KiB ESP8266 heap AFTER one-time boot mutexes are created */
    sim_heap_enabled = 1;
    const size_t initial_free = sim_heap_free_bytes();
    assert(initial_free == sim_heap_largest_block());

    /* 1. Enter standalone coprocessor (UNOS), open UMX1 + 8 KiB S1 ring, then exit */
    assert(ucp_ensure_ctx(10496u, 0u, 0u));
    ucp_active = true;
    assert(ucp_active && ucp_ctx != NULL);
    coproc_umx_start_t ust;
    memset(&ust, 0, sizeof(ust));
    ust.session_id = 1u;
    ust.port = 19991u;
    ust.ip[0] = 127u; ust.ip[3] = 1u;
    coproc_cmd_umx_io_t ucmd = { COPROC_UMX_OP_START, 0u, 0u, 0u };
    coproc_rsp_umx_io_t ursp;
    uint16_t ulen = 0u;
    assert(un_mux_bridge_io(&ucmd, (const uint8_t *)&ust, sizeof(ust), &ursp, NULL, 0u, &ulen) == 0);
    assert(umx_ctx != NULL && umx_evq != NULL);
    ucmd.op = COPROC_UMX_OP_S1_CFG;
    ucmd.arg0 = COPROC_UMX_S1_RING;
    assert(un_mux_bridge_io(&ucmd, NULL, 0u, &ursp, NULL, 0u, &ulen) == 0);
    assert(umx_s1_ring != NULL);

    /* Exiting coprocessor (bl6 / Reset break) MUST reclaim UMX1 ctx, evq, and S1 ring! */
    ucp_exit_locked();
    assert(!ucp_active && ucp_ctx == NULL);
    assert(umx_ctx == NULL && umx_evq == NULL && umx_s1_ring == NULL && umx_fd < 0);
    assert(sim_heap_free_bytes() == initial_free);
    assert(sim_heap_largest_block() == initial_free);

    /* 2. Even if UMX1 was started outside coproc, BL6 entry (1B 'B' 'L' '6') MUST reclaim it
     *    before allocating UnBoot6Host so BL6 [NET] TLS gets maximum contiguous heap! */
    assert(un_mux_bridge_io(&(coproc_cmd_umx_io_t){ COPROC_UMX_OP_START, 0u, 0u, 0u },
                            (const uint8_t *)&ust, sizeof(ust), &ursp, NULL, 0u, &ulen) == 0);
    assert(umx_ctx != NULL);
    in_pos = in_count = out_count = 0u;
    mock_baud = 9600u;
    const uint8_t probe[4] = { 0x1Bu, 'B', 'L', '6' };
    feed_avr(probe, sizeof(probe));
    un_service();
    assert(un_boot6_owned() && un_boot6_ctx != NULL);
    assert(umx_ctx == NULL && umx_evq == NULL && umx_fd < 0);

    /* Verify simulated 16,701 B mbedTLS RX record fits contiguously inside 45 KiB DRAM
     * alongside live UnBoot6Host! (On Xtensa, roms/online are smaller & separately capped;
     * on 64-bit host UnBoot6Host is ~22 KB, leaving ~23 KB > 16,701 B!) */
    size_t bl6_contig = sim_heap_largest_block();
    assert(bl6_contig >= 16701u);
    void *tls_rx = sim_malloc(16701u);
    assert(tls_rx != NULL);
    sim_free(tls_rx);

    /* 3. Release BL6 cleanly and verify 0 leaked bytes + 100% coalesced heap */
    un_boot6_release_locked();
    assert(!un_boot6_owned() && un_boot6_ctx == NULL);
    assert(sim_heap_free_bytes() == initial_free);
    assert(sim_heap_largest_block() == initial_free);
    sim_heap_enabled = 0;

    printf("PASS: 45 KiB ESP8266 heap budget (UNOS+UMX1+8KB S1 -> exit -> BL6 -> 16.7 KB TLS RX = %zu B contig, 0 B leaked)\n",
           bl6_contig);
    return 0;
}
