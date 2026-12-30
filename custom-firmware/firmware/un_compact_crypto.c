/* Compact rolled SHA-1 / MD5 / AES-128/192/256 and WPA-to-mbedTLS deduplication.
 *
 * On ESP8266 with CONFIG_UN_COPROC=y, stock wpa_supplicant and mbedTLS link
 * unrolled SHA1Transform (~4.6 KiB), unrolled MD5Transform (~2.5 KiB), a
 * duplicate Rijndael AES encoder (~3.1 KiB), and unrolled T-table AES
 * (~6.3 KiB). Replacing those with compact rolled FIPS 180-4 / RFC 1321 /
 * FIPS 197 implementations reclaims ~14 KiB of flash on both 1 MiB and 2 MiB
 * builds with bit-identical output and zero feature loss.
 */
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif

#if (defined(CONFIG_UN_COPROC) && defined(CONFIG_IDF_TARGET_ESP8266)) || defined(UN_COMPACT_CRYPTO_HOST_TEST)

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(CONFIG_IDF_TARGET_ESP8266) && defined(__XTENSA__) && !defined(UN_COMPACT_CRYPTO_HOST_TEST) && !defined(UN_COMPACT_CRYPTO_REF)
#define UN_COMPACT_CRYPTO_XTENSA_ASM 1
#endif
#if defined(UN_COMPACT_CRYPTO_XTENSA_ASM) || defined(UN_COMPACT_CRYPTO_REF)
#define UN_CRYPTO_TBL_LINK
#else
#define UN_CRYPTO_TBL_LINK static
#endif

#ifdef UN_COMPACT_CRYPTO_XTENSA_ASM
void un_compact_sha1_block(uint32_t state[5], const unsigned char data[64]);
void un_compact_md5_block(uint32_t state[4], const unsigned char data[64]);
void un_compact_aes_encrypt_block(const uint8_t rk[240], int nr,
                                  const uint8_t input[16], uint8_t output[16]);
void un_compact_aes_decrypt_block(const uint8_t rk[240], int nr,
                                  const uint8_t input[16], uint8_t output[16]);
#else
static inline uint32_t un_rol32(uint32_t x, unsigned n) {
    return (x << n) | (x >> (32u - n));
}

void un_compact_sha1_block(uint32_t state[5], const unsigned char data[64]) {
    uint32_t w[16];
    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    uint32_t e = state[4];

    for (unsigned i = 0; i < 80u; i++) {
        uint32_t wi;
        if (i < 16u) {
            const unsigned char *p = data + (i * 4u);
            wi = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                 ((uint32_t)p[2] << 8)  |  (uint32_t)p[3];
        } else {
            wi = un_rol32(w[(i - 3u) & 15u] ^ w[(i - 8u) & 15u] ^
                          w[(i - 14u) & 15u] ^ w[i & 15u], 1u);
        }
        w[i & 15u] = wi;

        uint32_t f, k;
        if (i < 20u) {
            f = d ^ (b & (c ^ d));
            k = 0x5A827999u;
        } else if (i < 40u) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60u) {
            f = (b & c) | (d & (b | c));
            k = 0x8F1BBCDCu;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6u;
        }

        uint32_t t = un_rol32(a, 5u) + f + e + k + wi;
        e = d;
        d = c;
        c = un_rol32(b, 30u);
        b = a;
        a = t;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}
#endif /* !UN_COMPACT_CRYPTO_XTENSA_ASM */

typedef struct {
    uint32_t state[5];
    uint32_t count[2];
    unsigned char buffer[64];
} un_sha1_ctx_t;

typedef char un_sha1_ctx_size_ok[sizeof(un_sha1_ctx_t) == 92u ? 1 : -1];

void un_compact_sha1_init(void *vctx) {
    un_sha1_ctx_t *ctx = (un_sha1_ctx_t *)vctx;
    ctx->state[0] = 0x67452301u;
    ctx->state[1] = 0xEFCDAB89u;
    ctx->state[2] = 0x98BADCFEu;
    ctx->state[3] = 0x10325476u;
    ctx->state[4] = 0xC3D2E1F0u;
    ctx->count[0] = 0u;
    ctx->count[1] = 0u;
}

