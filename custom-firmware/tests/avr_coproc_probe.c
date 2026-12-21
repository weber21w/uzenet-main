#include <stdint.h>
#include "../client/un_coproc_avr.h"

static uint8_t g_rx_buf[128];
static uint8_t g_ring[256] __attribute__((aligned(256)));
static uint8_t g_fb[64];
static uint8_t g_head;
static volatile uint8_t g_sink;

static void sink_put(void *user, uint8_t b) {
    (void)user;
    g_sink = b;
}

static void mmio_cb(void *user, uint16_t addr, uint8_t val) {
    (void)user;
    g_sink = (uint8_t)(addr ^ val);
}

int main(void) {
    ucp_avr_rx_t rx;
    ucp_avr_rx_init(&rx, g_rx_buf, sizeof(g_rx_buf));
    ucp_avr_set_uart_baud_1m79();
    ucp_avr_ping(1, COPROC_FLAG_NO_CRC, sink_put, 0);
    ucp_avr_set_baud(2, 3579545ul, 0, sink_put, 0);
    ucp_avr_pa7_mode(3, COPROC_PA7_TX_ARM, 0, 64, 0, sink_put, 0);
    ucp_avr_pa7_pulse();
    ucp_avr_mmio_log_req(4, 1, COPROC_MMIO_LOG_DRAIN, 0xFF10u, 0xFF3Fu, 0, sink_put, 0);
    g_head = ucp_avr_poll_rxc0_c(g_ring, g_head);
    if (ucp_avr_rx_feed(&rx, g_ring[0])) {
        if (rx.hdr.opcode == COPROC_RSP_MMIO_LOG) {
            ucp_avr_apply_mmio_log(ucp_avr_rx_payload(&rx), rx.hdr.length, mmio_cb, 0);
        } else if (rx.hdr.opcode == COPROC_RSP_FB_LINES) {
            const coproc_rsp_fb_lines_t *fl = (const coproc_rsp_fb_lines_t *)ucp_avr_rx_payload(&rx);
            const uint8_t *pl = ucp_avr_rx_payload(&rx) + sizeof(*fl);
            uint16_t n = (uint16_t)(rx.hdr.length - sizeof(*fl));
            if (fl->pack_mode == COPROC_FB_PACK_BTC4)
                (void)ucp_avr_decode_btc4(fl, pl, n, g_fb, 8, 8, 1);
            else
                (void)ucp_avr_decode_fb_lines(fl, pl, n, g_fb, 1);
        }
    }
    return g_sink;
}
