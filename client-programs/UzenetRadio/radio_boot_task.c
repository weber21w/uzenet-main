#include "radio_boot_task.h"
#include <string.h>

/* Binary PA7 UN protocol framing & commands (no AT commands). */
#define RB_DELIM             0x7eu
#define RB_ESCAPE            0x7du
#define RB_PROTO_VER         4u
#define RB_CMD_EXIT          0x03u
#define RB_CMD_SET_BAUD      0x09u
#define RB_CMD_SET_FEATURES  0x0au
#define RB_CMD_LINK_CTRL     0x0bu
#define RB_RSP_ENTERED       0x80u
#define RB_RSP_EXIT          0x83u
#define RB_RSP_SET_BAUD      0x89u
#define RB_RSP_SET_FEATURES  0x8au
#define RB_RSP_LINK_CTRL     0x8bu
#define RB_RSP_ERROR         0x7fu
#define RB_FEATURES_MASK     0x3ffeu

#define RB_PA7_ARM_FRAMES    7u   /* >=100 ms high before entry pulse */
#define RB_PA7_PULSE_FRAMES  2u   /* ~33 ms low (inside 20..100 ms window) */
#define RB_PA7_ACK_TIMEOUT   120u /* up to 2 s (allows deferred link start) */
#define RB_CMD_TIMEOUT       120u
#define RB_BAUD_SETTLE       3u   /* 50 ms for ESP TX drain + UART switch */
#define RB_LINK_PING_FRAMES  12u  /* ~200 ms raw LINK_PING retry cadence */

enum {
    DONE, TX, LINK, IDENTITY,
    PA7_ARM, PA7_PULSE, PA7_ACK_LOW, PA7_ACK_HIGH, PA7_ENTRY,
    LINK_CHECK, FEATURES, SET_BAUD, BAUD_SETTLE, EXIT_WAIT, EXIT_HOLD
};

static uint8_t crc8_step(uint8_t crc, uint8_t b)
{
    crc ^= b;
    for (uint8_t i = 0u; i < 8u; ++i)
        crc = (uint8_t)((crc & 0x80u) ? (((unsigned)crc << 1) ^ 0x07u) : ((unsigned)crc << 1));
    return crc;
}

static __attribute__((noinline)) void wait_state(radio_boot_task_t *t, uint8_t state,
                                                 uint16_t now, uint16_t limit)
{
    t->state = state;
    t->since = now;
    t->limit = limit;
    t->rx_flags = 0u;
    t->rx_len = 0u;
    t->rx_count = 0u;
    t->rx_tail_pos = 0u;
    t->rx_tail_count = 0u;
}

/* Deferred-link firmware holds the saved link until PA7 (ESP GPIO0) is low
 * 150..400 ms: 12 frames, from 0.5 s into each 1.5 s while no pong has come. */
static __attribute__((noinline)) void link_pulse(const radio_boot_task_t *t, uint16_t now)
{
    uint16_t age = (uint16_t)(now - t->since);
    uint8_t phase = (uint8_t)(age % 90u);
    UzenetPlatformLinkPin(phase >= 30u && phase < 42u && age < t->limit);
}

static void finish(radio_boot_task_t *t, uint8_t result)
{
    if (t->state != EXIT_WAIT && t->state != EXIT_HOLD)
        t->failed_state = t->state;
    t->result = result;
    t->state = DONE;
    UzenetPlatformLinkPin(0u);
}

uint8_t RadioBootFailureStage(const radio_boot_task_t *t)
{
    switch (t->failed_state) {
    case PA7_ARM: case PA7_PULSE: case PA7_ACK_LOW: case PA7_ACK_HIGH: case PA7_ENTRY:
        return RADIO_BOOT_STAGE_ESCAPE;
    case FEATURES: return RADIO_BOOT_STAGE_FEATURES;
    case SET_BAUD: case BAUD_SETTLE: return RADIO_BOOT_STAGE_UART;
    case EXIT_WAIT: case EXIT_HOLD: return RADIO_BOOT_STAGE_SEND;
    case LINK: return RADIO_BOOT_STAGE_LINK;
    case IDENTITY: return RADIO_BOOT_STAGE_ID;
    default: return RADIO_BOOT_STAGE_TX;
    }
}