void un_compact_sha1_update(void *vctx, const void *vdata, uint32_t len) {
    un_sha1_ctx_t *ctx = (un_sha1_ctx_t *)vctx;
    const unsigned char *data = (const unsigned char *)vdata;
    uint32_t j = (ctx->count[0] >> 3) & 63u;
    if ((ctx->count[0] += len << 3) < (len << 3)) ctx->count[1]++;
    ctx->count[1] += len >> 29;
    uint32_t i = 0u;
    if (j + len >= 64u) {
        i = 64u - j;
        memcpy(ctx->buffer + j, data, i);
        un_compact_sha1_block(ctx->state, ctx->buffer);
        while (i + 63u < len) {
            un_compact_sha1_block(ctx->state, data + i);
            i += 64u;
        }
        j = 0u;
    }
    if (len > i) memcpy(ctx->buffer + j, data + i, len - i);
}

void un_compact_sha1_final(unsigned char digest[20], void *vctx) {
    un_sha1_ctx_t *ctx = (un_sha1_ctx_t *)vctx;
    unsigned char finalcount[8];
    for (unsigned i = 0; i < 8u; i++) {
        finalcount[i] = (unsigned char)(ctx->count[(i >= 4u) ? 0u : 1u] >> ((3u - (i & 3u)) * 8u));
    }
    unsigned char pad = 0x80u;
    un_compact_sha1_update(ctx, &pad, 1u);
    pad = 0u;
    while ((ctx->count[0] & 504u) != 448u) {
        un_compact_sha1_update(ctx, &pad, 1u);
    }
    un_compact_sha1_update(ctx, finalcount, 8u);
    for (unsigned i = 0; i < 20u; i++) {
        digest[i] = (unsigned char)(ctx->state[i >> 2] >> ((3u - (i & 3u)) * 8u));
    }
    memset(ctx, 0, sizeof(*ctx));
}

UN_CRYPTO_TBL_LINK const uint32_t un_k_md5_t[64] = {
    0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu,
    0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
    0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
    0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
    0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
    0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
    0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
    0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
    0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
    0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
    0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u,
    0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
    0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u,
    0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
    0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
    0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u
};

UN_CRYPTO_TBL_LINK const uint8_t un_k_md5_s[16] __attribute__((aligned(4))) = {
    7u, 12u, 17u, 22u,
    5u,  9u, 14u, 20u,
    4u, 11u, 16u, 23u,
    6u, 10u, 15u, 21u
};

