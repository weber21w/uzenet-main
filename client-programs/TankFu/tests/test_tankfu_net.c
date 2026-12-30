/* Host unit tests for Tank Fu's UzeNet UART-v4 lockstep adapter.
 * Build & run:
 *   cc -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined \
 *      -DTF_NET_HOST_TEST -Itests -Isrc/network \
 *      tests/test_tankfu_net.c src/network/tankfu_net.c \
 *      src/network/un_minimal.c src/network/un_wire.c \
 *      -o /tmp/test_tankfu_net && /tmp/test_tankfu_net
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "host_platform.h"
#include "tankfu_net.h"
#include "un_minimal.h"

volatile uint8_t uart_rx_faults;

static uint16_t sim_ms;
static uint8_t avr_drive_low;
static uint8_t esp_drive_low;
static uint8_t active_ubrr;
static uint8_t uart_enabled;
static uint8_t esp_reset_count;

/* Ring buffers: tx = AVR -> ESP, rx = ESP -> AVR */
static uint8_t tx_buf[256], rx_buf[256];
static uint8_t tx_head, tx_tail, rx_head, rx_tail;

static void reset_hw(void) {
    sim_ms = 0;
    avr_drive_low = 0;
    esp_drive_low = 0;
    active_ubrr = 0;
    uart_enabled = 0;
    esp_reset_count = 0;
    uart_rx_faults = 0;
    tx_head = tx_tail = rx_head = rx_tail = 0;
}

uint16_t tf_now(void) { return sim_ms; }

uint8_t um_write(uint8_t b) {
    uint8_t next = (uint8_t)(tx_head + 1u);
    if (next == tx_tail) return 0u;
    tx_buf[tx_head] = b;
    tx_head = next;
    return 1u;
}

void um_drive(uint8_t low) { avr_drive_low = low ? 1u : 0u; }
uint8_t um_pin(void) { return (!avr_drive_low && !esp_drive_low) ? 1u : 0u; }

void tf_uart_cfg(uint8_t ubrr, uint8_t enable_rxtx) {
    active_ubrr = ubrr;
    uart_enabled = enable_rxtx;
    rx_head = rx_tail = tx_head = tx_tail = 0;
    uart_rx_faults = 0;
}

void tf_esp_reset(void) {
    esp_reset_count++;
    avr_drive_low = 0;
    esp_drive_low = 0;
    uart_enabled = 0;
}

uint8_t tf_rx_empty(void) { return rx_head == rx_tail; }

int16_t tf_rx_read(void) {
    if (rx_head == rx_tail) return -1;
    uint8_t b = rx_buf[rx_tail++];
    return (int16_t)b;
}

uint8_t tf_host_free_bytes(void) {
    uint8_t used = (uint8_t)(rx_head - rx_tail);
    return (used < 63u) ? (uint8_t)(63u - used) : 0u;
}

void tf_flow(void) {
    /* Handled inside un_minimal flow on real hardware; keep PA7 ready in test. */
    (void)tf_host_free_bytes();
}

static void esp_push_raw(uint8_t b) {
    uint8_t next = (uint8_t)(rx_head + 1u);
    assert(next != rx_tail);
    rx_buf[rx_head] = b;
    rx_head = next;
}

void un_put(uint8_t b) { esp_push_raw(b); }

static void esp_send_frame(uint8_t type, const uint8_t *payload, uint8_t len) {
    un_send(type, payload, len);
}

static UnRx esp_rx;
static uint8_t esp_pop_frame(uint8_t *out, uint8_t *out_len) {
    while (tx_tail != tx_head) {
        uint8_t b = tx_buf[tx_tail++];
        uint8_t n = un_receive(&esp_rx, b);
        if (n) {
            memcpy(out, esp_rx.data, n);
            *out_len = n;
            return 1u;
        }
    }
    return 0u;
}

static uint8_t auto_cancel_reply;
void tf_host_wait_frame(void) {
    sim_ms = (uint16_t)(sim_ms + 17u);
    if (auto_cancel_reply) {
        uint8_t pkt[UN_BODY_MAX], n = 0;
        if (esp_pop_frame(pkt, &n) && pkt[0] == UN_CANCEL) {
            uint8_t ok = 1u;
            esp_send_frame(UN_CANCEL_REPLY, &ok, 1u);
        }
    }
}

