/* Native Windows test backend for the same HMAC-SHA256 wire authentication.
 * Production firmware continues to use its existing cryptographic backend. */
#include "un_relay.h"
#include <windows.h>
#include <bcrypt.h>
#include <string.h>
int ur_mac(const uint8_t key[32],uint8_t domain,const uint8_t *body,size_t bytes,uint8_t tag[16]){
    BCRYPT_ALG_HANDLE alg=0;BCRYPT_HASH_HANDLE hash=0;
    unsigned char output[32];int ok=0;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,0,BCRYPT_ALG_HANDLE_HMAC_FLAG))goto done;
    if(BCryptCreateHash(alg,&hash,0,0,(PUCHAR)key,32,0))goto done;
    if(BCryptHashData(hash,&domain,1,0)||BCryptHashData(hash,(PUCHAR)body,(ULONG)bytes,0))goto done;
    if(BCryptFinishHash(hash,output,32,0))goto done;
    memcpy(tag,output,16);ok=1;
done:
    if(hash)BCryptDestroyHash(hash);
    if(alg)BCryptCloseAlgorithmProvider(alg,0);
    return ok;
}
