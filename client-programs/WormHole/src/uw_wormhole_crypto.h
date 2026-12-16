#ifndef UW_WORMHOLE_CRYPTO_H
#define UW_WORMHOLE_CRYPTO_H

#include <stddef.h>
#include <stdint.h>
#include "uw_spake2.h"
#include "uw_secretbox.h"

#define UW_WORMHOLE_SIDE_HEX_BYTES 10u
#define UW_WORMHOLE_MASTER_KEY_BYTES 32u
#define UW_WORMHOLE_VERIFIER_BYTES 32u
#define UW_WORMHOLE_VERSION_PLAINTEXT "{\"app_versions\": {}}"
#define UW_WORMHOLE_VERSION_PLAINTEXT_BYTES 20u
#define UW_WORMHOLE_VERSION_PACKET_BYTES \
    (UW_SECRETBOX_OVERHEAD + UW_WORMHOLE_VERSION_PLAINTEXT_BYTES)
#define UW_WORMHOLE_PAKE_BODY_BYTES 81u /* body length, excluding NUL */

typedef enum {
    UW_WORMHOLE_EMPTY=0,
    UW_WORMHOLE_PAKE_SENT=1,
    UW_WORMHOLE_KEY_READY=2,
    UW_WORMHOLE_VERIFIED=3,
    UW_WORMHOLE_SCARED=4
} uw_wormhole_state_id;

typedef struct {
    uw_spake2_state spake;
    uint8_t master_key[UW_WORMHOLE_MASTER_KEY_BYTES];
    char side[UW_WORMHOLE_SIDE_HEX_BYTES+1u];
    uint8_t state;
} uw_wormhole_crypto;

/* Current Python Magic-Wormhole phase key:
 * HKDF-SHA256(master, info="wormhole:phase:" || SHA256(side) || SHA256(phase)). */
int uw_wormhole_derive_phase_key(const uint8_t master_key[32],
                                 const char *side,
                                 const char *phase,
                                 uint8_t out[32]);

/* HKDF-SHA256(master, info="wormhole:verifier"). */
int uw_wormhole_derive_verifier(const uint8_t master_key[32],uint8_t out[32]);

/* Build/parse the PAKE mailbox payload. The builder deliberately matches
 * Python json.dumps({"pake_v1": hex(msg)}) including the space after ':'. */
int uw_wormhole_build_pake_body(const uint8_t msg[UW_SPAKE2_MSG_BYTES],
                                uint8_t *body,size_t body_capacity,size_t *body_len);
int uw_wormhole_parse_pake_body(const uint8_t *body,size_t body_len,
                                uint8_t msg[UW_SPAKE2_MSG_BYTES]);

/* Start the PAKE and build the local "pake" body. side is the 10-lowercase-hex
 * mailbox side identifier. entropy64 must be fresh. */
int uw_wormhole_begin(uw_wormhole_crypto *w,const char *side,
                      const uint8_t *code,size_t code_len,
                      const uint8_t entropy64[UW_SPAKE2_RANDOM_BYTES],
                      uint8_t *pake_body,size_t pake_capacity,size_t *pake_len);

/* Consume the peer PAKE body, establish the master key, and produce our
 * encrypted minimal VERSION packet using the caller-provided fresh 24-byte
 * nonce. appid is normally UW_WORMHOLE_FILE_APPID. */
int uw_wormhole_accept_pake(uw_wormhole_crypto *w,
                            const uint8_t *code,size_t code_len,
                            const uint8_t *appid,size_t appid_len,
                            const uint8_t *peer_pake,size_t peer_pake_len,
                            const uint8_t version_nonce[UW_SECRETBOX_NONCE_BYTES],
                            uint8_t *version_packet,size_t version_capacity,
                            size_t *version_len);

/* Encrypt/decrypt arbitrary Wormhole mailbox phases once KEY_READY. Packet is
 * nonce || SecretBox(MAC || ciphertext), exactly PyNaCl SecretBox.encrypt(). */
int uw_wormhole_seal_phase(const uw_wormhole_crypto *w,const char *phase,
                           const uint8_t nonce[UW_SECRETBOX_NONCE_BYTES],
                           const uint8_t *plaintext,size_t plaintext_len,
                           uint8_t *packet,size_t packet_capacity,size_t *packet_len);
int uw_wormhole_open_phase(uw_wormhole_crypto *w,const char *peer_side,
                           const char *phase,const uint8_t *packet,size_t packet_len,
                           uint8_t *plaintext,size_t plaintext_capacity,
                           size_t *plaintext_len);

void uw_wormhole_crypto_wipe(uw_wormhole_crypto *w);

#endif
