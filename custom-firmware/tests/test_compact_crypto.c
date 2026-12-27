/* Host verification for un_compact_crypto.c (FIPS 180-4 SHA-1, RFC 1321 MD5,
 * and NIST FIPS 197 Appendix C AES-128 / AES-192 / AES-256). */
#define UN_COMPACT_CRYPTO_HOST_TEST 1
#include "../firmware/un_compact_crypto.c"
#include <assert.h>
#include <stdio.h>

static void hex_to_bytes(const char *hex, uint8_t *out, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned v = 0;
        for (int k = 0; k < 2; k++) {
            char c = hex[i * 2 + (size_t)k];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
            else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        }
        out[i] = (uint8_t)v;
    }
}

static void test_sha1_md5(void) {
    un_sha1_ctx_t sctx;
    uint8_t sha[20], expect_sha[20];
    un_compact_sha1_init(&sctx);
    un_compact_sha1_update(&sctx, "abc", 3);
    un_compact_sha1_final(sha, &sctx);
    hex_to_bytes("a9993e364706816aba3e25717850c26c9cd0d89d", expect_sha, 20);
    assert(memcmp(sha, expect_sha, 20) == 0);

    un_md5_ctx_t mctx;
    uint8_t md5[16], expect_md5[16];
    const char *msg = "The quick brown fox jumps over the lazy dog";
    un_compact_md5_init(&mctx);
    un_compact_md5_update(&mctx, (const unsigned char *)msg, (unsigned)strlen(msg));
    un_compact_md5_final(md5, &mctx);
    hex_to_bytes("9e107d9d372bb6826bd81d3542a419d6", expect_md5, 16);
    assert(memcmp(md5, expect_md5, 16) == 0);
}

static void check_aes_kat(unsigned keybits, const char *key_hex,
                          const char *pt_hex, const char *ct_hex) {
    uint8_t key[32], pt[16], expect_ct[16], ct[16], dec[16], rk[240];
    hex_to_bytes(key_hex, key, keybits / 8u);
    hex_to_bytes(pt_hex, pt, 16u);
    hex_to_bytes(ct_hex, expect_ct, 16u);

    int nr = un_compact_aes_expand(rk, key, keybits);
    assert(nr == (int)(keybits / 32u + 6u));

    un_compact_aes_encrypt_block(rk, nr, pt, ct);
    assert(memcmp(ct, expect_ct, 16u) == 0);

    un_compact_aes_decrypt_block(rk, nr, ct, dec);
    assert(memcmp(dec, pt, 16u) == 0);

    /* In-place encrypt & decrypt (input == output, used by mbedtls_aes_crypt_cbc). */
    memcpy(ct, pt, 16u);
    un_compact_aes_encrypt_block(rk, nr, ct, ct);
    assert(memcmp(ct, expect_ct, 16u) == 0);
    un_compact_aes_decrypt_block(rk, nr, ct, ct);
    assert(memcmp(ct, pt, 16u) == 0);
}

