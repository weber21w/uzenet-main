/* Uzenet UART-v4 deterministic 2-player lockstep adapter for Tank Fu:
 * - Online UzeNet (Room/TLS) and SoftAP LAN play (AT+UNROOM=<mode>,<slot>)
 * - Binary PA7 entry (9600 bps with cold-boot retries and 115200 bps fallback)
 * - Live UN_SET_BAUD(149148, max_batch=12) with 115200 and entry-baud fallback
 * - PD1 idle-high TX guard before disabling USART0
 * - Warm UM_CANCEL session reuse across online matches
 * - UE_NOT_READY / LAN-host wait retries for UM_START
 * - 1-byte/seat redundant deferred lockstep (UM_EXCHANGE) + UM_AUTO_DELAY|4
 * - UzeNet player name lookup (UM_NAME_GET) + UM_BARRIER + UM_CHECK
 * - UM_STATUS_TEXT v2 failure diagnostics
 * Shared transport sources: uzenet-main/custom-firmware (GPL-3.0-or-later). */

#include "tankfu_net.h"
#include "un_minimal.h"
#include <string.h>

#ifdef TF_NET_HOST_TEST
#include "host_platform.h"
#define TF_PROGMEM
#define tf_pgm_byte(p) (*(const uint8_t *)(p))
#define tf_memcpy_P memcpy
#else
#include <uzebox.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(tankfu_rom_identity, TANKFU_ROM_ID, TANKFU_ROM_BUILD);
#define TF_PROGMEM PROGMEM
#define tf_pgm_byte(p) pgm_read_byte(p)
#define tf_memcpy_P memcpy_P
#endif

#include "un_cancel.h"

#define TF_UBRR_9600   0u   /* UBRR0H=1, UBRR0L=116 (372 => 9622 bps, +0.2%) */
#define TF_UBRR_149148 23u  /* 28636360 / (8 * 24) = 149147.7 bps */
#define TF_UBRR_115200 30u  /* 28636360 / (8 * 31) = 115469.2 bps */

#define TF_STATUS_COLS 26u
#define TF_STATUS_ROWS 2u
#define TF_STATUS_MAX  33u

enum {
    TF_SUB_NONE = 0,
    TF_SUB_BAUD_FAST,
    TF_SUB_BAUD_FALL,
    TF_SUB_BAUD_SETTLE,
    TF_SUB_START_RETRY,
    TF_SUB_FAIL_STATUS
};

#define TF_F_UART_ON      0x01u
#define TF_F_ENTRY_115200 0x02u
#define TF_F_NO_STATUS    0x04u
#define TF_F_WANT_STATUS  0x08u
#define TF_F_HAS_STATUS   0x10u
#define TF_F_BAUD_DONE    0x20u

static struct {
    UnMinimal serial;
    uint8_t request[26];
    char status[TF_STATUS_MAX + 1u];
    uint8_t handles[2][3];
    char names[2][TF_NAME_MAX + 1u];
    uint32_t compatibility;
    uint32_t seed;
    uint32_t check_frame;
    uint32_t check_hash;
    uint16_t sent_at;
    uint16_t started;
    uint16_t name_at;
    uint8_t phase;
    uint8_t seat;
    uint8_t op;
    uint8_t ubrr;
    uint8_t sub;
    uint8_t error;
    uint8_t entry_tries;
    uint8_t last_sphase;
    uint8_t st_off;
    uint8_t flags;
    uint8_t name_seat;
    uint8_t tx_pad;
    uint8_t want_send;
    uint8_t pads[2];
    uint8_t have_pads;
    uint8_t check_due;
    uint8_t lan_mode;
    uint8_t lan_slot;
    uint8_t at_ok_match;
    uint8_t at_err_match;
    uint8_t at_sent;
    uint8_t at_tries;
} tf_net;

static uint8_t tf_saved_ubrr;
static uint8_t tf_has_saved_ubrr;
static uint8_t tf_status_rev;

#ifndef TF_NET_HOST_TEST
static uint16_t tf_now(void) { return (uint16_t)(GetVsyncCounter() * 17u); }

uint8_t um_write(uint8_t b) { return UartSendChar(b) == 0; }

