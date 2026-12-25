/* Compact rolled SHA-1 / MD5 and WPA-to-mbedTLS AES deduplication.
 *
 * On ESP8266 with CONFIG_UN_COPROC=y, stock wpa_supplicant links unrolled
 * SHA1Transform (~4.6 KiB), unrolled MD5Transform (~2.5 KiB), and a duplicate
 * Rijndael AES encoder (~3.1 KiB). Replacing those with compact rolled block
 * functions and forwarding aes_encrypt* to mbedTLS reclaims ~9.2 KiB of flash
 * on both 1 MiB and 2 MiB builds with bit-identical FIPS 180-4 / RFC 1321 /
 * FIPS 197 output and zero feature loss.
 */
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif

#if (defined(CONFIG_UN_COPROC) && defined(CONFIG_IDF_TARGET_ESP8266)) || defined(UN_COMPACT_CRYPTO_HOST_TEST)

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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

static const uint32_t k_md5_t[64] = {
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

static const uint8_t k_md5_s[16] = {
    7u, 12u, 17u, 22u,
    5u,  9u, 14u, 20u,
    4u, 11u, 16u, 23u,
    6u, 10u, 15u, 21u
};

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
        unsigned s = k_md5_s[((i >> 4) << 2) | (i & 3u)];
        uint32_t t = d;
        d = c;
        c = b;
        b = b + un_rol32(a + f + k_md5_t[i] + m[g], s);
        a = t;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}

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