static void drive_pa7_entry(void) {
    /* 100ms high -> pulse low (~33ms) -> ESP ACKs low -> ESP releases high -> ENTERED v4 */
    for (int i = 0; i < 12 && !avr_drive_low; ++i) { sim_ms += 17; tf_net_poll(); }
    assert(avr_drive_low == 1u);
    for (int i = 0; i < 6 && avr_drive_low; ++i) { sim_ms += 17; tf_net_poll(); }
    assert(avr_drive_low == 0u);
    esp_drive_low = 1u;
    sim_ms += 17; tf_net_poll();
    esp_drive_low = 0u;
    sim_ms += 17; tf_net_poll();
    uint8_t entered[10] = {'U','N',4,2,0xe5,1,0,13,12,40};
    esp_send_frame(0x80u, entered, 10u);
    sim_ms += 17; tf_net_poll();
}

static void test_full_match_and_warm_reuse(void) {
    reset_hw();
    memset(&esp_rx, 0, sizeof(esp_rx));
    auto_cancel_reply = 1u;

    tf_net_begin(TANKFU_NET_COMPAT);
    assert(tf_net_phase() == TF_NET_ENTER);
    assert(active_ubrr == 0u); /* starts at 9600 bps */

    drive_pa7_entry();

    /* Expect UN_SET_BAUD(149148) */
    uint8_t pkt[UN_BODY_MAX], n = 0;
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[0] == UN_SET_BAUD && n == 5u);
    uint32_t req_baud = (uint32_t)pkt[1] | ((uint32_t)pkt[2]<<8) | ((uint32_t)pkt[3]<<16) | ((uint32_t)pkt[4]<<24);
    assert(req_baud == 149148UL);

    /* Reply UN_SET_BAUD_REPLY */
    uint8_t baud_rep[5] = { pkt[1], pkt[2], pkt[3], pkt[4], 12u };
    esp_send_frame(UN_SET_BAUD_REPLY, baud_rep, 5u);
    sim_ms += 17; tf_net_poll();
    assert(active_ubrr == 0u); /* still settling */
    sim_ms += 34; tf_net_poll();
    assert(active_ubrr == 23u); /* switched to 149148 bps */

    /* Now UM_START should be sent (27+ encoded bytes, spans 2 polls at budget=24) */
    sim_ms += 17; tf_net_poll();
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_MATCH);
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[0] == UM_REQUEST && pkt[2] == UM_START && n == 24u);
    assert(memcmp(pkt + 3, "TANKFU01", 8u) == 0);
    assert(pkt[19] == 1u && pkt[20] == 2u);
    assert(pkt[21] == (uint8_t)(1u | 0x80u | UM_DEFER));
    assert(pkt[22] == (uint8_t)(UM_AUTO_DELAY | 4u));
    assert(pkt[23] == 0u);

    /* Simulate UE_NOT_READY (code 3) for deferred UzeNet-only saved link */
    uint8_t nr[3] = { pkt[1], UM_ERROR, 3u };
    esp_send_frame(UM_REPLY, nr, 3u);
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_MATCH);

    /* Should request UM_STATUS_TEXT */
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[0] == UM_REQUEST && pkt[2] == UM_STATUS_TEXT);
    const char *st = "starting link";
    uint8_t st_rep[20];
    st_rep[0] = pkt[1]; st_rep[1] = UM_OK; st_rep[2] = 1; st_rep[3] = 0;
    st_rep[4] = (uint8_t)strlen(st); st_rep[5] = 0;
    memcpy(st_rep + 6, st, strlen(st));
    esp_send_frame(UM_REPLY, st_rep, (uint8_t)(6u + strlen(st)));
    sim_ms += 17; tf_net_poll();
    assert(tf_net_status_text() != NULL);
    assert(strcmp(tf_net_status_text(), "STARTING LINK") == 0);

    /* After 350ms backoff, retries UM_START */
    sim_ms += 400; tf_net_poll();
    sim_ms += 17; tf_net_poll();
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[0] == UM_REQUEST && pkt[2] == UM_START);

    /* Room match reply: seat 1 (mask 1), all mask 3, width 1, seed 0x12345678 */
    uint8_t room[9] = { pkt[1], UM_OK, 1u, 3u, 1u, 0x78, 0x56, 0x34, 0x12 };
    esp_send_frame(UM_REPLY, room, 9u);
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_NAMES);
    assert(tf_net_seat() == 0u);
    assert(tf_net_seed() == 0x12345678UL);

    /* UM_NAME_GET for seat 0 and seat 1 */
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[2] == UM_NAME_GET && pkt[3] == 0u);
    uint8_t n0[11] = { pkt[1], UM_OK, 0u, 6u, 0u, 'a','l','p','h','a','1' };
    esp_send_frame(UM_REPLY, n0, 11u);
    sim_ms += 17; tf_net_poll();
    assert(memcmp(tf_net_handle(0), "ALP", 3u) == 0);
    assert(strcmp(tf_net_name(0), "ALPHA1") == 0);

    sim_ms += 68; tf_net_poll();
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[2] == UM_NAME_GET && pkt[3] == 1u);
    uint8_t n1[10] = { pkt[1], UM_OK, 1u, 5u, 0u, 'B','e','t','a','2' };
    esp_send_frame(UM_REPLY, n1, 10u);
    sim_ms += 17; tf_net_poll();
    assert(memcmp(tf_net_handle(1), "BET", 3u) == 0);
    assert(strcmp(tf_net_name(1), "BETA2") == 0);
    assert(tf_net_phase() == TF_NET_FENCE);

    /* UM_BARRIER label 1 */
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[2] == UM_BARRIER && pkt[3] == 1u);
    uint8_t bar_ok[2] = { pkt[1], UM_OK };
    esp_send_frame(UM_REPLY, bar_ok, 2u);
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_PLAY);

    /* Lockstep exchange + UM_CHECK */
    assert(tf_net_send_input(TF_PAD_UP | TF_PAD_A));
    sim_ms += 17; tf_net_poll();
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[2] == UM_EXCHANGE && pkt[3] == (TF_PAD_UP | TF_PAD_A));
    uint8_t ex_ok[4] = { pkt[1], UM_OK, TF_PAD_UP | TF_PAD_A, TF_PAD_LEFT | TF_PAD_B };
    esp_send_frame(UM_REPLY, ex_ok, 4u);
    sim_ms += 17; tf_net_poll();
    uint8_t p1 = 0, p2 = 0;
    assert(tf_net_take_inputs(&p1, &p2));
    assert(p1 == (TF_PAD_UP | TF_PAD_A));
    assert(p2 == (TF_PAD_LEFT | TF_PAD_B));

    /* Schedule UM_CHECK and next UM_EXCHANGE together: CHECK goes first */
    tf_net_check(63u, 0xCAFEBABEUL);
    assert(tf_net_send_input(TF_PAD_DOWN));
    sim_ms += 17; tf_net_poll();
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[2] == UM_CHECK && n == 11u);
    uint8_t chk_ok[2] = { pkt[1], UM_OK };
    esp_send_frame(UM_REPLY, chk_ok, 2u);
    sim_ms += 17; tf_net_poll();
    /* Now UM_EXCHANGE fires automatically */
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[2] == UM_EXCHANGE && pkt[3] == TF_PAD_DOWN);

    /* Warm cancel & session reuse */
    tf_net_close();
    assert(tf_net_phase() == TF_NET_OFF);
    assert(tf_net_reusable() == 1u);
    assert(esp_reset_count == 0u);

    /* Rejoin immediately reuses UBRR=23 and sends UM_START directly without PA7 entry */
    tf_net_begin(TANKFU_NET_COMPAT);
    assert(active_ubrr == 23u);
    sim_ms += 17; tf_net_poll();
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_MATCH);
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[0] == UM_REQUEST && pkt[2] == UM_START);

    /* Test disconnect/desync error + UM_STATUS_TEXT */
    uint8_t err6[3] = { pkt[1], UM_ERROR, 6u };
    esp_send_frame(UM_REPLY, err6, 3u);
    sim_ms += 17; tf_net_poll();
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[2] == UM_STATUS_TEXT);
    const char *desync = "state mismatch";
    st_rep[0] = pkt[1]; st_rep[1] = UM_OK; st_rep[2] = 5; st_rep[3] = 2;
    st_rep[4] = (uint8_t)strlen(desync); st_rep[5] = 0;
    memcpy(st_rep + 6, desync, strlen(desync));
    esp_send_frame(UM_REPLY, st_rep, (uint8_t)(6u + strlen(desync)));
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_ERROR);
    assert(tf_net_error() == 6u);
    assert(strcmp(tf_net_status_text(), "STATE MISMATCH") == 0);

    /* Error close resets ESP cleanly */
    tf_net_close();
    assert(esp_reset_count == 1u);
    assert(tf_net_reusable() == 0u);
    printf("PASS test_full_match_and_warm_reuse\n");
}

