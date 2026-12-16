#ifndef UW_ENTROPY_H
#define UW_ENTROPY_H
#include <stdint.h>
#include <stddef.h>

#define UW_TRUE_RANDOM_POOL_BYTES 32u

/* Kernel patch supplies this when TRUE_RANDOM_GEN=1 and TRUE_RANDOM_GEN_BYTES>=32. */
uint8_t GetTrueRandomByte(uint8_t index);

/* Expands the startup hardware pool to arbitrary deterministic bytes with
 * HMAC-SHA256. Each session must use a new stream. This is an entropy
 * conditioner/DRBG, not a claim that 32 input bytes contain 256 bits of independent entropy. */
typedef struct {
    uint8_t key[32];
    uint32_t counter;
} uw_entropy_stream;

void uw_entropy_init(uw_entropy_stream *s);
void uw_entropy_read(uw_entropy_stream *s,uint8_t *out,size_t len);
void uw_entropy_wipe(uw_entropy_stream *s);

#endif
