/*
 * uzenet-phone-server.c -- Server-side SIP/VoIP.ms <-> UzeNet Voice Gateway
 *
 * Bridges authenticated UzeNet consoles (real Uzebox + ESP8266 or CUzeboxEX)
 * directly to PSTN/mobile numbers through a shared VoIP.ms trunk (with daily
 * per-user quotas and toll-fraud guardrails) or per-user BYO SIP credentials
 * stored encrypted in accounts.db. Guests are strictly denied PSTN calling.
 *
 * Control plane : UzeNet Room sidecar socket (TUNNEL_PHONE = 12)
 * Media plane   : UzeNet Voice ('U','V') UDP <-> SIP RTP PCMU (G.711 u-law)
 * Dependencies  : libsqlite3, libcrypto (OpenSSL), pthread (zero PJSIP/Speex)
 */

#define _GNU_SOURCE 1
#include "uzenet-phone.h"
#include "../uzenet-audit/native.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <sqlite3.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

#define PHONE_DB_PATH_DEFAULT       "/var/lib/uzenet/accounts.db"
#define PHONE_ROOM_SOCK_DEFAULT     "/run/uzenet/room.sock"
#define ROOM_HEADER_BYTES           5u
#define ROOM_MAX_PAYLOAD            512u
#define MAX_ACTIVE_CALLS            16
#define UV_HDR_SIZE                 14u
#define UV_MAX_PKT                  (UV_HDR_SIZE + 264u)
#define UV_CODEC_ADPCM4             1u
#define UV_CODEC_PCM8               2u
#define UV_CODEC_ULAW8              3u
#define RTP_PT_PCMU                 0u
#define RTP_PT_TELEPHONE_EVENT      101u
#define RTP_FRAME_SAMPLES           160u  /* 20 ms @ 8000 Hz */
#define UV_OUT_SAMPLES              160u  /* ~20.3 ms @ 7867 Hz (<=255 B u-law) */

static volatile sig_atomic_t g_stop = 0;
static int g_room_fd = -1;
static pthread_mutex_t g_room_tx_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_uv_udp_fd = -1;
static uint16_t g_uv_udp_port = PHN_DEFAULT_UDP_PORT;
static int g_cooldown_sec = 5;
static int g_media_idle_sec = 25;
static int g_ring_timeout_sec = 45;      /* INVITE sent -> answered, whatever the carrier sends */
static int g_usage_checkpoint_sec = 15;  /* how often an active call's usage is written */
/* BYO trunks are user-supplied, so their SIP host and media addresses must be
 * public unicast. UZENET_PHONE_ALLOW_PRIVATE_BYO=1 lifts that, for local tests only. */
static bool g_allow_private_byo = false;
#define UV_REBIND_QUIET_MS 2000u          /* NAT port change: old port silent this long */

static void on_signal(int sig) {
    (void)sig;
    g_stop = 1;
}

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static void utc_today_str(char out[16]) {
    time_t now = time(NULL);
    struct tm tm_utc;
    gmtime_r(&now, &tm_utc);
    if (strftime(out, 16, "%Y-%m-%d", &tm_utc) == 0) {
        strcpy(out, "1970-01-01");
    }
}

static uint32_t rand_u32(void) {
    uint32_t v = 0;
    if (RAND_bytes((unsigned char *)&v, sizeof(v)) != 1) {
        v = (uint32_t)time(NULL) ^ (uint32_t)getpid() ^ (uint32_t)now_ms();
    }
    return v ? v : 1u;
}

static void rand_hex(char *out, size_t nbytes) {
    unsigned char buf[32];
    if (nbytes > sizeof(buf)) nbytes = sizeof(buf);
    if (RAND_bytes(buf, (int)nbytes) != 1) {
        for (size_t i = 0; i < nbytes; ++i) buf[i] = (unsigned char)(rand_u32() & 0xFFu);
    }
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < nbytes; ++i) {
        out[i * 2]     = hex[buf[i] >> 4];
        out[i * 2 + 1] = hex[buf[i] & 0x0Fu];
    }
    out[nbytes * 2] = '\0';
}

/* =========================================================================
 * Encrypted SIP Secret Decryption (matches uzenet-api/account_store.py)
 * ========================================================================= */
static int hex_decode(const char *hex, uint8_t *out, size_t cap, size_t *out_len) {
    size_t n = strlen(hex);
    if ((n & 1u) != 0u || (n / 2u) > cap) return -1;
    for (size_t i = 0; i < n; i += 2u) {
        int hi = isdigit((unsigned char)hex[i]) ? (hex[i] - '0') :
                 (isxdigit((unsigned char)hex[i]) ? (tolower((unsigned char)hex[i]) - 'a' + 10) : -1);
        int lo = isdigit((unsigned char)hex[i + 1]) ? (hex[i + 1] - '0') :
                 (isxdigit((unsigned char)hex[i + 1]) ? (tolower((unsigned char)hex[i + 1]) - 'a' + 10) : -1);
        if (hi < 0 || lo < 0) return -1;
        out[i / 2u] = (uint8_t)((hi << 4) | lo);
    }
    *out_len = n / 2u;
    return 0;
}

static int derive_key(const char *secret, const char *purpose, uint8_t out[32]) {
    unsigned int len = 0;
    return (HMAC(EVP_sha256(), secret, (int)strlen(secret),
                 (const unsigned char *)purpose, strlen(purpose),
                 out, &len) && len == 32u) ? 0 : -1;
}

static int decrypt_phone_secret(const char *value, const char *secret,
                                char *out, size_t out_cap) {
    char *copy = NULL, *save = NULL;
    uint8_t nonce[16], cipher[512], tag[32], expected[32], enc_key[32], mac_key[32];
    size_t nonce_len = 0, cipher_len = 0, tag_len = 0;
    int rc = -1;

    if (!value || !*value || !secret || strlen(secret) < 16u || !out || out_cap == 0u) return -1;
    copy = strdup(value);
    if (!copy) return -1;

    char *ver = strtok_r(copy, ":", &save);
    char *nonce_hex = strtok_r(NULL, ":", &save);
    char *cipher_hex = strtok_r(NULL, ":", &save);
    char *tag_hex = strtok_r(NULL, ":", &save);
    if (!ver || strcmp(ver, "v1") != 0 || !nonce_hex || !cipher_hex || !tag_hex) goto done;
    if (hex_decode(nonce_hex, nonce, sizeof(nonce), &nonce_len) != 0 || nonce_len != 16u) goto done;
    if (hex_decode(cipher_hex, cipher, sizeof(cipher), &cipher_len) != 0 || cipher_len + 1u > out_cap) goto done;
    if (hex_decode(tag_hex, tag, sizeof(tag), &tag_len) != 0 || tag_len != 32u) goto done;
    if (derive_key(secret, "uzenet-phone-enc-v1", enc_key) != 0 ||
        derive_key(secret, "uzenet-phone-mac-v1", mac_key) != 0) goto done;

    {
        size_t tin_len = 3u + nonce_len + cipher_len;
        uint8_t *tin = (uint8_t *)malloc(tin_len);
        unsigned int mlen = 0;
        if (!tin) goto done;
        memcpy(tin, "tag", 3u);
        memcpy(tin + 3u, nonce, nonce_len);
        memcpy(tin + 3u + nonce_len, cipher, cipher_len);
        if (!HMAC(EVP_sha256(), mac_key, 32, tin, tin_len, expected, &mlen) || mlen != 32u) {
            free(tin);
            goto done;
        }
        free(tin);
    }
    if (CRYPTO_memcmp(tag, expected, 32u) != 0) goto done;

    for (size_t off = 0, ctr = 0; off < cipher_len; off += 32u, ++ctr) {
        uint8_t ctr_in[20], block[32];
        unsigned int blen = 0;
        memcpy(ctr_in, nonce, 16u);
        ctr_in[16] = (uint8_t)((ctr >> 24) & 0xFFu);
        ctr_in[17] = (uint8_t)((ctr >> 16) & 0xFFu);
        ctr_in[18] = (uint8_t)((ctr >> 8) & 0xFFu);
        ctr_in[19] = (uint8_t)(ctr & 0xFFu);
        if (!HMAC(EVP_sha256(), enc_key, 32, ctr_in, sizeof(ctr_in), block, &blen) || blen != 32u) {
            goto done;
        }
        size_t chunk = (cipher_len - off < 32u) ? (cipher_len - off) : 32u;
        for (size_t i = 0; i < chunk; ++i) {
            out[off + i] = (char)(cipher[off + i] ^ block[i]);
        }
    }
    out[cipher_len] = '\0';
    rc = 0;

done:
    OPENSSL_cleanse(enc_key, sizeof(enc_key));
    OPENSSL_cleanse(mac_key, sizeof(mac_key));
    free(copy);
    return rc;
}

/* =========================================================================
 * Audio Codecs (G.711 u-law + IMA-ADPCM4) & Integer Linear Resampler
 * ========================================================================= */
static const int16_t IMA_STEP[89] = {
    7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,
    97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,
    658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
    3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,
    13899,15289,16818,18500,20350,22385,24623,27086,29794,32767
};
static const int8_t IMA_IDX[16] = {-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8};

static int16_t ima_decode_nib(uint8_t nib, int16_t *pred, uint8_t *step_idx) {
    int idx = *step_idx;
    if (idx > 88) idx = 88;
    int step = IMA_STEP[idx];
    int diff = step >> 3;
    if (nib & 1u) diff += step >> 2;
    if (nib & 2u) diff += step >> 1;
    if (nib & 4u) diff += step;
    int p = *pred + ((nib & 8u) ? -diff : diff);
    if (p > 32767) p = 32767;
    if (p < -32768) p = -32768;
    idx += IMA_IDX[nib & 0x0Fu];
    if (idx < 0) idx = 0;
    if (idx > 88) idx = 88;
    *pred = (int16_t)p;
    *step_idx = (uint8_t)idx;
    return (int16_t)p;
}

static uint8_t ulaw_encode(int16_t sample) {
    int sign = (sample < 0) ? 0x80 : 0x00;
    int mag = (sample < 0) ? (-(int)sample) : (int)sample;
    if (mag > 32635) mag = 32635;
    mag += 0x84;
    int exp = 7;
    for (int mask = 0x4000; (mag & mask) == 0 && exp > 0; mask >>= 1) exp--;
    int mant = (mag >> (exp + 3)) & 0x0F;
    return (uint8_t)~(sign | (exp << 4) | mant);
}

static int16_t ulaw_decode(uint8_t u) {
    u = (uint8_t)~u;
    int sign = u & 0x80;
    int exp = (u >> 4) & 0x07;
    int mant = u & 0x0F;
    int mag = ((mant << 3) + 0x84) << exp;
    mag -= 0x84;
    return (int16_t)(sign ? -mag : mag);
}

typedef struct {
    uint32_t in_rate;
    uint32_t out_rate;
    uint32_t frac_q16;
    int16_t  prev;
    bool     has_prev;
} lin_resamp_t;

static void resamp_init(lin_resamp_t *r, uint32_t in_rate, uint32_t out_rate) {
    memset(r, 0, sizeof(*r));
    r->in_rate = in_rate ? in_rate : 8000u;
    r->out_rate = out_rate ? out_rate : 8000u;
}

static size_t resamp_push(lin_resamp_t *r, const int16_t *in, size_t in_n,
                          int16_t *out, size_t out_cap) {
    if (!in_n || !out_cap) return 0;
    if (r->in_rate == r->out_rate) {
        size_t n = in_n < out_cap ? in_n : out_cap;
        memcpy(out, in, n * sizeof(int16_t));
        r->prev = in[n - 1];
        r->has_prev = true;
        return n;
    }
    uint32_t step = (uint32_t)(((uint64_t)r->in_rate << 16) / r->out_rate);
    size_t produced = 0;
    if (!r->has_prev) {
        r->prev = in[0];
        r->has_prev = true;
    }
    uint32_t pos = r->frac_q16;
    while (produced < out_cap) {
        uint32_t idx = pos >> 16;
        if (idx >= in_n) break;
        int16_t s0 = (idx == 0) ? r->prev : in[idx - 1];
        int16_t s1 = in[idx];
        uint32_t f = pos & 0xFFFFu;
        int32_t v = (int32_t)s0 + (int32_t)(((int64_t)(s1 - s0) * (int64_t)f) >> 16);
        out[produced++] = (int16_t)v;
        pos += step;
    }
    uint32_t total_q16 = (uint32_t)(in_n << 16);
    r->frac_q16 = (pos >= total_q16) ? (pos - total_q16) : 0u;
    r->prev = in[in_n - 1];
    return produced;
}

/* =========================================================================
 * Room Sidecar I/O
 * ========================================================================= */
static int write_full(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    while (len > 0) {
        ssize_t w = send(fd, p, len, MSG_NOSIGNAL);
        if (w < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (w == 0) return -1;
        p += (size_t)w;
        len -= (size_t)w;
    }
    return 0;
}

static int read_full(int fd, void *buf, size_t len) {
    uint8_t *p = (uint8_t *)buf;
    while (len > 0) {
        ssize_t r = recv(fd, p, len, 0);
        if (r < 0) {
            if (errno == EINTR) {
                if (g_stop) return -1;
                continue;
            }
            return -1;
        }
        if (r == 0) return 0;
        p += (size_t)r;
        len -= (size_t)r;
    }
    return 1;
}

static void room_send(uint16_t uid, const uint8_t *payload, uint16_t len) {
    uint8_t hdr[ROOM_HEADER_BYTES];
    if (!uid || uid == 0xFFFFu || !payload || !len || len > 255u) return;
    hdr[0] = (uint8_t)(uid >> 8);
    hdr[1] = (uint8_t)(uid & 0xFFu);
    hdr[2] = PHN_TUNNEL_ID;
    hdr[3] = (uint8_t)(len >> 8);
    hdr[4] = (uint8_t)(len & 0xFFu);
    pthread_mutex_lock(&g_room_tx_lock);
    if (g_room_fd >= 0) {
        if (write_full(g_room_fd, hdr, sizeof(hdr)) != 0 ||
            write_full(g_room_fd, payload, len) != 0) {
            close(g_room_fd);
            g_room_fd = -1;
        }
    }
    pthread_mutex_unlock(&g_room_tx_lock);
}

static void send_state(uint16_t uid, uint8_t state, uint8_t reason, uint16_t rem_sec) {
    uint8_t msg[5];
    msg[0] = PHN_SV_STATE;
    msg[1] = state;
    msg[2] = reason;
    msg[3] = (uint8_t)(rem_sec >> 8);
    msg[4] = (uint8_t)(rem_sec & 0xFFu);
    room_send(uid, msg, sizeof(msg));
}

static void send_media_ready(uint16_t uid, uint32_t token, uint16_t udp_port,
                             uint8_t codec, uint16_t rem_sec, uint8_t trunk_kind) {
    uint8_t msg[11];
    msg[0] = PHN_SV_MEDIA_READY;
    msg[1] = (uint8_t)(token >> 24);
    msg[2] = (uint8_t)(token >> 16);
    msg[3] = (uint8_t)(token >> 8);
    msg[4] = (uint8_t)(token & 0xFFu);
    msg[5] = (uint8_t)(udp_port >> 8);
    msg[6] = (uint8_t)(udp_port & 0xFFu);
    msg[7] = codec;
    msg[8] = (uint8_t)(rem_sec >> 8);
    msg[9] = (uint8_t)(rem_sec & 0xFFu);
    msg[10] = trunk_kind;
    room_send(uid, msg, sizeof(msg));
}

/* =========================================================================
 * SQLite Policy, Quotas & Encrypted SIP Trunk Lookup
 * ========================================================================= */
typedef struct {
    uint8_t  trunk_kind;     /* PHN_TRUNK_* */
    char     host[132];
    uint16_t port;
    char     username[68];
    char     password[132];
    char     caller_id[36];
    uint32_t daily_limit_sec;
    uint32_t used_today_sec;
    uint32_t max_call_sec;
    uint32_t max_concurrent;
    time_t   last_call_at;
    char     allowed_prefixes[1024]; /* API allows 64 prefixes of up to 12 digits */
    char     blocked_prefixes[1024];
} phone_trunk_t;

static sqlite3 *open_accounts_db(int readonly) {
    const char *path = getenv("UZENET_DB_PATH");
    if (!path || !*path) path = PHONE_DB_PATH_DEFAULT;
    sqlite3 *db = NULL;
    int flags = readonly ? SQLITE_OPEN_READONLY : (SQLITE_OPEN_READWRITE);
    if (sqlite3_open_v2(path, &db, flags, NULL) != SQLITE_OK) {
        if (db) sqlite3_close(db);
        return NULL;
    }
    sqlite3_busy_timeout(db, 3000);
    return db;
}

static int query_exists_uid(sqlite3 *db, const char *sql, uint16_t uid) {
    sqlite3_stmt *st = NULL;
    int found = 0;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, uid);
        if (sqlite3_step(st) == SQLITE_ROW) found = 1;
        sqlite3_finalize(st);
    }
    return found;
}