static void test_aes_fips197(void) {
    /* Invalid key length rejected. */
    uint8_t rk[240], key[32] = {0};
    assert(un_compact_aes_expand(rk, key, 64u) == -1);
    assert(un_compact_aes_expand(rk, key, 160u) == -1);

    /* NIST FIPS 197 Appendix C.1 (AES-128). */
    check_aes_kat(128u,
                  "000102030405060708090a0b0c0d0e0f",
                  "00112233445566778899aabbccddeeff",
                  "69c4e0d86a7b0430d8cdb78070b4c55a");

    /* NIST FIPS 197 Appendix C.2 (AES-192). */
    check_aes_kat(192u,
                  "000102030405060708090a0b0c0d0e0f1011121314151617",
                  "00112233445566778899aabbccddeeff",
                  "dda97ca4864cdfe06eaf70a0ec0d7191");

    /* NIST FIPS 197 Appendix C.3 (AES-256). */
    check_aes_kat(256u,
                  "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
                  "00112233445566778899aabbccddeeff",
                  "8ea2b7ca516745bfeafc49904b496089");

    /* NIST FIPS 197 Appendix B (AES-128). */
    check_aes_kat(128u,
                  "2b7e151628aed2a6abf7158809cf4f3c",
                  "3243f6a8885a308d313198a2e0370734",
                  "3925841d02dc09fbdc118597196a0b32");

    /* 256-iteration chained round-trip across all three key lengths. */
    uint8_t blk[16] = { 0x13u, 0x37u, 0x42u, 0x99u };
    for (unsigned k = 0; k < 3u; k++) {
        unsigned bits = (k == 0u) ? 128u : (k == 1u ? 192u : 256u);
        for (unsigned i = 0; i < 32u; i++) key[i] = (uint8_t)(i * 19u + k * 7u + 3u);
        int nr = un_compact_aes_expand(rk, key, bits);
        assert(nr > 0);
        uint8_t cur[16], tmp[16], back[16];
        memcpy(cur, blk, 16u);
        for (int iter = 0; iter < 64; iter++) {
            un_compact_aes_encrypt_block(rk, nr, cur, tmp);
            un_compact_aes_decrypt_block(rk, nr, tmp, back);
            assert(memcmp(back, cur, 16u) == 0);
            memcpy(cur, tmp, 16u);
        }
    }
    /* NIST SP 800-38A F.2.1 (AES-128-CBC, 2 blocks) + in-place test. */
    {
        uint8_t k[16], iv[16], pt[32], ct[32], expect[32], dec[32];
        hex_to_bytes("2b7e151628aed2a6abf7158809cf4f3c", k, 16);
        hex_to_bytes("000102030405060708090a0b0c0d0e0f", iv, 16);
        hex_to_bytes("6bc1bee22e409f96e93d7e117393172a"
                     "ae2d8a571e03ac9c9eb76fac45af8e51", pt, 32);
        hex_to_bytes("7649abac8119b246cee98e9b12e9197d"
                     "5086cb9b507219ee95db113a917678b2", expect, 32);
        int nr = un_compact_aes_expand(rk, k, 128u);
        assert(nr == 10);
        assert(un_compact_aes_cbc(rk, nr, 1, 15, iv, pt, ct) == -1);
        assert(un_compact_aes_cbc(rk, nr, 1, 32, iv, pt, ct) == 0);
        assert(memcmp(ct, expect, 32) == 0);
        assert(memcmp(iv, expect + 16, 16) == 0);

        hex_to_bytes("000102030405060708090a0b0c0d0e0f", iv, 16);
        memcpy(dec, ct, 32);
        assert(un_compact_aes_cbc(rk, nr, 0, 32, iv, dec, dec) == 0);
        assert(memcmp(dec, pt, 32) == 0);
    }

    /* NIST SP 800-38A F.5.1 (AES-128-CTR, 2 blocks, split across partial call). */
    {
        uint8_t k[16], ctr[16], sb[16], pt[32], ct[32], expect[32], dec[32];
        size_t off = 0;
        hex_to_bytes("2b7e151628aed2a6abf7158809cf4f3c", k, 16);
        hex_to_bytes("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff", ctr, 16);
        hex_to_bytes("6bc1bee22e409f96e93d7e117393172a"
                     "ae2d8a571e03ac9c9eb76fac45af8e51", pt, 32);
        hex_to_bytes("874d6191b620e3261bef6864990db6ce"
                     "9806f66b7970fdff8617187bb9fffdff", expect, 32);
        int nr = un_compact_aes_expand(rk, k, 128u);
        assert(un_compact_aes_ctr(rk, nr, 7, &off, ctr, sb, pt, ct) == 0);
        assert(off == 7);
        assert(un_compact_aes_ctr(rk, nr, 25, &off, ctr, sb, pt + 7, ct + 7) == 0);
        assert(off == 0);
        assert(memcmp(ct, expect, 32) == 0);

        hex_to_bytes("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff", ctr, 16);
        assert(un_compact_aes_ctr(rk, nr, 32, &off, ctr, sb, ct, dec) == 0);
        assert(memcmp(dec, pt, 32) == 0);
    }
}

int main(void) {
    test_sha1_md5();
    test_aes_fips197();
    puts("test_compact_crypto: OK");
    return 0;
}