static void tf_uart_cfg(uint8_t ubrr, uint8_t enable_rxtx) {
    /* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
     * sees a low break during PA7 entry or baud switch. */
    PORTD |= _BV(PD1);
    DDRD |= _BV(PD1);
    UCSR0B = 0;
    while (UCSR0A & _BV(RXC0)) {
        uint8_t discard = UDR0;
        (void)discard;
    }
    UCSR0A = _BV(U2X0);
    UBRR0H = (uint8_t)!ubrr;
    UBRR0L = ubrr ? ubrr : 116u;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    InitUartRxBuffer();
    InitUartTxBuffer();
    uart_rx_faults = 0;
    if (enable_rxtx) {
        UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    }
}

static void tf_esp_reset(void) {
    /* Release PA7 before asserting ESP reset so GPIO0 stays high. */
    PORTA &= (uint8_t)~_BV(PA7);
    DDRA &= (uint8_t)~_BV(PA7);
    PORTD |= _BV(PD1);
    DDRD |= _BV(PD1);
    UCSR0B = 0;
    PORTD &= (uint8_t)~_BV(PD3);
    DDRD |= _BV(PD3);
    WaitVsync(2);
    DDRD &= (uint8_t)~_BV(PD3);
}

static uint8_t tf_rx_empty(void) { return IsUartRxBufferEmpty(); }
static int16_t tf_rx_read(void) { return UartReadChar(); }

static void tf_flow(void) {
    /* Never cli() across UartUnreadCount()/um_flow(): TIMER1_COMPA_vect only
     * tolerates 5 cycles of HSYNC/VSYNC jitter. uart_rx_head is an atomic u8
     * read, the UART=3 ISR never touches PA7, and um_flow() uses atomic bit ops. */
    if (tf_net.sub == TF_SUB_BAUD_SETTLE) {
        um_flow(&tf_net.serial, 0u);
    } else {
        uint8_t unread = UartUnreadCount();
        uint8_t free_b = (unread < 63u) ? (uint8_t)(63u - unread) : 0u;
        um_flow(&tf_net.serial, free_b);
    }
}
#endif

static void tf_apply_uart(uint8_t ubrr, uint8_t enable_rxtx) {
    tf_uart_cfg(ubrr, enable_rxtx);
    if (enable_rxtx) tf_net.flags |= TF_F_UART_ON;
    else tf_net.flags &= (uint8_t)~TF_F_UART_ON;
}

static void tf_reset_esp(void) {
    tf_esp_reset();
    tf_net.flags &= (uint8_t)~TF_F_UART_ON;
}

static uint8_t tf_sanitize_char(uint8_t c) {
    if (c >= 'a' && c <= 'z') return (uint8_t)(c - 32u);
    if (c == '\n') return '\n';
    if (c >= 32u && c <= 95u) return c;
    return ' ';
}

static const char tf_str_at_unroom[] TF_PROGMEM = "AT+UNROOM=";
static const char tf_str_ok[] TF_PROGMEM = "OK\r\n";
static const char tf_str_err[] TF_PROGMEM = "ERROR\r\n";
static const char tf_str_unroom_unsup[] TF_PROGMEM = "LAN UNROOM UNSUPPORTED";
static const char tf_str_no_at[] TF_PROGMEM = "NO ESP AT RESPONSE";
static const char tf_str_player_pfx[] TF_PROGMEM = "PLAYER ";
static const char tf_str_rom_id[] TF_PROGMEM = TANKFU_ROM_ID;

static void tf_store_player_name(uint8_t seat, const uint8_t *src, uint8_t len) {
    uint8_t nlen = 0u;
    for (uint8_t i = 0u; i < len && nlen < TF_NAME_MAX; ++i) {
        uint8_t c = tf_sanitize_char(src[i]);
        if (c == '\n') c = ' ';
        tf_net.names[seat][nlen++] = (char)c;
    }
    while (nlen && tf_net.names[seat][nlen - 1u] == ' ') --nlen;
    if (nlen) {
        tf_net.names[seat][nlen] = '\0';
    }

    /* Keep distinct P1 / P2 HUD labels when ESP has only default "PLAYER N". */
    if (len >= 7u) {
        uint8_t is_def = 1u;
        for (uint8_t i = 0u; i < 7u; ++i) {
            if (src[i] != tf_pgm_byte(&tf_str_player_pfx[i])) { is_def = 0u; break; }
        }
        if (is_def) return;
    }
    uint8_t out = 0u;
    for (uint8_t i = 0u; i < len && out < 3u; ++i) {
        uint8_t c = src[i];
        if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            tf_net.handles[seat][out++] = c;
        }
    }
    if (!out) return;
    while (out < 3u) tf_net.handles[seat][out++] = ' ';
}