static void test_baud_fallback_to_115200(void) {
    reset_hw();
    memset(&esp_rx, 0, sizeof(esp_rx));
    auto_cancel_reply = 1u;

    tf_net_begin(TANKFU_NET_COMPAT);
    drive_pa7_entry();

    uint8_t pkt[UN_BODY_MAX], n = 0;
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[0] == UN_SET_BAUD && n == 5u); /* 149148 */

    /* Reject 149148 -> should fall back to 115200 */
    uint8_t reject[2] = { UN_SET_BAUD, 1u };
    esp_send_frame(UN_ERROR, reject, 2u);
    sim_ms += 17; tf_net_poll();
    assert(esp_pop_frame(pkt, &n));
    assert(pkt[0] == UN_SET_BAUD && n == 5u);
    uint32_t req_baud = (uint32_t)pkt[1] | ((uint32_t)pkt[2]<<8) | ((uint32_t)pkt[3]<<16) | ((uint32_t)pkt[4]<<24);
    assert(req_baud == 115200UL);

    uint8_t baud_rep[5] = { pkt[1], pkt[2], pkt[3], pkt[4], 12u };
    esp_send_frame(UN_SET_BAUD_REPLY, baud_rep, 5u);
    sim_ms += 17; tf_net_poll();
    sim_ms += 34; tf_net_poll();
    assert(active_ubrr == 30u); /* 115200 bps */

    tf_net_close();
    assert(tf_net_reusable() == 1u);
    printf("PASS test_baud_fallback_to_115200\n");
}

