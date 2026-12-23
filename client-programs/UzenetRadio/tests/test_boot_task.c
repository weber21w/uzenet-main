#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "radio_boot_task.h"

static unsigned rxlen, rxpos, txlen, rawpos, waits, reopens;
static uint8_t rx[4096], tx[4096];
static uint8_t ready, drop, reject_baud, reject_features, silent_features, silent_entry, silent_check;
static uint8_t sim_saved, sim_wifi, sim_tls, sim_state;
static uint32_t baud, esp_baud;
static uint16_t esp_features;
static uint16_t frame_now, run_start, link_delay;
static unsigned link_ctrl_calls, features_calls, set_baud_calls, exit_calls;
static uint8_t last_exit_mode, last_link_ctrl_action;

/* PA7 binary session simulator */
static uint8_t pin_low, esp_ack_frames, session_active, entered_sent, exit_armed;
static uint8_t high_frames, low_frames;
static unsigned pin_pulses, pin_first_low, pin_last_length, pin_low_at;
static uint8_t rx_frame[32], rx_flags, rx_cnt;

static uint8_t crc_buf(const uint8_t *p, uint8_t n)
{
    uint8_t c = 0u;
    for (uint8_t i = 0u; i < n; ++i) {
        c ^= p[i];
        for (uint8_t b = 0u; b < 8u; ++b)
            c = (uint8_t)((c & 0x80u) ? (((unsigned)c << 1) ^ 0x07u) : ((unsigned)c << 1));
    }
    return c;
}

static void feed_bytes(const uint8_t *p, size_t n)
{
    assert(rxlen + n <= sizeof(rx));
    memcpy(rx + rxlen, p, n);
    rxlen += n;
}

static void send_un(uint8_t type, const uint8_t *payload, uint8_t len)
{
    uint8_t raw[32];
    raw[0] = type;
    if (len) memcpy(raw + 1u, payload, len);
    raw[len + 1u] = crc_buf(raw, (uint8_t)(len + 1u));
    uint8_t d = 0x7eu;
    feed_bytes(&d, 1u);
    for (uint8_t i = 0u; i < len + 2u; ++i) {
        uint8_t b = raw[i];
        if (b == 0x7eu || b == 0x7du) {
            uint8_t e[2] = { 0x7du, (uint8_t)(b ^ 0x20u) };
            feed_bytes(e, 2u);
        } else {
            feed_bytes(&b, 1u);
        }
    }
    feed_bytes(&d, 1u);
}

static void reset(void)
{
    rxlen = rxpos = txlen = rawpos = waits = reopens = 0u;
    ready = 1u; drop = reject_baud = reject_features = silent_features = silent_entry = silent_check = 0u;
    sim_saved = 1u; sim_wifi = 1u; sim_tls = 1u; sim_state = 2u;
    baud = 9600u; esp_baud = 9600u; esp_features = 0u;
    frame_now = run_start = link_delay = 0u;
    link_ctrl_calls = features_calls = set_baud_calls = exit_calls = 0u;
    last_exit_mode = 0xffu; last_link_ctrl_action = 0xffu;
    pin_low = esp_ack_frames = session_active = entered_sent = exit_armed = 0u;
    high_frames = low_frames = 0u;
    pin_pulses = pin_first_low = pin_last_length = pin_low_at = 0u;
    rx_flags = rx_cnt = 0u;
}

void UzenetPlatformLinkPin(uint8_t low)
{
    uint8_t was_low = pin_low;
    if (low && !pin_low) {
        pin_low_at = (uint16_t)(frame_now - run_start);
        if (!pin_pulses) pin_first_low = pin_low_at;
    }
    if (!low && pin_low) {
        ++pin_pulses;
        pin_last_length = (uint16_t)(frame_now - run_start) - pin_low_at;
    }
    pin_low = low ? 1u : 0u;
    if (!session_active && was_low && !pin_low && high_frames >= 6u && low_frames >= 2u && low_frames <= 6u) {
        if (!silent_entry) {
            esp_ack_frames = 2u;
            session_active = 1u;
            entered_sent = 0u;
            rx_flags = rx_cnt = 0u;
        }
    }
    if (session_active && pin_low && !esp_ack_frames && !entered_sent && !exit_armed) {
        uint8_t entry[10] = { 'U', 'N', 4, 2, 0xff, 1, 0, 2, 1, 40 };
        entered_sent = 1u;
        send_un(0x80u, entry, 10u);
    }
}