static void tf_fail_final(uint8_t code) {
    tf_net.error = code;
    tf_net.sub = TF_SUB_NONE;
    um_abort(&tf_net.serial);
    tf_saved_ubrr = 0u;
    tf_has_saved_ubrr = 0u;
    um_session_reusable = 0u;
    tf_net.phase = TF_NET_ERROR;
}

static void tf_fail_with_status(uint8_t code) {
    if (tf_net.phase == TF_NET_ERROR) return;
    if (tf_net.serial.phase == UM_READY && !(tf_net.flags & TF_F_NO_STATUS) &&
        tf_net.sub != TF_SUB_FAIL_STATUS && !uart_rx_faults &&
        !tf_net.serial.pending && !tf_net.serial.length) {
        tf_net.error = code;
        tf_net.status[0] = '\0';
        tf_net.flags &= (uint8_t)~TF_F_HAS_STATUS;
        tf_net.flags |= TF_F_WANT_STATUS;
        tf_net.st_off = 0u;
        tf_net.sub = TF_SUB_FAIL_STATUS;
        tf_net.sent_at = tf_now();
        return;
    }
    tf_fail_final(code);
}

static uint8_t tf_request(uint8_t op, const uint8_t *args, uint8_t count) {
    if (tf_net.serial.pending || tf_net.serial.length) return 0u;
    tf_net.request[2] = op;
    if (count && args != tf_net.request + 3) {
        memcpy(tf_net.request + 3, args, count);
    }
    if (!um_request(&tf_net.serial, tf_net.request, count)) return 0u;
    tf_net.op = op;
    tf_net.sent_at = tf_net.serial.since = tf_now();
    return 1u;
}

static uint8_t tf_send_start(void) {
    uint8_t p[21];
    tf_memcpy_P(p, tf_str_rom_id, 8u);
    uint32_t compat = tf_net.compatibility;
    for (uint8_t i = 0u; i < 4u; ++i) p[8u + i] = (uint8_t)(compat >> (8u * i));
    memset(p + 12u, 0, 4u);            /* Room 0: public automatch / LAN room */
    p[16] = 1u;                        /* 1 local seat */
    p[17] = 2u;                        /* 2 total seats */
    p[18] = (uint8_t)(1u | 0x80u | UM_DEFER); /* 1 byte/seat, redundant, deferred */
    p[19] = (uint8_t)(UM_AUTO_DELAY | 4u);    /* auto initial delay up to 4 frames */
    p[20] = 0u;                        /* lockstep: 0 rollback window */
    return tf_request(UM_START, p, 21u);
}

static uint8_t tf_send_status_text(void) {
    uint8_t p[4] = {
        TF_STATUS_COLS,
        TF_STATUS_ROWS,
        (uint8_t)(UM_TXT_WAIT_OPPONENT | UM_TXT_PREFER_NAME | UM_TXT_SHOW_CODE),
        tf_net.st_off
    };
    return tf_request(UM_STATUS_TEXT, p, 4u);
}

static uint8_t tf_start_baud(uint8_t tier) {
    uint32_t baud = (tier == 0u) ? 149148UL : 115200UL;
    uint8_t sub   = (tier == 0u) ? TF_SUB_BAUD_FAST : TF_SUB_BAUD_FALL;
    if (!um_set_baud(&tf_net.serial, tf_net.request, baud)) return 0u;
    tf_net.sub = sub;
    tf_net.sent_at = tf_net.serial.since = tf_now();
    return 1u;
}

/* Arm ESP SoftAP LAN room before PA7 binary entry: AT+UNROOM=<mode>,<slot>\r\n */
static void tf_send_at_unroom(uint16_t time) {
    for (uint8_t i = 0u; i < 10u; ++i) (void)um_write(tf_pgm_byte(&tf_str_at_unroom[i]));
    (void)um_write((uint8_t)('0' + tf_net.lan_mode));
    (void)um_write(',');
    (void)um_write((uint8_t)('0' + tf_net.lan_slot));
    (void)um_write('\r');
    (void)um_write('\n');
    tf_net.at_ok_match = 0u;
    tf_net.at_err_match = 0u;
    tf_net.at_sent = 1u;
    tf_net.sent_at = time;
}

static uint8_t tf_match_token_P(uint8_t *state, uint8_t byte, const char *tok, uint8_t len) {
    if (byte == tf_pgm_byte(&tok[*state])) {
        (*state)++;
        if (*state == len) {
            *state = 0u;
            return 1u;
        }
    } else {
        *state = (byte == tf_pgm_byte(&tok[0])) ? 1u : 0u;
    }
    return 0u;
}

