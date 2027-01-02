/*
 * uzenet_coop.c - 2-Player Online UzeNet Room Lockstep Co-op Client for STOFRAGE.UZE.
 *
 * Protocol (UART-v4 Minimal UM_REQUEST / UM_REPLY over 0x7E framing):
 *   - UM_START (op=1, 21 B): game="UZSOR301", compat=2, room=0, local=1, total=2,
 *     width=0x82 (redundant + 2 bytes/seat = full 12-bit SNES pad),
 *     delay=UM_AUTO_DELAY|4, rollback=0 (deterministic lockstep)
 *   - Retries UE_NOT_READY (err=3) while saved TLS link finishes connecting
 *   - UM_POLL (op=2) until matched -> receives local seat (0 or 1) + shared 32-bit seed
 *   - UM_DISPLAY_NAME (op=30) for seats 0 and 1
 *   - UM_EXCHANGE (op=3, 2 B local -> 4 B reply: p1_le16, p2_le16) every game tick
 *   - UM_CHECK (op=18, 8 B: frame_le32, hash_le32) every 64 ticks for desync check
 *   - UM_END (op=23, 1 B reason=0) on clean exit
 */
#include "uzenet_coop.h"
#include "coproc_client.h"
#include <avr/pgmspace.h>
#include <string.h>

#define UM_REQUEST        0x30u
#define UM_REPLY          0xB1u
#define UN_CANCEL         0x05u
#define UN_CANCEL_REPLY   0x85u

#define UM_START          1u
#define UM_POLL           2u
#define UM_EXCHANGE       3u
#define UM_CHECK          18u
#define UM_END            23u
#define UM_DISPLAY_NAME   30u

#define UM_OK             0x80u
#define UM_OOB            0x40u
#define UM_REPAIR         0x20u
#define UM_ERROR          0x10u
#define UM_AUTO_DELAY     0x80u

static uint8_t  g_unet_st = UNET_ST_OFF;
static uint8_t  g_unet_seat = 0u;
static uint32_t g_unet_seed = 0x1A2B3C4DUL;
static uint32_t g_unet_frame = 0UL;
static uint8_t  g_unet_err = 0u;

static uint8_t           g_tag = 0u;
static volatile uint8_t  g_pending = 0u;       /* 0=idle, 1=UM_REQUEST, 2=UN_CANCEL */
static uint8_t  g_pend_op = 0u;
static uint8_t  g_pend_ticks = 0u;
static uint8_t  g_retry_wait = 0u;    /* ticks before retrying START / POLL / EXCHANGE */
static uint8_t  g_need_start = 0u;
static uint8_t  g_need_cancel = 0u;
static uint8_t  g_ever_started = 0u;
static uint8_t  g_name_seat = 0u;
static uint16_t g_lobby_ticks = 0u;

static uint8_t  g_ex_ready = 0u;
static uint16_t g_ex_p1 = 0u;
static uint16_t g_ex_p2 = 0u;
static uint16_t g_latched_pad = 0u;
static uint8_t  g_latched_valid = 0u;

static uint8_t  g_chk_pending = 0u;
uint32_t        g_chk_frame = 0UL;
uint32_t        g_chk_hash = 0UL;

static char     g_names[2][10];
static char     g_status_msg[26];

static void set_status_P(const char *pstr) {
    uint8_t i = 0u;
    for (; i < sizeof(g_status_msg) - 1u; i++) {
        char c = (char)pgm_read_byte(pstr + i);
        g_status_msg[i] = c;
        if (!c) break;
    }
    g_status_msg[sizeof(g_status_msg) - 1u] = '\0';
}

static void reset_default_names(void) {
    memcpy_P(g_names[0], PSTR("P1"), 3);
    memcpy_P(g_names[1], PSTR("P2"), 3);
}

static uint8_t send_um(uint8_t op, const uint8_t *args, uint8_t n) {
    if (!cp_is_pa7_online() || g_pending || n > 22u) return 0u;
    uint8_t body[24];
    g_tag++;
    if (g_tag == 0u) g_tag = 1u;
    body[0] = g_tag;
    body[1] = op;
    if (n && args) memcpy(body + 2, args, n);
    cp_net_send_7e(UM_REQUEST, body, (uint8_t)(n + 2u));
    g_pending = 1u;
    g_pend_op = op;
    g_pend_ticks = 0u;
    /* Wait briefly (~1 ms) in VBlank for the immediate non-blocking ESP 0x7E reply
     * so 0x7E replies never overlap with subsequent 0xA5/0xA6 coprocessor traffic! */
    cp_net_wait_reply(&g_pending, 6u);
    return 1u;
}

