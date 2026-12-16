#include "uw_hkdf.h"
#include "uw_sha256.h"
#include <string.h>

void uw_hmac_sha256(const uint8_t *key,size_t key_len,const uint8_t *msg,size_t msg_len,uint8_t out[32]){
    uint8_t k[64],inner[32];
    uw_sha256_ctx c;
    size_t i;
    memset(k,0,sizeof(k));
    if(key_len>64) uw_sha256(key,key_len,k); else if(key_len) memcpy(k,key,key_len);
    for(i=0;i<64;i++) k[i]^=0x36;
    uw_sha256_init(&c); uw_sha256_update(&c,k,64); uw_sha256_update(&c,msg,msg_len); uw_sha256_final(&c,inner);
    for(i=0;i<64;i++) k[i]^=(0x36^0x5c);
    uw_sha256_init(&c); uw_sha256_update(&c,k,64); uw_sha256_update(&c,inner,32); uw_sha256_final(&c,out);
    memset(k,0,sizeof(k)); memset(inner,0,sizeof(inner));
}

int uw_hkdf_sha256(const uint8_t *ikm,size_t ikm_len,const uint8_t *salt,size_t salt_len,
                   const uint8_t *info,size_t info_len,uint8_t *out,size_t out_len){
    uint8_t prk[32],t[32],zero_salt[32],block[128];
    size_t done=0,tlen=0;
    uint8_t counter=1;
    if(out_len>255u*32u || info_len>95u) return 0; /* AVR-oriented bounded scratch */
    if(!salt || !salt_len){ memset(zero_salt,0,sizeof(zero_salt)); salt=zero_salt; salt_len=32; }
    uw_hmac_sha256(salt,salt_len,ikm,ikm_len,prk);
    while(done<out_len){
        size_t n;
        if(tlen) memcpy(block,t,tlen);
        if(info_len) memcpy(block+tlen,info,info_len);
        block[tlen+info_len]=counter;
        uw_hmac_sha256(prk,32,block,tlen+info_len+1,t);
        tlen=32; n=(out_len-done<32)?out_len-done:32;
        memcpy(out+done,t,n); done+=n; counter++;
    }
    memset(prk,0,sizeof(prk)); memset(t,0,sizeof(t)); memset(block,0,sizeof(block)); memset(zero_salt,0,sizeof(zero_salt));
    return 1;
}
