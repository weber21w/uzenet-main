/* Windows equivalent of firmware/tests/relay_crypto.c for isolated tests. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include "un_relay.h"
#include <string.h>
int ur_mac(const uint8_t key[32],uint8_t domain,const uint8_t *body,size_t bytes,uint8_t tag[16]){
    BCRYPT_ALG_HANDLE a=0;BCRYPT_HASH_HANDLE h=0;uint8_t output[32];int ok=0;
    if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,0,BCRYPT_ALG_HANDLE_HMAC_FLAG)<0)return 0;
    if(BCryptCreateHash(a,&h,0,0,(PUCHAR)key,32,0)<0)goto done;
    if(BCryptHashData(h,&domain,1,0)<0 || BCryptHashData(h,(PUCHAR)body,(ULONG)bytes,0)<0)goto done;
    if(BCryptFinishHash(h,output,32,0)<0)goto done;
    memcpy(tag,output,16);ok=1;
done:
    if(h)BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(a,0);return ok;
}
