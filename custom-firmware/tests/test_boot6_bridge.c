/*
 * ESP firmware bridge test for CONFIG_UN_BOOT6_HOST (un_esp.inc + un_boot6.inc + un_boot6_host.c).
 * Compiles un_esp.inc with CONFIG_UN_BOOT6_HOST=1 under -Wall -Wextra -Werror and verifies:
 *   1. Non-BL6 AT bytes at 9600 baud (including partial ESC prefix) pass intact to AT.
 *   2. 1B 'B' 'L' '6' triggers lazy UnBoot6Host allocation, sends 1B 'U' 'N' 0x00,
 *      switches baud to 1,789,772, and fences AT read/available/write.
 *   3. Full TICK -> SD_INIT -> EEPROM_RW -> UI render -> END_FRAME -> BOOT_APP cycle
 *      runs through un_service(), frees UnBoot6Host, and restores 9600 baud.
 */
#define CONFIG_UN_BOOT6_HOST 1
#define UN_NET_HOST_TEST 1
#include <stdint.h>
static int uart_set_baudrate(int port, uint32_t baud);
#define main legacy_bridge_main
#include "test_bridge.c"
#undef main

static unsigned boot6_baud_changes;
static int uart_set_baudrate(int port, uint32_t baud)
{
    (void)port;
    mock_baud = baud;
    boot6_baud_changes++;
    return ESP_OK;
}

static void feed_avr(const uint8_t *p, size_t n)
{
    assert(in_count + n <= sizeof(uart_in));
    memcpy(uart_in + in_count, p, n);
    in_count += (unsigned)n;
}

static void drain_host_tx(void)
{
    mock_drain();
}

int main(void)
{
    /* Run all existing AT/PA7 bridge assertions with CONFIG_UN_BOOT6_HOST enabled */
    assert(legacy_bridge_main() == 0);
    /* legacy_bridge_main leaves a PA7 session active; exit it before testing 9600-baud boot */
    un_exit_locked();

    /* Reset mock UART to 9600 baud (stock boot rate) */
    in_pos = in_count = out_count = 0;
    mock_fifo_count = 0;
    mock_shift_valid = false;
    mock_baud = 9600;
    boot6_baud_changes = 0;

    /* 1. Ordinary AT traffic + false ESC prefix at 9600 baud must pass intact to AT */
    const uint8_t at_bytes[] = { 'A', 'T', 0x1B, 'X', '\r', '\n' };
    feed_avr(at_bytes, sizeof(at_bytes));
    un_service();
    assert(!un_boot6_owned());
    uint8_t got[16];
    size_t got_n = 0;
    while (un_at_available() > 0 && got_n < sizeof(got)) {
        int32_t r = un_at_read(got + got_n, (int32_t)(sizeof(got) - got_n));
        assert(r > 0);
        got_n += (size_t)r;
        un_service();
    }
    assert(got_n == sizeof(at_bytes));
    assert(memcmp(got, at_bytes, sizeof(at_bytes)) == 0);

    /* 2. Send 1B 'B' 'L' '6' probe -> enters BL6 thin-client mode */
    const uint8_t probe[4] = { 0x1B, 'B', 'L', '6' };
    feed_avr(probe, sizeof(probe));
    un_service();
    drain_host_tx();
    assert(un_boot6_owned());
    assert(mock_baud == BL6_BAUD_1790K);
    assert(boot6_baud_changes == 1u);
    assert(out_count == 4u);
    assert(uart_out[0] == 0x1B && uart_out[1] == 'U' && uart_out[2] == 'N' && uart_out[3] == 0u);
    out_count = 0;

    /* AT read/available/write must be fenced while BL6 host owns UART */
    assert(un_at_available() == 0);
    assert(un_at_read(got, 4) == 0);
    uint8_t dummy = 'A';
    assert(un_at_write(&dummy, 1) == -1);

    /* 3. Frame 1 TICK (8 bytes) -> host emits OP_SD_INIT -> AVR replies no-SD -> host emits OP_EEPROM_RW */
    const uint8_t tick1[BL6_TICK_LEN] = { BL6_TICK_MAGIC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    feed_avr(tick1, sizeof(tick1));
    un_service();
    drain_host_tx();
    assert(out_count == 1u && uart_out[0] == BL6_OP_SD_INIT);
    out_count = 0;

    const uint8_t sd_fail[3] = { BL6_TICK_MAGIC, 0x01, 0x00 };
    feed_avr(sd_fail, sizeof(sd_fail));
    un_service();
    drain_host_tx();
    /* BL5 parity: first SD_Init failure retries OP_SD_INIT once before reporting absent */
    assert(out_count == 1u && uart_out[0] == BL6_OP_SD_INIT);
    out_count = 0;

    feed_avr(sd_fail, sizeof(sd_fail));
    un_service();
    drain_host_tx();
    assert(out_count == 5u && uart_out[0] == BL6_OP_EEPROM_RW);
    out_count = 0;

    const uint8_t ee_ok[3] = { BL6_TICK_MAGIC, 0x00, 0x01 };
    feed_avr(ee_ok, sizeof(ee_ok));
    un_service();
    drain_host_tx();
    assert(out_count == 5u && uart_out[0] == BL6_OP_EEPROM_RW);
    out_count = 0;

    const uint8_t ee_flags_blank[3] = { BL6_TICK_MAGIC, 0x00, 0xFF };
    feed_avr(ee_flags_blank, sizeof(ee_flags_blank));
    un_service();
    drain_host_tx();
    /* Host sends palette + linecol + RLE VRAM + ui_ctrl + END_FRAME (0x00) */
    assert(out_count > 40u && uart_out[out_count - 1u] == BL6_OP_END_FRAME);
    out_count = 0;

    /* 4. Frame 2 TICK with B pressed -> host sends OP_BOOT_APP -> AVR ACKs -> host frees & restores 9600 */
    const uint8_t tick2[BL6_TICK_LEN] = { BL6_TICK_MAGIC, 0x00, BL6_BTN_B, 0x00, 0x00, 0x00, 0x00, 0x00 };
    feed_avr(tick2, sizeof(tick2));
    un_service();
    drain_host_tx();
    assert(out_count == 1u && uart_out[0] == BL6_OP_BOOT_APP);
    out_count = 0;

    const uint8_t boot_ack[2] = { BL6_TICK_MAGIC, 0x00 };
    feed_avr(boot_ack, sizeof(boot_ack));
    un_service();
    assert(!un_boot6_owned());
    assert(un_boot6_ctx == NULL);
    assert(mock_baud == BL6_BAUD_PROBE);
    assert(boot6_baud_changes == 2u);

    puts("PASS: CONFIG_UN_BOOT6_HOST bridge (AT passthrough, 1B BL6 entry, baud switch, fence, RPC UI, BOOT_APP release + 9600 restore)");
    return 0;
}
