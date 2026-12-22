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
    char     allowed_prefixes[260];
    char     blocked_prefixes[520];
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
                if (!decrypt_pw || (secret && decrypt_phone_secret(pw_ct, secret, out->password, sizeof(out->password)) == 0)) {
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
                    snprintf(out->allowed_prefixes, sizeof(out->allowed_prefixes), "%s", allow ? allow : "");
                    snprintf(out->blocked_prefixes, sizeof(out->blocked_prefixes), "%s", block ? block : "");
                    sqlite3_finalize(st);
                    return 0;
                }
            }
        }
        sqlite3_finalize(st);
    }

    return -1;
}

static void record_call_usage(uint16_t uid, uint8_t trunk_kind, const char *dialed,
                              const char *status_str, uint32_t duration_sec,
                              time_t started_at, time_t ended_at) {
    sqlite3 *db = open_accounts_db(0);
    if (!db) return;
    char today[16];
    char masked[24];
    utc_today_str(today);
    size_t dlen = strlen(dialed);
    if (dlen >= 4) {
        snprintf(masked, sizeof(masked), "***%s", dialed + dlen - 4);
    } else {
        snprintf(masked, sizeof(masked), "***");
    }

    if (trunk_kind == PHN_TRUNK_SHARED) {
        sqlite3_stmt *st = NULL;
        if (sqlite3_prepare_v2(db,
                "INSERT INTO phone_daily_usage(user_id,usage_date,used_seconds,call_count,last_call_at) "
                "VALUES(?,?,?,1,?) "
                "ON CONFLICT(user_id,usage_date) DO UPDATE SET "
                "used_seconds=used_seconds+excluded.used_seconds,"
                "call_count=call_count+1,"
                "last_call_at=excluded.last_call_at",
                -1, &st, NULL) == SQLITE_OK) {
            sqlite3_bind_int(st, 1, uid);
            sqlite3_bind_text(st, 2, today, -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(st, 3, (int)duration_sec);
            sqlite3_bind_int64(st, 4, (sqlite3_int64)ended_at);
            sqlite3_step(st);
            sqlite3_finalize(st);
        }
    }
    {
        sqlite3_stmt *st = NULL;
        if (sqlite3_prepare_v2(db,
                "INSERT INTO phone_call_log(user_id,trunk_kind,dialed_masked,status,duration_sec,started_at,ended_at) "
                "VALUES(?,?,?,?,?,?,?)",
                -1, &st, NULL) == SQLITE_OK) {
            sqlite3_bind_int(st, 1, uid);
            sqlite3_bind_text(st, 2, trunk_kind == PHN_TRUNK_PERSONAL ? "personal" : "shared", -1, SQLITE_STATIC);
            sqlite3_bind_text(st, 3, masked, -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(st, 4, status_str, -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(st, 5, (int)duration_sec);
            sqlite3_bind_int64(st, 6, (sqlite3_int64)started_at);
            sqlite3_bind_int64(st, 7, (sqlite3_int64)ended_at);
            sqlite3_step(st);
            sqlite3_finalize(st);
        }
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
        /* When shared trunk restricts to NANP ('1'), enforce strict 11-digit 1-NXX-NXX-XXXX */
        if (strcmp(trunk->allowed_prefixes, "1") == 0) {
            if (n != 11u || out_num[0] != '1' ||
                out_num[1] < '2' || out_num[1] > '9' ||
                out_num[4] < '2' || out_num[4] > '9') {
                return PHN_RSN_NUMBER_BLOCKED;
            }
        }
        if (trunk->blocked_prefixes[0] && csv_prefix_matches(trunk->blocked_prefixes, out_num)) {
            return PHN_RSN_NUMBER_BLOCKED;
        }
        if (trunk->allowed_prefixes[0] && !csv_prefix_matches(trunk->allowed_prefixes, out_num)) {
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
    snprintf(a1_in, sizeof(a1_in), "%s:%s:%s", user, realm, pass);
    snprintf(a2_in, sizeof(a2_in), "%s:%s", method, uri);
    if (hash_hex(md, a1_in, ha1) != 0 || hash_hex(md, a2_in, ha2) != 0) return false;

    bool use_qop_auth = (strcasestr(qop, "auth") != NULL);
    char cnonce[24] = "";
    if (use_qop_auth) {
        rand_hex(cnonce, 8);
        snprintf(resp_in, sizeof(resp_in), "%s:%s:00000001:%s:auth:%s",
                 ha1, nonce, cnonce, ha2);
    } else {
        snprintf(resp_in, sizeof(resp_in), "%s:%s:%s", ha1, nonce, ha2);
    }
    if (hash_hex(md, resp_in, resp) != 0) return false;

    int n = snprintf(out, cap,
                     "%s: Digest username=\"%s\", realm=\"%s\", nonce=\"%s\", uri=\"%s\", "
                     "response=\"%s\", algorithm=%s",
                     is_proxy ? "Proxy-Authorization" : "Authorization",
                     user, realm, nonce, uri, resp, algo);
    if (n < 0 || (size_t)n >= cap) return false;
    if (use_qop_auth) {
        n += snprintf(out + n, cap - (size_t)n, ", qop=auth, nc=00000001, cnonce=\"%s\"", cnonce);
    }
    if (opaque[0]) {
        n += snprintf(out + n, cap - (size_t)n, ", opaque=\"%s\"", opaque);
    }
    snprintf(out + n, cap - (size_t)n, "\r\n");
    return true;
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
    volatile uint8_t     pending_dtmf;
    uint8_t              call_state;
    uint32_t             allowed_sec;
    time_t               started_at;
    uint64_t             started_mono_ms;
    uint64_t             active_since_ms;
    uint64_t             last_uze_rx_ms;

    /* Network sockets */
    int                  sip_fd;
    int                  rtp_fd;
    struct sockaddr_in   sip_remote;
    struct sockaddr_in   rtp_remote;
    bool                 rtp_remote_valid;
    struct sockaddr_in   uze_addr;
    bool                 uze_addr_valid;
    char                 local_ip[48];
    uint16_t             sip_local_port;
    uint16_t             rtp_local_port;

    /* SIP dialog identifiers */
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

static bool extract_sip_header(const char *msg, const char *name, char *out, size_t cap) {
    size_t nlen = strlen(name);
    const char *p = msg;
    while (*p) {
        const char *eol = strstr(p, "\r\n");
        if (!eol || eol == p) break;
        if ((size_t)(eol - p) > nlen + 1 && strncasecmp(p, name, nlen) == 0 && p[nlen] == ':') {
            const char *v = p + nlen + 1;
            while (v < eol && isspace((unsigned char)*v)) v++;
            size_t vlen = (size_t)(eol - v);
            if (vlen >= cap) vlen = cap - 1;
            memcpy(out, v, vlen);
            out[vlen] = '\0';
            return true;
        }
        p = eol + 2;
    }
    return false;
}

static void extract_to_tag(const char *msg, char *out, size_t cap) {
    char to_hdr[256];
    if (!extract_sip_header(msg, "To", to_hdr, sizeof(to_hdr))) return;
    const char *t = strcasestr(to_hdr, ";tag=");
    if (!t) return;
    t += 5;
    size_t i = 0;
    while (*t && *t != ';' && !isspace((unsigned char)*t) && i + 1 < cap) out[i++] = *t++;
    out[i] = '\0';
}

static void send_sip_invite(phone_call_t *c) {
    char sdp[512], pkt[2048];
    const char *from_user = c->trunk.caller_id[0] ? c->trunk.caller_id : c->trunk.username;
    snprintf(sdp, sizeof(sdp),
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
                     from_user, c->trunk.host, c->from_tag,
                     c->dialed, c->trunk.host,
                     c->trunk.username, c->local_ip, (unsigned)c->sip_local_port,
                     c->call_id,
                     c->cseq,
                     c->auth_hdr,
                     strlen(sdp),
                     sdp);
    if (n > 0) {
        (void)sendto(c->sip_fd, pkt, (size_t)n, 0,
                     (struct sockaddr *)&c->sip_remote, sizeof(c->sip_remote));
    }
}

static void send_sip_simple(phone_call_t *c, const char *method, uint32_t seq, const char *branch) {
    char pkt[1024];
    const char *from_user = c->trunk.caller_id[0] ? c->trunk.caller_id : c->trunk.username;
    char to_suffix[80] = "";
    if (c->to_tag[0]) snprintf(to_suffix, sizeof(to_suffix), ";tag=%s", c->to_tag);
    int n = snprintf(pkt, sizeof(pkt),
                     "%s sip:%s@%s:%u SIP/2.0\r\n"
                     "Via: SIP/2.0/UDP %s:%u;rport;branch=%s\r\n"
                     "Max-Forwards: 70\r\n"
                     "From: <sip:%s@%s>;tag=%s\r\n"
                     "To: <sip:%s@%s>%s\r\n"
                     "Call-ID: %s\r\n"
                     "CSeq: %u %s\r\n"
                     "User-Agent: UzeNetPhone/1.0\r\n"
                     "Content-Length: 0\r\n"
                     "\r\n",
                     method, c->dialed, c->trunk.host, (unsigned)c->trunk.port,
                     c->local_ip, (unsigned)c->sip_local_port, branch,
                     from_user, c->trunk.host, c->from_tag,
                     c->dialed, c->trunk.host, to_suffix,
                     c->call_id,
                     seq, method);
    if (n > 0) {
        (void)sendto(c->sip_fd, pkt, (size_t)n, 0,
                     (struct sockaddr *)&c->sip_remote, sizeof(c->sip_remote));
    }
}

static void send_sip_200_ok_for_request(phone_call_t *c, const char *req,
                                        const struct sockaddr_in *from) {
    char via[256] = "", from_h[256] = "", to_h[256] = "", cid[128] = "", cseq[64] = "";
    extract_sip_header(req, "Via", via, sizeof(via));
    extract_sip_header(req, "From", from_h, sizeof(from_h));
    extract_sip_header(req, "To", to_h, sizeof(to_h));
    extract_sip_header(req, "Call-ID", cid, sizeof(cid));
    extract_sip_header(req, "CSeq", cseq, sizeof(cseq));
    char pkt[1024];
    int n = snprintf(pkt, sizeof(pkt),
                     "SIP/2.0 200 OK\r\n"
                     "Via: %s\r\n"
                     "From: %s\r\n"
                     "To: %s\r\n"
                     "Call-ID: %s\r\n"
                     "CSeq: %s\r\n"
                     "Content-Length: 0\r\n"
                     "\r\n",
                     via, from_h, to_h, cid, cseq);
    if (n > 0) {
        (void)sendto(c->sip_fd, pkt, (size_t)n, 0,
                     (const struct sockaddr *)from, sizeof(*from));
    }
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
    uint8_t sdiv = (c->uze_sample_rate <= 4500u) ? 4u : 2u;
    pkt[0] = 'U';
    pkt[1] = 'V';
    pkt[2] = (uint8_t)(c->session_token & 0xFFu);
    pkt[3] = (uint8_t)((c->session_token >> 8) & 0xFFu);
    pkt[4] = (uint8_t)((c->session_token >> 16) & 0xFFu);
    pkt[5] = (uint8_t)((c->session_token >> 24) & 0xFFu);
    pkt[6] = 0u; /* peer 0 = PSTN remote party */
    pkt[7] = (uint8_t)((UV_CODEC_ULAW8 & 0x07u) | ((sdiv & 0x03u) << 3));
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
    c->uze_addr = *from;
    c->uze_addr_valid = true;
    c->last_uze_rx_ms = now_ms();
    if (c->uze_sample_rate != rate) {
        c->uze_sample_rate = rate;
        resamp_init(&c->rs_u2r, rate, 8000u);
        resamp_init(&c->rs_r2u, 8000u, rate);
    }
    if (c->rtp_remote_valid && n_samp > 0) {
        int16_t resampled[512];
        size_t rn = resamp_push(&c->rs_u2r, dec_pcm, n_samp, resampled, 512u);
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

static void *call_worker_thread(void *arg) {
    phone_call_t *c = (phone_call_t *)arg;
    uint8_t end_reason = PHN_RSN_OK;
    char log_status_buf[32] = "completed";
    const char *log_status = log_status_buf;
    uint64_t invite_sent_ms = 0;
    uint64_t next_retrans_ms = 500;
    int retrans_count = 0;
    bool got_provisional = false;
    uint64_t last_quota_push_ms = 0;

    c->sip_fd = socket(AF_INET, SOCK_DGRAM, 0);
    c->rtp_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (c->sip_fd < 0 || c->rtp_fd < 0 ||
        resolve_ipv4(c->trunk.host, c->trunk.port, &c->sip_remote) != 0) {
        end_reason = PHN_RSN_SIP_ERROR;
        log_status = "dns_error";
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
    snprintf(c->branch, sizeof(c->branch), "z9hG4bK");
    rand_hex(c->branch + 7, 8);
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

        /* Pending RFC 4733 DTMF digit */
        uint8_t dtmf = c->pending_dtmf;
        if (dtmf != 0u) {
            c->pending_dtmf = 0u;
            pthread_mutex_lock(&c->lock);
            if (c->call_state == PHN_CS_ACTIVE && c->rtp_remote_valid) {
                send_rtp_dtmf(c, dtmf);
            }
            pthread_mutex_unlock(&c->lock);
        }

        /* SIP INVITE retransmission / ring timeout */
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
        } else if (c->call_state == PHN_CS_RINGING) {
            if (tnow - c->started_mono_ms > 45000ULL) {
                end_reason = PHN_RSN_NO_ANSWER;
                log_status = "no_answer";
                break;
            }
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
            if (g_media_idle_sec > 0 &&
                (tnow - c->last_uze_rx_ms) > (uint64_t)g_media_idle_sec * 1000ULL) {
                end_reason = PHN_RSN_OK;
                log_status = "idle_timeout";
                break;
            }
        }

        if (pr <= 0) continue;

        /* Incoming SIP message */
        if (pfds[0].revents & POLLIN) {
            char buf[4096];
            struct sockaddr_in from;
            socklen_t flen = sizeof(from);
            ssize_t r = recvfrom(c->sip_fd, buf, sizeof(buf) - 1, 0,
                                 (struct sockaddr *)&from, &flen);
            if (r > 0) {
                buf[r] = '\0';
                if (strncmp(buf, "SIP/2.0 ", 8) == 0) {
                    int code = atoi(buf + 8);
                    extract_to_tag(buf, c->to_tag, sizeof(c->to_tag));
                    if (code == 100) {
                        got_provisional = true;
                    } else if (code == 180 || code == 183) {
                        got_provisional = true;
                        struct sockaddr_in rtp_ep;
                        if (parse_sdp_media(buf, &rtp_ep)) {
                            pthread_mutex_lock(&c->lock);
                            c->rtp_remote = rtp_ep;
                            c->rtp_remote_valid = true;
                            pthread_mutex_unlock(&c->lock);
                        }
                        if (c->call_state != PHN_CS_RINGING && c->call_state != PHN_CS_ACTIVE) {
                            c->call_state = PHN_CS_RINGING;
                            send_state(c->uid, PHN_CS_RINGING, PHN_RSN_OK,
                                       (uint16_t)(c->allowed_sec > 65535u ? 65535u : c->allowed_sec));
                        }
                    } else if (code == 200) {
                        /* Only handle 200 OK to INVITE */
                        char cseq_hdr[64] = "";
                        extract_sip_header(buf, "CSeq", cseq_hdr, sizeof(cseq_hdr));
                        if (strstr(cseq_hdr, "INVITE")) {
                            struct sockaddr_in rtp_ep;
                            if (parse_sdp_media(buf, &rtp_ep)) {
                                pthread_mutex_lock(&c->lock);
                                c->rtp_remote = rtp_ep;
                                c->rtp_remote_valid = true;
                                pthread_mutex_unlock(&c->lock);
                            }
                            char ack_br[40];
                            snprintf(ack_br, sizeof(ack_br), "z9hG4bK");
                            rand_hex(ack_br + 7, 8);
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
                            }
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
                            c->to_tag[0] = '\0';
                            c->cseq++;
                            snprintf(c->branch, sizeof(c->branch), "z9hG4bK");
                            rand_hex(c->branch + 7, 8);
                            got_provisional = false;
                            retrans_count = 0;
                            next_retrans_ms = 500;
                            send_sip_invite(c);
                            invite_sent_ms = tnow;
                        } else {
                            end_reason = PHN_RSN_SIP_AUTH_FAIL;
                            log_status = "auth_failed";
                            break;
                        }
                    } else if (code >= 400) {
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
                        break;
                    }
                } else if (strncmp(buf, "BYE ", 4) == 0) {
                    send_sip_200_ok_for_request(c, buf, &from);
                    end_reason = PHN_RSN_REMOTE_BYE;
                    log_status = "remote_bye";
                    c->call_state = PHN_CS_ENDED;
                    break;
                } else if (strncmp(buf, "OPTIONS ", 8) == 0) {
                    send_sip_200_ok_for_request(c, buf, &from);
                }
            }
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
                if (pt == RTP_PT_PCMU && hdr_len < (size_t)r) {
                    size_t n_ulaw = (size_t)r - hdr_len;
                    if (n_ulaw > 320u) n_ulaw = 320u;
                    int16_t pcm8k[320];
                    for (size_t i = 0; i < n_ulaw; ++i) pcm8k[i] = ulaw_decode(rtp[hdr_len + i]);
                    pthread_mutex_lock(&c->lock);
                    if (c->uze_addr_valid) {
                        int16_t resampled[384];
                        size_t rn = resamp_push(&c->rs_r2u, pcm8k, n_ulaw, resampled, 384u);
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

    /* Send SIP teardown if we initiated hangup/timeout */
    if (c->sip_fd >= 0) {
        if (c->call_state == PHN_CS_ACTIVE) {
            char bye_br[40];
            snprintf(bye_br, sizeof(bye_br), "z9hG4bK");
            rand_hex(bye_br + 7, 8);
            c->cseq++;
            send_sip_simple(c, "BYE", c->cseq, bye_br);
        } else if (c->call_state == PHN_CS_DIALING || c->call_state == PHN_CS_RINGING) {
            send_sip_simple(c, "CANCEL", c->cseq, c->branch);
        }
    }

finish:
    {
        time_t ended_at = time(NULL);
        uint32_t dur = 0;
        if (c->active_since_ms > 0) {
            uint64_t ms = now_ms() - c->active_since_ms;
            dur = (uint32_t)((ms + 999ULL) / 1000ULL);
            if (dur == 0) dur = 1;
        }
        record_call_usage(c->uid, c->trunk.trunk_kind, c->dialed, log_status,
                          dur, c->started_at, ended_at);
        send_state(c->uid,
                   (end_reason == PHN_RSN_OK || end_reason == PHN_RSN_REMOTE_BYE || end_reason == PHN_RSN_TIME_LIMIT)
                       ? PHN_CS_ENDED : PHN_CS_ERROR,
                   end_reason, 0u);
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
            g_calls[i].pending_dtmf = digit;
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

    pthread_join(udp_thr, NULL);
    close(g_uv_udp_fd);
    closelog();
    return 0;
}