static __attribute__((noinline)) void tf_poll_at_unroom(uint16_t time) {
    if (!tf_net.at_sent) {
        tf_send_at_unroom(time);
        return;
    }
    for (uint8_t budget = 64u; budget && !tf_rx_empty(); --budget) {
        int16_t r = tf_rx_read();
        if (r < 0) break;
        uint8_t b = (uint8_t)r;
        if (tf_match_token_P(&tf_net.at_ok_match, b, tf_str_ok, 4u)) {
            /* LAN room armed! Enter PA7 binary session at this same baud. */
            if (tf_net.ubrr == TF_UBRR_115200) tf_net.flags |= TF_F_ENTRY_115200;
            else tf_net.flags &= (uint8_t)~TF_F_ENTRY_115200;
            tf_apply_uart(tf_net.ubrr, 0u);
            um_start(&tf_net.serial, time, 13u, 3u);
            tf_net.last_sphase = tf_net.serial.phase;
            tf_net.phase = TF_NET_ENTER;
            return;
        }
        if (tf_match_token_P(&tf_net.at_err_match, b, tf_str_err, 7u)) {
            tf_memcpy_P(tf_net.status, tf_str_unroom_unsup, 23u);
            tf_net.flags |= TF_F_HAS_STATUS;
            tf_fail_final(25u);
            return;
        }
    }
    if ((uint16_t)(time - tf_net.sent_at) >= 400u) {
        tf_net.at_tries++;
        if (tf_net.at_tries >= 10u) {
            tf_memcpy_P(tf_net.status, tf_str_no_at, 19u);
            tf_net.flags |= TF_F_HAS_STATUS;
            tf_fail_final(25u);
            return;
        }
        tf_net.ubrr = (tf_net.ubrr == TF_UBRR_9600) ? TF_UBRR_115200 : TF_UBRR_9600;
        tf_apply_uart(tf_net.ubrr, 1u);
        tf_send_at_unroom(time);
    }
}

static void tf_handle_status_text(uint8_t status, uint8_t n, const uint8_t *v) {
    if ((status & UM_OK) && n >= 7u && v[6] == tf_net.st_off) {
        uint8_t total = (v[5] > TF_STATUS_MAX) ? TF_STATUS_MAX : v[5];
        uint8_t chunk = (uint8_t)(n - 7u);
        uint8_t off = tf_net.st_off;
        for (uint8_t i = 0u; i < chunk && off < total; ++i) {
            tf_net.status[off++] = (char)tf_sanitize_char(v[7u + i]);
        }
        tf_net.status[off] = '\0';
        if (chunk && off < total) {
            tf_net.st_off = off;
            tf_net.flags |= TF_F_WANT_STATUS;
            return;
        }
        tf_net.st_off = 0u;
        tf_net.flags &= (uint8_t)~TF_F_WANT_STATUS;
        if (tf_net.status[0]) {
            tf_net.flags |= TF_F_HAS_STATUS;
            tf_status_rev++;
        }
    } else {
        tf_net.flags |= TF_F_NO_STATUS;
        tf_net.flags &= (uint8_t)~TF_F_WANT_STATUS;
        tf_net.st_off = 0u;
    }
    if (tf_net.sub == TF_SUB_FAIL_STATUS) tf_fail_final(tf_net.error);
}