uint8_t UzenetPlatformLinkPinRead(void)
{
    return (pin_low || esp_ack_frames) ? 0u : 1u;
}

int16_t UzenetPlatformUartGet(void) { return rxpos < rxlen ? rx[rxpos++] : -1; }
void UzenetPlatformUartFlushRx(void) { rxpos = rxlen; }
void UzenetPlatformUartReopen(uint32_t b) { baud = b; ++reopens; }
void UzenetPlatformWaitFrame(void) { ++waits; assert(!"state machine called a blocking wait"); }

static void handle_un(const uint8_t *f, uint8_t n)
{
    uint8_t type = f[0];
    if (type == 0x0bu && n == 2u) {
        ++link_ctrl_calls;
        last_link_ctrl_action = f[1];
        if (silent_check) return;
        uint8_t rep[8] = { sim_saved, sim_state, sim_wifi, sim_tls, 0x01, 0x02, 0x03, 0x04 };
        send_un(0x8bu, rep, 8u);
    } else if (type == 0x0au && n == 3u) {
        ++features_calls;
        if (silent_features) return;
        if (reject_features) { uint8_t err[2] = { 0x0au, 1u }; send_un(0x7fu, err, 2u); return; }
        esp_features = (uint16_t)f[1] | ((uint16_t)f[2] << 8);
        uint8_t rep[2] = { f[1], f[2] };
        send_un(0x8au, rep, 2u);
    } else if (type == 0x09u && n == 5u) {
        ++set_baud_calls;
        if (reject_baud) { uint8_t err[2] = { 0x09u, 1u }; send_un(0x7fu, err, 2u); return; }
        esp_baud = (uint32_t)f[1] | ((uint32_t)f[2] << 8) | ((uint32_t)f[3] << 16) | ((uint32_t)f[4] << 24);
        uint8_t rep[5] = { f[1], f[2], f[3], f[4], 12u };
        send_un(0x89u, rep, 5u);
    } else if (type == 0x03u && (n == 1u || n == 2u)) {
        ++exit_calls;
        last_exit_mode = (n == 2u) ? f[1] : 0u;
        send_un(0x83u, NULL, 0u);
        exit_armed = 1u;
    }
}

