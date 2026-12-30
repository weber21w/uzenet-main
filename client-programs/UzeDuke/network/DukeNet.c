/*
 * DukeNet.c - UzeNet v4 4-player drop-in lockstep transport for UzeDuke.
 *
 * Combines:
 *   - MegaDoom's 4-seat lockstep UM_EXCHANGE, late-join UM_JOIN snapshots,
 *     and 4-seat UM_DISPLAY_NAME roster
 *   - ArduGolf Patch 26/27's pure-binary PA7 entry (9600 bps with retries +
 *     115200 fallback), live UN_SET_BAUD(894886, max_batch=12) with 149148 &
 *     115200 fallbacks, UE_NOT_READY UM_START retry, UM_STATUS_TEXT v2,
 *     warm UM_CANCEL session reuse, and idle-boundary 0x7E/0xA5 coproc mux!
 */
#include "DukeNet.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "uzenet_rom_identity.h"
#include "../coproc/uzeduke_config.h"
#include "../coproc/duke_coproc.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#else
#include <string.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define memcpy_P memcpy
#endif

UZENET_ROM_IDENTITY_DEFINE(duke_rom_identity, "UZEDUKE1", UZEDUKE_BUILD_NUM);

extern volatile uint16_t g_scanline;
extern uint16_t duke_vblank_counter(void);
extern void     duke_wait_vblank(void);

/* Compat signature: bumped whenever simulation or wire layout changes */
#define DUKE_NET_COMPAT_BYTES 0x44u, 0x55u, 0x4Bu, 0x31u

enum {
    NET_OFF = 0,
    NET_ENTRY,
    NET_BAUD_TURBO,
    NET_BAUD_FAST,
    NET_BAUD_FALL,
    NET_BAUD_SETTLE,
    NET_START,
    NET_START_RETRY,
    NET_IDLE,
    NET_WAIT,
    NET_RUN,
    NET_JOIN,
    NET_NAME,
    NET_STATUS_REQ,
    NET_FAILED
};

static UnMinimal net_serial;
static uint8_t   net_req[26];
static uint8_t   net_setup[25];
static uint8_t   net_phase;
static uint8_t   net_reply;
static uint8_t   net_mask;
static uint8_t   net_upload;
static uint8_t   net_error;
static uint8_t   net_ubrr_code; /* 0=9600, 3=895k, 23=149k, 30=115k */
static uint8_t   net_saved_ubrr;
static uint8_t   net_entry_tries;
static uint8_t   net_entry_115k;
static uint16_t  net_progress;
static uint16_t  net_sent_at;
static uint16_t  net_offset;
static uint16_t  net_total;
static char      net_names[4][12];
static uint8_t   net_name_seat;
static uint8_t   net_name_tried;
static uint8_t   net_name_tick;
static char      net_status_txt[34];

/* Config template: UM_START + "DUKE4NET" + 4-byte compat + 4 zero + min=1 max=4 flags=0x53 delay=2 */
static const uint8_t duke_net_config[25] PROGMEM = {
    0, 0, UM_START, 'D','U','K','E','4','N','E','T',
    DUKE_NET_COMPAT_BYTES, 0, 0, 0, 0, 1, 4, 0x53, 2, 0, 0
};

static uint16_t net_now_ms(void) {
    return (uint16_t)(duke_vblank_counter() * 17u);
}

static uint16_t ubrr_from_code(uint8_t c) {
    return c ? (uint16_t)c : UBRR_9600;
}

static uint8_t vblank_safe(void) {
#ifdef __AVR__
    uint16_t a, b;
    do { a = g_scanline; b = g_scanline; } while (a != b);
    return (a >= VBLANK_LINE || (a >= 9u && a <= 42u)) ? 1u : 0u;
#else
    return 1u;
#endif
}

/* UnMinimal platform hooks */
uint8_t um_write(uint8_t b) {
    duke_uart_tx_u8(b);
    return 1u;
}