static __attribute__((noinline)) void tf_accept(uint8_t n) {
    const uint8_t *v = tf_net.serial.rx.data;
    if (tf_net.sub == TF_SUB_BAUD_FAST || tf_net.sub == TF_SUB_BAUD_FALL) {
        if (n == 6u && v[0] == UN_SET_BAUD_REPLY) {
            tf_net.ubrr = (tf_net.sub == TF_SUB_BAUD_FAST) ? TF_UBRR_149148 : TF_UBRR_115200;
            tf_net.sub = TF_SUB_BAUD_SETTLE;
            tf_net.sent_at = tf_now();
            tf_flow();
            return;
        }
        if (n == 3u && v[0] == UN_ERROR && v[1] == UN_SET_BAUD) {
            if (tf_net.sub == TF_SUB_BAUD_FAST) {
                if (!tf_start_baud(1u)) tf_fail_final(23u);
                return;
            }
            /* Older firmware or emulators without UN_SET_BAUD stay on the
             * working entry baud (9600 or 115200) instead of failing. */
            tf_net.sub = TF_SUB_NONE;
            tf_net.flags |= TF_F_BAUD_DONE;
            return;
        }
        if (n == 11u && v[0] == 0x80u) return;
        tf_fail_final(23u);
        return;
    }
    if (n == 11u && v[0] == 0x80u) return;
    if (n < 3u || v[0] != UM_REPLY) {
        if (tf_net.sub == TF_SUB_FAIL_STATUS) tf_fail_final(tf_net.error);
        else tf_fail_final(24u);
        return;
    }

    uint8_t status = (uint8_t)(v[2] & (uint8_t)~UM_OOB);
    if (tf_net.op == UM_STATUS_TEXT) {
        tf_handle_status_text(status, n, v);
        return;
    }
    if (status & (UM_ERROR | UM_REPAIR)) {
        uint8_t code = ((status & UM_ERROR) && n == 4u && v[3]) ? v[3] : 24u;
        uint8_t retryable_start = (code == 3u) || (tf_net.lan_mode != 0u && code == 4u);
        if ((tf_net.op == UM_START || tf_net.op == UM_POLL) &&
            (status & UM_ERROR) && retryable_start &&
            (uint16_t)(tf_now() - tf_net.started) < 30000u) {
            tf_net.sub = TF_SUB_START_RETRY;
            tf_net.sent_at = tf_now();
            if (!tf_net.lan_mode && !(tf_net.flags & TF_F_NO_STATUS)) {
                tf_net.st_off = 0u;
                tf_net.flags |= TF_F_WANT_STATUS;
            }
            return;
        }
        if (tf_net.op == UM_NAME_GET) {
            /* Graceful fallback if name lookup is unsupported. */
            tf_net.phase = TF_NET_FENCE;
            return;
        }
        tf_fail_with_status(code);
        return;
    }
    if (!(status & UM_OK)) {
        if (status || n != 3u) {
            tf_fail_final(24u);
            return;
        }
        if (tf_net.op == UM_NAME_GET) {
            tf_net.sent_at = tf_now();
        }
        return;
    }

    switch (tf_net.op) {
    case UM_START:
    case UM_POLL:
        if (n != 10u || (v[3] != 1u && v[3] != 2u) || v[4] != 3u || v[5] != 1u) {
            tf_fail_final(24u);
            break;
        }
        tf_net.seat = (uint8_t)(v[3] - 1u);
        tf_net.seed = (uint32_t)v[6] |
                      ((uint32_t)v[7] << 8) |
                      ((uint32_t)v[8] << 16) |
                      ((uint32_t)v[9] << 24);
        tf_net.sub = TF_SUB_NONE;
        tf_net.flags &= (uint8_t)~(TF_F_WANT_STATUS | TF_F_HAS_STATUS);
        tf_net.name_seat = 0u;
        tf_net.name_at = tf_now();
        tf_net.phase = TF_NET_NAMES;
        break;
    case UM_NAME_GET:
        if (n >= 6u && v[3] == tf_net.name_seat && v[5] == 0u) {
            tf_store_player_name(tf_net.name_seat, v + 6u, (uint8_t)(n - 6u));
        }
        tf_net.name_seat++;
        if (tf_net.name_seat >= 2u) {
            tf_net.phase = TF_NET_FENCE;
        }
        break;
    case UM_BARRIER:
        if (n != 3u) {
            tf_fail_final(24u);
            break;
        }
        tf_net.phase = TF_NET_PLAY;
        break;
    case UM_EXCHANGE:
        if (n != 5u || tf_net.have_pads) {
            tf_fail_final(24u);
            break;
        }
        tf_net.pads[0] = v[3];
        tf_net.pads[1] = v[4];
        tf_net.have_pads = 1u;
        tf_net.want_send = 0u;
        break;
    case UM_CHECK:
        if (n != 3u) {
            tf_fail_final(24u);
            break;
        }
        tf_net.check_due = 0u;
        break;
    default:
        tf_fail_final(24u);
        break;
    }
}

static void tf_retry_cold_entry(uint16_t time, uint8_t baud_mismatch) {
    tf_net.entry_tries++;
    if (baud_mismatch && !tf_net.lan_mode) {
        tf_net.flags ^= TF_F_ENTRY_115200;
        tf_reset_esp();
    }
    tf_net.ubrr = (tf_net.flags & TF_F_ENTRY_115200) ? TF_UBRR_115200 : TF_UBRR_9600;
    tf_apply_uart(tf_net.ubrr, 0u);
    um_start(&tf_net.serial, time, 13u, 3u);
    tf_net.last_sphase = tf_net.serial.phase;
}