uint8_t UzenetPlatformUartTryPut(uint8_t b)
{
    if (!ready) return 0u;
    assert(txlen < sizeof(tx));
    tx[txlen++] = b;
    if (session_active) {
        if (b == 0x7eu) {
            if (rx_flags == 1u && rx_cnt >= 2u && crc_buf(rx_frame, rx_cnt) == 0u)
                handle_un(rx_frame, (uint8_t)(rx_cnt - 1u));
            rx_flags = 1u; rx_cnt = 0u;
            return 1u;
        }
        if (!(rx_flags & 1u) || (rx_flags & 4u)) return 1u;
        if (rx_flags & 2u) { rx_flags &= ~2u; b ^= 0x20u; }
        else if (b == 0x7du) { rx_flags |= 2u; return 1u; }
        if (rx_cnt < sizeof(rx_frame)) rx_frame[rx_cnt++] = b; else rx_flags |= 4u;
        return 1u;
    }
    if (b == 0x37u && !rawpos) {
        if (!drop && (uint16_t)(frame_now - run_start) >= link_delay) {
            uint8_t pong = 0x38u;
            feed_bytes(&pong, 1u);
        }
        return 1u;
    }
    if (++rawpos == 14u) {
        static const uint8_t rsvp[10] = { 0x36, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
        feed_bytes(rsvp, sizeof(rsvp));
        rawpos = 0u;
    }
    return 1u;
}

static void run(radio_boot_task_t *t, uint16_t start, unsigned maximum)
{
    run_start = start;
    for (unsigned frame = 0u; frame < maximum; ++frame) {
        frame_now = (uint16_t)(start + frame);
        if (!session_active) {
            if (!pin_low) { if (high_frames < 255u) ++high_frames; low_frames = 0u; }
            else { ++low_frames; }
        } else {
            if (esp_ack_frames) --esp_ack_frames;
            if (exit_armed && pin_low) {
                session_active = 0u; exit_armed = 0u;
                if (!last_exit_mode) { esp_baud = 9600u; esp_features = 0u; }
                high_frames = low_frames = rawpos = 0u;
            }
        }
        for (unsigned poll = 0u; poll < 40u; ++poll) {
            unsigned before = txlen;
            uint8_t done = RadioBootPoll(t, frame_now);
            assert(txlen <= before + 1u);
            assert(waits == 0u);
            if (done) return;
        }
    }
    assert(!"operation failed to finish before bounded deadline");
}

int main(void)
{
    radio_boot_task_t t;
    static const uint8_t rom[8] = { 'T', 'E', 'S', 'T', '0', '0', '0', '1' };

    /* 1. Link stage + deferred-link 200ms pulse */
    reset(); RadioBootBegin(&t, RADIO_BOOT_LINK, 65530u, 120u, 0u, 0); run(&t, 65530u, 121u);
    assert(t.result == UZENET_BOOT_OK && txlen == 1u && !pin_pulses && !pin_low);

    reset(); drop = 1u; RadioBootBegin(&t, RADIO_BOOT_LINK, 65500u, 120u, 0u, 0); run(&t, 65500u, 121u);
    assert(t.result == UZENET_BOOT_NO_LINK && pin_pulses == 1u && pin_first_low == 30u && pin_last_length == 12u && !pin_low);

    reset(); link_delay = 50u; RadioBootBegin(&t, RADIO_BOOT_LINK, 0u, 300u, 0u, 0); run(&t, 0u, 301u);
    assert(t.result == UZENET_BOOT_OK && pin_pulses == 1u && !pin_low);

    /* 2. ROM identify */
    reset(); RadioBootBegin(&t, RADIO_BOOT_IDENTIFY, 0u, 300u, 0u, rom); run(&t, 0u, 301u);
    assert(t.result == UZENET_BOOT_OK && t.received == 10u && t.bytes[0] == 0x36u && t.bytes[9] == 9u);

    /* 3. Binary PA7 START: starts held link with action=1 even while Wi-Fi is still joining */
    reset(); sim_wifi = 0u; sim_saved = 1u; link_delay = 25u;
    RadioBootBegin(&t, RADIO_BOOT_START, 65500u, 0u, 0u, 0); run(&t, 65500u, 300u);
    assert(t.result == UZENET_BOOT_OK && link_ctrl_calls == 1u && last_link_ctrl_action == 1u);
    assert(features_calls == 1u && esp_features == 0x3ffeu && exit_calls == 1u && last_exit_mode == 1u);

    /* START still fails fast when no UzeNet link is configured */
    reset(); sim_wifi = 0u; sim_saved = 0u;
    RadioBootBegin(&t, RADIO_BOOT_START, 0u, 0u, 0u, 0); run(&t, 0u, 300u);
    assert(t.result == UZENET_BOOT_NOT_SET_UP && link_ctrl_calls == 1u && !features_calls && last_exit_mode == 0u);

    /* START reports RADIO_BOOT_STAGE_ESCAPE when ESP does not answer PA7 (triggers reset fallback) */
    reset(); silent_entry = 1u;
    RadioBootBegin(&t, RADIO_BOOT_START, 0u, 0u, 0u, 0); run(&t, 0u, 300u);
    assert(t.result == UZENET_BOOT_BAUD_FAILED && RadioBootFailureStage(&t) == RADIO_BOOT_STAGE_ESCAPE && !pin_low);

    /* 4. Binary PA7 RESUME: happy path (UN_LINK_CTRL -> UN_SET_FEATURES -> UN_EXIT(1) -> LINK_PING) */
    reset(); RadioBootBegin(&t, RADIO_BOOT_RESUME, 65500u, 0u, 0u, 0); run(&t, 65500u, 300u);
    assert(t.result == UZENET_BOOT_OK && link_ctrl_calls == 1u && last_link_ctrl_action == 1u && features_calls == 1u && exit_calls == 1u);
    assert(esp_features == 0x3ffeu && last_exit_mode == 1u && !session_active && !pin_low && !reopens);

    /* 4. Binary PA7 RESUME diagnosis: no Wi-Fi and not set up */
    reset(); sim_wifi = 0u; sim_saved = 1u;
    RadioBootBegin(&t, RADIO_BOOT_RESUME, 65500u, 0u, 0u, 0); run(&t, 65500u, 300u);
    assert(t.result == UZENET_BOOT_NO_WIFI && link_ctrl_calls == 1u && !features_calls && exit_calls == 1u && last_exit_mode == 0u && !session_active);

    reset(); sim_wifi = 1u; sim_saved = 0u;
    RadioBootBegin(&t, RADIO_BOOT_RESUME, 0u, 0u, 0u, 0); run(&t, 0u, 300u);
    assert(t.result == UZENET_BOOT_NOT_SET_UP && link_ctrl_calls == 1u && !features_calls && exit_calls == 1u && last_exit_mode == 0u && !session_active);

    /* Silent UN_LINK_CTRL falls through to UN_SET_FEATURES and resumes cleanly */
    reset(); silent_check = 1u;
    RadioBootBegin(&t, RADIO_BOOT_RESUME, 0u, 0u, 0u, 0); run(&t, 0u, 400u);
    assert(t.result == UZENET_BOOT_OK && features_calls == 1u && esp_features == 0x3ffeu && last_exit_mode == 1u);

    /* Feature rejection & feature timeout */
    reset(); reject_features = 1u;
    RadioBootBegin(&t, RADIO_BOOT_RESUME, 0u, 0u, 0u, 0); run(&t, 0u, 300u);
    assert(t.result == UZENET_BOOT_BAD_REPLY && RadioBootFailureStage(&t) == RADIO_BOOT_STAGE_FEATURES && t.rejected && last_exit_mode == 0u);

    reset(); silent_features = 1u;
    RadioBootBegin(&t, RADIO_BOOT_RESUME, 65500u, 0u, 0u, 0); run(&t, 65500u, 400u);
    assert(t.result == UZENET_BOOT_BAD_REPLY && RadioBootFailureStage(&t) == RADIO_BOOT_STAGE_FEATURES && !pin_low);

    /* 5. Binary PA7 BAUD: happy path (UN_SET_FEATURES -> UN_SET_BAUD -> reopen -> UN_EXIT(1) -> LINK_PING) */
    reset(); RadioBootBegin(&t, RADIO_BOOT_BAUD, 65530u, 0u, 223460u, 0); run(&t, 65530u, 300u);
    assert(t.result == UZENET_BOOT_OK && baud == 223460u && esp_baud == 223460u && esp_features == 0x3ffeu);
    assert(reopens == 1u && !link_ctrl_calls && features_calls == 1u && set_baud_calls == 1u && exit_calls == 1u && last_exit_mode == 1u && !session_active && !pin_low);

    /* Baud rejection cleanly restores via UN_EXIT(0) without changing AVR UART */
    reset(); reject_baud = 1u;
    RadioBootBegin(&t, RADIO_BOOT_BAUD, 0u, 0u, 223460u, 0); run(&t, 0u, 300u);
    assert(t.result == UZENET_BOOT_BAUD_FAILED && RadioBootFailureStage(&t) == RADIO_BOOT_STAGE_UART);
    assert(t.rejected && !reopens && baud == 9600u && last_exit_mode == 0u && !session_active);

    /* PA7 entry timeout reports RADIO_BOOT_STAGE_ESCAPE */
    reset(); silent_entry = 1u;
    RadioBootBegin(&t, RADIO_BOOT_BAUD, 0u, 0u, 115200u, 0); run(&t, 0u, 300u);
    assert(t.result == UZENET_BOOT_BAUD_FAILED && RadioBootFailureStage(&t) == RADIO_BOOT_STAGE_ESCAPE && !reopens && !pin_low);

    /* Post-baud missing PONG reports RADIO_BOOT_STAGE_LINK */
    reset(); drop = 1u;
    RadioBootBegin(&t, RADIO_BOOT_BAUD, 0u, 0u, 115200u, 0); run(&t, 0u, 600u);
    assert(t.result == UZENET_BOOT_NO_LINK && RadioBootFailureStage(&t) == RADIO_BOOT_STAGE_LINK && reopens == 1u && !pin_low);

    /* TX backpressure & identify timeout */
    reset(); ready = 0u; RadioBootBegin(&t, RADIO_BOOT_IDENTIFY, 0u, 10u, 0u, rom); run(&t, 0u, 11u);
    assert(t.result == UZENET_BOOT_SEND_FAILED && !txlen);

    puts("PASS: UzenetRadio binary PA7 bootstrap (UN_LINK_CTRL, UN_SET_FEATURES, UN_SET_BAUD, UN_EXIT, zero AT)");
    return 0;
}