void um_drive(uint8_t low) {
#ifdef __AVR__
    PORTA &= (uint8_t)~_BV(PA7);
    if (low) DDRA |= _BV(PA7);
    else     DDRA &= (uint8_t)~_BV(PA7);
#else
    (void)low;
#endif
}

uint8_t um_pin(void) {
#ifdef __AVR__
    return (PINA & _BV(PA7)) != 0u;
#else
    return 1u;
#endif
}

static void net_uart_cfg(uint8_t ubrr_c, uint8_t enable) {
    net_ubrr_code = ubrr_c;
    duke_uart_cfg_ubrr(ubrr_from_code(ubrr_c), enable);
    g_uart_isr_catch_en = enable ? 1u : 0u;
}

static void net_esp_reset(void) {
#ifdef __AVR__
    um_drive(0u);
    g_uart_isr_catch_en = 0u;
    PORTD |= _BV(PD1); DDRD |= _BV(PD1);
    UCSR0B = 0u;
    PORTD &= (uint8_t)~_BV(PD3); DDRD |= _BV(PD3);
    duke_wait_vblank(); duke_wait_vblank();
    DDRD &= (uint8_t)~_BV(PD3);
#endif
}

static void set_status_P(const char *ps) {
    uint8_t i = 0u;
    while (i < 33u) {
        char c = (char)pgm_read_byte(ps + i);
        net_status_txt[i++] = c;
        if (!c) break;
    }
    net_status_txt[33] = '\0';
}

static void net_fail(uint8_t err) {
    net_error = err;
    net_phase = NET_FAILED;
    um_flow(&net_serial, 0u);
    if (!net_status_txt[0]) {
        if (err == 1u)      set_status_P(PSTR("NO UZENET ESP LINK"));
        else if (err == 2u) set_status_P(PSTR("PA7 HANDSHAKE FAULT"));
        else if (err == 5u) set_status_P(PSTR("SERVER TIMEOUT"));
        else                set_status_P(PSTR("UZENET MATCH ERROR"));
    }
}

static void net_flow(void) {
#ifdef __AVR__
    uint8_t s = SREG; cli();
    if (net_phase == NET_BAUD_SETTLE || !vblank_safe()) {
        um_flow(&net_serial, 0u);
    } else {
        uint8_t cnt = duke_uart_rx_count();
        uint8_t free_b = (cnt < 62u) ? (uint8_t)(62u - cnt) : 0u;
        um_flow(&net_serial, free_b);
    }
    SREG = s;
#endif
}

static uint8_t send_um_req(uint8_t op, const uint8_t *args, uint8_t arg_len) {
    if (net_serial.length || net_serial.pending) return 0u;
    net_req[2] = op;
    for (uint8_t i = 0; i < arg_len; i++) net_req[3u + i] = args[i];
    if (!um_request(&net_serial, net_req, arg_len)) return 0u;
    net_sent_at = net_now_ms();
    return 1u;
}

static void start_pa7_entry(void) {
    uint8_t u = net_entry_115k ? (uint8_t)UBRR_115200 : 0u;
    net_uart_cfg(u, 1u);
    um_start(&net_serial, net_now_ms(), 13u, 2u);
    net_phase = NET_ENTRY;
    net_progress = duke_vblank_counter();
}