static uint8_t check_user_eligibility(sqlite3 *db, uint16_t uid) {
    if (uid == 0u || uid == 0xFFFFu) return PHN_RSN_GUEST_DENIED;
    if (!query_exists_uid(db, "SELECT 1 FROM users WHERE id=? AND status='active'", uid)) {
        return PHN_RSN_NO_PERMISSION;
    }
    if (query_exists_uid(db,
            "SELECT 1 FROM user_permissions WHERE user_id=? "
            "AND permission IN ('browser.guest','browser.guest.isolated')", uid) ||
        query_exists_uid(db,
            "SELECT 1 FROM account_invites WHERE user_id=? "
            "AND purpose='account' AND note='Guest device registration'", uid)) {
        return PHN_RSN_GUEST_DENIED;
    }
    {
        sqlite3_stmt *st = NULL;
        int has_bg = 0;
        if (sqlite3_prepare_v2(db,
                "SELECT 1 FROM sqlite_master WHERE type='table' AND name='browser_guests'",
                -1, &st, NULL) == SQLITE_OK) {
            if (sqlite3_step(st) == SQLITE_ROW) has_bg = 1;
            sqlite3_finalize(st);
        }
        if (has_bg && query_exists_uid(db, "SELECT 1 FROM browser_guests WHERE user_id=?", uid)) {
            return PHN_RSN_GUEST_DENIED;
        }
    }
    if (!query_exists_uid(db, "SELECT 1 FROM account_founders WHERE user_id=?", uid) &&
        !query_exists_uid(db,
            "SELECT 1 FROM user_permissions WHERE user_id=? AND permission='phone.use'", uid)) {
        return PHN_RSN_NO_PERMISSION;
    }
    return PHN_RSN_OK;
}

static void load_usage_today(sqlite3 *db, uint16_t uid, uint32_t *used_sec, time_t *last_at) {
    char today[16];
    sqlite3_stmt *st = NULL;
    *used_sec = 0;
    *last_at = 0;
    utc_today_str(today);
    if (sqlite3_prepare_v2(db,
            "SELECT used_seconds,last_call_at FROM phone_daily_usage WHERE user_id=? AND usage_date=?",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, uid);
        sqlite3_bind_text(st, 2, today, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st) == SQLITE_ROW) {
            *used_sec = (uint32_t)sqlite3_column_int(st, 0);
            *last_at = (time_t)sqlite3_column_int64(st, 1);
        }
        sqlite3_finalize(st);
    }
}

static int load_trunk_for_user(sqlite3 *db, uint16_t uid, bool decrypt_pw, phone_trunk_t *out) {
    const char *secret = getenv("UZENET_SESSION_SECRET");
    sqlite3_stmt *st = NULL;
    memset(out, 0, sizeof(*out));
    load_usage_today(db, uid, &out->used_today_sec, &out->last_call_at);

    /* 1) Check personal BYO SIP first */
    if (sqlite3_prepare_v2(db,
            "SELECT sip_host,sip_port,sip_username,password_ciphertext,caller_id "
            "FROM phone_sip_accounts WHERE user_id=?",
            -1, &st, NULL) == SQLITE_OK) {
        sqlite3_bind_int(st, 1, uid);
        if (sqlite3_step(st) == SQLITE_ROW) {
            const char *h = (const char *)sqlite3_column_text(st, 0);
            int p = sqlite3_column_int(st, 1);
            const char *u = (const char *)sqlite3_column_text(st, 2);
            const char *pw_ct = (const char *)sqlite3_column_text(st, 3);
            const char *cid = (const char *)sqlite3_column_text(st, 4);
            if (h && *h && u && *u && pw_ct && *pw_ct) {
                if (decrypt_pw &&
                    (!secret || decrypt_phone_secret(pw_ct, secret, out->password, sizeof(out->password)) != 0)) {
                    /* The user chose their own trunk. If its password cannot be
                     * read (rotated session secret, damaged row), fail the call:
                     * quietly dialling on the shared trunk would bill the house
                     * for a number the shared policy may never have allowed. */
                    syslog(LOG_ERR, "uid=%u: personal SIP password could not be decrypted",
                           (unsigned)uid);
                    OPENSSL_cleanse(out->password, sizeof(out->password));
                    sqlite3_finalize(st);
                    memset(out, 0, sizeof(*out));
                    return -2;
                }
                {
                    out->trunk_kind = PHN_TRUNK_PERSONAL;
                    snprintf(out->host, sizeof(out->host), "%s", h);
                    out->port = (uint16_t)(p > 0 && p <= 65535 ? p : 5060);
                    snprintf(out->username, sizeof(out->username), "%s", u);
                    snprintf(out->caller_id, sizeof(out->caller_id), "%s", cid ? cid : "");
                    out->daily_limit_sec = 0; /* Unlimited daily on personal plan */
                    out->max_call_sec = 3600;
                    out->max_concurrent = 1;
                    sqlite3_finalize(st);
                    return 0;
                }
            }
        }
        sqlite3_finalize(st);
    }

    /* 2) Fallback to admin-configured shared VoIP.ms trunk */
    if (sqlite3_prepare_v2(db,
            "SELECT enabled,sip_host,sip_port,sip_username,password_ciphertext,caller_id,"
            "daily_limit_sec,max_call_sec,max_concurrent,allowed_prefixes,blocked_prefixes "
            "FROM phone_shared_trunk WHERE id=1",
            -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) {
            int enabled = sqlite3_column_int(st, 0);
            const char *h = (const char *)sqlite3_column_text(st, 1);
            int p = sqlite3_column_int(st, 2);
            const char *u = (const char *)sqlite3_column_text(st, 3);
            const char *pw_ct = (const char *)sqlite3_column_text(st, 4);
            const char *cid = (const char *)sqlite3_column_text(st, 5);
            int dlim = sqlite3_column_int(st, 6);
            int mcall = sqlite3_column_int(st, 7);
            int mconc = sqlite3_column_int(st, 8);
            const char *allow = (const char *)sqlite3_column_text(st, 9);
            const char *block = (const char *)sqlite3_column_text(st, 10);
            if (enabled && h && *h && u && *u && pw_ct && *pw_ct) {
                if (!decrypt_pw || (secret && decrypt_phone_secret(pw_ct, secret, out->password, sizeof(out->password)) == 0)) {
                    out->trunk_kind = PHN_TRUNK_SHARED;
                    snprintf(out->host, sizeof(out->host), "%s", h);
                    out->port = (uint16_t)(p > 0 && p <= 65535 ? p : 5060);
                    snprintf(out->username, sizeof(out->username), "%s", u);
                    snprintf(out->caller_id, sizeof(out->caller_id), "%s", cid ? cid : "");
                    out->daily_limit_sec = dlim > 0 ? (uint32_t)dlim : 0u;
                    out->max_call_sec = mcall >= 15 ? (uint32_t)mcall : 180u;
                    out->max_concurrent = mconc >= 1 ? (uint32_t)mconc : 2u;
                    int an = snprintf(out->allowed_prefixes, sizeof(out->allowed_prefixes), "%s", allow ? allow : "");
                    int bn = snprintf(out->blocked_prefixes, sizeof(out->blocked_prefixes), "%s", block ? block : "");
                    sqlite3_finalize(st);
                    if (an < 0 || bn < 0 || (size_t)an >= sizeof(out->allowed_prefixes) ||
                        (size_t)bn >= sizeof(out->blocked_prefixes)) {
                        /* A truncated dial policy could drop blocked prefixes: refuse the trunk. */
                        syslog(LOG_ERR, "shared trunk prefix lists are too long; trunk disabled");
                        OPENSSL_cleanse(out->password, sizeof(out->password));
                        memset(out, 0, sizeof(*out));
                        return -1;
                    }
                    return 0;
                }
            }
        }
        sqlite3_finalize(st);
    }

    return -1;
}

/* Write one call's usage. phone_daily_usage gets only the seconds not billed
 * yet (so a call can be checkpointed many times), and phone_call_log gets one
 * row, inserted on the first write and updated after. Both go in one
 * transaction. Returns false if the database refused; the caller tries again
 * at the next checkpoint, and nothing counts as billed until it succeeds. */
static bool write_call_usage(sqlite3 *db, uint16_t uid, uint8_t trunk_kind, const char *dialed,
                             const char *status_str, uint32_t duration_sec,
                             time_t started_at, time_t at,
                             int64_t *log_row_id, uint32_t *billed_sec) {
    char today[16];
    char masked[24];
    utc_today_str(today);
    size_t dlen = strlen(dialed);
    if (dlen >= 4) {
        snprintf(masked, sizeof(masked), "***%s", dialed + dlen - 4);
    } else {
        snprintf(masked, sizeof(masked), "***");
    }
    if (sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK) {
        syslog(LOG_ERR, "uid=%u: phone usage write could not start: %s", (unsigned)uid, sqlite3_errmsg(db));
        return false;
    }
    bool ok = true;
    if (trunk_kind == PHN_TRUNK_SHARED) {
        sqlite3_stmt *st = NULL;
        uint32_t delta = duration_sec > *billed_sec ? duration_sec - *billed_sec : 0u;
        ok = sqlite3_prepare_v2(db,
                "INSERT INTO phone_daily_usage(user_id,usage_date,used_seconds,call_count,last_call_at) "
                "VALUES(?,?,?,?,?) "
                "ON CONFLICT(user_id,usage_date) DO UPDATE SET "
                "used_seconds=used_seconds+excluded.used_seconds,"
                "call_count=call_count+excluded.call_count,"
                "last_call_at=excluded.last_call_at",
                -1, &st, NULL) == SQLITE_OK;
        if (ok) {
            sqlite3_bind_int(st, 1, uid);
            sqlite3_bind_text(st, 2, today, -1, SQLITE_TRANSIENT);
            sqlite3_bind_int64(st, 3, (sqlite3_int64)delta);
            sqlite3_bind_int(st, 4, *log_row_id == 0 ? 1 : 0);
            sqlite3_bind_int64(st, 5, (sqlite3_int64)at);
            ok = sqlite3_step(st) == SQLITE_DONE;
        }
        sqlite3_finalize(st);
    }
    int64_t row = *log_row_id;
    if (ok) {
        sqlite3_stmt *st = NULL;
        if (row == 0) {
            ok = sqlite3_prepare_v2(db,
                    "INSERT INTO phone_call_log(user_id,trunk_kind,dialed_masked,status,duration_sec,started_at,ended_at) "
                    "VALUES(?,?,?,?,?,?,?)",
                    -1, &st, NULL) == SQLITE_OK;
            if (ok) {
                sqlite3_bind_int(st, 1, uid);
                sqlite3_bind_text(st, 2, trunk_kind == PHN_TRUNK_PERSONAL ? "personal" : "shared", -1, SQLITE_STATIC);
                sqlite3_bind_text(st, 3, masked, -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(st, 4, status_str, -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(st, 5, (sqlite3_int64)duration_sec);
                sqlite3_bind_int64(st, 6, (sqlite3_int64)started_at);
                sqlite3_bind_int64(st, 7, (sqlite3_int64)at);
                ok = sqlite3_step(st) == SQLITE_DONE;
                if (ok) row = (int64_t)sqlite3_last_insert_rowid(db);
            }
        } else {
            ok = sqlite3_prepare_v2(db,
                    "UPDATE phone_call_log SET status=?,duration_sec=?,ended_at=? WHERE id=?",
                    -1, &st, NULL) == SQLITE_OK;
            if (ok) {
                sqlite3_bind_text(st, 1, status_str, -1, SQLITE_TRANSIENT);
                sqlite3_bind_int64(st, 2, (sqlite3_int64)duration_sec);
                sqlite3_bind_int64(st, 3, (sqlite3_int64)at);
                sqlite3_bind_int64(st, 4, (sqlite3_int64)row);
                ok = sqlite3_step(st) == SQLITE_DONE;
            }
        }
        sqlite3_finalize(st);
    }
    if (ok && sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) == SQLITE_OK) {
        *log_row_id = row;
        if (duration_sec > *billed_sec) *billed_sec = duration_sec;
        return true;
    }
    syslog(LOG_ERR, "uid=%u: phone usage write failed (%s), %u s not yet billed",
           (unsigned)uid, sqlite3_errmsg(db),
           (unsigned)(duration_sec > *billed_sec ? duration_sec - *billed_sec : 0u));
    sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
    return false;
}

static bool shared_trunk_enabled(sqlite3 *db) {
    sqlite3_stmt *st = NULL;
    bool on = false;
    if (sqlite3_prepare_v2(db, "SELECT enabled FROM phone_shared_trunk WHERE id=1", -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) on = sqlite3_column_int(st, 0) != 0;
        sqlite3_finalize(st);
    }
    return on;
}

/* A gateway that was killed mid-call left rows marked 'active'. Their seconds
 * were billed up to the last checkpoint; mark them so they don't look live. */
static void close_out_interrupted_calls(void) {
    sqlite3 *db = open_accounts_db(0);
    if (!db) return;
    if (sqlite3_exec(db, "UPDATE phone_call_log SET status='interrupted' WHERE status='active'",
                     NULL, NULL, NULL) != SQLITE_OK) {
        syslog(LOG_ERR, "could not close out interrupted calls: %s", sqlite3_errmsg(db));
    } else if (sqlite3_changes(db) > 0) {
        syslog(LOG_WARNING, "%d call(s) were cut off by a gateway restart", sqlite3_changes(db));
    }
    sqlite3_close(db);
}

static bool csv_prefix_matches(const char *csv, const char *number) {
    if (!csv || !*csv) return false;
    const char *p = csv;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        if (!*p) break;
        const char *q = p;
        while (*q && *q != ',' && *q != ' ') q++;
        size_t len = (size_t)(q - p);
        if (len > 0 && strncmp(number, p, len) == 0) return true;
        p = q;
    }
    return false;
}

