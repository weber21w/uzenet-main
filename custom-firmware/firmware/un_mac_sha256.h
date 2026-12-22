/* HMAC-SHA256 for the fixed 32-byte Uzenet key; same 16-byte wire tag.
 * Use the SDK SHA-256 implementation without per-packet heap allocation.
 * A domain byte precedes the packet body, as in the existing backend.
 * No cached key/context, SDK-private fields or new cryptographic primitive.
 */
#ifndef UN_MAC_SHA256_H
#define UN_MAC_SHA256_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "mbedtls/sha256.h"
#include "mbedtls/platform_util.h"

#ifndef UN_MAC_MAX_BODY
#define UN_MAC_MAX_BODY 319u
#endif
static int un_mac_sha256(const uint8_t key[32],uint8_t domain,
                         const uint8_t *body,size_t bytes,uint8_t tag[16]){
    mbedtls_sha256_context ctx;
    uint8_t pad[64],digest[32];
    int ok=0;
    if(bytes>UN_MAC_MAX_BODY)return 0;
    mbedtls_sha256_init(&ctx);
    memset(pad,0x36,sizeof pad);
    for(unsigned i=0;i<32;i++)pad[i]^=key[i];
    if(mbedtls_sha256_starts(&ctx,0) ||
       mbedtls_sha256_update(&ctx,pad,sizeof pad) ||
       mbedtls_sha256_update(&ctx,&domain,1) ||
       mbedtls_sha256_update(&ctx,body,bytes) ||
       mbedtls_sha256_finish(&ctx,digest))goto done;
    for(unsigned i=0;i<sizeof pad;i++)pad[i]^=0x36^0x5c;
    if(mbedtls_sha256_starts(&ctx,0) ||
       mbedtls_sha256_update(&ctx,pad,sizeof pad) ||
       mbedtls_sha256_update(&ctx,digest,sizeof digest) ||
       mbedtls_sha256_finish(&ctx,digest))goto done;
    memcpy(tag,digest,16);ok=1;
done:
    mbedtls_sha256_free(&ctx);
    mbedtls_platform_zeroize(pad,sizeof pad);
    mbedtls_platform_zeroize(digest,sizeof digest);
    return ok;
}
#endif