void DukeNetBegin(uint8_t map_idx, uint8_t frag_limit) {
    /* Pin UZROMID1 ("UZEDUKE1") marker in Flash against --gc-sections */
    volatile uint8_t keep_id = pgm_read_byte(&duke_rom_identity.magic[0]);
    (void)keep_id;
    /* Cleanly exit any standalone coproc session before entering PA7 UzeNet */
    if (g_coproc_info.ready && !g_coproc_info.online_mux) {
        duke_coproc_exit_standalone();
    }
    um_abort(&net_serial);
    memset(&net_serial, 0, sizeof(net_serial));
    memcpy_P(net_setup, duke_net_config, sizeof(net_setup));
    /* Bake selected map_idx and frag_limit into compat bytes so only matching peers pair! */
    net_setup[11] ^= map_idx;
    net_setup[12] ^= frag_limit;
    memset(net_names, 0, sizeof(net_names));
    net_status_txt[0] = '\0';
    net_name_tried = 0u;
    net_reply = net_mask = net_error = 0u;
    net_entry_tries = 0u;
    net_entry_115k = 0u;
    net_progress = duke_vblank_counter();

    set_status_P(PSTR("CONNECTING UZENET..."));
    if (um_session_reusable && net_saved_ubrr) {
        net_uart_cfg(net_saved_ubrr, 1u);
        um_reconnect(&net_serial, net_now_ms(), 13u, 2u);
        net_phase = NET_START;
        if (!um_request(&net_serial, net_setup, 21u)) {
            um_session_reusable = 0u;
            start_pa7_entry();
        } else {
            net_sent_at = net_now_ms();
        }
        return;
    }
    start_pa7_entry();
}

static uint8_t handle_baud_reply(uint8_t n) {
    const uint8_t *v = net_serial.rx.data;
    if (n == 6u && v[0] == UN_SET_BAUD_REPLY) {
        uint8_t target = (net_phase == NET_BAUD_TURBO) ? (uint8_t)UBRR_895K :
                         (net_phase == NET_BAUD_FAST)  ? (uint8_t)UBRR_149148 :
                                                         (uint8_t)UBRR_115200;
        um_flow(&net_serial, 0u);
        net_saved_ubrr = target;
        net_phase = NET_BAUD_SETTLE;
        net_sent_at = net_now_ms();
        return 1u;
    }
    /* Baud step rejected -> try next lower speed */
    if (net_phase == NET_BAUD_TURBO) {
        net_phase = NET_BAUD_FAST;
        if (um_set_baud_cap(&net_serial, net_req, 149148UL, 12u)) { net_sent_at = net_now_ms(); return 1u; }
    } else if (net_phase == NET_BAUD_FAST) {
        net_phase = NET_BAUD_FALL;
        if (um_set_baud(&net_serial, net_req, 115200UL)) { net_sent_at = net_now_ms(); return 1u; }
    }
    /* Fall through to UM_START at entry baud */
    net_saved_ubrr = net_ubrr_code;
    if (!um_request(&net_serial, net_setup, 21u)) { net_fail(3u); return 0u; }
    net_phase = NET_START;
    net_sent_at = net_now_ms();
    return 1u;
}

