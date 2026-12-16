#ifndef UW_SECRETBOX_H
#define UW_SECRETBOX_H

#include <stdint.h>
#include <stddef.h>

#define UW_SECRETBOX_KEY_BYTES   32u
#define UW_SECRETBOX_NONCE_BYTES 24u
#define UW_SECRETBOX_MAC_BYTES   16u
#define UW_SECRETBOX_OVERHEAD    (UW_SECRETBOX_NONCE_BYTES + UW_SECRETBOX_MAC_BYTES)

/* PyNaCl SecretBox-compatible packet format:
 *   nonce[24] || poly1305_mac[16] || xsalsa20_ciphertext[plaintext_len]
 * The caller supplies a fresh 24-byte nonce. */
int uw_secretbox_seal(const uint8_t key[UW_SECRETBOX_KEY_BYTES],
                      const uint8_t nonce[UW_SECRETBOX_NONCE_BYTES],
                      const uint8_t *plaintext,size_t plaintext_len,
                      uint8_t *packet,size_t packet_capacity,
                      size_t *packet_len);

int uw_secretbox_open(const uint8_t key[UW_SECRETBOX_KEY_BYTES],
                      const uint8_t *packet,size_t packet_len,
                      uint8_t *plaintext,size_t plaintext_capacity,
                      size_t *plaintext_len);

#ifdef UW_EXTERNAL_STORE
int uw_secretbox_open_store(const uint8_t key[32],uint32_t address,uint32_t packet_len);
#endif

#endif