#ifndef UN_COMPACT_CRYPTO_XTENSA_ASM
void un_compact_md5_block(uint32_t state[4], const unsigned char data[64]) {
    uint32_t m[16];
    for (unsigned i = 0; i < 16u; i++) {
        const unsigned char *p = data + (i * 4u);
        m[i] = (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
               ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    }

    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];

    for (unsigned i = 0; i < 64u; i++) {
        uint32_t f;
        unsigned g;
        if (i < 16u) {
            f = d ^ (b & (c ^ d));
            g = i;
        } else if (i < 32u) {
            f = c ^ (d & (b ^ c));
            g = (5u * i + 1u) & 15u;
        } else if (i < 48u) {
            f = b ^ c ^ d;
            g = (3u * i + 5u) & 15u;
        } else {
            f = c ^ (b | ~d);
            g = (7u * i) & 15u;
        }
        unsigned s = un_k_md5_s[((i >> 4) << 2) | (i & 3u)];
        uint32_t t = d;
        d = c;
        c = b;
        b = b + un_rol32(a + f + un_k_md5_t[i] + m[g], s);
        a = t;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}
#endif /* !UN_COMPACT_CRYPTO_XTENSA_ASM */

typedef struct {
    uint32_t buf[4];
    uint32_t bits[2];
    unsigned char in[64];
} un_md5_ctx_t;

typedef char un_md5_ctx_size_ok[sizeof(un_md5_ctx_t) == 88u ? 1 : -1];

void un_compact_md5_init(void *vctx) {
    un_md5_ctx_t *ctx = (un_md5_ctx_t *)vctx;
    ctx->buf[0] = 0x67452301u;
    ctx->buf[1] = 0xefcdab89u;
    ctx->buf[2] = 0x98badcfeu;
    ctx->buf[3] = 0x10325476u;
    ctx->bits[0] = 0u;
    ctx->bits[1] = 0u;
}

void un_compact_md5_update(void *vctx, const unsigned char *buf, unsigned len) {
    un_md5_ctx_t *ctx = (un_md5_ctx_t *)vctx;
    uint32_t t = ctx->bits[0];
    if ((ctx->bits[0] = t + ((uint32_t)len << 3)) < t) {
        ctx->bits[1]++;
    }
    ctx->bits[1] += len >> 29;

    unsigned used = (t >> 3) & 63u;
    if (used) {
        unsigned take = 64u - used;
        if (len < take) {
            memcpy(ctx->in + used, buf, len);
            return;
        }
        memcpy(ctx->in + used, buf, take);
        un_compact_md5_block(ctx->buf, ctx->in);
        buf += take;
        len -= take;
    }
    while (len >= 64u) {
        un_compact_md5_block(ctx->buf, buf);
        buf += 64u;
        len -= 64u;
    }
    if (len) memcpy(ctx->in, buf, len);
}

void un_compact_md5_final(unsigned char digest[16], void *vctx) {
    un_md5_ctx_t *ctx = (un_md5_ctx_t *)vctx;
    unsigned count = (ctx->bits[0] >> 3) & 63u;
    unsigned char *p = ctx->in + count;
    *p++ = 0x80u;
    unsigned pad = 63u - count;
    if (pad < 8u) {
        memset(p, 0, pad);
        un_compact_md5_block(ctx->buf, ctx->in);
        memset(ctx->in, 0, 56u);
    } else {
        memset(p, 0, pad - 8u);
    }
    for (unsigned i = 0; i < 4u; i++) {
        ctx->in[56u + i] = (unsigned char)(ctx->bits[0] >> (i * 8u));
        ctx->in[60u + i] = (unsigned char)(ctx->bits[1] >> (i * 8u));
    }
    un_compact_md5_block(ctx->buf, ctx->in);
    for (unsigned i = 0; i < 4u; i++) {
        digest[i * 4u + 0u] = (unsigned char)(ctx->buf[i]);
        digest[i * 4u + 1u] = (unsigned char)(ctx->buf[i] >> 8);
        digest[i * 4u + 2u] = (unsigned char)(ctx->buf[i] >> 16);
        digest[i * 4u + 3u] = (unsigned char)(ctx->buf[i] >> 24);
    }
    memset(ctx, 0, sizeof(*ctx));
}

#ifndef UN_COMPACT_CRYPTO_HOST_TEST

#include "mbedtls/aes.h"

#endif /* !UN_COMPACT_CRYPTO_HOST_TEST */

/* Compact rolled FIPS 197 AES-128 / AES-192 / AES-256 (no 2 KiB FT0/RT0 tables). */
UN_CRYPTO_TBL_LINK const uint8_t un_k_aes_sbox[256] __attribute__((aligned(4))) = {
    0x63u,0x7cu,0x77u,0x7bu,0xf2u,0x6bu,0x6fu,0xc5u,0x30u,0x01u,0x67u,0x2bu,0xfeu,0xd7u,0xabu,0x76u,
    0xcau,0x82u,0xc9u,0x7du,0xfau,0x59u,0x47u,0xf0u,0xadu,0xd4u,0xa2u,0xafu,0x9cu,0xa4u,0x72u,0xc0u,
    0xb7u,0xfdu,0x93u,0x26u,0x36u,0x3fu,0xf7u,0xccu,0x34u,0xa5u,0xe5u,0xf1u,0x71u,0xd8u,0x31u,0x15u,
    0x04u,0xc7u,0x23u,0xc3u,0x18u,0x96u,0x05u,0x9au,0x07u,0x12u,0x80u,0xe2u,0xebu,0x27u,0xb2u,0x75u,
    0x09u,0x83u,0x2cu,0x1au,0x1bu,0x6eu,0x5au,0xa0u,0x52u,0x3bu,0xd6u,0xb3u,0x29u,0xe3u,0x2fu,0x84u,
    0x53u,0xd1u,0x00u,0xedu,0x20u,0xfcu,0xb1u,0x5bu,0x6au,0xcbu,0xbeu,0x39u,0x4au,0x4cu,0x58u,0xcfu,
    0xd0u,0xefu,0xaau,0xfbu,0x43u,0x4du,0x33u,0x85u,0x45u,0xf9u,0x02u,0x7fu,0x50u,0x3cu,0x9fu,0xa8u,
    0x51u,0xa3u,0x40u,0x8fu,0x92u,0x9du,0x38u,0xf5u,0xbcu,0xb6u,0xdau,0x21u,0x10u,0xffu,0xf3u,0xd2u,
    0xcdu,0x0cu,0x13u,0xecu,0x5fu,0x97u,0x44u,0x17u,0xc4u,0xa7u,0x7eu,0x3du,0x64u,0x5du,0x19u,0x73u,
    0x60u,0x81u,0x4fu,0xdcu,0x22u,0x2au,0x90u,0x88u,0x46u,0xeeu,0xb8u,0x14u,0xdeu,0x5eu,0x0bu,0xdbu,
    0xe0u,0x32u,0x3au,0x0au,0x49u,0x06u,0x24u,0x5cu,0xc2u,0xd3u,0xacu,0x62u,0x91u,0x95u,0xe4u,0x79u,
    0xe7u,0xc8u,0x37u,0x6du,0x8du,0xd5u,0x4eu,0xa9u,0x6cu,0x56u,0xf4u,0xeau,0x65u,0x7au,0xaeu,0x08u,
    0xbau,0x78u,0x25u,0x2eu,0x1cu,0xa6u,0xb4u,0xc6u,0xe8u,0xddu,0x74u,0x1fu,0x4bu,0xbdu,0x8bu,0x8au,
    0x70u,0x3eu,0xb5u,0x66u,0x48u,0x03u,0xf6u,0x0eu,0x61u,0x35u,0x57u,0xb9u,0x86u,0xc1u,0x1du,0x9eu,
    0xe1u,0xf8u,0x98u,0x11u,0x69u,0xd9u,0x8eu,0x94u,0x9bu,0x1eu,0x87u,0xe9u,0xceu,0x55u,0x28u,0xdfu,
    0x8cu,0xa1u,0x89u,0x0du,0xbfu,0xe6u,0x42u,0x68u,0x41u,0x99u,0x2du,0x0fu,0xb0u,0x54u,0xbbu,0x16u
};

UN_CRYPTO_TBL_LINK const uint8_t un_k_aes_rsbox[256] __attribute__((aligned(4))) = {
    0x52u,0x09u,0x6au,0xd5u,0x30u,0x36u,0xa5u,0x38u,0xbfu,0x40u,0xa3u,0x9eu,0x81u,0xf3u,0xd7u,0xfbu,
    0x7cu,0xe3u,0x39u,0x82u,0x9bu,0x2fu,0xffu,0x87u,0x34u,0x8eu,0x43u,0x44u,0xc4u,0xdeu,0xe9u,0xcbu,
    0x54u,0x7bu,0x94u,0x32u,0xa6u,0xc2u,0x23u,0x3du,0xeeu,0x4cu,0x95u,0x0bu,0x42u,0xfau,0xc3u,0x4eu,
    0x08u,0x2eu,0xa1u,0x66u,0x28u,0xd9u,0x24u,0xb2u,0x76u,0x5bu,0xa2u,0x49u,0x6du,0x8bu,0xd1u,0x25u,
    0x72u,0xf8u,0xf6u,0x64u,0x86u,0x68u,0x98u,0x16u,0xd4u,0xa4u,0x5cu,0xccu,0x5du,0x65u,0xb6u,0x92u,
    0x6cu,0x70u,0x48u,0x50u,0xfdu,0xedu,0xb9u,0xdau,0x5eu,0x15u,0x46u,0x57u,0xa7u,0x8du,0x9du,0x84u,
    0x90u,0xd8u,0xabu,0x00u,0x8cu,0xbcu,0xd3u,0x0au,0xf7u,0xe4u,0x58u,0x05u,0xb8u,0xb3u,0x45u,0x06u,
    0xd0u,0x2cu,0x1eu,0x8fu,0xcau,0x3fu,0x0fu,0x02u,0xc1u,0xafu,0xbdu,0x03u,0x01u,0x13u,0x8au,0x6bu,
    0x3au,0x91u,0x11u,0x41u,0x4fu,0x67u,0xdcu,0xeau,0x97u,0xf2u,0xcfu,0xceu,0xf0u,0xb4u,0xe6u,0x73u,
    0x96u,0xacu,0x74u,0x22u,0xe7u,0xadu,0x35u,0x85u,0xe2u,0xf9u,0x37u,0xe8u,0x1cu,0x75u,0xdfu,0x6eu,
    0x47u,0xf1u,0x1au,0x71u,0x1du,0x29u,0xc5u,0x89u,0x6fu,0xb7u,0x62u,0x0eu,0xaau,0x18u,0xbeu,0x1bu,
    0xfcu,0x56u,0x3eu,0x4bu,0xc6u,0xd2u,0x79u,0x20u,0x9au,0xdbu,0xc0u,0xfeu,0x78u,0xcdu,0x5au,0xf4u,
    0x1fu,0xddu,0xa8u,0x33u,0x88u,0x07u,0xc7u,0x31u,0xb1u,0x12u,0x10u,0x59u,0x27u,0x80u,0xecu,0x5fu,
    0x60u,0x51u,0x7fu,0xa9u,0x19u,0xb5u,0x4au,0x0du,0x2du,0xe5u,0x7au,0x9fu,0x93u,0xc9u,0x9cu,0xefu,
    0xa0u,0xe0u,0x3bu,0x4du,0xaeu,0x2au,0xf5u,0xb0u,0xc8u,0xebu,0xbbu,0x3cu,0x83u,0x53u,0x99u,0x61u,
    0x17u,0x2bu,0x04u,0x7eu,0xbau,0x77u,0xd6u,0x26u,0xe1u,0x69u,0x14u,0x63u,0x55u,0x21u,0x0cu,0x7du
};

static inline uint8_t un_aes_xtime(uint8_t x) {
    return (uint8_t)((x << 1) ^ ((x & 0x80u) ? 0x1Bu : 0u));
}

#ifndef UN_COMPACT_CRYPTO_XTENSA_ASM
static void un_aes_add_rk(uint8_t s[16], const uint8_t *rk) {
    for (unsigned i = 0; i < 16u; i++) s[i] ^= rk[i];
}

static void un_aes_mix_columns(uint8_t s[16]) {
    for (unsigned c = 0; c < 16u; c += 4u) {
        uint8_t a0 = s[c], a1 = s[c + 1u], a2 = s[c + 2u], a3 = s[c + 3u];
        uint8_t t = (uint8_t)(a0 ^ a1 ^ a2 ^ a3);
        s[c]      = (uint8_t)(a0 ^ t ^ un_aes_xtime((uint8_t)(a0 ^ a1)));
        s[c + 1u] = (uint8_t)(a1 ^ t ^ un_aes_xtime((uint8_t)(a1 ^ a2)));
        s[c + 2u] = (uint8_t)(a2 ^ t ^ un_aes_xtime((uint8_t)(a2 ^ a3)));
        s[c + 3u] = (uint8_t)(a3 ^ t ^ un_aes_xtime((uint8_t)(a3 ^ a0)));
    }
}
#endif

int un_compact_aes_expand(uint8_t rk[240], const uint8_t *key, unsigned keybits) {
    if (keybits != 128u && keybits != 192u && keybits != 256u) return -1;
    unsigned nk = keybits >> 5;
    unsigned nr = nk + 6u;
    memcpy(rk, key, nk * 4u);
    uint8_t rcon = 1u;
    for (unsigned i = nk; i < 4u * (nr + 1u); i++) {
        uint8_t t[4];
        memcpy(t, rk + (i - 1u) * 4u, 4u);
        if ((i % nk) == 0u) {
            uint8_t tmp = t[0];
            t[0] = un_k_aes_sbox[t[1]] ^ rcon;
            t[1] = un_k_aes_sbox[t[2]];
            t[2] = un_k_aes_sbox[t[3]];
            t[3] = un_k_aes_sbox[tmp];
            rcon = un_aes_xtime(rcon);
        } else if (nk > 6u && (i % nk) == 4u) {
            for (unsigned k = 0; k < 4u; k++) t[k] = un_k_aes_sbox[t[k]];
        }
        for (unsigned k = 0; k < 4u; k++) {
            rk[i * 4u + k] = (uint8_t)(rk[(i - nk) * 4u + k] ^ t[k]);
        }
    }
    return (int)nr;
}

#ifndef UN_COMPACT_CRYPTO_XTENSA_ASM
void un_compact_aes_encrypt_block(const uint8_t rk[240], int nr,
                                  const uint8_t input[16], uint8_t output[16]) {
    uint8_t s[16];
    memcpy(s, input, 16u);
    un_aes_add_rk(s, rk);
    for (int round = 1; round <= nr; round++) {
        for (unsigned i = 0; i < 16u; i++) s[i] = un_k_aes_sbox[s[i]];
        uint8_t t;
        t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
        t = s[2]; s[2] = s[10]; s[10] = t; t = s[6]; s[6] = s[14]; s[14] = t;
        t = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = s[3]; s[3] = t;
        if (round < nr) un_aes_mix_columns(s);
        un_aes_add_rk(s, rk + (size_t)round * 16u);
    }
    memcpy(output, s, 16u);
}

void un_compact_aes_decrypt_block(const uint8_t rk[240], int nr,
                                  const uint8_t input[16], uint8_t output[16]) {
    uint8_t s[16];
    memcpy(s, input, 16u);
    un_aes_add_rk(s, rk + (size_t)nr * 16u);
    for (int round = nr - 1; round >= 0; round--) {
        uint8_t t;
        t = s[13]; s[13] = s[9]; s[9] = s[5]; s[5] = s[1]; s[1] = t;
        t = s[2]; s[2] = s[10]; s[10] = t; t = s[6]; s[6] = s[14]; s[14] = t;
        t = s[3]; s[3] = s[7]; s[7] = s[11]; s[11] = s[15]; s[15] = t;
        for (unsigned i = 0; i < 16u; i++) s[i] = un_k_aes_rsbox[s[i]];
        un_aes_add_rk(s, rk + (size_t)round * 16u);
        if (round > 0) {
            /* InvMixColumns(x) == MixColumns(x ^ {u, v, u, v}) where
             * u = 4*(a0^a2), v = 4*(a1^a3) in GF(2^8). */
            for (unsigned c = 0; c < 16u; c += 4u) {
                uint8_t u = un_aes_xtime(un_aes_xtime((uint8_t)(s[c] ^ s[c + 2u])));
                uint8_t v = un_aes_xtime(un_aes_xtime((uint8_t)(s[c + 1u] ^ s[c + 3u])));
                s[c]      ^= u;
                s[c + 1u] ^= v;
                s[c + 2u] ^= u;
                s[c + 3u] ^= v;
            }
            un_aes_mix_columns(s);
        }
    }
    memcpy(output, s, 16u);
}
#endif /* !UN_COMPACT_CRYPTO_XTENSA_ASM */

int un_compact_aes_cbc(const uint8_t rk[240], int nr, int encrypt,
                       size_t length, uint8_t iv[16],
                       const uint8_t *input, uint8_t *output) {
    if (length & 15u) return -1;
    uint8_t tmp[16];
    while (length > 0u) {
        if (encrypt) {
            for (unsigned i = 0; i < 16u; i++) tmp[i] = (uint8_t)(input[i] ^ iv[i]);
            un_compact_aes_encrypt_block(rk, nr, tmp, output);
            memcpy(iv, output, 16u);
        } else {
            memcpy(tmp, input, 16u);
            un_compact_aes_decrypt_block(rk, nr, tmp, output);
            for (unsigned i = 0; i < 16u; i++) output[i] ^= iv[i];
            memcpy(iv, tmp, 16u);
        }
        input += 16u;
        output += 16u;
        length -= 16u;
    }
    return 0;
}

int un_compact_aes_ctr(const uint8_t rk[240], int nr,
                       size_t length, size_t *nc_off,
                       uint8_t nonce_counter[16], uint8_t stream_block[16],
                       const uint8_t *input, uint8_t *output) {
    size_t n = *nc_off;
    if (n > 15u) return -1;
    while (length--) {
        if (n == 0u) {
            un_compact_aes_encrypt_block(rk, nr, nonce_counter, stream_block);
            for (int i = 15; i >= 0; i--) {
                if (++nonce_counter[i] != 0u) break;
            }
        }
        *output++ = (uint8_t)(*input++ ^ stream_block[n]);
        n = (n + 1u) & 15u;
    }
    *nc_off = n;
    return 0;
}

#ifndef UN_COMPACT_CRYPTO_HOST_TEST

typedef char un_mbedtls_aes_buf_size_ok[sizeof(((mbedtls_aes_context *)0)->MBEDTLS_PRIVATE(buf)) >= 240u ? 1 : -1];

int __wrap_mbedtls_aes_setkey_enc(mbedtls_aes_context *ctx,
                                  const unsigned char *key,
                                  unsigned int keybits) {
    if (!ctx || !key) return MBEDTLS_ERR_AES_BAD_INPUT_DATA;
    int nr = un_compact_aes_expand((uint8_t *)ctx->MBEDTLS_PRIVATE(buf), key, keybits);
    if (nr < 0) return MBEDTLS_ERR_AES_INVALID_KEY_LENGTH;
    ctx->MBEDTLS_PRIVATE(nr) = nr;
    ctx->MBEDTLS_PRIVATE(rk_offset) = 0u;
    return 0;
}

int __wrap_mbedtls_aes_setkey_dec(mbedtls_aes_context *ctx,
                                  const unsigned char *key,
                                  unsigned int keybits) {
    return __wrap_mbedtls_aes_setkey_enc(ctx, key, keybits);
}

int __wrap_mbedtls_internal_aes_encrypt(mbedtls_aes_context *ctx,
                                        const unsigned char input[16],
                                        unsigned char output[16]) {
    un_compact_aes_encrypt_block((const uint8_t *)ctx->MBEDTLS_PRIVATE(buf),
                                 ctx->MBEDTLS_PRIVATE(nr), input, output);
    return 0;
}

int __wrap_mbedtls_internal_aes_decrypt(mbedtls_aes_context *ctx,
                                        const unsigned char input[16],
                                        unsigned char output[16]) {
    un_compact_aes_decrypt_block((const uint8_t *)ctx->MBEDTLS_PRIVATE(buf),
                                 ctx->MBEDTLS_PRIVATE(nr), input, output);
    return 0;
}

int __wrap_mbedtls_aes_crypt_ecb(mbedtls_aes_context *ctx,
                                 int mode,
                                 const unsigned char input[16],
                                 unsigned char output[16]) {
    if (mode != MBEDTLS_AES_ENCRYPT && mode != MBEDTLS_AES_DECRYPT) {
        return MBEDTLS_ERR_AES_BAD_INPUT_DATA;
    }
    if (mode == MBEDTLS_AES_DECRYPT) {
        return __wrap_mbedtls_internal_aes_decrypt(ctx, input, output);
    }
    return __wrap_mbedtls_internal_aes_encrypt(ctx, input, output);
}

int __wrap_mbedtls_aes_crypt_cbc(mbedtls_aes_context *ctx,
                                 int mode,
                                 size_t length,
                                 unsigned char iv[16],
                                 const unsigned char *input,
                                 unsigned char *output) {
    if (mode != MBEDTLS_AES_ENCRYPT && mode != MBEDTLS_AES_DECRYPT) {
        return MBEDTLS_ERR_AES_BAD_INPUT_DATA;
    }
    if (length == 0u) return 0;
    if (un_compact_aes_cbc((const uint8_t *)ctx->MBEDTLS_PRIVATE(buf),
                           ctx->MBEDTLS_PRIVATE(nr),
                           mode == MBEDTLS_AES_ENCRYPT,
                           length, iv, input, output) != 0) {
        return MBEDTLS_ERR_AES_INVALID_INPUT_LENGTH;
    }
    return 0;
}

int __wrap_mbedtls_aes_crypt_ctr(mbedtls_aes_context *ctx,
                                 size_t length,
                                 size_t *nc_off,
                                 unsigned char nonce_counter[16],
                                 unsigned char stream_block[16],
                                 const unsigned char *input,
                                 unsigned char *output) {
    if (!nc_off || un_compact_aes_ctr((const uint8_t *)ctx->MBEDTLS_PRIVATE(buf),
                                      ctx->MBEDTLS_PRIVATE(nr),
                                      length, nc_off, nonce_counter,
                                      stream_block, input, output) != 0) {
        return MBEDTLS_ERR_AES_BAD_INPUT_DATA;
    }
    return 0;
}

#if !defined(CONFIG_AT_EAP_COMMAND_SUPPORT)
/* When AT EAP commands are disabled, WPA2-Enterprise is never enabled, yet
 * precompiled at_eapCmd.c.obj still references esp_wifi_sta_wpa2_ent_disable.
 * Wrapping at_release_wpa2 avoids linking unreachable EAP teardown code. */
void __wrap_at_release_wpa2(void) {}
#endif

void __wrap_SHA1Transform(uint32_t state[5], const unsigned char buffer[64]) {
    un_compact_sha1_block(state, buffer);
}

void __wrap_SHA1Init(void *ctx) {
    un_compact_sha1_init(ctx);
}

void __wrap_SHA1Update(void *ctx, const void *data, uint32_t len) {
    un_compact_sha1_update(ctx, data, len);
}

void __wrap_SHA1Final(unsigned char digest[20], void *ctx) {
    un_compact_sha1_final(digest, ctx);
}

int __wrap_sha1_vector(size_t num_elem, const unsigned char *addr[],
                       const size_t *len, unsigned char *mac) {
    un_sha1_ctx_t ctx;
    un_compact_sha1_init(&ctx);
    for (size_t i = 0; i < num_elem; i++) {
        un_compact_sha1_update(&ctx, addr[i], (uint32_t)len[i]);
    }
    un_compact_sha1_final(mac, &ctx);
    return 0;
}

void __wrap_MD5Init(void *ctx) {
    un_compact_md5_init(ctx);
}

void __wrap_MD5Update(void *ctx, const unsigned char *buf, unsigned len) {
    un_compact_md5_update(ctx, buf, len);
}

void __wrap_MD5Final(unsigned char digest[16], void *ctx) {
    un_compact_md5_final(digest, ctx);
}

int __wrap_md5_vector(size_t num_elem, const unsigned char *addr[],
                      const size_t *len, unsigned char *mac) {
    un_md5_ctx_t ctx;
    un_compact_md5_init(&ctx);
    for (size_t i = 0; i < num_elem; i++) {
        un_compact_md5_update(&ctx, addr[i], (unsigned)len[i]);
    }
    un_compact_md5_final(mac, &ctx);
    return 0;
}

void *__wrap_aes_encrypt_init(const unsigned char *key, size_t len) {
    mbedtls_aes_context *ctx = (mbedtls_aes_context *)malloc(sizeof(*ctx));
    if (!ctx) return NULL;
    mbedtls_aes_init(ctx);
    if (mbedtls_aes_setkey_enc(ctx, key, (unsigned int)(len * 8u)) != 0) {
        mbedtls_aes_free(ctx);
        free(ctx);
        return NULL;
    }
    return ctx;
}

void __wrap_aes_encrypt(void *ctx, const unsigned char *plain, unsigned char *crypt) {
    (void)mbedtls_aes_crypt_ecb((mbedtls_aes_context *)ctx, MBEDTLS_AES_ENCRYPT,
                                plain, crypt);
}

void __wrap_aes_encrypt_deinit(void *ctx) {
    if (!ctx) return;
    mbedtls_aes_free((mbedtls_aes_context *)ctx);
    free(ctx);
}

#endif /* !UN_COMPACT_CRYPTO_HOST_TEST */
#endif /* (CONFIG_UN_COPROC && CONFIG_IDF_TARGET_ESP8266) || UN_COMPACT_CRYPTO_HOST_TEST */