static void start_link(radio_boot_task_t *t, uint16_t now, uint16_t limit)
{
    UzenetPlatformLinkPin(0u);
    wait_state(t, LINK, now, limit);
    t->ping = (uint16_t)(now - RB_LINK_PING_FRAMES);
}

static void record_rx(radio_boot_task_t *t, uint8_t b)
{
    if (t->rx_count < 255u) ++t->rx_count;
    t->rx_tail[t->rx_tail_pos] = b;
    t->rx_tail_pos = (uint8_t)((t->rx_tail_pos + 1u) & 15u);
    if (t->rx_tail_count < 16u) ++t->rx_tail_count;
}

static void append_escaped(radio_boot_task_t *t, uint8_t b)
{
    if (b == RB_DELIM || b == RB_ESCAPE) {
        t->bytes[t->length++] = RB_ESCAPE;
        t->bytes[t->length++] = (uint8_t)(b ^ 0x20u);
    } else {
        t->bytes[t->length++] = b;
    }
}

static void send_un(radio_boot_task_t *t, uint8_t type, const uint8_t *payload,
                    uint8_t plen, uint8_t next, uint16_t now, uint16_t limit)
{
    uint8_t crc = crc8_step(0u, type);
    t->length = 0u;
    t->bytes[t->length++] = RB_DELIM;
    append_escaped(t, type);
    for (uint8_t i = 0u; i < plen; ++i) {
        crc = crc8_step(crc, payload[i]);
        append_escaped(t, payload[i]);
    }
    append_escaped(t, crc);
    t->bytes[t->length++] = RB_DELIM;
    t->position = 0u;
    t->next = next;
    wait_state(t, TX, now, limit);
}

static void send_features(radio_boot_task_t *t, uint16_t now)
{
    uint8_t p[2] = { (uint8_t)RB_FEATURES_MASK, (uint8_t)(RB_FEATURES_MASK >> 8) };
    send_un(t, RB_CMD_SET_FEATURES, p, 2u, FEATURES, now, RB_CMD_TIMEOUT);
}

static void send_exit(radio_boot_task_t *t, uint8_t mode, uint8_t exit_result, uint16_t now)
{
    if (exit_result != UZENET_BOOT_OK)
        t->failed_state = t->state;
    t->exit_result = exit_result;
    send_un(t, RB_CMD_EXIT, &mode, 1u, EXIT_WAIT, now, RB_CMD_TIMEOUT);
}

/* Feed one byte into the framed UN RX decoder. Returns type+payload length on
 * a valid CRC-8 packet (stored in t->rx_buf[0..n-1]), or 0 otherwise. */
static uint8_t rx_un_byte(radio_boot_task_t *t, uint8_t b)
{
    if (b == RB_DELIM) {
        uint8_t n = 0u;
        if (t->rx_flags == 1u && t->rx_len >= 2u) {
            uint8_t crc = 0u;
            for (uint8_t i = 0u; i < t->rx_len; ++i) crc = crc8_step(crc, t->rx_buf[i]);
            if (!crc) n = (uint8_t)(t->rx_len - 1u);
        }
        t->rx_flags = 1u;
        t->rx_len = 0u;
        return n;
    }
    if (!(t->rx_flags & 1u) || (t->rx_flags & 4u)) return 0u;
    if (t->rx_flags & 2u) {
        t->rx_flags &= (uint8_t)~2u;
        if (b != 0x5du && b != 0x5eu) { t->rx_flags |= 4u; return 0u; }
        b ^= 0x20u;
    } else if (b == RB_ESCAPE) {
        t->rx_flags |= 2u;
        return 0u;
    }
    if (t->rx_len >= sizeof(t->rx_buf)) { t->rx_flags |= 4u; return 0u; }
    t->rx_buf[t->rx_len++] = b;
    return 0u;
}