uint8_t DukeNetPoll(void) {
    uint16_t now_vb = duke_vblank_counter();
    uint16_t t = (uint16_t)(now_vb * 17u);
    if (net_phase == NET_OFF || net_phase == NET_FAILED) return 0u;

    if (net_phase == NET_BAUD_SETTLE) {
        if ((uint16_t)(t - net_sent_at) >= 34u) {
            net_uart_cfg(net_saved_ubrr, 1u);
            if (!um_request(&net_serial, net_setup, 21u)) { net_fail(3u); return 0u; }
            net_phase = NET_START;
            net_sent_at = t;
            set_status_P(PSTR("JOINING DUKE4NET..."));
        }
        return 0u;
    }

    if (net_phase == NET_START_RETRY) {
        if ((uint16_t)(t - net_sent_at) >= 340u) {
            if (!um_request(&net_serial, net_setup, 21u)) { net_fail(3u); return 0u; }
            net_phase = NET_START;
            net_sent_at = t;
        }
        return 0u;
    }

    um_poll(&net_serial, t, 8u);
    if (net_serial.phase == UM_FAULT) {
        if (net_phase == NET_ENTRY && net_entry_tries < 3u) {
            net_entry_tries++;
            if (net_entry_tries == 2u) net_entry_115k = 1u;
            net_esp_reset();
            start_pa7_entry();
            return 0u;
        }
        net_fail(2u);
        return 0u;
    }

    /* Once PA7 enters UM_READY, negotiate 894,886 bps for online coproc + lockstep! */
    if (net_phase == NET_ENTRY && net_serial.phase == UM_READY && !net_serial.length) {
        if (um_set_baud_cap(&net_serial, net_req, 894886UL, 12u)) {
            net_phase = NET_BAUD_TURBO;
            net_sent_at = t;
            set_status_P(PSTR("LINKING 895K BAUD..."));
        } else {
            net_fail(3u);
            return 0u;
        }
    }

    uint8_t budget = 48u;
    while (!net_reply && budget--) {
        int16_t ch = duke_uart_rx_pop();
        if (ch < 0) break;
        uint8_t n = um_byte(&net_serial, (uint8_t)ch);
        if (!n) continue;

        if (net_phase >= NET_BAUD_TURBO && net_phase <= NET_BAUD_FALL) {
            (void)handle_baud_reply(n);
            break;
        }
        if (net_serial.rx.data[0] == UM_REPLY) {
            uint8_t st = net_serial.rx.data[2];
            /* Retry UM_START gracefully when ESP saved link is still coming up (UE_NOT_READY=3) */
            if (net_phase == NET_START && (st & UM_ERROR) && n >= 4u && net_serial.rx.data[3] == 3u) {
                net_phase = NET_START_RETRY;
                net_sent_at = t;
                set_status_P(PSTR("WAITING WIFI/SERVER..."));
                break;
            }
            if (net_phase == NET_STATUS_REQ) {
                if ((st & UM_OK) && n >= 6u) {
                    uint8_t tl = net_serial.rx.data[5];
                    if (tl > 32u) tl = 32u;
                    if ((uint8_t)(6u + tl) <= n) {
                        for (uint8_t i = 0; i < tl; i++) net_status_txt[i] = (char)net_serial.rx.data[6u + i];
                        net_status_txt[tl] = '\0';
                    }
                }
                net_fail(net_error ? net_error : 4u);
                break;
            }
            if (st & (UM_ERROR | UM_REPAIR)) {
                uint8_t code = (n >= 4u && (st & UM_ERROR) && net_serial.rx.data[3]) ? net_serial.rx.data[3] : 4u;
                net_error = code;
                /* Request UM_STATUS_TEXT v2 human-readable failure text once! */
                uint8_t sargs[3] = { 20u, 2u, UM_TXT_SHOW_CODE };
                if (send_um_req(UM_STATUS_TEXT, sargs, 3u)) {
                    net_phase = NET_STATUS_REQ;
                } else {
                    net_fail(code);
                }
                break;
            }
            net_reply = n;
        }
    }

    net_flow();
    if (net_serial.pending && (uint16_t)(t - net_sent_at) >= 260u) {
        if (um_retry(&net_serial)) net_sent_at = t;
    }
    if ((uint16_t)(now_vb - net_progress) > 7200u) net_fail(5u);
    return net_serial.length ? 0u : net_reply;
}

uint8_t DukeNetConnect(uint8_t *seat, uint16_t *seed) {
    DukeNetPoll();
    if (net_phase == NET_FAILED) return 2u;
    if (net_phase != NET_START || !net_reply || net_serial.length) return 0u;
    const uint8_t *v = net_serial.rx.data;
    if (net_reply != 10u || !(v[2] & UM_OK) || !v[3] || (v[3] & (v[3] - 1u)) ||
        (v[4] & 0xF0u) || !(v[4] & 1u) || !(v[4] & v[3]) || v[5] != 3u) {
        net_fail(6u);
        return 2u;
    }
    *seat = 0u;
    while (!(v[3] & (uint8_t)(1u << *seat))) ++(*seat);
    net_mask = v[4];
    *seed = (uint16_t)v[6] | ((uint16_t)v[7] << 8);
    net_reply = 0u;
    net_phase = NET_IDLE;
    net_progress = duke_vblank_counter();
    set_status_P(PSTR("ONLINE - MATCH LIVE!"));
    return 1u;
}