static uint8_t send_start_req(void) {
    uint8_t p[21];
    memcpy_P(p, PSTR(UNET_GAME_ID_STR), 8);
    uint32_t compat = UNET_COMPAT_VER;
    p[8]  = (uint8_t)(compat & 0xFFu);
    p[9]  = (uint8_t)((compat >> 8) & 0xFFu);
    p[10] = (uint8_t)((compat >> 16) & 0xFFu);
    p[11] = (uint8_t)((compat >> 24) & 0xFFu);
    memset(p + 12, 0, 4);        /* Room 0 = public automatch */
    p[16] = 1u;                  /* 1 local seat */
    p[17] = 2u;                  /* 2 total seats */
    p[18] = 0x82u;               /* Redundant lockstep + 2 bytes/seat (12 SNES buttons!) */
    p[19] = (uint8_t)(UM_AUTO_DELAY | 4u);
    p[20] = 0u;                  /* strict lockstep (rollback = 0) */
    if (!send_um(UM_START, p, 21u)) return 0u;
    g_ever_started = 1u;
    g_need_start = 0u;
    return 1u;
}

static void fail_net(uint8_t err, const char *pmsg) {
    g_unet_st = UNET_ST_ERROR;
    g_unet_err = err;
    g_pending = 0u;
    set_status_P(pmsg);
}

void uzenet_coop_on_frame(const uint8_t *v, uint8_t n) {
    if (n == 0u) return;
    /* Ignore stray UN_ENTERED banners */
    if (v[0] == 0x80u) return;

    if (g_pending == 2u && v[0] == UN_CANCEL_REPLY && n >= 2u) {
        g_pending = 0u;
        if (v[1] == 1u) {
            g_need_cancel = 0u;
            g_tag = 0u;
        } else if (v[1] == 0u) {
            /* Web emulator closing prior Room lease asynchronously -> poll UN_CANCEL again */
            g_need_cancel = 1u;
            g_retry_wait = 2u;
        } else {
            fail_net(0xE1u, PSTR("UZENET RESET FAILED"));
        }
        return;
    }

    if (g_pending != 1u || n < 3u || v[0] != UM_REPLY || v[1] != g_tag) return;
    g_pending = 0u;

    uint8_t op = g_pend_op;
    uint8_t st = (uint8_t)(v[2] & (uint8_t)~UM_OOB);

    if (op == UM_END) {
        return;
    }

    if (st & (UM_ERROR | UM_REPAIR)) {
        uint8_t code = ((st & UM_ERROR) && n >= 4u && v[3]) ? v[3] : 0xEEu;
        if (op == UM_DISPLAY_NAME) {
            /* Names are optional -> proceed straight to playing! */
            g_unet_st = UNET_ST_PLAYING;
            set_status_P(PSTR("ONLINE COOP READY!"));
            return;
        }
        /* UE_NOT_READY (3): saved TLS link still connecting -> retry cleanly! */
        if ((op == UM_START || op == UM_POLL) && (st & UM_ERROR) &&
            code == 3u && g_lobby_ticks < 600u) {
            g_need_start = 1u;
            g_retry_wait = 12u;
            set_status_P(PSTR("CONNECTING UZENET..."));
            return;
        }
        if (code == 7u || code == 8u) {
            fail_net(code, PSTR("PARTNER DISCONNECTED"));
        } else if (code == 3u) {
            fail_net(code, PSTR("UZENET NOT CONNECTED"));
        } else {
            fail_net(code, PSTR("UZENET LINK ERROR"));
        }
        return;
    }

    if (!(st & UM_OK)) {
        /* WAIT status (0x00) */
        if (op == UM_START || op == UM_POLL) {
            g_retry_wait = 4u;
            set_status_P(PSTR("WAITING FOR PARTNER.."));
        } else if (op == UM_EXCHANGE) {
            g_retry_wait = 1u;
        }
        return;
    }

    /* UM_OK reply */
    if (op == UM_START || op == UM_POLL) {
        if (n < 10u || (v[3] != 1u && v[3] != 2u) || v[4] != 3u || v[5] != 2u) {
            fail_net(0xF1u, PSTR("PROTOCOL MISMATCH"));
            return;
        }
        g_unet_seat = (uint8_t)(v[3] - 1u);
        g_unet_seed = (uint32_t)v[6] | ((uint32_t)v[7] << 8) |
                      ((uint32_t)v[8] << 16) | ((uint32_t)v[9] << 24);
        if (!g_unet_seed) g_unet_seed = 0x1A2B3C4DUL;
        g_unet_frame = 0UL;
        g_ex_ready = 0u;
        g_latched_valid = 0u;
        g_chk_pending = 0u;
        g_name_seat = 0u;
        g_unet_st = UNET_ST_NAMES;
        set_status_P(PSTR("MATCHED! SYNCING..."));
        return;
    }

    if (op == UM_DISPLAY_NAME) {
        if (n >= 5u && v[3] == g_name_seat) {
            uint8_t len = v[4];
            if (len > 8u) len = 8u;
            if (len > 0u && (uint8_t)(5u + len) <= n) {
                for (uint8_t i = 0u; i < len; i++) {
                    uint8_t c = v[5u + i];
                    if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 32u);
                    else if (c < 32u || c > 95u) c = ' ';
                    g_names[g_name_seat][i] = (char)c;
                }
                g_names[g_name_seat][len] = '\0';
            }
        }
        g_name_seat++;
        if (g_name_seat >= 2u) {
            g_unet_st = UNET_ST_PLAYING;
            set_status_P(PSTR("ONLINE COOP READY!"));
        }
        return;
    }

    if (op == UM_EXCHANGE) {
        if (n < 7u) {
            fail_net(0xF2u, PSTR("SYNC PACKET ERROR"));
            return;
        }
        g_ex_p1 = (uint16_t)v[3] | ((uint16_t)v[4] << 8);
        g_ex_p2 = (uint16_t)v[5] | ((uint16_t)v[6] << 8);
        g_ex_ready = 1u;
        g_latched_valid = 0u;
        g_unet_frame++;
        return;
    }

    if (op == UM_CHECK) {
        g_chk_pending = 0u;
        return;
    }
}