void RadioBootBegin(radio_boot_task_t *t, uint8_t operation, uint16_t now,
                    uint16_t frames, uint32_t baud, const uint8_t *rom)
{
    memset(t, 0, sizeof(*t));
    t->operation = operation;
    t->baud = baud;
    t->started = now;
    t->result = UZENET_BOOT_OK;
    if (operation == RADIO_BOOT_LINK) { start_link(t, now, frames); return; }
    if (operation == RADIO_BOOT_IDENTIFY) {
        UzenetPlatformLinkPin(0u);
        t->bytes[0] = UZENET_CMD_ROM_IDENTIFY;
        memcpy(t->bytes + 1u, rom, 8u);
        t->bytes[9] = UZENET_CMD_SET_AUTO_FILTER;
        t->bytes[10] = t->bytes[11] = 0u;
        t->bytes[12] = UZENET_CMD_CHECK_RSVP;
        t->bytes[13] = 0u;
        t->length = 14u;
        t->next = IDENTITY;
        wait_state(t, TX, now, frames);
        return;
    }
    /* RADIO_BOOT_START, RADIO_BOOT_RESUME, and RADIO_BOOT_BAUD use a binary PA7 session. */
    UzenetPlatformLinkPin(0u);
    UzenetPlatformUartFlushRx();
    wait_state(t, PA7_ARM, now, RB_PA7_ACK_TIMEOUT);
    t->ping = now;
}