static void join_step(void) {
    if (net_serial.length) return;
    if (net_reply) {
        const uint8_t *v = net_serial.rx.data;
        if (v[2] & UM_OK) {
            if (net_offset == net_total) {
                DukeNetStateDone();
                net_phase = NET_IDLE;
                net_reply = 0u;
                net_progress = duke_vblank_counter();
                return;
            }
            if (!net_upload) {
                if (net_reply != 19u) { net_fail(7u); return; }
                for (uint8_t i = 0; i < 16u; i++) (void)DukeNetStateByte((uint16_t)(net_offset + i), 1u, v[3u + i]);
            }
            net_offset = (uint16_t)(net_offset + (net_upload ? 6u : 16u));
            if (net_offset > net_total) net_offset = net_total;
            net_progress = duke_vblank_counter();
        } else if (v[2]) {
            net_fail(7u);
            return;
        }
        net_reply = 0u;
    }
    if (net_serial.pending) return;
    uint8_t n = 2u;
    net_req[2] = UM_JOIN;
    net_req[3] = (uint8_t)(net_offset & 0xFFu);
    net_req[4] = (uint8_t)(net_offset >> 8);
    if (net_offset == net_total) {
        net_req[3] = net_req[4] = 0xFFu;
        net_req[5] = (uint8_t)(net_total & 0xFFu);
        net_req[6] = (uint8_t)(net_total >> 8);
        n = 4u;
    } else if (net_upload) {
        uint8_t cnt = (uint16_t)(net_total - net_offset) > 6u ? 6u : (uint8_t)(net_total - net_offset);
        for (uint8_t i = 0; i < cnt; i++) net_req[5u + i] = DukeNetStateByte((uint16_t)(net_offset + i), 0u, 0u);
        n = (uint8_t)(n + cnt);
    }
    if (um_request(&net_serial, net_req, n)) net_sent_at = net_now_ms();
}

const uint8_t *DukeNetExchange(uint8_t input, uint8_t aux, int8_t pitch) {
    DukeNetPoll();
    if (net_phase == NET_FAILED) return 0;
    if (net_phase == NET_RUN) { net_reply = 0u; net_phase = NET_IDLE; }
    if (net_phase == NET_JOIN) { join_step(); return 0; }

    if (net_phase == NET_NAME) {
        if (!net_reply || net_serial.length) return 0;
        const uint8_t *v = net_serial.rx.data;
        if (v[2] & UM_OK) {
            uint8_t n = v[4];
            if (n <= 12u && net_reply == (uint8_t)(5u + n) && v[3] == net_name_seat) {
                for (uint8_t i = 0; i < n; i++) {
                    uint8_t c = v[5u + i];
                    if (c >= 'a' && c <= 'z') c = (uint8_t)(c - ('a' - 'A'));
                    net_names[net_name_seat][i] = (c >= ' ' && c <= 'Z') ? (char)c : ' ';
                }
            }
        }
        net_reply = 0u;
        net_phase = NET_IDLE;
    }

    if (net_phase == NET_IDLE) {
        uint8_t tick = (uint8_t)duke_vblank_counter();
        if ((uint8_t)(tick - net_name_tick) >= 120u) { net_name_tried = 0u; net_name_tick = tick; }
        for (net_name_seat = 0u; net_name_seat < 4u; net_name_seat++) {
            uint8_t bit = (uint8_t)(1u << net_name_seat);
            if ((net_mask & bit) && !(net_name_tried & bit) && !net_names[net_name_seat][0]) {
                uint8_t args[2] = { net_name_seat, 12u };
                if (send_um_req(UM_DISPLAY_NAME, args, 2u)) {
                    net_name_tried |= bit;
                    net_phase = NET_NAME;
                }
                return 0;
            }
        }
        uint8_t sample[3] = { input, aux, (uint8_t)pitch };
        if (send_um_req(UM_EXCHANGE, sample, 3u)) net_phase = NET_WAIT;
        return 0;
    }

    if (net_phase != NET_WAIT || !net_reply || net_serial.length) return 0;
    const uint8_t *v = net_serial.rx.data;
    if (v[2] == UM_JOINING && net_reply == 5u && (v[3] == 1u || v[3] == 2u) &&
        (v[4] & 1u) && (v[4] & net_mask) == net_mask && !(v[4] & 0xF0u)) {
        net_upload = (v[3] == 1u) ? 1u : 0u;
        net_mask = v[4];
        net_offset = 0u;
        net_total = DukeNetStateSize();
        memset(net_names, 0, sizeof(net_names));
        net_name_tried = 0u;
        if (!net_total || net_total > 1536u || (net_total & 15u)) { net_fail(7u); return 0; }
        net_phase = NET_JOIN;
        net_reply = 0u;
        net_progress = duke_vblank_counter();
        set_status_P(PSTR("PLAYER JOINING SYNC..."));
        return 0;
    }
    if (!(v[2] & UM_OK) || net_reply != 15u) { net_fail(9u); return 0; }
    net_phase = NET_RUN;
    net_progress = duke_vblank_counter();
    return v + 3;
}

