#ifndef UW_HKDF_H
#define UW_HKDF_H
#include <stdint.h>
#include <stddef.h>

void uw_hmac_sha256(const uint8_t *key,size_t key_len,const uint8_t *msg,size_t msg_len,uint8_t out[32]);
int uw_hkdf_sha256(const uint8_t *ikm,size_t ikm_len,
                   const uint8_t *salt,size_t salt_len,
                   const uint8_t *info,size_t info_len,
                   uint8_t *out,size_t out_len);
/* As above, but info points to flash on AVR. */
int uw_hkdf_sha256_pgm(const uint8_t *ikm,size_t ikm_len,const uint8_t *salt,size_t salt_len,
    const uint8_t *info,size_t info_len,uint8_t *out,size_t out_len);
#endif
