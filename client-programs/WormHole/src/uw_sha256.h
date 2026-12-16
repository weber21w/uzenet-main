#ifndef UW_SHA256_H
#define UW_SHA256_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint32_t h[8];
    uint64_t total;
    uint8_t block[64];
    uint8_t used;
} uw_sha256_ctx;

void uw_sha256_init(uw_sha256_ctx *ctx);
void uw_sha256_update(uw_sha256_ctx *ctx, const void *data, size_t len);
void uw_sha256_final(uw_sha256_ctx *ctx, uint8_t out[32]);
void uw_sha256(const void *data, size_t len, uint8_t out[32]);

#endif
