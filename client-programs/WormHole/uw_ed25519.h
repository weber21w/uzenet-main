#ifndef UW_ED25519_H
#define UW_ED25519_H

#include <stdint.h>
#include <stddef.h>

#define UW_ED25519_POINT_BYTES 32u
#define UW_ED25519_SCALAR_BYTES 32u

typedef struct {
    uint16_t X[16];
    uint16_t Y[16];
    uint16_t Z[16];
    uint16_t T[16];
} uw_ed25519_point;

/* Optional single-session workspace. The caller must provide at least 640
 * bytes, disjoint from inputs/outputs. Mailbox JSON scratch may be reused
 * after parsing. The default host/library implementation stays reentrant. */
#ifdef UW_CRYPTO_WORKSPACE
extern uint8_t *const uw_crypto_workspace;
#define UW_POINT(name,offset) uw_ed25519_point *const name=(uw_ed25519_point*)(uw_crypto_workspace+(offset))
#else
#define UW_POINT(name,offset) uw_ed25519_point name[1]
#endif

/* Reduce an arbitrary big-endian integer modulo the Ed25519 subgroup order L.
 * out is the conventional 32-byte little-endian scalar used by this module. */
void uw_ed25519_scalar_reduce_be(const uint8_t *in, size_t in_len,
                                 uint8_t out[UW_ED25519_SCALAR_BYTES]);
void uw_ed25519_scalar_negate(uint8_t out[UW_ED25519_SCALAR_BYTES],
                              const uint8_t a[UW_ED25519_SCALAR_BYTES]);

void uw_ed25519_scalarmult(uw_ed25519_point *out,
                           const uw_ed25519_point *p,
                           const uint8_t scalar[UW_ED25519_SCALAR_BYTES]);
void uw_ed25519_scalarmult_base(uw_ed25519_point *out,
                                const uint8_t scalar[UW_ED25519_SCALAR_BYTES]);
void uw_ed25519_scalarmult_spake_s(uw_ed25519_point *out,
                                   const uint8_t scalar[UW_ED25519_SCALAR_BYTES]);
void uw_ed25519_add(uw_ed25519_point *out,
                    const uw_ed25519_point *a,
                    const uw_ed25519_point *b);
void uw_ed25519_negate(uw_ed25519_point *p);

void uw_ed25519_encode(uint8_t out[UW_ED25519_POINT_BYTES],
                       const uw_ed25519_point *p);
/* Strict decoder for SPAKE2 peer points: canonical encoding, not identity,
 * on curve, and in the prime-order subgroup. */
int uw_ed25519_decode(uw_ed25519_point *out,
                      const uint8_t in[UW_ED25519_POINT_BYTES]);

/* Test/debug helpers: no dynamic allocation, no hidden state. */
void uw_ed25519_identity(uw_ed25519_point *p);
int uw_ed25519_is_identity(const uw_ed25519_point *p);

#endif