static void esp_push_str(const char *s) {
    while (*s) esp_push_raw((uint8_t)*s++);
}

static void test_lan_unroom_and_retry(void) {
    reset_hw();
    memset(&esp_rx, 0, sizeof(esp_rx));
    auto_cancel_reply = 0u;

    /* Previous test left a warm online session; entering LAN mode must reset ESP first */
    tf_net_begin_mode(TANKFU_NET_COMPAT, TF_LAN_JOIN, 3u);
    assert(esp_reset_count == 1u);
    assert(tf_net_phase() == TF_NET_AT_UNROOM);
    assert(tf_net_lan_mode() == TF_LAN_JOIN);

    /* Verify AT+UNROOM=2,3\r\n was emitted */
    char at_cmd[32];
    uint8_t alen = 0u;
    while (tx_tail != tx_head && alen < sizeof(at_cmd) - 1u) {
        at_cmd[alen++] = (char)tx_buf[tx_tail++];
    }
    at_cmd[alen] = '\0';
    assert(strcmp(at_cmd, "AT+UNROOM=2,3\r\n") == 0);

    /* ESP responds OK\r\n -> immediately transitions to PA7 entry */
    esp_push_str("\r\nOK\r\n");
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_ENTER);

    drive_pa7_entry();

    /* Reject UN_SET_BAUD twice -> gracefully stay on entry baud */
    uint8_t pkt[UN_BODY_MAX], n = 0;
    assert(esp_pop_frame(pkt, &n) && pkt[0] == UN_SET_BAUD);
    uint8_t rej[2] = { UN_SET_BAUD, 1u };
    esp_send_frame(UN_ERROR, rej, 2u);
    sim_ms += 17; tf_net_poll();
    assert(esp_pop_frame(pkt, &n) && pkt[0] == UN_SET_BAUD);
    esp_send_frame(UN_ERROR, rej, 2u);
    sim_ms += 17; tf_net_poll();
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_MATCH);
    assert(esp_pop_frame(pkt, &n) && pkt[2] == UM_START);

    /* Host SoftAP not ready yet -> UE_BACKEND (code 4) should retry in LAN mode! */
    uint8_t busy[3] = { pkt[1], UM_ERROR, 4u };
    esp_send_frame(UM_REPLY, busy, 3u);
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_MATCH);

    /* After 350ms backoff, retries UM_START and succeeds */
    sim_ms += 400; tf_net_poll();
    sim_ms += 17; tf_net_poll();
    assert(esp_pop_frame(pkt, &n) && pkt[2] == UM_START);
    uint8_t room[9] = { pkt[1], UM_OK, 2u, 3u, 1u, 0x11, 0x22, 0x33, 0x44 };
    esp_send_frame(UM_REPLY, room, 9u);
    sim_ms += 17; tf_net_poll();
    assert(tf_net_phase() == TF_NET_NAMES);
    assert(tf_net_seat() == 1u);

    /* Closing a LAN session resets the ESP (does not leave SoftAP/UNROOM active) */
    tf_net_close();
    assert(tf_net_phase() == TF_NET_OFF);
    assert(esp_reset_count == 2u);
    assert(tf_net_reusable() == 0u);
    printf("PASS test_lan_unroom_and_retry\n");
}

int main(void) {
    test_full_match_and_warm_reuse();
    test_baud_fallback_to_115200();
    test_lan_unroom_and_retry();
    printf("ALL TANKFU_NET HOST TESTS PASSED\n");
    return 0;
}
