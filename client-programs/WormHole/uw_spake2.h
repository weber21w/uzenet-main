#ifndef UW_SPAKE2_H
#define UW_SPAKE2_H

#include <stdint.h>
#include <stddef.h>
#include "uw_wormhole_params.h"

typedef struct {
    uint8_t x[32];
    uint8_t outbound_point[32];
    uint8_t started;
} uw_spake2_state;

/* Magic-Wormhole SPAKE2_Symmetric/Ed25519 profile.
 * password is the complete wormhole code, including numeric nameplate.
 * entropy64 must be fresh for every start() and is destroyed by the caller. */
int uw_spake2_start(uw_spake2_state *st,
                    const uint8_t *password,size_t password_len,
                    const uint8_t entropy64[UW_SPAKE2_RANDOM_BYTES],
                    uint8_t msg_out[UW_SPAKE2_MSG_BYTES]);

/* Returns the 32-byte python-spake2 shared key. The state is one-shot and is
 * wiped whether finish succeeds or fails. */
int uw_spake2_finish(uw_spake2_state *st,
                     const uint8_t *password,size_t password_len,
                     const uint8_t *identity,size_t identity_len,
                     const uint8_t msg_in[UW_SPAKE2_MSG_BYTES],
                     uint8_t key_out[32]);
void uw_spake2_wipe(uw_spake2_state *st);

#endif