uint8_t DukeNetMask(void)          { return net_mask; }
uint8_t DukeNetJoining(void)       { return (net_phase == NET_JOIN) ? 1u : 0u; }
uint8_t DukeNetFailed(void)        { return (net_phase == NET_FAILED) ? 1u : 0u; }
uint8_t DukeNetError(void)         { return net_error; }
const char *DukeNetName(uint8_t s) { return (s < 4u) ? net_names[s] : ""; }
const char *DukeNetStatusText(void){ return net_status_txt; }
uint16_t DukeNetActiveUbrr(void)   { return ubrr_from_code(net_ubrr_code); }

uint8_t DukeNetCoprocSafe(void) {
    return (net_phase >= NET_IDLE && net_phase <= NET_RUN &&
            net_serial.phase == UM_READY && !net_serial.pending && !net_serial.length) ? 1u : 0u;
}

void DukeNetPauseForCoproc(void) {
    if (net_phase == NET_OFF) return;
    while (net_serial.length) um_poll(&net_serial, net_now_ms(), 32u);
    um_flow(&net_serial, 0u);
    /* Drain any trailing PA7 bytes before issuing 0xA5 coprocessor traffic */
    for (uint16_t spin = 0; spin < 500u; spin++) {
        int16_t ch = duke_uart_rx_pop();
        if (ch >= 0) {
            uint8_t n = um_byte(&net_serial, (uint8_t)ch);
            if (n && net_serial.rx.data[0] == UM_REPLY) net_reply = n;
            spin = 0u;
        }
    }
}

void DukeNetStop(void) {
    if (net_phase != NET_OFF && net_serial.phase == UM_READY) {
        /* Try clean warm UM_CANCEL reuse so next online match skips PA7 & baud negotiation */
        uint8_t cancel_buf[2];
        if (um_cancel(&net_serial, cancel_buf)) {
            uint16_t start = net_now_ms();
            while ((uint16_t)(net_now_ms() - start) < 250u) {
                um_poll(&net_serial, net_now_ms(), 16u);
                int16_t ch = duke_uart_rx_pop();
                if (ch >= 0) {
                    uint8_t n = um_byte(&net_serial, (uint8_t)ch);
                    if (n && net_serial.rx.data[0] == UN_CANCEL_REPLY) {
                        um_session_reusable = 1u;
                        um_flow(&net_serial, 0u);
                        net_phase = NET_OFF;
                        return;
                    }
                }
            }
        }
    }
    um_session_reusable = 0u;
    um_abort(&net_serial);
    net_esp_reset();
    net_phase = NET_OFF;
}