uint8_t RadioBootPoll(radio_boot_task_t *t, uint16_t now)
{
    uint8_t expired = (uint16_t)(now - t->since) >= t->limit;
    if (t->state == DONE) return 1u;

    if (t->state == PA7_ARM) {
        for (uint8_t n = 0u; n < 16u; ++n) if (UzenetPlatformUartGet() < 0) break;
        if (!UzenetPlatformLinkPinRead()) {
            t->ping = now;
        } else if ((uint16_t)(now - t->ping) >= RB_PA7_ARM_FRAMES) {
            UzenetPlatformLinkPin(1u);
            wait_state(t, PA7_PULSE, now, RB_PA7_PULSE_FRAMES);
            return 0u;
        }
        if (expired) finish(t, UZENET_BOOT_BAUD_FAILED);
        return t->state == DONE;
    }
    if (t->state == PA7_PULSE) {
        if (expired) {
            UzenetPlatformLinkPin(0u);
            wait_state(t, PA7_ACK_LOW, now, RB_PA7_ACK_TIMEOUT);
        }
        return 0u;
    }
    if (t->state == PA7_ACK_LOW) {
        if (!UzenetPlatformLinkPinRead()) {
            wait_state(t, PA7_ACK_HIGH, now, 30u);
        } else if (expired) {
            finish(t, UZENET_BOOT_BAUD_FAILED);
        }
        return t->state == DONE;
    }
    if (t->state == PA7_ACK_HIGH) {
        if (UzenetPlatformLinkPinRead()) {
            UzenetPlatformUartFlushRx();
            UzenetPlatformLinkPin(1u); /* assert AVR READY for UN_ENTERED */
            wait_state(t, PA7_ENTRY, now, RB_CMD_TIMEOUT);
        } else if (expired) {
            finish(t, UZENET_BOOT_BAUD_FAILED);
        }
        return t->state == DONE;
    }
    if (t->state == BAUD_SETTLE) {
        if (expired) {
            UzenetPlatformUartReopen(t->baud);
            UzenetPlatformUartFlushRx();
            send_exit(t, 1u, UZENET_BOOT_OK, now);
        }
        return 0u;
    }
    if (t->state == EXIT_HOLD) {
        if (expired) {
            UzenetPlatformLinkPin(0u);
            UzenetPlatformUartFlushRx();
            if (t->exit_result != UZENET_BOOT_OK) {
                finish(t, t->exit_result);
            } else {
                start_link(t, now, t->operation == RADIO_BOOT_BAUD ? 300u :
                                   t->operation == RADIO_BOOT_START ? 900u : 1800u);
            }
        }
        return t->state == DONE;
    }
    if (t->state == TX) {
        if (UzenetPlatformUartTryPut(t->bytes[t->position])) {
            if (++t->position == t->length) wait_state(t, t->next, now, t->limit);
        } else if (expired) {
            finish(t, UZENET_BOOT_SEND_FAILED);
        }
        return t->state == DONE;
    }

    if (t->state == LINK) {
        link_pulse(t, now);
        if ((uint16_t)(now - t->ping) >= RB_LINK_PING_FRAMES) {
            if (UzenetPlatformUartTryPut(UZENET_CMD_LINK_PING)) t->ping = now;
        }
    }

    for (uint8_t count = 0u; count < 16u; ++count) {
        int16_t r = UzenetPlatformUartGet();
        if (r < 0) break;
        uint8_t b = (uint8_t)r;
        record_rx(t, b);
        if (t->state == LINK) {
            if (b == UZENET_EVT_LINK_PONG) { finish(t, UZENET_BOOT_OK); return 1u; }
            continue;
        }
        if (t->state == IDENTITY) {
            if (!t->received && b != UZENET_EVT_RSVP_RESULT) continue;
            t->bytes[t->received++] = b;
            if (t->received == 10u) { finish(t, UZENET_BOOT_OK); return 1u; }
            continue;
        }
        uint8_t n = rx_un_byte(t, b);
        if (!n) continue;
        uint8_t type = t->rx_buf[0];

        if (t->state == PA7_ENTRY) {
            if (type == RB_RSP_ENTERED && n == 11u &&
                t->rx_buf[1] == 'U' && t->rx_buf[2] == 'N' && t->rx_buf[3] == RB_PROTO_VER) {
                if (t->operation == RADIO_BOOT_START || t->operation == RADIO_BOOT_RESUME) {
                    uint8_t action = 1u;
                    send_un(t, RB_CMD_LINK_CTRL, &action, 1u, LINK_CHECK, now, RB_CMD_TIMEOUT);
                } else {
                    send_features(t, now);
                }
                return 0u;
            }
        } else if (t->state == LINK_CHECK) {
            if (type == RB_RSP_LINK_CTRL && n == 9u) {
                uint8_t saved = t->rx_buf[1];
                uint8_t wifi = t->rx_buf[3];
                t->link_status = wifi ? '2' : '5';
                t->link_mode = saved ? '1' : '0';
                if (!saved) { send_exit(t, 0u, UZENET_BOOT_NOT_SET_UP, now); return 0u; }
                if (!wifi && t->operation == RADIO_BOOT_RESUME) {
                    send_exit(t, 0u, UZENET_BOOT_NO_WIFI, now);
                    return 0u;
                }
                send_features(t, now);
                return 0u;
            }
            if (type == RB_RSP_ERROR) {
                /* Older/minimal response: proceed directly to feature mask. */
                send_features(t, now);
                return 0u;
            }
        } else if (t->state == FEATURES) {
            if (type == RB_RSP_SET_FEATURES && n == 3u) {
                if (t->operation == RADIO_BOOT_BAUD) {
                    uint8_t p[4] = {
                        (uint8_t)t->baud, (uint8_t)(t->baud >> 8),
                        (uint8_t)(t->baud >> 16), (uint8_t)(t->baud >> 24)
                    };
                    send_un(t, RB_CMD_SET_BAUD, p, 4u, SET_BAUD, now, RB_CMD_TIMEOUT);
                } else {
                    send_exit(t, 1u, UZENET_BOOT_OK, now);
                }
                return 0u;
            }
            if (type == RB_RSP_ERROR) {
                t->rejected = 1u;
                send_exit(t, 0u, UZENET_BOOT_BAD_REPLY, now);
                return 0u;
            }
        } else if (t->state == SET_BAUD) {
            if (type == RB_RSP_SET_BAUD && n == 6u) {
                wait_state(t, BAUD_SETTLE, now, RB_BAUD_SETTLE);
                return 0u;
            }
            if (type == RB_RSP_ERROR) {
                t->rejected = 1u;
                send_exit(t, 0u, UZENET_BOOT_BAUD_FAILED, now);
                return 0u;
            }
        } else if (t->state == EXIT_WAIT) {
            if (type == RB_RSP_EXIT && n == 1u) {
                /* Hold PA7 low for 1 frame so ESP completes un_exit_locked(). */
                wait_state(t, EXIT_HOLD, now, 1u);
                return 0u;
            }
            if (type == RB_RSP_ERROR) {
                t->rejected = 1u;
                finish(t, t->exit_result != UZENET_BOOT_OK ? t->exit_result : UZENET_BOOT_LINK_FAILED);
                return 1u;
            }
        }
    }

    if (expired) {
        if (t->state == LINK_CHECK) {
            send_features(t, now);
        } else if (t->state == EXIT_WAIT && t->exit_result != UZENET_BOOT_OK) {
            finish(t, t->exit_result);
        } else {
            finish(t, t->state == LINK ? UZENET_BOOT_NO_LINK :
                      (t->state == IDENTITY || t->state == FEATURES) ? UZENET_BOOT_BAD_REPLY :
                      UZENET_BOOT_BAUD_FAILED);
        }
    }
    return t->state == DONE;
}