/* Hard floor for the shared trunk, which the admin blocklist can add to but
 * never remove from:
 *  - 1-900 premium rate;
 *  - NANP countries outside the US and Canada (Caribbean, Bermuda), which
 *    look like 1-NPA-NXX-XXXX but are billed at international rates and are
 *    the classic toll-fraud targets;
 *  - non-geographic area codes that are billed per call or per minute, or
 *    route somewhere unexpected: 456 inbound international, 500/52x/533/544/
 *    566/577/588 personal numbers, 600/622 Canadian services, 700 carrier
 *    services, 710 US government, 880-882 paid toll-free.
 * US territories are left to the admin blocklist (its default blocks the
 * high-cost Pacific ones: Guam, Northern Marianas, American Samoa). */
static const char SHARED_TRUNK_ALWAYS_BLOCKED[] =
    "1900,"
    "1242,1246,1264,1268,1284,1345,1441,1473,1649,1658,1664,"
    "1721,1758,1767,1784,1809,1829,1849,1868,1869,1876,"
    "1456,1500,1521,1522,1523,1524,1525,1526,1527,1528,1529,"
    "1533,1544,1566,1577,1588,1600,1622,1700,1710,1880,1881,1882";

/* 1-NPA-976-XXXX: the 976 premium exchange can sit under any area code, so a
 * "1976" prefix (area code 976, which does not exist) never matches it. */
static bool is_nanp_premium_exchange(const char *num) {
    return strlen(num) == 11u && num[0] == '1' && strncmp(num + 4, "976", 3) == 0;
}

/* Rules no prefix list can express, for 11-digit 1-NPA-NXX-XXXX numbers:
 * reserved area codes (N9X, 37X, 96X are held for expansion, so nothing
 * legitimate lives there) and NPA-555-1212 directory assistance, which is
 * charged per call. */
static bool is_nanp_reserved_or_paid_service(const char *num) {
    if (strlen(num) != 11u || num[0] != '1') return false;
    if (num[2] == '9') return true;                          /* N9X */
    if (num[1] == '3' && num[2] == '7') return true;         /* 37X */
    if (num[1] == '9' && num[2] == '6') return true;         /* 96X */
    return strcmp(num + 4, "5551212") == 0;
}

static bool is_emergency_number(const char *num) {
    /* Strip leading international exit prefixes (011 or 00) before inspection */
    const char *p = num;
    if (strncmp(p, "011", 3) == 0) p += 3;
    else if (strncmp(p, "00", 2) == 0) p += 2;

    /* Exact global emergency & crisis short codes (with or without leading 1) */
    static const char *const EXACT_EMERG[] = {
        "911", "1911", "933", "1933", "988", "1988",
        "112", "999", "000", "111", "106",
        "110", "113", "114", "115", "117", "118", "119",
        "15", "17", "18", "061", "062", "080", "091", "092",
        "100", "101", "102", "103", "104", "107", "108", "109",
        "120", "122", "123", "130", "131", "132", "133", "144",
        "150", "155", "158", "166", "177",
        "190", "191", "192", "193", "194", "197", "199",
        "912", "990", "991", "992", "993", "994", "995", "997", "998",
        "10111", "10177",
        /* Country-code + emergency combinations (e.g. 44999, 49112, 61000, 64111) */
        "44999", "44112", "49110", "49112", "33112", "3315", "3317", "3318",
        "39112", "39113", "39115", "39118", "34112", "31112", "32112",
        "46112", "47112", "47113", "45112", "41112", "41117", "41118", "41144",
        "43112", "43122", "43133", "43144", "48112", "48997", "48998", "48999",
        "61000", "61112", "64111", "81110", "81119", "82112", "82119",
        "86110", "86119", "86120", "91112", "91100", "91101", "91102", "91108",
        "55190", "55192", "55193", "52911", "2710111", "2710177", "27112",
        NULL
    };
    for (size_t i = 0; EXACT_EMERG[i] != NULL; ++i) {
        if (strcmp(num, EXACT_EMERG[i]) == 0 || strcmp(p, EXACT_EMERG[i]) == 0) {
            return true;
        }
    }
    /* Block any number prefixed with emergency short codes (e.g. 911xxxx, 1911xxx, 112xxx, 999xxx, 000xxx) */
    if (strncmp(p, "911", 3) == 0 || strncmp(p, "1911", 4) == 0 ||
        strncmp(p, "933", 3) == 0 || strncmp(p, "1933", 4) == 0 ||
        strncmp(p, "988", 3) == 0 || strncmp(p, "1988", 4) == 0 ||
        strncmp(p, "112", 3) == 0 || strncmp(p, "999", 3) == 0 ||
        strncmp(p, "000", 3) == 0 || strncmp(p, "111", 3) == 0) {
        return true;
    }
    /* Block NANP N11 area codes (1-X11-...) and N11 exchanges (1-XXX-X11-...) */
    if (strlen(p) == 11 && p[0] == '1') {
        if (p[2] == '1' && p[3] == '1') return true;
        if (p[5] == '1' && p[6] == '1') return true;
    }
    return false;
}

static uint8_t normalize_and_validate_number(const char *raw, size_t raw_len,
                                             const phone_trunk_t *trunk,
                                             char out_num[PHN_MAX_DIGITS + 2]) {
    size_t n = 0;
    for (size_t i = 0; i < raw_len; ++i) {
        unsigned char c = (unsigned char)raw[i];
        if (isdigit(c)) {
            if (n >= PHN_MAX_DIGITS) return PHN_RSN_BAD_NUMBER;
            out_num[n++] = (char)c;
        } else if (c == '+' || c == '-' || c == ' ' || c == '(' || c == ')' || c == '.') {
            continue;
        } else {
            return PHN_RSN_BAD_NUMBER;
        }
    }
    out_num[n] = '\0';

    /* Unconditionally block emergency numbers worldwide on ALL trunks (shared & BYO SIP) */
    if (is_emergency_number(out_num)) {
        return PHN_RSN_NUMBER_BLOCKED;
    }
    /* Allow VoIP.ms free echo test (4443) for audio verification */
    if (strcmp(out_num, "4443") == 0) {
        return PHN_RSN_OK;
    }
    /* Reject all other short codes (< 7 digits, or < 7 digits after stripping 011/00) */
    {
        const char *stripped = out_num;
        if (strncmp(stripped, "011", 3) == 0) stripped += 3;
        else if (strncmp(stripped, "00", 2) == 0) stripped += 2;
        if (n < 7u || n > 15u || strlen(stripped) < 7u) {
            return PHN_RSN_NUMBER_BLOCKED;
        }
    }

    /* Convenience: normalize 10-digit NANP NXX-NXX-XXXX -> 1NXXNXXXXXX */
    if (n == 10u && out_num[0] >= '2' && out_num[0] <= '9') {
        memmove(out_num + 1, out_num, n + 1);
        out_num[0] = '1';
        n++;
    }

    /* Re-check emergency / N11 rules after 10->11 NANP normalization */
    if (is_emergency_number(out_num)) {
        return PHN_RSN_NUMBER_BLOCKED;
    }

    if (trunk->trunk_kind == PHN_TRUNK_SHARED) {
        /* An empty allow list means the safe default (NANP only), never "anything". */
        const char *allowed = trunk->allowed_prefixes[0] ? trunk->allowed_prefixes : "1";
        /* When shared trunk restricts to NANP ('1'), enforce strict 11-digit 1-NXX-NXX-XXXX */
        if (strcmp(allowed, "1") == 0) {
            if (n != 11u || out_num[0] != '1' ||
                out_num[1] < '2' || out_num[1] > '9' ||
                out_num[4] < '2' || out_num[4] > '9') {
                return PHN_RSN_NUMBER_BLOCKED;
            }
        }
        if (csv_prefix_matches(SHARED_TRUNK_ALWAYS_BLOCKED, out_num) ||
            is_nanp_premium_exchange(out_num) || is_nanp_reserved_or_paid_service(out_num)) {
            return PHN_RSN_NUMBER_BLOCKED;
        }
        if (trunk->blocked_prefixes[0] && csv_prefix_matches(trunk->blocked_prefixes, out_num)) {
            return PHN_RSN_NUMBER_BLOCKED;
        }
        if (!csv_prefix_matches(allowed, out_num)) {
            return PHN_RSN_NUMBER_BLOCKED;
        }
    }
    return PHN_RSN_OK;
}

/* =========================================================================
 * SIP Digest Authentication (RFC 2617 / RFC 7616: MD5 & SHA-256)
 * ========================================================================= */
static int hash_hex(const EVP_MD *md, const char *data, char *out_hex) {
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int dlen = 0;
    if (!EVP_Digest(data, strlen(data), digest, &dlen, md, NULL)) return -1;
    static const char hex[] = "0123456789abcdef";
    for (unsigned int i = 0; i < dlen; ++i) {
        out_hex[i * 2]     = hex[digest[i] >> 4];
        out_hex[i * 2 + 1] = hex[digest[i] & 0x0Fu];
    }
    out_hex[dlen * 2] = '\0';
    return 0;
}

/* Append to a fixed buffer. Returns false, leaving *len unchanged, if the
 * text would not fit; never writes past cap. */
static bool buf_appendf(char *out, size_t cap, size_t *len, const char *fmt, ...) {
    if (*len >= cap) return false;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(out + *len, cap - *len, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= cap - *len) {
        out[*len] = '\0';
        return false;
    }
    *len += (size_t)n;
    return true;
}

static bool parse_auth_param(const char *hdr, const char *key, char *out, size_t cap) {
    size_t klen = strlen(key);
    const char *p = hdr;
    while (*p) {
        while (*p && (isspace((unsigned char)*p) || *p == ',')) p++;
        if (strncasecmp(p, key, klen) == 0 && p[klen] == '=') {
            p += klen + 1;
            size_t i = 0;
            if (*p == '"') {
                p++;
                while (*p && *p != '"' && i + 1 < cap) out[i++] = *p++;
            } else {
                while (*p && *p != ',' && !isspace((unsigned char)*p) && i + 1 < cap) out[i++] = *p++;
            }
            out[i] = '\0';
            return true;
        }
        while (*p && *p != ',') {
            if (*p == '"') {
                p++;
                while (*p && *p != '"') p++;
                if (*p == '"') p++;
            } else {
                p++;
            }
        }
    }
    return false;
}

static bool build_digest_header(const char *challenge, const char *method,
                                const char *uri, const char *user, const char *pass,
                                bool is_proxy, char *out, size_t cap) {
    char realm[128] = "", nonce[160] = "", qop[64] = "", opaque[128] = "", algo[32] = "MD5";
    const char *dig = strcasestr(challenge, "Digest ");
    if (!dig) return false;
    dig += 7;
    if (!parse_auth_param(dig, "realm", realm, sizeof(realm)) ||
        !parse_auth_param(dig, "nonce", nonce, sizeof(nonce))) {
        return false;
    }
    parse_auth_param(dig, "qop", qop, sizeof(qop));
    parse_auth_param(dig, "opaque", opaque, sizeof(opaque));
    parse_auth_param(dig, "algorithm", algo, sizeof(algo));

    const EVP_MD *md = (strcasestr(algo, "SHA-256") != NULL) ? EVP_sha256() : EVP_md5();
    char a1_in[512], a2_in[512], ha1[130], ha2[130], resp_in[768], resp[130];
    size_t a1_len = 0, a2_len = 0, resp_len = 0;
    if (!buf_appendf(a1_in, sizeof(a1_in), &a1_len, "%s:%s:%s", user, realm, pass) ||
        !buf_appendf(a2_in, sizeof(a2_in), &a2_len, "%s:%s", method, uri)) {
        return false;
    }
    if (hash_hex(md, a1_in, ha1) != 0 || hash_hex(md, a2_in, ha2) != 0) return false;

    bool use_qop_auth = (strcasestr(qop, "auth") != NULL);
    char cnonce[24] = "";
    if (use_qop_auth) {
        rand_hex(cnonce, 8);
        if (!buf_appendf(resp_in, sizeof(resp_in), &resp_len, "%s:%s:00000001:%s:auth:%s",
                         ha1, nonce, cnonce, ha2)) return false;
    } else {
        if (!buf_appendf(resp_in, sizeof(resp_in), &resp_len, "%s:%s:%s", ha1, nonce, ha2)) return false;
    }
    if (hash_hex(md, resp_in, resp) != 0) return false;

    /* Every piece is bounds-checked: a long realm/nonce/opaque from the
     * carrier must fail the auth attempt, never run past `out`. */
    size_t len = 0;
    bool ok = buf_appendf(out, cap, &len,
                          "%s: Digest username=\"%s\", realm=\"%s\", nonce=\"%s\", uri=\"%s\", "
                          "response=\"%s\", algorithm=%s",
                          is_proxy ? "Proxy-Authorization" : "Authorization",
                          user, realm, nonce, uri, resp, algo);
    if (ok && use_qop_auth)
        ok = buf_appendf(out, cap, &len, ", qop=auth, nc=00000001, cnonce=\"%s\"", cnonce);
    if (ok && opaque[0])
        ok = buf_appendf(out, cap, &len, ", opaque=\"%s\"", opaque);
    if (ok)
        ok = buf_appendf(out, cap, &len, "\r\n");
    if (!ok && cap > 0) out[0] = '\0';
    return ok;
}

/* =========================================================================
 * Active Call Session & SIP/RTP <-> UzeNet 'U','V' Audio Bridge
 * ========================================================================= */
typedef struct {
    bool                 in_use;
    uint16_t             uid;
    uint32_t             session_token;
    phone_trunk_t        trunk;
    char                 dialed[PHN_MAX_DIGITS + 2];

    /* Call lifecycle */
    volatile int         hangup_req;
    uint8_t              dtmf_q[16];       /* keypad digits waiting to be sent (c->lock) */
    uint8_t              dtmf_head, dtmf_tail;
    uint64_t             last_dtmf_ms;
    uint8_t              call_state;
    int64_t              log_row_id;       /* phone_call_log row, written once answered */
    uint32_t             billed_sec;       /* seconds already added to phone_daily_usage */
    uint64_t             last_checkpoint_ms;
    uint32_t             allowed_sec;
    time_t               started_at;
    uint64_t             started_mono_ms;
    uint64_t             active_since_ms;
    uint64_t             last_uze_rx_ms;
    uint32_t             uv_foreign_drops;  /* UV packets with our token from another address */
    uint32_t             sip_foreign_drops; /* SIP from anyone but the carrier, or not our dialog */
    uint32_t             rtp_foreign_drops; /* RTP from anyone but the negotiated media address */

    /* Network sockets */
    int                  sip_fd;
    int                  rtp_fd;
    struct sockaddr_in   sip_remote;
    struct sockaddr_in   rtp_remote;
    bool                 rtp_remote_valid;
    struct sockaddr_in   rtp_rx_addr;       /* where carrier media actually arrives from */
    bool                 rtp_rx_valid;
    uint64_t             last_rtp_rx_ms;
    struct sockaddr_in   uze_addr;
    bool                 uze_addr_valid;
    char                 local_ip[48];
    uint16_t             sip_local_port;
    uint16_t             rtp_local_port;

    /* SIP dialog identifiers */
    char                 from_user[68];    /* From/Contact user part: caller ID digits or username */
    char                 call_id[48];
    char                 from_tag[24];
    char                 to_tag[64];
    char                 branch[40];
    uint32_t             cseq;
    bool                 auth_retried;
    char                 auth_hdr[640];

    /* RTP / UzeNet audio state */
    uint32_t             rtp_ssrc;
    uint16_t             rtp_seq;
    uint32_t             rtp_ts;
    uint16_t             uv_out_seq;
    uint32_t             uze_sample_rate;
    lin_resamp_t         rs_u2r;
    lin_resamp_t         rs_r2u;
    int16_t              u2r_pcm_buf[512];
    size_t               u2r_pcm_len;
    int16_t              r2u_pcm_buf[512];
    size_t               r2u_pcm_len;

    pthread_mutex_t      lock;
    pthread_t            thread;
} phone_call_t;