void unet_init(void) {
    g_unet_st = UNET_ST_OFF;
    g_unet_seat = 0u;
    g_unet_seed = 0x1A2B3C4DUL;
    g_unet_frame = 0UL;
    g_unet_err = 0u;
    g_pending = 0u;
    g_retry_wait = 0u;
    g_need_start = 0u;
    g_need_cancel = 0u;
    g_ex_ready = 0u;
    g_latched_valid = 0u;
    g_chk_pending = 0u;
    reset_default_names();
    set_status_P(PSTR("READY"));
}

uint8_t unet_begin_match(void) {
    unet_init();
    if (!cp_is_pa7_online()) {
        /* Try live upgrade into PA7 online mux (e.g. web user clicked Connect online after boot!) */
        if (!cp_upgrade_to_pa7_online()) {
            fail_net(0xE0u, PSTR("CLICK CONNECT ONLINE"));
            return 0u;
        }
        g_ever_started = 0u;
        g_tag = 0u;
    }
    g_unet_st = UNET_ST_CONNECTING;
    g_lobby_ticks = 0u;
    g_need_start = 1u;
    g_retry_wait = 0u;
    set_status_P(PSTR("CONNECTING UZENET..."));
    if (g_ever_started) {
        /* Reset any prior endpoint state cleanly before sending UM_START */
        g_need_cancel = 1u;
        cp_net_send_7e(UN_CANCEL, NULL, 0u);
        g_pending = 2u;
        g_pend_ticks = 0u;
        cp_net_wait_reply(&g_pending, 6u);
    } else {
        g_need_cancel = 0u;
        g_tag = 0u;
    }
    return 1u;
}

void unet_end_match(void) {
    if (cp_is_pa7_online() && g_unet_st != UNET_ST_OFF) {
        /* Cancel any in-flight request, then cleanly send UM_END (0-byte payload) */
        cp_net_send_7e(UN_CANCEL, NULL, 0u);
        g_pending = 0u;
        g_tag = 0u;
        (void)send_um(UM_END, NULL, 0u);
        g_pending = 0u;
    }
    unet_init();
}