void tf_net_begin_mode(uint32_t compatibility, uint8_t lan_mode, uint8_t lan_slot) {
#ifndef TF_NET_HOST_TEST
    UZENET_ROM_IDENTITY_KEEP(tankfu_rom_identity);
#endif
    if (lan_mode > TF_LAN_AUTO) lan_mode = TF_LAN_OFF;
    if (lan_slot > 9u) lan_slot = 0u;

    uint8_t was_reusable = um_session_reusable;
    uint8_t reuse = (!lan_mode && was_reusable && tf_has_saved_ubrr) ? 1u : 0u;
    uint8_t reuse_ubrr = tf_saved_ubrr;

    if (lan_mode && was_reusable) {
        /* Exit any warm online PA7 session cleanly before sending AT+UNROOM. */
        tf_reset_esp();
        um_session_reusable = 0u;
        tf_saved_ubrr = 0u;
        tf_has_saved_ubrr = 0u;
    }

    memset(&tf_net, 0, sizeof(tf_net));
    tf_net.handles[0][0] = 'P'; tf_net.handles[0][1] = '1'; tf_net.handles[0][2] = ' ';
    tf_net.handles[1][0] = 'P'; tf_net.handles[1][1] = '2'; tf_net.handles[1][2] = ' ';
    tf_memcpy_P(tf_net.names[0], tf_str_player_pfx, 7u);
    tf_net.names[0][7] = '1'; tf_net.names[0][8] = '\0';
    tf_memcpy_P(tf_net.names[1], tf_str_player_pfx, 7u);
    tf_net.names[1][7] = '2'; tf_net.names[1][8] = '\0';
    tf_net.compatibility = compatibility;
    tf_net.lan_mode = lan_mode;
    tf_net.lan_slot = lan_slot;
    tf_net.started = tf_now();

    if (lan_mode != TF_LAN_OFF) {
        um_session_reusable = 0u;
        tf_saved_ubrr = 0u;
        tf_has_saved_ubrr = 0u;
        tf_net.ubrr = TF_UBRR_9600;
        tf_net.phase = TF_NET_AT_UNROOM;
        tf_apply_uart(TF_UBRR_9600, 1u);
        tf_send_at_unroom(tf_net.started);
        return;
    }

    tf_net.phase = TF_NET_ENTER;
    if (reuse && (reuse_ubrr == TF_UBRR_149148 || reuse_ubrr == TF_UBRR_115200 || reuse_ubrr == TF_UBRR_9600)) {
        tf_net.ubrr = reuse_ubrr;
        tf_net.flags = TF_F_BAUD_DONE;
        tf_apply_uart(reuse_ubrr, 1u);
        um_reconnect(&tf_net.serial, tf_net.started, 13u, 3u);
    } else {
        um_session_reusable = 0u;
        tf_saved_ubrr = 0u;
        tf_has_saved_ubrr = 0u;
        tf_net.ubrr = TF_UBRR_9600;
        tf_apply_uart(TF_UBRR_9600, 0u);
        um_start(&tf_net.serial, tf_net.started, 13u, 3u);
    }
    tf_net.last_sphase = tf_net.serial.phase;
}

void tf_net_begin(uint32_t compatibility) {
    tf_net_begin_mode(compatibility, TF_LAN_OFF, 0u);
}