static phone_call_t g_calls[MAX_ACTIVE_CALLS];
static pthread_mutex_t g_calls_lock = PTHREAD_MUTEX_INITIALIZER;

static int resolve_ipv4(const char *host, uint16_t port, struct sockaddr_in *out) {
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(host, NULL, &hints, &res) != 0 || !res) return -1;
    memset(out, 0, sizeof(*out));
    out->sin_family = AF_INET;
    out->sin_port = htons(port);
    out->sin_addr = ((struct sockaddr_in *)res->ai_addr)->sin_addr;
    freeaddrinfo(res);
    return 0;
}

static void detect_local_ip(const struct sockaddr_in *target, char out[48]) {
    const char *override = getenv("UZENET_PHONE_PUBLIC_IP");
    if (!override || !*override) override = getenv("UZENET_UN_RELAY_IPV4");
    if (override && *override) {
        snprintf(out, 48, "%s", override);
        return;
    }
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s >= 0) {
        struct sockaddr_in local;
        socklen_t llen = sizeof(local);
        if (connect(s, (const struct sockaddr *)target, sizeof(*target)) == 0 &&
            getsockname(s, (struct sockaddr *)&local, &llen) == 0 &&
            inet_ntop(AF_INET, &local.sin_addr, out, 48) != NULL) {
            close(s);
            return;
        }
        close(s);
    }
    snprintf(out, 48, "127.0.0.1");
}

static bool parse_sdp_media(const char *msg, struct sockaddr_in *out_rtp) {
    const char *body = strstr(msg, "\r\n\r\n");
    if (!body) return false;
    body += 4;
    char ip[64] = "";
    int port = 0;
    const char *line = body;
    while (*line) {
        const char *eol = strstr(line, "\r\n");
        size_t len = eol ? (size_t)(eol - line) : strlen(line);
        if (len > 9 && strncmp(line, "c=IN IP4 ", 9) == 0) {
            size_t i = 0;
            const char *p = line + 9;
            while (p < line + len && *p != '/' && !isspace((unsigned char)*p) && i + 1 < sizeof(ip)) {
                ip[i++] = *p++;
            }
            ip[i] = '\0';
        } else if (len > 8 && strncmp(line, "m=audio ", 8) == 0) {
            port = atoi(line + 8);
        }
        if (!eol) break;
        line = eol + 2;
    }
    if (!ip[0] || port <= 0 || port > 65535) return false;
    struct in_addr ina;
    if (inet_pton(AF_INET, ip, &ina) != 1) return false;
    memset(out_rtp, 0, sizeof(*out_rtp));
    out_rtp->sin_family = AF_INET;
    out_rtp->sin_port = htons((uint16_t)port);
    out_rtp->sin_addr = ina;
    return true;
}

/* RFC 3261 7.3.3 compact header names, so a carrier that sends "i:" or "f:"
 * still matches the dialog checks below. */
static char sip_compact_name(const char *name) {
    static const struct { const char *full; char compact; } map[] = {
        {"Call-ID", 'i'}, {"From", 'f'}, {"To", 't'}, {"Via", 'v'},
        {"Contact", 'm'}, {"Content-Length", 'l'}, {"Content-Type", 'c'},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); ++i) {
        if (strcasecmp(name, map[i].full) == 0) return map[i].compact;
    }
    return 0;
}

/* If the header line at p is `name` (full or compact form), return its value. */
static const char *sip_header_value(const char *p, const char *eol, const char *name) {
    size_t nlen = strlen(name);
    char compact = sip_compact_name(name);
    const char *colon = NULL;
    if ((size_t)(eol - p) > nlen && strncasecmp(p, name, nlen) == 0) colon = p + nlen;
    else if (compact && eol - p > 1 && tolower((unsigned char)p[0]) == compact) colon = p + 1;
    if (!colon) return NULL;
    while (colon < eol && (*colon == ' ' || *colon == '\t')) colon++;
    if (colon >= eol || *colon != ':') return NULL;
    const char *v = colon + 1;
    while (v < eol && isspace((unsigned char)*v)) v++;
    return v;
}

static bool extract_sip_header(const char *msg, const char *name, char *out, size_t cap) {
    const char *p = msg;
    while (*p) {
        const char *eol = strstr(p, "\r\n");
        if (!eol || eol == p) break;
        const char *v = sip_header_value(p, eol, name);
        if (v) {
            const char *e = eol;
            while (e > v && isspace((unsigned char)e[-1])) e--;
            size_t vlen = (size_t)(e - v);
            if (vlen >= cap) vlen = cap - 1;
            memcpy(out, v, vlen);
            out[vlen] = '\0';
            return true;
        }
        p = eol + 2;
    }
    return false;
}

/* The ;tag= parameter of a From/To header, or "" if it has none. */
static void extract_header_tag(const char *msg, const char *name, char *out, size_t cap) {
    char h[256];
    out[0] = '\0';
    if (!extract_sip_header(msg, name, h, sizeof(h))) return;
    const char *t = strcasestr(h, ";tag=");
    if (!t) return;
    t += 5;
    size_t i = 0;
    while (*t && *t != ';' && *t != '>' && !isspace((unsigned char)*t) && i + 1 < cap) out[i++] = *t++;
    out[i] = '\0';
}

static void extract_to_tag(const char *msg, char *out, size_t cap) {
    char tag[64];
    extract_header_tag(msg, "To", tag, sizeof(tag));
    if (tag[0]) snprintf(out, cap, "%s", tag);
}

/* Public unicast IPv4: not loopback, private, CGNAT, link-local, multicast,
 * documentation, benchmarking or reserved space. */
static bool is_public_ipv4(struct in_addr a) {
    uint32_t ip = ntohl(a.s_addr);
    static const struct { uint32_t net, mask; } blocked[] = {
        {0x00000000u, 0xFF000000u}, /* 0.0.0.0/8 */
        {0x0A000000u, 0xFF000000u}, /* 10.0.0.0/8 */
        {0x64400000u, 0xFFC00000u}, /* 100.64.0.0/10 */
        {0x7F000000u, 0xFF000000u}, /* 127.0.0.0/8 */
        {0xA9FE0000u, 0xFFFF0000u}, /* 169.254.0.0/16 */
        {0xAC100000u, 0xFFF00000u}, /* 172.16.0.0/12 */
        {0xC0000000u, 0xFFFFFF00u}, /* 192.0.0.0/24 */
        {0xC0000200u, 0xFFFFFF00u}, /* 192.0.2.0/24 */
        {0xC0A80000u, 0xFFFF0000u}, /* 192.168.0.0/16 */
        {0xC6120000u, 0xFFFE0000u}, /* 198.18.0.0/15 */
        {0xC6336400u, 0xFFFFFF00u}, /* 198.51.100.0/24 */
        {0xCB007100u, 0xFFFFFF00u}, /* 203.0.113.0/24 */
        {0xE0000000u, 0xE0000000u}, /* 224.0.0.0/4 multicast + 240.0.0.0/4 reserved */
    };
    for (size_t i = 0; i < sizeof(blocked) / sizeof(blocked[0]); ++i) {
        if ((ip & blocked[i].mask) == blocked[i].net) return false;
    }
    return true;
}

