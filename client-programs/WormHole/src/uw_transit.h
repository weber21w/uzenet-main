#ifndef UW_TRANSIT_H
#define UW_TRANSIT_H

#include <stddef.h>
#include <stdint.h>

#define UW_TRANSIT_KEY_BYTES 32u
#define UW_TRANSIT_SIDE_BYTES 8u
#define UW_TRANSIT_SIDE_HEX_BYTES 16u
#define UW_TRANSIT_RECORD_MAX 512u
#define UW_TRANSIT_PACKET_OVERHEAD 40u /* nonce + SecretBox MAC */
#define UW_TRANSIT_FRAME_OVERHEAD 44u  /* 4-byte BE length + packet overhead */
#define UW_TRANSIT_PACKET_MAX (UW_TRANSIT_RECORD_MAX + UW_TRANSIT_PACKET_OVERHEAD)
#define UW_TRANSIT_FRAME_MAX (UW_TRANSIT_RECORD_MAX + UW_TRANSIT_FRAME_OVERHEAD)

#define UW_TRANSIT_RELAY_TOKEN_HEX_BYTES 64u
#define UW_TRANSIT_RELAY_HANDSHAKE_MAX 104u
#define UW_TRANSIT_ROLE_HANDSHAKE_MAX 89u

typedef enum {
    UW_TRANSIT_SENDER=1,
    UW_TRANSIT_RECEIVER=2
} uw_transit_role;

typedef struct {
    uint8_t transit_key[UW_TRANSIT_KEY_BYTES];
    uint8_t send_key[UW_TRANSIT_KEY_BYTES];
    uint8_t receive_key[UW_TRANSIT_KEY_BYTES];
    uint8_t side[UW_TRANSIT_SIDE_BYTES];
    uint32_t send_nonce;       /* practical AVR counter; encoded in low 32 bits of 192-bit BE nonce */
    uint32_t receive_nonce;
    uint8_t role;
} uw_transit;

/* Magic Wormhole issue #339 compatibility: derive the Transit key from the
 * Wormhole master key with this fixed purpose regardless of caller APPID. */
int uw_transit_derive_key(const uint8_t wormhole_master_key[32],uint8_t transit_key[32]);

int uw_transit_init(uw_transit *t,uw_transit_role role,
                    const uint8_t transit_key[32],const uint8_t side[8]);

/* Current Python relay-v1 wire format:
 *   please relay HEX64 for side HEX16\n */
int uw_transit_build_relay_handshake(const uw_transit *t,char *out,size_t cap,size_t *out_len);

/* direct/relay post-ok role handshake: 87 bytes for sender, 89 for receiver. */
int uw_transit_build_role_handshake(const uw_transit *t,char *out,size_t cap,size_t *out_len);
int uw_transit_build_expected_peer_handshake(const uw_transit *t,char *out,size_t cap,size_t *out_len);

/* Transit encrypted record. `frame` is:
 *   uint32_be packet_length || nonce24 || mac16 || ciphertext
 * Current Python magic-wormhole encodes the monotonically-increasing nonce as
 * a 192-bit BIG-ENDIAN integer. The protocol prose still says little-endian;
 * this implementation deliberately follows the current Python wire behavior. */
int uw_transit_seal_record(uw_transit *t,const uint8_t *plain,size_t plain_len,
                           uint8_t *frame,size_t frame_cap,size_t *frame_len);

/* Open one complete length-prefixed frame. For the one-buffer AVR path, pass
 * `plain = frame + UW_TRANSIT_FRAME_OVERHEAD`; decryption then occurs in place. */
int uw_transit_open_record(uw_transit *t,const uint8_t *frame,size_t frame_len,
                           uint8_t *plain,size_t plain_cap,size_t *plain_len);

void uw_transit_wipe(uw_transit *t);

#endif