void tf_net_poll(void) {
    if (!tf_net.phase || tf_net.phase == TF_NET_ERROR) return;
    uint16_t time = tf_now();

    if (tf_net.phase == TF_NET_AT_UNROOM) {
        tf_poll_at_unroom(time);
        return;
    }

    if (tf_net.sub == TF_SUB_BAUD_SETTLE) {
        tf_flow();
        if ((uint16_t)(time - tf_net.sent_at) >= 34u) {
            tf_apply_uart(tf_net.ubrr, 1u);
            tf_net.sub = TF_SUB_NONE;
            tf_net.flags |= TF_F_BAUD_DONE;
            tf_flow();
        }
        return;
    }

    tf_flow();
    um_poll(&tf_net.serial, time, 24u);

    if (tf_net.phase == TF_NET_ENTER && !(tf_net.flags & TF_F_UART_ON) &&
        tf_net.serial.phase >= UM_LOW_ACK && tf_net.serial.phase <= UM_READY) {
        tf_apply_uart((tf_net.flags & TF_F_ENTRY_115200) ? TF_UBRR_115200 : TF_UBRR_9600, 1u);
    }

    for (uint8_t budget = 64u; budget && !tf_rx_empty(); --budget) {
        int16_t b = tf_rx_read();
        if (b < 0) break;
        uint8_t n = um_byte(&tf_net.serial, (uint8_t)b);
        if (n) tf_accept(n);
        if (tf_net.phase == TF_NET_ERROR || tf_net.sub == TF_SUB_BAUD_SETTLE) return;
    }
    tf_flow();
    time = tf_now();

    if (uart_rx_faults || tf_net.serial.phase == UM_FAULT) {
        if (tf_net.phase == TF_NET_ENTER && !(tf_net.flags & TF_F_BAUD_DONE) &&
            tf_net.sub == TF_SUB_NONE && tf_net.entry_tries < 5u) {
            tf_retry_cold_entry(time, (uint8_t)(uart_rx_faults || tf_net.last_sphase >= UM_ENTRY));
            return;
        }
        if (tf_net.sub == TF_SUB_FAIL_STATUS) tf_fail_final(tf_net.error);
        else tf_fail_final(21u);
        return;
    }
    tf_net.last_sphase = tf_net.serial.phase;

    if (tf_net.sub == TF_SUB_FAIL_STATUS && (uint16_t)(time - tf_net.sent_at) >= 600u) {
        tf_fail_final(tf_net.error);
        return;
    }

    if (tf_net.serial.pending) {
        if (tf_net.serial.length) um_poll(&tf_net.serial, time, 24u);
        if (tf_net.sub == TF_SUB_BAUD_FAST && (uint16_t)(time - tf_net.sent_at) >= 750u) {
            tf_net.serial.pending = tf_net.serial.length = 0u;
            if (!tf_start_baud(1u)) tf_fail_final(23u);
            return;
        }
        if (tf_net.sub == TF_SUB_BAUD_FALL && (uint16_t)(time - tf_net.sent_at) >= 2000u) {
            tf_net.serial.pending = tf_net.serial.length = 0u;
            tf_net.sub = TF_SUB_NONE;
            tf_net.flags |= TF_F_BAUD_DONE;
            return;
        }
        if (tf_net.phase != TF_NET_MATCH) {
            uint16_t limit = (tf_net.phase == TF_NET_PLAY || tf_net.phase == TF_NET_FENCE) ? 15000u : 5000u;
            if ((uint16_t)(time - tf_net.sent_at) > limit) {
                if (tf_net.sub == TF_SUB_FAIL_STATUS) tf_fail_final(tf_net.error);
                else tf_fail_with_status(22u);
                return;
            }
        }
        if ((uint16_t)(time - tf_net.serial.since) >= 250u && um_retry(&tf_net.serial)) {
            tf_net.serial.since = time;
        }
        return;
    }

    if (tf_net.serial.length || tf_net.serial.phase != UM_READY) return;

    if (tf_net.sub == TF_SUB_FAIL_STATUS) {
        if (tf_net.flags & TF_F_WANT_STATUS) {
            if (!tf_send_status_text()) tf_fail_final(tf_net.error);
        } else {
            tf_fail_final(tf_net.error);
        }
    } else if (tf_net.phase == TF_NET_ENTER) {
        if (!(tf_net.flags & TF_F_BAUD_DONE)) {
            if (tf_net.sub == TF_SUB_NONE) tf_start_baud(0u);
        } else if (tf_send_start()) {
            tf_net.phase = TF_NET_MATCH;
        }
    } else if (tf_net.phase == TF_NET_MATCH) {
        if ((tf_net.flags & TF_F_WANT_STATUS) && !(tf_net.flags & TF_F_NO_STATUS)) {
            tf_send_status_text();
        } else if (tf_net.sub == TF_SUB_START_RETRY) {
            if ((uint16_t)(time - tf_net.sent_at) >= 350u) {
                tf_net.sub = TF_SUB_NONE;
                tf_send_start();
            }
        } else {
            tf_request(UM_POLL, 0, 0u);
        }
    } else if (tf_net.phase == TF_NET_NAMES) {
        if ((uint16_t)(time - tf_net.name_at) >= 1200u) {
            tf_net.phase = TF_NET_FENCE;
        } else if ((uint16_t)(time - tf_net.sent_at) >= 60u || tf_net.op != UM_NAME_GET) {
            uint8_t args[3] = { tf_net.name_seat, 0u, TF_NAME_MAX };
            tf_request(UM_NAME_GET, args, 3u);
        }
    } else if (tf_net.phase == TF_NET_FENCE) {
        uint8_t label = 1u;
        tf_request(UM_BARRIER, &label, 1u);
    } else if (tf_net.phase == TF_NET_PLAY) {
        if (tf_net.check_due) {
            uint8_t args[8];
            for (uint8_t i = 0u; i < 4u; ++i) {
                args[i] = (uint8_t)(tf_net.check_frame >> (8u * i));
                args[4u + i] = (uint8_t)(tf_net.check_hash >> (8u * i));
            }
            tf_request(UM_CHECK, args, 8u);
        } else if (tf_net.want_send && !tf_net.have_pads) {
            tf_request(UM_EXCHANGE, &tf_net.tx_pad, 1u);
        }
    }

    if (tf_net.serial.length) {
        um_poll(&tf_net.serial, time, 24u);
    }
}