void unet_tick_lobby(void) {
    cp_net_poll_rx();
    if (g_unet_st == UNET_ST_OFF || g_unet_st == UNET_ST_ERROR || g_unet_st == UNET_ST_PLAYING) {
        return;
    }
    g_lobby_ticks++;
    if (g_pending) {
        if (++g_pend_ticks >= 45u) {
            /* Request timed out -> cancel & retry cleanly */
            g_pending = 0u;
            g_pend_ticks = 0u;
            if (g_unet_st == UNET_ST_NAMES) {
                g_unet_st = UNET_ST_PLAYING;
                set_status_P(PSTR("ONLINE COOP READY!"));
                return;
            }
            cp_net_send_7e(UN_CANCEL, NULL, 0u);
            g_need_cancel = 1u;
            g_need_start = 1u;
            g_pending = 2u;
            cp_net_wait_reply(&g_pending, 6u);
        }
        return;
    }
    if (g_retry_wait > 0u) {
        g_retry_wait--;
        return;
    }
    if (g_unet_st == UNET_ST_CONNECTING) {
        if (g_need_cancel) {
            cp_net_send_7e(UN_CANCEL, NULL, 0u);
            g_pending = 2u;
            g_pend_ticks = 0u;
            cp_net_wait_reply(&g_pending, 6u);
        } else if (g_need_start) {
            (void)send_start_req();
        } else {
            (void)send_um(UM_POLL, NULL, 0u);
        }
    } else if (g_unet_st == UNET_ST_NAMES) {
        uint8_t name_args[2] = { g_name_seat, 8u };
        (void)send_um(UM_DISPLAY_NAME, name_args, 2u);
    }
}

void unet_queue_check(uint32_t frame, uint32_t state_hash) {
    if (g_unet_st != UNET_ST_PLAYING || g_chk_pending) return;
    g_chk_frame = frame;
    g_chk_hash = state_hash;
    g_chk_pending = 1u;
}

uint8_t unet_exchange_step(uint16_t local_pad, uint16_t *out_p1, uint16_t *out_p2) {
    cp_net_poll_rx();
    if (g_unet_st != UNET_ST_PLAYING) return 0u;

    if (g_ex_ready) {
        *out_p1 = g_ex_p1;
        *out_p2 = g_ex_p2;
        g_ex_ready = 0u;
        return 1u;
    }

    if (!g_latched_valid) {
        g_latched_pad = local_pad;
        g_latched_valid = 1u;
    }

    if (g_pending) {
        if (++g_pend_ticks >= 90u) {
            fail_net(0xF3u, PSTR("CONNECTION TIMED OUT"));
        }
        return 0u;
    }

    if (g_retry_wait > 0u) {
        g_retry_wait--;
        return 0u;
    }

    if (g_chk_pending) {
        /* Compact lockstep UM_CHECK (4 bytes = hash_le32 for the current synced frame!) */
        uint8_t cp[4] = {
            (uint8_t)(g_chk_hash & 0xFFu),
            (uint8_t)((g_chk_hash >> 8) & 0xFFu),
            (uint8_t)((g_chk_hash >> 16) & 0xFFu),
            (uint8_t)((g_chk_hash >> 24) & 0xFFu),
        };
        (void)send_um(UM_CHECK, cp, 4u);
        return 0u;
    }

    uint8_t ep[2] = {
        (uint8_t)(g_latched_pad & 0xFFu),
        (uint8_t)(g_latched_pad >> 8)
    };
    (void)send_um(UM_EXCHANGE, ep, 2u);
    /* Check if ESP replied immediately on the fast local link */
    cp_net_poll_rx();
    if (g_ex_ready) {
        *out_p1 = g_ex_p1;
        *out_p2 = g_ex_p2;
        g_ex_ready = 0u;
        return 1u;
    }
    return 0u;
}

uint8_t     unet_state(void)               { return g_unet_st; }
uint8_t     unet_seat(void)                { return g_unet_seat; }
uint32_t    unet_seed(void)                { return g_unet_seed; }
uint32_t    unet_sync_frame(void)          { return g_unet_frame; }
uint8_t     unet_last_err(void)            { return g_unet_err; }
const char *unet_status_line(void)         { return g_status_msg; }
const char *unet_player_name(uint8_t seat) { return g_names[seat & 1u]; }