static bool same_sockaddr(const struct sockaddr_in *a, const struct sockaddr_in *b) {
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

/* The per-call SIP socket listens on every interface, so anyone who finds its
 * port can send to it. Only the carrier we sent the INVITE to may talk to us. */
static bool sip_from_carrier(const phone_call_t *c, const struct sockaddr_in *from) {
    return same_sockaddr(from, &c->sip_remote);
}

/* Requests (BYE, re-INVITE, OPTIONS) may come from another port on the
 * carrier's host, so for those only the address must match. */
static bool sip_from_carrier_host(const phone_call_t *c, const struct sockaddr_in *from) {
    return from->sin_addr.s_addr == c->sip_remote.sin_addr.s_addr;
}

/* Carrier media must come from the address its SDP gave. If it arrives from
 * another port on that host (some media servers send from a different port),
 * follow it, but only once the current source has been quiet for a while, so
 * a stranger on a shared address cannot cut in. Call with c->lock held. */
static bool rtp_from_carrier(phone_call_t *c, const struct sockaddr_in *from, uint64_t now) {
    if (!c->rtp_remote_valid) return false;
    if (c->rtp_rx_valid && same_sockaddr(from, &c->rtp_rx_addr)) {
        c->last_rtp_rx_ms = now;
        return true;
    }
    bool exact = same_sockaddr(from, &c->rtp_remote);
    bool same_host = from->sin_addr.s_addr == c->rtp_remote.sin_addr.s_addr;
    if (exact || (same_host && (!c->rtp_rx_valid || now - c->last_rtp_rx_ms >= UV_REBIND_QUIET_MS))) {
        c->rtp_rx_addr = *from;
        c->rtp_rx_valid = true;
        c->last_rtp_rx_ms = now;
        return true;
    }
    return false;
}

static void note_sip_drop(phone_call_t *c, const struct sockaddr_in *from, const char *what) {
    char ip[INET_ADDRSTRLEN] = "?";
    inet_ntop(AF_INET, &from->sin_addr, ip, sizeof(ip));
    /* First few only: a flood must not flood syslog too. */
    if (c->sip_foreign_drops++ < 5u) {
        syslog(LOG_WARNING, "call uid=%u: dropped SIP %s from %s:%u (not the carrier or not this call)",
               (unsigned)c->uid, what, ip, (unsigned)ntohs(from->sin_port));
    }
}

/* A response is for this call only if it echoes our Call-ID and From tag. */
static bool sip_response_is_ours(const phone_call_t *c, const char *msg) {
    char cid[128], ftag[64];
    if (!extract_sip_header(msg, "Call-ID", cid, sizeof(cid)) || strcmp(cid, c->call_id) != 0) return false;
    extract_header_tag(msg, "From", ftag, sizeof(ftag));
    return strcmp(ftag, c->from_tag) == 0;
}

/* A request from the far end belongs to our dialog: same Call-ID, its To tag is
 * our From tag, and its From tag is the remote tag we learned (if any yet). */
static bool sip_request_in_dialog(const phone_call_t *c, const char *msg) {
    char cid[128], ttag[64], ftag[64];
    if (!extract_sip_header(msg, "Call-ID", cid, sizeof(cid)) || strcmp(cid, c->call_id) != 0) return false;
    extract_header_tag(msg, "To", ttag, sizeof(ttag));
    extract_header_tag(msg, "From", ftag, sizeof(ftag));
    if (strcmp(ttag, c->from_tag) != 0) return false;
    return !c->to_tag[0] || strcmp(ftag, c->to_tag) == 0;
}

/* The caller ID is free text ("+1 (404) 555-0100"); a SIP URI user part must
 * not contain spaces or parentheses. Keep a leading '+' and the digits, or
 * fall back to the account username. */
static void sip_user_from_caller_id(const char *cid, const char *fallback, char *out, size_t cap) {
    size_t n = 0;
    const char *p = cid ? cid : "";
    while (*p == ' ') p++;
    if (*p == '+' && n + 1 < cap) out[n++] = *p++;
    for (; *p && n + 1 < cap; ++p) {
        if (isdigit((unsigned char)*p)) out[n++] = *p;
    }
    out[n] = '\0';
    if (n == 0 || (n == 1 && out[0] == '+')) snprintf(out, cap, "%s", fallback ? fallback : "");
}

/* Media address from the far end's SDP. A BYO carrier is user-controlled, so it
 * may not aim our RTP at loopback or private space. c=0.0.0.0 means "hold". */
static void call_set_rtp_remote(phone_call_t *c, const struct sockaddr_in *ep) {
    if (ep->sin_addr.s_addr != 0 && c->trunk.trunk_kind == PHN_TRUNK_PERSONAL &&
        !g_allow_private_byo && !is_public_ipv4(ep->sin_addr)) {
        syslog(LOG_WARNING, "call uid=%u: BYO carrier sent a non-public media address; ignored",
               (unsigned)c->uid);
        return;
    }
    pthread_mutex_lock(&c->lock);
    if (!c->rtp_remote_valid || !same_sockaddr(ep, &c->rtp_remote)) c->rtp_rx_valid = false;
    c->rtp_remote = *ep;
    c->rtp_remote_valid = (ep->sin_addr.s_addr != 0);
    pthread_mutex_unlock(&c->lock);
}

static int build_local_sdp(const phone_call_t *c, char *sdp, size_t cap) {
    return snprintf(sdp, cap,
                    "v=0\r\n"
                    "o=uzenet %u 1 IN IP4 %s\r\n"
                    "s=UzeNetPhone\r\n"
                    "c=IN IP4 %s\r\n"
                    "t=0 0\r\n"
                    "m=audio %u RTP/AVP 0 101\r\n"
                    "a=rtpmap:0 PCMU/8000\r\n"
                    "a=rtpmap:101 telephone-event/8000\r\n"
                    "a=fmtp:101 0-16\r\n"
                    "a=ptime:20\r\n"
                    "a=sendrecv\r\n",
                    c->rtp_ssrc, c->local_ip, c->local_ip, (unsigned)c->rtp_local_port);
}

/* Copy every header line called `name` (full or compact) as "name: value\r\n". */
static bool copy_header_lines(const char *msg, const char *name, char *out, size_t cap, size_t *len) {
    const char *p = msg;
    while (*p) {
        const char *eol = strstr(p, "\r\n");
        if (!eol || eol == p) break;
        const char *v = sip_header_value(p, eol, name);
        if (v && !buf_appendf(out, cap, len, "%s: %.*s\r\n", name, (int)(eol - v), v)) return false;
        p = eol + 2;
    }
    return true;
}

/* Answer a request from the carrier. All Via (and, for INVITE, Record-Route)
 * lines are echoed in order; with_sdp adds our Contact and media description. */
static void send_sip_response(phone_call_t *c, const char *req, const struct sockaddr_in *to_addr,
                              const char *status, bool with_sdp) {
    char pkt[2048], from_h[256] = "", to_h[256] = "", cid[128] = "", cseq[64] = "", sdp[512] = "";
    size_t len = 0;
    extract_sip_header(req, "From", from_h, sizeof(from_h));
    extract_sip_header(req, "To", to_h, sizeof(to_h));
    extract_sip_header(req, "Call-ID", cid, sizeof(cid));
    extract_sip_header(req, "CSeq", cseq, sizeof(cseq));
    bool ok = buf_appendf(pkt, sizeof(pkt), &len, "SIP/2.0 %s\r\n", status) &&
              copy_header_lines(req, "Via", pkt, sizeof(pkt), &len) &&
              (!with_sdp || copy_header_lines(req, "Record-Route", pkt, sizeof(pkt), &len)) &&
              buf_appendf(pkt, sizeof(pkt), &len, "From: %s\r\nTo: %s%s%s\r\nCall-ID: %s\r\nCSeq: %s\r\n",
                          from_h, to_h, strcasestr(to_h, ";tag=") ? "" : ";tag=",
                          strcasestr(to_h, ";tag=") ? "" : c->from_tag, cid, cseq);
    if (ok && with_sdp) {
        int sn = build_local_sdp(c, sdp, sizeof(sdp));
        ok = sn > 0 && (size_t)sn < sizeof(sdp) &&
             buf_appendf(pkt, sizeof(pkt), &len,
                         "Contact: <sip:%s@%s:%u>\r\nContent-Type: application/sdp\r\n"
                         "Content-Length: %d\r\n\r\n%s",
                         c->trunk.username, c->local_ip, (unsigned)c->sip_local_port, sn, sdp);
    } else if (ok) {
        ok = buf_appendf(pkt, sizeof(pkt), &len, "Content-Length: 0\r\n\r\n");
    }
    if (ok) {
        (void)sendto(c->sip_fd, pkt, len, 0, (const struct sockaddr *)to_addr, sizeof(*to_addr));
    }
}

static void send_sip_invite(phone_call_t *c) {
    char sdp[512], pkt[2048];
    int sn = build_local_sdp(c, sdp, sizeof(sdp));
    if (sn <= 0 || (size_t)sn >= sizeof(sdp)) return;

    int n = snprintf(pkt, sizeof(pkt),
                     "INVITE sip:%s@%s:%u SIP/2.0\r\n"
                     "Via: SIP/2.0/UDP %s:%u;rport;branch=%s\r\n"
                     "Max-Forwards: 70\r\n"
                     "From: <sip:%s@%s>;tag=%s\r\n"
                     "To: <sip:%s@%s>\r\n"
                     "Contact: <sip:%s@%s:%u>\r\n"
                     "Call-ID: %s\r\n"
                     "CSeq: %u INVITE\r\n"
                     "User-Agent: UzeNetPhone/1.0\r\n"
                     "Allow: INVITE, ACK, CANCEL, BYE, OPTIONS\r\n"
                     "%s"
                     "Content-Type: application/sdp\r\n"
                     "Content-Length: %zu\r\n"
                     "\r\n"
                     "%s",
                     c->dialed, c->trunk.host, (unsigned)c->trunk.port,
                     c->local_ip, (unsigned)c->sip_local_port, c->branch,
                     c->from_user, c->trunk.host, c->from_tag,
                     c->dialed, c->trunk.host,
                     c->trunk.username, c->local_ip, (unsigned)c->sip_local_port,
                     c->call_id,
                     c->cseq,
                     c->auth_hdr,
                     strlen(sdp),
                     sdp);
    if (n > 0 && (size_t)n < sizeof(pkt)) {
        (void)sendto(c->sip_fd, pkt, (size_t)n, 0,
                     (struct sockaddr *)&c->sip_remote, sizeof(c->sip_remote));
    }
}

/* Send an in-dialog or transaction request. `to_tag` may be "" (CANCEL must
 * carry the INVITE's untagged To); `extra_hdrs` holds full header lines such as
 * a digest Authorization header, or "". */
static void send_sip_request(phone_call_t *c, const char *method, uint32_t seq, const char *branch,
                             const char *to_tag, const char *extra_hdrs) {
    char pkt[2048];
    char to_suffix[80] = "";
    if (to_tag && to_tag[0]) snprintf(to_suffix, sizeof(to_suffix), ";tag=%s", to_tag);
    int n = snprintf(pkt, sizeof(pkt),
                     "%s sip:%s@%s:%u SIP/2.0\r\n"
                     "Via: SIP/2.0/UDP %s:%u;rport;branch=%s\r\n"
                     "Max-Forwards: 70\r\n"
                     "From: <sip:%s@%s>;tag=%s\r\n"
                     "To: <sip:%s@%s>%s\r\n"
                     "Call-ID: %s\r\n"
                     "CSeq: %u %s\r\n"
                     "User-Agent: UzeNetPhone/1.0\r\n"
                     "%s"
                     "Content-Length: 0\r\n"
                     "\r\n",
                     method, c->dialed, c->trunk.host, (unsigned)c->trunk.port,
                     c->local_ip, (unsigned)c->sip_local_port, branch,
                     c->from_user, c->trunk.host, c->from_tag,
                     c->dialed, c->trunk.host, to_suffix,
                     c->call_id,
                     seq, method,
                     extra_hdrs ? extra_hdrs : "");
    if (n > 0 && (size_t)n < sizeof(pkt)) {
        (void)sendto(c->sip_fd, pkt, (size_t)n, 0,
                     (struct sockaddr *)&c->sip_remote, sizeof(c->sip_remote));
    }
}

static void send_sip_simple(phone_call_t *c, const char *method, uint32_t seq, const char *branch) {
    send_sip_request(c, method, seq, branch, c->to_tag, "");
}

static void send_sip_200_ok_for_request(phone_call_t *c, const char *req,
                                        const struct sockaddr_in *from) {
    send_sip_response(c, req, from, "200 OK", false);
}

static void send_rtp_pcmu(phone_call_t *c, const int16_t *pcm160) {
    if (!c->rtp_remote_valid || c->rtp_fd < 0) return;
    uint8_t pkt[12 + RTP_FRAME_SAMPLES];
    pkt[0] = 0x80u;
    pkt[1] = RTP_PT_PCMU;
    uint16_t seq = c->rtp_seq++;
    pkt[2] = (uint8_t)(seq >> 8);
    pkt[3] = (uint8_t)(seq & 0xFFu);
    uint32_t ts = c->rtp_ts;
    c->rtp_ts += RTP_FRAME_SAMPLES;
    pkt[4] = (uint8_t)(ts >> 24);
    pkt[5] = (uint8_t)(ts >> 16);
    pkt[6] = (uint8_t)(ts >> 8);
    pkt[7] = (uint8_t)(ts & 0xFFu);
    pkt[8] = (uint8_t)(c->rtp_ssrc >> 24);
    pkt[9] = (uint8_t)(c->rtp_ssrc >> 16);
    pkt[10] = (uint8_t)(c->rtp_ssrc >> 8);
    pkt[11] = (uint8_t)(c->rtp_ssrc & 0xFFu);
    for (size_t i = 0; i < RTP_FRAME_SAMPLES; ++i) {
        pkt[12 + i] = ulaw_encode(pcm160[i]);
    }
    (void)sendto(c->rtp_fd, pkt, sizeof(pkt), 0,
                 (struct sockaddr *)&c->rtp_remote, sizeof(c->rtp_remote));
}

static void send_rtp_dtmf(phone_call_t *c, uint8_t digit_ascii) {
    if (!c->rtp_remote_valid || c->rtp_fd < 0) return;
    int ev = -1;
    if (digit_ascii >= '0' && digit_ascii <= '9') ev = digit_ascii - '0';
    else if (digit_ascii == '*') ev = 10;
    else if (digit_ascii == '#') ev = 11;
    else if (digit_ascii >= 'A' && digit_ascii <= 'D') ev = 12 + (digit_ascii - 'A');
    if (ev < 0) return;

    uint32_t ev_ts = c->rtp_ts;
    for (int step = 0; step < 6; ++step) {
        uint8_t pkt[16];
        bool end = (step >= 3);
        uint16_t dur = (uint16_t)((step < 3 ? (step + 1) : 4) * 160u);
        pkt[0] = 0x80u;
        pkt[1] = (uint8_t)(RTP_PT_TELEPHONE_EVENT | (step == 0 ? 0x80u : 0x00u));
        uint16_t seq = c->rtp_seq++;
        pkt[2] = (uint8_t)(seq >> 8);
        pkt[3] = (uint8_t)(seq & 0xFFu);
        pkt[4] = (uint8_t)(ev_ts >> 24);
        pkt[5] = (uint8_t)(ev_ts >> 16);
        pkt[6] = (uint8_t)(ev_ts >> 8);
        pkt[7] = (uint8_t)(ev_ts & 0xFFu);
        pkt[8] = (uint8_t)(c->rtp_ssrc >> 24);
        pkt[9] = (uint8_t)(c->rtp_ssrc >> 16);
        pkt[10] = (uint8_t)(c->rtp_ssrc >> 8);
        pkt[11] = (uint8_t)(c->rtp_ssrc & 0xFFu);
        pkt[12] = (uint8_t)ev;
        pkt[13] = (uint8_t)((end ? 0x80u : 0x00u) | 10u); /* -10 dBm0 */
        pkt[14] = (uint8_t)(dur >> 8);
        pkt[15] = (uint8_t)(dur & 0xFFu);
        (void)sendto(c->rtp_fd, pkt, sizeof(pkt), 0,
                     (struct sockaddr *)&c->rtp_remote, sizeof(c->rtp_remote));
    }
    c->rtp_ts += 640u;
}

static void send_uv_ulaw_packet(phone_call_t *c, const int16_t *pcm, size_t n) {
    if (!c->uze_addr_valid || g_uv_udp_fd < 0 || n == 0 || n > 255u) return;
    uint8_t pkt[UV_HDR_SIZE + 255u];
    /* Same 2-bit field the console sends: 0 = 3933 Hz, 1 = 15734 Hz, 2 = 7867 Hz. */
    uint8_t sdiv = (c->uze_sample_rate <= 4500u) ? 0u : ((c->uze_sample_rate >= 12000u) ? 1u : 2u);
    pkt[0] = 'U';
    pkt[1] = 'V';
    pkt[2] = (uint8_t)(c->session_token & 0xFFu);
    pkt[3] = (uint8_t)((c->session_token >> 8) & 0xFFu);
    pkt[4] = (uint8_t)((c->session_token >> 16) & 0xFFu);
    pkt[5] = (uint8_t)((c->session_token >> 24) & 0xFFu);
    pkt[6] = 0u; /* peer 0 = PSTN remote party */
    pkt[7] = (uint8_t)((UV_CODEC_ULAW8 & 0x07u) | (uint8_t)(sdiv << 3));
    uint16_t seq = c->uv_out_seq++;
    pkt[8] = (uint8_t)(seq & 0xFFu);
    pkt[9] = (uint8_t)(seq >> 8);
    pkt[10] = 0u;
    pkt[11] = 0u;
    pkt[12] = 0u;
    pkt[13] = (uint8_t)n;
    for (size_t i = 0; i < n; ++i) {
        pkt[UV_HDR_SIZE + i] = ulaw_encode(pcm[i]);
    }
    (void)sendto(g_uv_udp_fd, pkt, UV_HDR_SIZE + n, 0,
                 (struct sockaddr *)&c->uze_addr, sizeof(c->uze_addr));
}

/* Called from UzeNet 'U','V' UDP demux thread when a valid packet matches session_token */
static void call_feed_uv_uplink(phone_call_t *c, const struct sockaddr_in *from,
                                const uint8_t *pkt, size_t len) {
    if (len < UV_HDR_SIZE) return;
    uint8_t meta = pkt[7];
    uint8_t codec = meta & 0x07u;
    uint8_t sdiv_bits = (meta >> 3) & 0x03u;
    uint32_t rate = (sdiv_bits == 0u) ? 3933u : ((sdiv_bits == 1u) ? 15734u : 7867u);
    uint8_t plen = pkt[13];
    if (UV_HDR_SIZE + (size_t)plen > len) return;

    int16_t dec_pcm[512];
    size_t n_samp = 0;
    const uint8_t *pay = pkt + UV_HDR_SIZE;
    if (codec == UV_CODEC_ULAW8) {
        for (size_t i = 0; i < plen && n_samp < 512u; ++i) dec_pcm[n_samp++] = ulaw_decode(pay[i]);
    } else if (codec == UV_CODEC_ADPCM4) {
        int16_t pred = (int16_t)((uint16_t)pkt[10] | ((uint16_t)pkt[11] << 8));
        uint8_t sidx = pkt[12];
        for (size_t i = 0; i < plen && n_samp + 2u <= 512u; ++i) {
            dec_pcm[n_samp++] = ima_decode_nib(pay[i] & 0x0Fu, &pred, &sidx);
            dec_pcm[n_samp++] = ima_decode_nib(pay[i] >> 4, &pred, &sidx);
        }
    } else if (codec == UV_CODEC_PCM8) {
        for (size_t i = 0; i < plen && n_samp < 512u; ++i) {
            dec_pcm[n_samp++] = (int16_t)((int8_t)pay[i] << 8);
        }
    } else {
        return;
    }

    pthread_mutex_lock(&c->lock);
    uint64_t rx_ms = now_ms();
    /* The token alone is not proof: it is only 32 bits and travels to the
     * console in the clear. Latch the first source and follow it to a new port
     * only if it comes from the same IP after the old port went quiet (NAT
     * rebinding); anything else is dropped before it can steal the downlink. */
    if (c->uze_addr_valid && !same_sockaddr(from, &c->uze_addr)) {
        bool rebind = from->sin_addr.s_addr == c->uze_addr.sin_addr.s_addr &&
                      rx_ms - c->last_uze_rx_ms >= UV_REBIND_QUIET_MS;
        if (!rebind) {
            c->uv_foreign_drops++;
            pthread_mutex_unlock(&c->lock);
            return;
        }
    }
    c->uze_addr = *from;
    c->uze_addr_valid = true;
    c->last_uze_rx_ms = rx_ms;
    if (c->uze_sample_rate != rate) {
        c->uze_sample_rate = rate;
        resamp_init(&c->rs_u2r, rate, 8000u);
        resamp_init(&c->rs_r2u, 8000u, rate);
    }
    if (c->rtp_remote_valid && n_samp > 0) {
        /* 512 samples at 3933 Hz become ~1042 at 8 kHz: size for the worst case
         * so long packets are not cut short. */
        int16_t resampled[1100];
        size_t rn = resamp_push(&c->rs_u2r, dec_pcm, n_samp, resampled,
                                sizeof(resampled) / sizeof(resampled[0]));
        for (size_t i = 0; i < rn; ++i) {
            if (c->u2r_pcm_len < 512u) c->u2r_pcm_buf[c->u2r_pcm_len++] = resampled[i];
            if (c->u2r_pcm_len >= RTP_FRAME_SAMPLES) {
                send_rtp_pcmu(c, c->u2r_pcm_buf);
                size_t rem = c->u2r_pcm_len - RTP_FRAME_SAMPLES;
                if (rem > 0) memmove(c->u2r_pcm_buf, c->u2r_pcm_buf + RTP_FRAME_SAMPLES, rem * sizeof(int16_t));
                c->u2r_pcm_len = rem;
            }
        }
    }
    pthread_mutex_unlock(&c->lock);
}

/* RFC 3261 non-INVITE transaction timers (UDP): retransmit starting at T1,
 * doubling up to T2, and give up after Timer F = 64*T1. */
#define SIP_T1_MS       500u
#define SIP_T2_MS       4000u
#define SIP_TIMER_F_MS  (64u * SIP_T1_MS)

static void new_branch(char out[40]) {
    snprintf(out, 40, "z9hG4bK");
    rand_hex(out + 7, 8);
}

/* Parse "CSeq: <number> <METHOD>". */
static bool sip_cseq(const char *msg, uint32_t *seq, char *method, size_t cap) {
    char hdr[64] = "";
    if (!extract_sip_header(msg, "CSeq", hdr, sizeof(hdr))) return false;
    char *end = NULL;
    unsigned long v = strtoul(hdr, &end, 10);
    if (end == hdr) return false;
    while (*end == ' ' || *end == '\t') end++;
    size_t i = 0;
    while (end[i] && !isspace((unsigned char)end[i]) && i + 1 < cap) {
        method[i] = end[i];
        i++;
    }
    method[i] = '\0';
    *seq = (uint32_t)v;
    return i > 0;
}

/* End the SIP side of a call and wait for the carrier to confirm it, so a
 * lost BYE/CANCEL (or one the carrier challenges for credentials) cannot
 * leave the call, and its billing, running. Returns true once confirmed. */
static bool sip_teardown(phone_call_t *c, bool got_provisional) {
    const char *method;
    char branch[40];
    char auth[sizeof(c->auth_hdr)] = "";
    const uint32_t invite_seq = c->cseq;
    uint32_t seq;
    bool auth_tried = false;
    bool req_done = false;      /* final response to our BYE / CANCEL */
    bool invite_done = true;    /* when cancelling: final response to the INVITE */
    uint64_t limit_ms = SIP_TIMER_F_MS;

    if (c->call_state == PHN_CS_ACTIVE) {
        method = "BYE";
        new_branch(branch);
        seq = ++c->cseq;
    } else if (c->call_state == PHN_CS_DIALING || c->call_state == PHN_CS_RINGING) {
        method = "CANCEL";      /* CANCEL reuses the INVITE's branch and CSeq */
        snprintf(branch, sizeof(branch), "%s", c->branch);
        seq = invite_seq;
        invite_done = false;
        /* Nothing ever answered the INVITE: try briefly, then let it go. */
        if (!got_provisional) limit_ms = 4u * SIP_T1_MS;
    } else {
        return true;
    }

    uint64_t started = now_ms();
    uint64_t next_send = started;
    uint64_t interval = SIP_T1_MS;
    while (!req_done || !invite_done) {
        uint64_t tnow = now_ms();
        if (tnow - started >= limit_ms) {
            syslog(LOG_WARNING, "call uid=%u: %s not confirmed by the carrier after %llu ms",
                   (unsigned)c->uid, method, (unsigned long long)(tnow - started));
            break;
        }
        if (!req_done && tnow >= next_send) {
            bool is_cancel = (strcmp(method, "CANCEL") == 0);
            send_sip_request(c, method, seq, branch, is_cancel ? "" : c->to_tag, auth);
            next_send = tnow + interval;
            interval = (interval * 2u < SIP_T2_MS) ? interval * 2u : SIP_T2_MS;
        }

        struct pollfd pfd = { .fd = c->sip_fd, .events = POLLIN, .revents = 0 };
        if (poll(&pfd, 1, 50) <= 0 || !(pfd.revents & POLLIN)) continue;
        char buf[4096];
        struct sockaddr_in from;
        socklen_t flen = sizeof(from);
        ssize_t r = recvfrom(c->sip_fd, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&from, &flen);
        if (r <= 0) continue;
        buf[r] = '\0';

        if (strncmp(buf, "SIP/2.0 ", 8) != 0) {
            bool ours = sip_from_carrier_host(c, &from) && sip_request_in_dialog(c, buf);
            if (!ours) {
                note_sip_drop(c, &from, "request");
            } else if (strncmp(buf, "BYE ", 4) == 0) {
                /* The far end hung up as well: the dialog is over either way. */
                send_sip_200_ok_for_request(c, buf, &from);
                req_done = invite_done = true;
            } else if (strncmp(buf, "ACK ", 4) != 0) {
                send_sip_response(c, buf, &from, "481 Call/Transaction Does Not Exist", false);
            }
            continue;
        }
        if (!sip_from_carrier(c, &from) || !sip_response_is_ours(c, buf)) {
            note_sip_drop(c, &from, "response");
            continue;
        }
        int code = atoi(buf + 8);
        uint32_t rseq = 0;
        char rmethod[16] = "";
        if (!sip_cseq(buf, &rseq, rmethod, sizeof(rmethod))) continue;

        if (rseq == seq && strcmp(rmethod, method) == 0) {
            if (code < 200) {
                interval = SIP_T2_MS;   /* provisional: keep retransmitting, slowly */
                continue;
            }
            if ((code == 401 || code == 407) && !auth_tried && strcmp(method, "BYE") == 0) {
                char chal[512] = "";
                char req_uri[256];
                bool is_proxy = (code == 407);
                auth_tried = true;
                snprintf(req_uri, sizeof(req_uri), "sip:%s@%s:%u",
                         c->dialed, c->trunk.host, (unsigned)c->trunk.port);
                if (extract_sip_header(buf, is_proxy ? "Proxy-Authenticate" : "WWW-Authenticate",
                                       chal, sizeof(chal)) &&
                    build_digest_header(chal, "BYE", req_uri, c->trunk.username, c->trunk.password,
                                        is_proxy, auth, sizeof(auth))) {
                    new_branch(branch);
                    seq = ++c->cseq;
                    next_send = 0;
                    interval = SIP_T1_MS;
                    continue;
                }
            }
            if (code >= 300) {
                syslog(LOG_WARNING, "call uid=%u: carrier answered %s with %d",
                       (unsigned)c->uid, method, code);
            }
            req_done = true;
            continue;
        }

        if (rseq == invite_seq && strcmp(rmethod, "INVITE") == 0) {
            if (code >= 200 && code < 300) {
                /* 2xx to the INVITE: ACK it (again, if our ACK was lost). If we
                 * were cancelling, the answer won the race and the call is up,
                 * so end it properly with a BYE. */
                char ack_br[40];
                new_branch(ack_br);
                extract_to_tag(buf, c->to_tag, sizeof(c->to_tag));
                send_sip_request(c, "ACK", invite_seq, ack_br, c->to_tag, "");
                if (strcmp(method, "CANCEL") == 0) {
                    method = "BYE";
                    new_branch(branch);
                    seq = ++c->cseq;
                    req_done = false;
                    invite_done = true;
                    auth_tried = false;
                    auth[0] = '\0';
                    started = tnow;
                    limit_ms = SIP_TIMER_F_MS;
                    next_send = 0;
                    interval = SIP_T1_MS;
                }
            } else if (code >= 300) {
                /* e.g. 487 Request Terminated: ACK reuses the INVITE branch. */
                char tag[64] = "";
                extract_to_tag(buf, tag, sizeof(tag));
                send_sip_request(c, "ACK", invite_seq, c->branch, tag, "");
                invite_done = true;
            }
        }
    }
    OPENSSL_cleanse(auth, sizeof(auth));
    return req_done && invite_done;
}

/* True if the console has sent no voice for idle_sec. last_rx_ms may be a
 * little ahead of now_ms (another thread stamped it after now_ms was read):
 * that means "just heard from", not "silent for 584 million years". */
static bool console_went_quiet(uint64_t now_ms_v, uint64_t last_rx_ms, int idle_sec) {
    return idle_sec > 0 && now_ms_v > last_rx_ms &&
           now_ms_v - last_rx_ms > (uint64_t)idle_sec * 1000ULL;
}

/* Billed seconds of an answered call: rounded up, at least 1. */
static uint32_t call_billed_seconds(const phone_call_t *c, uint64_t until_ms) {
    if (c->active_since_ms == 0 || until_ms < c->active_since_ms) return 0;
    uint32_t dur = (uint32_t)((until_ms - c->active_since_ms + 999ULL) / 1000ULL);
    return dur ? dur : 1u;
}

/* While a call is up: write its usage so far, and (with recheck) confirm the
 * caller may still use the phone and the shared trunk is still switched on.
 * Returns the reason to end the call, or PHN_RSN_OK. */
static uint8_t usage_checkpoint(phone_call_t *c, uint64_t tnow, bool recheck) {
    c->last_checkpoint_ms = tnow;
    sqlite3 *db = open_accounts_db(0);
    if (!db) {
        syslog(LOG_ERR, "call uid=%u: accounts database unavailable for usage checkpoint", (unsigned)c->uid);
        return PHN_RSN_OK;   /* the call's own time limit still bounds it */
    }
    /* This runs in the media loop: if the API holds the write lock, give up
     * quickly and try again at the next checkpoint rather than stall audio. */
    sqlite3_busy_timeout(db, 250);
    (void)write_call_usage(db, c->uid, c->trunk.trunk_kind, c->dialed, "active",
                           call_billed_seconds(c, tnow), c->started_at, time(NULL),
                           &c->log_row_id, &c->billed_sec);
    uint8_t rsn = PHN_RSN_OK;
    if (recheck) {
        rsn = check_user_eligibility(db, c->uid);
        if (rsn == PHN_RSN_OK && c->trunk.trunk_kind == PHN_TRUNK_SHARED && !shared_trunk_enabled(db)) {
            rsn = PHN_RSN_NO_TRUNK;
        }
    }
    sqlite3_close(db);
    return rsn;
}

static void *call_worker_thread(void *arg) {
    phone_call_t *c = (phone_call_t *)arg;
    uint8_t end_reason = PHN_RSN_OK;
    char log_status_buf[32] = "completed";
    const char *log_status = log_status_buf;
    uint64_t invite_sent_ms = 0;
    uint64_t next_retrans_ms = 500;
    int retrans_count = 0;
    bool got_provisional = false;
    uint32_t prev_cseq = 0;          /* INVITE replaced after a digest challenge */
    char prev_branch[40] = "";
    uint64_t last_quota_push_ms = 0;
    uint64_t ended_mono_ms = 0;
    time_t ended_at = 0;
    bool state_sent = false;

    c->sip_fd = socket(AF_INET, SOCK_DGRAM, 0);
    c->rtp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (c->sip_fd < 0 || c->rtp_fd < 0 ||
        resolve_ipv4(c->trunk.host, c->trunk.port, &c->sip_remote) != 0) {
        end_reason = PHN_RSN_SIP_ERROR;
        log_status = "dns_error";
        goto finish;
    }
    /* A personal trunk host is whatever the user typed. Checked after
     * resolution, so a public name that points at 127.0.0.1 or the LAN
     * cannot turn the gateway into a probe of its own network. */
    if (c->trunk.trunk_kind == PHN_TRUNK_PERSONAL && !g_allow_private_byo &&
        !is_public_ipv4(c->sip_remote.sin_addr)) {
        syslog(LOG_WARNING, "call uid=%u: personal SIP host resolves to a non-public address; refused",
               (unsigned)c->uid);
        end_reason = PHN_RSN_NO_TRUNK;
        log_status = "byo_private_host";
        goto finish;
    }
    {
        struct sockaddr_in sa;
        socklen_t sl = sizeof(sa);
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_addr.s_addr = htonl(INADDR_ANY);
        sa.sin_port = 0;
        if (bind(c->sip_fd, (struct sockaddr *)&sa, sizeof(sa)) != 0 ||
            getsockname(c->sip_fd, (struct sockaddr *)&sa, &sl) != 0) {
            end_reason = PHN_RSN_SIP_ERROR;
            log_status = "bind_error";
            goto finish;
        }
        c->sip_local_port = ntohs(sa.sin_port);

        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_addr.s_addr = htonl(INADDR_ANY);
        sa.sin_port = 0;
        sl = sizeof(sa);
        if (bind(c->rtp_fd, (struct sockaddr *)&sa, sizeof(sa)) != 0 ||
            getsockname(c->rtp_fd, (struct sockaddr *)&sa, &sl) != 0) {
            end_reason = PHN_RSN_SIP_ERROR;
            log_status = "rtp_bind_error";
            goto finish;
        }
        c->rtp_local_port = ntohs(sa.sin_port);
    }

    detect_local_ip(&c->sip_remote, c->local_ip);
    rand_hex(c->call_id, 12);
    strncat(c->call_id, "@uzenet", sizeof(c->call_id) - strlen(c->call_id) - 1);
    rand_hex(c->from_tag, 6);
    new_branch(c->branch);
    sip_user_from_caller_id(c->trunk.caller_id, c->trunk.username, c->from_user, sizeof(c->from_user));
    c->cseq = 1u;
    c->rtp_ssrc = rand_u32();
    c->uze_sample_rate = 7867u;
    resamp_init(&c->rs_u2r, 7867u, 8000u);
    resamp_init(&c->rs_r2u, 8000u, 7867u);
    c->last_uze_rx_ms = now_ms();

    /* Tell Uzebox/ESP8266 the UDP media endpoint & token, then place SIP INVITE */
    send_media_ready(c->uid, c->session_token, g_uv_udp_port, UV_CODEC_ULAW8,
                     (uint16_t)(c->allowed_sec > 65535u ? 65535u : c->allowed_sec),
                     c->trunk.trunk_kind);
    c->call_state = PHN_CS_DIALING;
    send_state(c->uid, PHN_CS_DIALING, PHN_RSN_OK,
               (uint16_t)(c->allowed_sec > 65535u ? 65535u : c->allowed_sec));

    send_sip_invite(c);
    invite_sent_ms = now_ms();

    while (!g_stop && !c->hangup_req) {
        struct pollfd pfds[2];
        pfds[0].fd = c->sip_fd;
        pfds[0].events = POLLIN;
        pfds[1].fd = c->rtp_fd;
        pfds[1].events = POLLIN;
        int pr = poll(pfds, 2, 50);
        uint64_t tnow = now_ms();

        /* Queued keypad digits, one RFC 4733 event every 150 ms. */
        if (c->call_state == PHN_CS_ACTIVE && tnow - c->last_dtmf_ms >= 150u) {
            pthread_mutex_lock(&c->lock);
            if (c->dtmf_head != c->dtmf_tail) {
                uint8_t dtmf = c->dtmf_q[c->dtmf_head];
                c->dtmf_head = (uint8_t)((c->dtmf_head + 1u) % sizeof(c->dtmf_q));
                if (c->rtp_remote_valid) send_rtp_dtmf(c, dtmf);
                c->last_dtmf_ms = tnow;
            }
            pthread_mutex_unlock(&c->lock);
        }

        /* SIP INVITE retransmission until the carrier answers at all */
        if (c->call_state == PHN_CS_DIALING && !got_provisional) {
            if (tnow - invite_sent_ms >= next_retrans_ms) {
                if (++retrans_count >= 5) {
                    end_reason = PHN_RSN_NO_ANSWER;
                    log_status = "sip_timeout";
                    break;
                }
                send_sip_invite(c);
                invite_sent_ms = tnow;
                next_retrans_ms = (next_retrans_ms < 4000u) ? (next_retrans_ms * 2u) : 4000u;
            }
        }
        /* Overall setup limit, whatever the carrier sends: a "100 Trying" and
         * then silence must not hold the call slot (and the user's one call)
         * forever. Timer B stops once a provisional arrives, so this is ours. */
        if ((c->call_state == PHN_CS_DIALING || c->call_state == PHN_CS_RINGING) &&
            tnow - c->started_mono_ms > (uint64_t)g_ring_timeout_sec * 1000ULL) {
            end_reason = PHN_RSN_NO_ANSWER;
            log_status = "no_answer";
            break;
        }

        /* Enforce active call duration / daily quota limit + periodic remaining_sec push */
        if (c->call_state == PHN_CS_ACTIVE && c->active_since_ms > 0) {
            uint64_t elapsed_sec = (tnow - c->active_since_ms) / 1000ULL;
            if (elapsed_sec >= c->allowed_sec) {
                end_reason = PHN_RSN_TIME_LIMIT;
                log_status = "time_limit";
                break;
            }
            if (tnow - last_quota_push_ms >= 15000ULL) {
                uint32_t rem = c->allowed_sec - (uint32_t)elapsed_sec;
                send_state(c->uid, PHN_CS_ACTIVE, PHN_RSN_OK,
                           (uint16_t)(rem > 65535u ? 65535u : rem));
                last_quota_push_ms = tnow;
            }
            if (g_usage_checkpoint_sec > 0 &&
                tnow - c->last_checkpoint_ms >= (uint64_t)g_usage_checkpoint_sec * 1000ULL) {
                uint8_t rsn = usage_checkpoint(c, tnow, true);
                if (rsn != PHN_RSN_OK) {
                    syslog(LOG_INFO, "call uid=%u ended mid-call: no longer allowed (reason %u)",
                           (unsigned)c->uid, (unsigned)rsn);
                    end_reason = rsn;
                    log_status = "revoked";
                    break;
                }
            }
            if (g_media_idle_sec > 0) {
                /* The UV thread stamps last_uze_rx_ms after tnow was taken (and
                 * the checkpoint above can take a while), so it may be ahead of
                 * tnow: never subtract the other way round. */
                pthread_mutex_lock(&c->lock);
                uint64_t last_rx = c->last_uze_rx_ms;
                pthread_mutex_unlock(&c->lock);
                if (console_went_quiet(now_ms(), last_rx, g_media_idle_sec)) {
                    end_reason = PHN_RSN_OK;
                    log_status = "idle_timeout";
                    break;
                }
            }
        }

        if (pr <= 0) continue;

        /* Incoming SIP message. Responses must come from the address we sent
         * the INVITE to and carry our Call-ID and From tag; requests must come
         * from the carrier's host and belong to this dialog. Everything else is
         * dropped: the socket listens on every interface, so anyone who finds
         * its port can send to it. */
        if (pfds[0].revents & POLLIN) {
            char buf[4096];
            struct sockaddr_in from;
            socklen_t flen = sizeof(from);
            ssize_t r = recvfrom(c->sip_fd, buf, sizeof(buf) - 1, 0,
                                 (struct sockaddr *)&from, &flen);
            bool call_over = false;
            if (r > 0) {
                buf[r] = '\0';
                if (strncmp(buf, "SIP/2.0 ", 8) == 0) {
                    int code = atoi(buf + 8);
                    uint32_t rseq = 0;
                    char rmethod[16] = "";
                    if (!sip_from_carrier(c, &from) || !sip_response_is_ours(c, buf) ||
                        !sip_cseq(buf, &rseq, rmethod, sizeof(rmethod)) ||
                        strcmp(rmethod, "INVITE") != 0) {
                        note_sip_drop(c, &from, "response");
                    } else if (rseq != c->cseq) {
                        /* A retransmitted final answer to the INVITE we replaced
                         * after a digest challenge: ACK it so the carrier stops. */
                        if (prev_cseq != 0u && rseq == prev_cseq && code >= 300) {
                            char tag[64];
                            extract_header_tag(buf, "To", tag, sizeof(tag));
                            send_sip_request(c, "ACK", prev_cseq, prev_branch, tag, "");
                        }
                    } else {
                        if (code > 100 && c->call_state != PHN_CS_ACTIVE) {
                            extract_to_tag(buf, c->to_tag, sizeof(c->to_tag));
                        }
                        if (code < 180) {
                            got_provisional = true;
                        } else if (code < 200) {
                            got_provisional = true;
                            struct sockaddr_in rtp_ep;
                            if (parse_sdp_media(buf, &rtp_ep)) call_set_rtp_remote(c, &rtp_ep);
                            if (c->call_state != PHN_CS_RINGING && c->call_state != PHN_CS_ACTIVE) {
                                c->call_state = PHN_CS_RINGING;
                                send_state(c->uid, PHN_CS_RINGING, PHN_RSN_OK,
                                           (uint16_t)(c->allowed_sec > 65535u ? 65535u : c->allowed_sec));
                            }
                        } else if (code < 300) {
                            struct sockaddr_in rtp_ep;
                            if (c->call_state != PHN_CS_ACTIVE && parse_sdp_media(buf, &rtp_ep)) {
                                call_set_rtp_remote(c, &rtp_ep);
                            }
                            char ack_br[40];
                            new_branch(ack_br);
                            send_sip_simple(c, "ACK", c->cseq, ack_br);
                            if (c->call_state != PHN_CS_ACTIVE) {
                                c->call_state = PHN_CS_ACTIVE;
                                c->active_since_ms = tnow;
                                last_quota_push_ms = tnow;
                                /* Send 1 silent PCMU frame to punch NAT for symmetric RTP */
                                int16_t silence[RTP_FRAME_SAMPLES] = {0};
                                pthread_mutex_lock(&c->lock);
                                send_rtp_pcmu(c, silence);
                                pthread_mutex_unlock(&c->lock);
                                send_state(c->uid, PHN_CS_ACTIVE, PHN_RSN_OK,
                                           (uint16_t)(c->allowed_sec > 65535u ? 65535u : c->allowed_sec));
                                /* Bill from the moment of answer, so a crash or kill
                                 * cannot make the call free. */
                                usage_checkpoint(c, tnow, false);
                            }
                        } else if ((code == 401 || code == 407) && !c->auth_retried) {
                            send_sip_simple(c, "ACK", c->cseq, c->branch);
                            char chal[512] = "";
                            bool is_proxy = (code == 407);
                            bool got_chal = extract_sip_header(
                                buf, is_proxy ? "Proxy-Authenticate" : "WWW-Authenticate",
                                chal, sizeof(chal));
                            char req_uri[256];
                            snprintf(req_uri, sizeof(req_uri), "sip:%s@%s:%u",
                                     c->dialed, c->trunk.host, (unsigned)c->trunk.port);
                            if (got_chal && build_digest_header(chal, "INVITE", req_uri,
                                                                c->trunk.username, c->trunk.password,
                                                                is_proxy, c->auth_hdr, sizeof(c->auth_hdr))) {
                                c->auth_retried = true;
                                prev_cseq = c->cseq;
                                snprintf(prev_branch, sizeof(prev_branch), "%s", c->branch);
                                c->to_tag[0] = '\0';
                                c->cseq++;
                                new_branch(c->branch);
                                got_provisional = false;
                                retrans_count = 0;
                                next_retrans_ms = 500;
                                send_sip_invite(c);
                                invite_sent_ms = tnow;
                            } else {
                                end_reason = PHN_RSN_SIP_AUTH_FAIL;
                                log_status = "auth_failed";
                                call_over = true;
                            }
                        } else {
                            char status_line[96] = "";
                            const char *eol = strstr(buf, "\r\n");
                            size_t slen = eol ? (size_t)(eol - buf) : strlen(buf);
                            if (slen >= sizeof(status_line)) slen = sizeof(status_line) - 1;
                            memcpy(status_line, buf, slen);
                            status_line[slen] = '\0';
                            syslog(LOG_INFO, "call uid=%u trunk=%u rejected: %s",
                                   (unsigned)c->uid, (unsigned)c->trunk.trunk_kind, status_line);
                            send_sip_simple(c, "ACK", c->cseq, c->branch);
                            snprintf(log_status_buf, sizeof(log_status_buf), "sip_%d", code);
                            log_status = log_status_buf;
                            if (code == 401 || code == 403 || code == 407) {
                                end_reason = PHN_RSN_SIP_AUTH_FAIL;
                            } else if (code == 486 || code == 600) {
                                end_reason = PHN_RSN_BUSY;
                            } else if (code == 408 || code == 480) {
                                end_reason = PHN_RSN_NO_ANSWER;
                            } else if (code == 404 || code == 484) {
                                end_reason = PHN_RSN_BAD_NUMBER;
                            } else {
                                end_reason = PHN_RSN_SIP_ERROR;
                            }
                            call_over = true;
                        }
                    }
                } else if (!sip_from_carrier_host(c, &from)) {
                    note_sip_drop(c, &from, "request");
                } else if (!sip_request_in_dialog(c, buf)) {
                    /* The carrier, but not about this call (a keepalive probe, or a
                     * request for a dialog that is gone). */
                    if (strncmp(buf, "OPTIONS ", 8) == 0) {
                        send_sip_200_ok_for_request(c, buf, &from);
                    } else if (strncmp(buf, "ACK ", 4) != 0) {
                        note_sip_drop(c, &from, "request");
                        send_sip_response(c, buf, &from, "481 Call/Transaction Does Not Exist", false);
                    }
                } else if (strncmp(buf, "BYE ", 4) == 0) {
                    send_sip_200_ok_for_request(c, buf, &from);
                    end_reason = PHN_RSN_REMOTE_BYE;
                    log_status = "remote_bye";
                    c->call_state = PHN_CS_ENDED;
                    call_over = true;
                } else if (strncmp(buf, "INVITE ", 7) == 0 || strncmp(buf, "UPDATE ", 7) == 0) {
                    /* Session refresh or media change (RFC 4028 / 3311): take
                     * the new media address and answer with ours. Left
                     * unanswered, the carrier drops the call. */
                    struct sockaddr_in rtp_ep;
                    if (parse_sdp_media(buf, &rtp_ep)) call_set_rtp_remote(c, &rtp_ep);
                    send_sip_response(c, buf, &from, "200 OK", true);
                } else if (strncmp(buf, "ACK ", 4) == 0) {
                    /* ACK for our answer to a re-INVITE: nothing to do. */
                } else if (strncmp(buf, "OPTIONS ", 8) == 0 || strncmp(buf, "INFO ", 5) == 0 ||
                           strncmp(buf, "NOTIFY ", 7) == 0) {
                    send_sip_200_ok_for_request(c, buf, &from);
                } else {
                    send_sip_response(c, buf, &from, "501 Not Implemented", false);
                }
            }
            if (call_over) break;
        }

        /* Incoming RTP PCMU -> Resample 8000 Hz -> Uzebox rate -> 'U','V' UDP */
        if (pfds[1].revents & POLLIN) {
            uint8_t rtp[1500];
            struct sockaddr_in from;
            socklen_t flen = sizeof(from);
            ssize_t r = recvfrom(c->rtp_fd, rtp, sizeof(rtp), 0,
                                 (struct sockaddr *)&from, &flen);
            if (r > 12 && (rtp[0] & 0xC0u) == 0x80u) {
                uint8_t cc = rtp[0] & 0x0Fu;
                uint8_t pt = rtp[1] & 0x7Fu;
                size_t hdr_len = 12u + (size_t)cc * 4u;
                if (rtp[0] & 0x10u) { /* RTP header extension */
                    if (hdr_len + 4u <= (size_t)r) {
                        uint16_t ext_words = (uint16_t)(((uint16_t)rtp[hdr_len + 2] << 8) | rtp[hdr_len + 3]);
                        hdr_len += 4u + (size_t)ext_words * 4u;
                    }
                }
                pthread_mutex_lock(&c->lock);
                bool media_ok = rtp_from_carrier(c, &from, tnow);
                if (!media_ok) c->rtp_foreign_drops++;
                pthread_mutex_unlock(&c->lock);
                if (media_ok && pt == RTP_PT_PCMU && hdr_len < (size_t)r) {
                    size_t n_ulaw = (size_t)r - hdr_len;
                    if (n_ulaw > 320u) n_ulaw = 320u;
                    int16_t pcm8k[320];
                    for (size_t i = 0; i < n_ulaw; ++i) pcm8k[i] = ulaw_decode(rtp[hdr_len + i]);
                    pthread_mutex_lock(&c->lock);
                    if (c->uze_addr_valid) {
                        /* 320 samples at 8 kHz are ~630 at 15734 Hz. */
                        int16_t resampled[700];
                        size_t rn = resamp_push(&c->rs_r2u, pcm8k, n_ulaw, resampled,
                                                sizeof(resampled) / sizeof(resampled[0]));
                        for (size_t i = 0; i < rn; ++i) {
                            if (c->r2u_pcm_len < 512u) c->r2u_pcm_buf[c->r2u_pcm_len++] = resampled[i];
                            if (c->r2u_pcm_len >= UV_OUT_SAMPLES) {
                                send_uv_ulaw_packet(c, c->r2u_pcm_buf, UV_OUT_SAMPLES);
                                size_t rem = c->r2u_pcm_len - UV_OUT_SAMPLES;
                                if (rem > 0) memmove(c->r2u_pcm_buf, c->r2u_pcm_buf + UV_OUT_SAMPLES, rem * sizeof(int16_t));
                                c->r2u_pcm_len = rem;
                            }
                        }
                    }
                    pthread_mutex_unlock(&c->lock);
                }
            }
        }
    }

    /* The call is over for the user (and for quota accounting) now; the SIP
     * teardown below may take a few retransmissions to be confirmed. */
    ended_mono_ms = now_ms();
    ended_at = time(NULL);
    send_state(c->uid,
               (end_reason == PHN_RSN_OK || end_reason == PHN_RSN_REMOTE_BYE || end_reason == PHN_RSN_TIME_LIMIT)
                   ? PHN_CS_ENDED : PHN_CS_ERROR,
               end_reason, 0u);
    state_sent = true;

    /* Send SIP teardown if we initiated hangup/timeout, and retransmit until confirmed */
    if (c->sip_fd >= 0) {
        (void)sip_teardown(c, got_provisional);
    }

finish:
    {
        if (!ended_mono_ms) {
            ended_mono_ms = now_ms();
            ended_at = time(NULL);
        }
        uint32_t dur = call_billed_seconds(c, ended_mono_ms);
        sqlite3 *db = open_accounts_db(0);
        bool written = false;
        for (int attempt = 0; db && attempt < 3 && !written; ++attempt) {
            written = write_call_usage(db, c->uid, c->trunk.trunk_kind, c->dialed, log_status,
                                       dur, c->started_at, ended_at, &c->log_row_id, &c->billed_sec);
        }
        if (db) sqlite3_close(db);
        if (!written) {
            syslog(LOG_ERR, "call uid=%u: final usage (%u s, %s) was not recorded",
                   (unsigned)c->uid, (unsigned)dur, log_status);
        }
        if (!state_sent) {
            send_state(c->uid,
                       (end_reason == PHN_RSN_OK || end_reason == PHN_RSN_REMOTE_BYE || end_reason == PHN_RSN_TIME_LIMIT)
                           ? PHN_CS_ENDED : PHN_CS_ERROR,
                       end_reason, 0u);
        }
    }

    pthread_mutex_lock(&g_calls_lock);
    pthread_mutex_lock(&c->lock);
    if (c->sip_fd >= 0) { close(c->sip_fd); c->sip_fd = -1; }
    if (c->rtp_fd >= 0) { close(c->rtp_fd); c->rtp_fd = -1; }
    OPENSSL_cleanse(c->trunk.password, sizeof(c->trunk.password));
    OPENSSL_cleanse(c->auth_hdr, sizeof(c->auth_hdr));
    c->in_use = false;
    pthread_mutex_unlock(&c->lock);
    pthread_mutex_unlock(&g_calls_lock);
    return NULL;
}

/* =========================================================================
 * UzeNet Voice ('U','V') UDP Receiver Thread
 * ========================================================================= */
static void *uv_udp_thread(void *arg) {
    (void)arg;
    uint8_t pkt[UV_MAX_PKT];
    while (!g_stop) {
        struct pollfd pfd = { .fd = g_uv_udp_fd, .events = POLLIN };
        if (poll(&pfd, 1, 100) <= 0) continue;
        struct sockaddr_in from;
        socklen_t flen = sizeof(from);
        ssize_t n = recvfrom(g_uv_udp_fd, pkt, sizeof(pkt), 0,
                             (struct sockaddr *)&from, &flen);
        if (n < (ssize_t)UV_HDR_SIZE || pkt[0] != 'U' || pkt[1] != 'V') continue;
        uint32_t token = (uint32_t)pkt[2] | ((uint32_t)pkt[3] << 8) |
                         ((uint32_t)pkt[4] << 16) | ((uint32_t)pkt[5] << 24);
        if (token == 0u) continue;
        phone_call_t *match = NULL;
        pthread_mutex_lock(&g_calls_lock);
        for (int i = 0; i < MAX_ACTIVE_CALLS; ++i) {
            if (g_calls[i].in_use && g_calls[i].session_token == token) {
                match = &g_calls[i];
                break;
            }
        }
        if (match) {
            call_feed_uv_uplink(match, &from, pkt, (size_t)n);
        }
        pthread_mutex_unlock(&g_calls_lock);
    }
    return NULL;
}

/* =========================================================================
 * Room Tunnel 12 Command Handlers
 * ========================================================================= */
static void handle_hello(uint16_t uid) {
    sqlite3 *db = open_accounts_db(1);
    if (!db) {
        send_state(uid, PHN_CS_ERROR, PHN_RSN_NO_TRUNK, 0);
        return;
    }
    uint8_t elig = check_user_eligibility(db, uid);
    if (elig != PHN_RSN_OK) {
        sqlite3_close(db);
        send_state(uid, PHN_CS_ERROR, elig, 0);
        return;
    }
    phone_trunk_t trunk;
    int have = load_trunk_for_user(db, uid, false, &trunk);
    sqlite3_close(db);

    uint8_t rsp[11];
    uint16_t dlim = (have == 0 && trunk.daily_limit_sec <= 65535u) ? (uint16_t)trunk.daily_limit_sec : 65535u;
    uint16_t used = (trunk.used_today_sec <= 65535u) ? (uint16_t)trunk.used_today_sec : 65535u;
    uint16_t mcall = (have == 0 && trunk.max_call_sec <= 65535u) ? (uint16_t)trunk.max_call_sec : 0u;
    rsp[0] = PHN_SV_INFO;
    rsp[1] = (have == 0) ? (PHN_CAP_OUTBOUND | PHN_CAP_DTMF | PHN_CAP_ULAW8 | PHN_CAP_ADPCM4) : 0u;
    rsp[2] = (have == 0) ? trunk.trunk_kind : PHN_TRUNK_NONE;
    rsp[3] = (uint8_t)(dlim >> 8);
    rsp[4] = (uint8_t)(dlim & 0xFFu);
    rsp[5] = (uint8_t)(used >> 8);
    rsp[6] = (uint8_t)(used & 0xFFu);
    rsp[7] = (uint8_t)(mcall >> 8);
    rsp[8] = (uint8_t)(mcall & 0xFFu);
    rsp[9] = (uint8_t)(g_uv_udp_port >> 8);
    rsp[10] = (uint8_t)(g_uv_udp_port & 0xFFu);
    room_send(uid, rsp, sizeof(rsp));
}

static void handle_dial(uint16_t uid, const uint8_t *payload, uint16_t len) {
    if (len < 3u) {
        send_state(uid, PHN_CS_ERROR, PHN_RSN_BAD_NUMBER, 0);
        return;
    }
    uint8_t dlen = payload[2];
    if (dlen == 0u || (uint16_t)(3u + dlen) > len || dlen > 32u) {
        send_state(uid, PHN_CS_ERROR, PHN_RSN_BAD_NUMBER, 0);
        return;
    }

    sqlite3 *db = open_accounts_db(1);
    if (!db) {
        send_state(uid, PHN_CS_ERROR, PHN_RSN_NO_TRUNK, 0);
        return;
    }
    uint8_t elig = check_user_eligibility(db, uid);
    if (elig != PHN_RSN_OK) {
        sqlite3_close(db);
        ua_event("phone.dial_denied", "policy", elig == PHN_RSN_GUEST_DENIED ? "guest" : "perm", 0);
        send_state(uid, PHN_CS_ERROR, elig, 0);
        return;
    }

    phone_trunk_t trunk;
    if (load_trunk_for_user(db, uid, true, &trunk) != 0) {
        sqlite3_close(db);
        send_state(uid, PHN_CS_ERROR, PHN_RSN_NO_TRUNK, 0);
        return;
    }
    sqlite3_close(db);

    char number[PHN_MAX_DIGITS + 2];
    uint8_t vrsn = normalize_and_validate_number((const char *)(payload + 3), dlen, &trunk, number);
    if (vrsn != PHN_RSN_OK) {
        OPENSSL_cleanse(trunk.password, sizeof(trunk.password));
        send_state(uid, PHN_CS_ERROR, vrsn, 0);
        return;
    }

    uint32_t allowed_sec = trunk.max_call_sec;
    if (trunk.trunk_kind == PHN_TRUNK_SHARED) {
        if (trunk.daily_limit_sec == 0u || trunk.used_today_sec >= trunk.daily_limit_sec) {
            OPENSSL_cleanse(trunk.password, sizeof(trunk.password));
            send_state(uid, PHN_CS_ERROR, PHN_RSN_QUOTA_EXCEEDED, 0);
            return;
        }
        uint32_t rem = trunk.daily_limit_sec - trunk.used_today_sec;
        if (rem < allowed_sec) allowed_sec = rem;
        if (g_cooldown_sec > 0 && trunk.last_call_at > 0 &&
            (time(NULL) - trunk.last_call_at) < g_cooldown_sec) {
            OPENSSL_cleanse(trunk.password, sizeof(trunk.password));
            send_state(uid, PHN_CS_ERROR, PHN_RSN_RATE_LIMITED, 0);
            return;
        }
    }

    pthread_mutex_lock(&g_calls_lock);
    int free_slot = -1;
    uint32_t shared_active = 0;
    for (int i = 0; i < MAX_ACTIVE_CALLS; ++i) {
        if (g_calls[i].in_use) {
            if (g_calls[i].uid == uid) {
                pthread_mutex_unlock(&g_calls_lock);
                OPENSSL_cleanse(trunk.password, sizeof(trunk.password));
                send_state(uid, PHN_CS_ERROR, PHN_RSN_BUSY, 0);
                return;
            }
            if (g_calls[i].trunk.trunk_kind == PHN_TRUNK_SHARED) shared_active++;
        } else if (free_slot < 0) {
            free_slot = i;
        }
    }
    if (free_slot < 0 ||
        (trunk.trunk_kind == PHN_TRUNK_SHARED && shared_active >= trunk.max_concurrent)) {
        pthread_mutex_unlock(&g_calls_lock);
        OPENSSL_cleanse(trunk.password, sizeof(trunk.password));
        send_state(uid, PHN_CS_ERROR, PHN_RSN_TRUNK_BUSY, 0);
        return;
    }

    phone_call_t *c = &g_calls[free_slot];
    pthread_mutex_lock(&c->lock);
    memset(c, 0, offsetof(phone_call_t, lock));
    c->in_use = true;
    c->uid = uid;
    c->session_token = rand_u32();
    c->trunk = trunk;
    snprintf(c->dialed, sizeof(c->dialed), "%s", number);
    c->allowed_sec = allowed_sec;
    c->started_at = time(NULL);
    c->started_mono_ms = now_ms();
    c->sip_fd = -1;
    c->rtp_fd = -1;
    pthread_mutex_unlock(&c->lock);

    if (pthread_create(&c->thread, NULL, call_worker_thread, c) != 0) {
        c->in_use = false;
        OPENSSL_cleanse(c->trunk.password, sizeof(c->trunk.password));
        pthread_mutex_unlock(&g_calls_lock);
        send_state(uid, PHN_CS_ERROR, PHN_RSN_SIP_ERROR, 0);
        return;
    }
    pthread_detach(c->thread);
    pthread_mutex_unlock(&g_calls_lock);
    OPENSSL_cleanse(trunk.password, sizeof(trunk.password));
}

static void handle_hangup(uint16_t uid) {
    bool found = false;
    pthread_mutex_lock(&g_calls_lock);
    for (int i = 0; i < MAX_ACTIVE_CALLS; ++i) {
        if (g_calls[i].in_use && g_calls[i].uid == uid) {
            g_calls[i].hangup_req = 1;
            found = true;
        }
    }
    pthread_mutex_unlock(&g_calls_lock);
    if (!found) send_state(uid, PHN_CS_IDLE, PHN_RSN_OK, 0);
}

static void handle_dtmf(uint16_t uid, uint8_t digit) {
    pthread_mutex_lock(&g_calls_lock);
    for (int i = 0; i < MAX_ACTIVE_CALLS; ++i) {
        if (g_calls[i].in_use && g_calls[i].uid == uid) {
            phone_call_t *c = &g_calls[i];
            pthread_mutex_lock(&c->lock);
            uint8_t next = (uint8_t)((c->dtmf_tail + 1u) % sizeof(c->dtmf_q));
            /* Digits typed before answer have nowhere to go; a full queue drops the newest. */
            if (c->call_state == PHN_CS_ACTIVE && next != c->dtmf_head) {
                c->dtmf_q[c->dtmf_tail] = digit;
                c->dtmf_tail = next;
            }
            pthread_mutex_unlock(&c->lock);
            break;
        }
    }
    pthread_mutex_unlock(&g_calls_lock);
}

static void handle_room_frame(uint16_t uid, uint8_t tid, const uint8_t *payload, uint16_t len) {
    if (tid != PHN_TUNNEL_ID || len == 0u) return;
    switch (payload[0]) {
        case PHN_CL_HELLO:  handle_hello(uid); break;
        case PHN_CL_DIAL:   handle_dial(uid, payload, len); break;
        case PHN_CL_HANGUP: handle_hangup(uid); break;
        case PHN_CL_DTMF:   if (len >= 2u) handle_dtmf(uid, payload[1]); break;
        case PHN_CL_PING: {
            uint8_t p = PHN_SV_PONG;
            room_send(uid, &p, 1u);
            break;
        }
        default: break;
    }
}

static int connect_to_room(void) {
    const char *tcp_port_s = getenv("UZENET_ROOM_TCP_PORT");
    if (tcp_port_s && *tcp_port_s) {
        int port = atoi(tcp_port_s);
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return -1;
        struct sockaddr_in sa;
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_port = htons((uint16_t)port);
        inet_pton(AF_INET, "127.0.0.1", &sa.sin_addr);
        if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
            close(fd);
            return -1;
        }
        return fd;
    }
    const char *sock_path = getenv("UZENET_ROOM_SOCK");
    if (!sock_path || !*sock_path) sock_path = PHONE_ROOM_SOCK_DEFAULT;
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_un su;
    memset(&su, 0, sizeof(su));
    su.sun_family = AF_UNIX;
    snprintf(su.sun_path, sizeof(su.sun_path), "%s", sock_path);
    if (connect(fd, (struct sockaddr *)&su, sizeof(su)) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

int main(void) {
    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    openlog("uzenet-phone", LOG_PID, LOG_DAEMON);

    if (getenv("UZENET_PHONE_UDP_PORT")) {
        int p = atoi(getenv("UZENET_PHONE_UDP_PORT"));
        if (p >= 0 && p <= 65535) g_uv_udp_port = (uint16_t)p;
    }
    if (getenv("UZENET_PHONE_COOLDOWN_SEC")) {
        g_cooldown_sec = atoi(getenv("UZENET_PHONE_COOLDOWN_SEC"));
    }
    if (getenv("UZENET_PHONE_IDLE_SEC")) {
        g_media_idle_sec = atoi(getenv("UZENET_PHONE_IDLE_SEC"));
    }
    if (getenv("UZENET_PHONE_RING_TIMEOUT_SEC")) {
        int v = atoi(getenv("UZENET_PHONE_RING_TIMEOUT_SEC"));
        if (v >= 1 && v <= 300) g_ring_timeout_sec = v;
    }
    if (getenv("UZENET_PHONE_CHECKPOINT_SEC")) {
        int v = atoi(getenv("UZENET_PHONE_CHECKPOINT_SEC"));
        if (v >= 1 && v <= 300) g_usage_checkpoint_sec = v;
    }
    {
        const char *v = getenv("UZENET_PHONE_ALLOW_PRIVATE_BYO");
        g_allow_private_byo = v && strcmp(v, "1") == 0;
        if (g_allow_private_byo) {
            syslog(LOG_WARNING, "UZENET_PHONE_ALLOW_PRIVATE_BYO=1: personal trunks may use private addresses");
        }
    }
    close_out_interrupted_calls();

    for (int i = 0; i < MAX_ACTIVE_CALLS; ++i) {
        pthread_mutex_init(&g_calls[i].lock, NULL);
        g_calls[i].sip_fd = -1;
        g_calls[i].rtp_fd = -1;
    }

    /* Bind central UzeNet Voice ('U','V') UDP listener */
    g_uv_udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_uv_udp_fd < 0) {
        syslog(LOG_ERR, "failed to create UDP socket: %s", strerror(errno));
        return 1;
    }
    {
        int yes = 1;
        setsockopt(g_uv_udp_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        struct sockaddr_in sa;
        socklen_t sl = sizeof(sa);
        memset(&sa, 0, sizeof(sa));
        sa.sin_family = AF_INET;
        sa.sin_addr.s_addr = htonl(INADDR_ANY);
        sa.sin_port = htons(g_uv_udp_port);
        if (bind(g_uv_udp_fd, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
            syslog(LOG_ERR, "failed to bind UDP port %u: %s", (unsigned)g_uv_udp_port, strerror(errno));
            return 1;
        }
        if (getsockname(g_uv_udp_fd, (struct sockaddr *)&sa, &sl) == 0) {
            g_uv_udp_port = ntohs(sa.sin_port);
        }
    }

    pthread_t udp_thr;
    if (pthread_create(&udp_thr, NULL, uv_udp_thread, NULL) != 0) {
        syslog(LOG_ERR, "failed to start UDP thread");
        return 1;
    }

    syslog(LOG_INFO, "uzenet-phone-server started (UDP port %u)", (unsigned)g_uv_udp_port);

    while (!g_stop) {
        int fd = connect_to_room();
        if (fd < 0) {
            usleep(250000);
            continue;
        }
        pthread_mutex_lock(&g_room_tx_lock);
        g_room_fd = fd;
        pthread_mutex_unlock(&g_room_tx_lock);

        while (!g_stop) {
            uint8_t hdr[ROOM_HEADER_BYTES];
            int rr = read_full(fd, hdr, sizeof(hdr));
            if (rr <= 0) break;
            uint16_t uid = (uint16_t)(((uint16_t)hdr[0] << 8) | hdr[1]);
            uint8_t tid = hdr[2];
            uint16_t len = (uint16_t)(((uint16_t)hdr[3] << 8) | hdr[4]);
            uint8_t buf[ROOM_MAX_PAYLOAD];
            if (len > sizeof(buf)) {
                /* Drain oversized frame */
                uint16_t left = len;
                while (left > 0) {
                    uint16_t chunk = left > sizeof(buf) ? (uint16_t)sizeof(buf) : left;
                    if (read_full(fd, buf, chunk) <= 0) { rr = -1; break; }
                    left -= chunk;
                }
                if (rr <= 0) break;
                continue;
            }
            if (len > 0 && read_full(fd, buf, len) <= 0) break;
            handle_room_frame(uid, tid, buf, len);
        }

        pthread_mutex_lock(&g_room_tx_lock);
        if (g_room_fd == fd) g_room_fd = -1;
        pthread_mutex_unlock(&g_room_tx_lock);
        close(fd);
        if (!g_stop) usleep(250000);
    }

    /* Trigger hangup on any active calls before shutdown */
    pthread_mutex_lock(&g_calls_lock);
    for (int i = 0; i < MAX_ACTIVE_CALLS; ++i) {
        if (g_calls[i].in_use) g_calls[i].hangup_req = 1;
    }
    pthread_mutex_unlock(&g_calls_lock);

    /* Let call threads send (and retransmit) BYE/CANCEL before the process exits. */
    {
        uint64_t wait_until = now_ms() + SIP_TIMER_F_MS + 2000u;
        for (;;) {
            bool busy = false;
            pthread_mutex_lock(&g_calls_lock);
            for (int i = 0; i < MAX_ACTIVE_CALLS; ++i) busy = busy || g_calls[i].in_use;
            pthread_mutex_unlock(&g_calls_lock);
            if (!busy || now_ms() >= wait_until) break;
            struct timespec pause = { .tv_sec = 0, .tv_nsec = 50000000L };
            (void)nanosleep(&pause, NULL);
        }
    }

    pthread_join(udp_thr, NULL);
    close(g_uv_udp_fd);
    closelog();
    return 0;
}