void tf_net_close(void) {
    /* Online sessions attempt warm UM_CANCEL reuse; LAN sessions reset the ESP
     * so AT+UNROOM SoftAP/UrRoomCore stops cleanly and home Wi-Fi is restored. */
    if (!tf_net.lan_mode && tf_net.phase && tf_net.phase != TF_NET_ERROR &&
        (tf_net.flags & TF_F_BAUD_DONE) && tf_net.sub == TF_SUB_NONE &&
        tf_net.serial.phase == UM_READY &&
        (tf_net.ubrr == TF_UBRR_149148 || tf_net.ubrr == TF_UBRR_115200 || tf_net.ubrr == TF_UBRR_9600) &&
#ifdef TF_NET_HOST_TEST
        UM_CANCEL_WAIT(&tf_net.serial, tf_host_free_bytes(), tf_rx_read(), tf_now(), tf_host_wait_frame())
#else
        UM_CANCEL_KERNEL(&tf_net.serial, 63u)
#endif
    ) {
        tf_saved_ubrr = tf_net.ubrr;
        tf_has_saved_ubrr = 1u;
        tf_apply_uart(tf_net.ubrr, 0u);
        tf_net.phase = TF_NET_OFF;
        return;
    }
    tf_saved_ubrr = 0u;
    tf_has_saved_ubrr = 0u;
    um_session_reusable = 0u;
    if (tf_net.phase) {
        um_abort(&tf_net.serial);
        tf_reset_esp();
    }
    tf_apply_uart(TF_UBRR_9600, 0u);
    tf_net.phase = TF_NET_OFF;
}

uint8_t tf_net_phase(void) { return tf_net.phase; }
uint8_t tf_net_seat(void) { return tf_net.seat; }
uint32_t tf_net_seed(void) { return tf_net.seed; }
uint8_t tf_net_error(void) { return tf_net.error; }
uint8_t tf_net_ubrr(void) { return tf_net.ubrr; }
uint8_t tf_net_reusable(void) { return um_session_reusable; }
uint8_t tf_net_lan_mode(void) { return tf_net.lan_mode; }

const char *tf_net_status_text(void) {
    return (tf_net.flags & TF_F_HAS_STATUS) ? tf_net.status : (const char *)0;
}

uint8_t tf_net_status_rev(void) { return tf_status_rev; }

const uint8_t *tf_net_handle(uint8_t seat) {
    return tf_net.handles[seat & 1u];
}

const char *tf_net_name(uint8_t seat) {
    return tf_net.names[seat & 1u];
}

uint8_t tf_net_send_input(uint8_t local_pad) {
    if (tf_net.phase != TF_NET_PLAY || tf_net.have_pads || tf_net.want_send) return 0u;
    tf_net.tx_pad = local_pad;
    tf_net.want_send = 1u;
    return 1u;
}

uint8_t tf_net_take_inputs(uint8_t *p1_pad, uint8_t *p2_pad) {
    if (tf_net.phase != TF_NET_PLAY || !tf_net.have_pads) return 0u;
    *p1_pad = tf_net.pads[0];
    *p2_pad = tf_net.pads[1];
    tf_net.have_pads = 0u;
    return 1u;
}

void tf_net_check(uint32_t frame, uint32_t hash) {
    if (tf_net.phase != TF_NET_PLAY) return;
    tf_net.check_frame = frame;
    tf_net.check_hash = hash;
    tf_net.check_due = 1u;
}
