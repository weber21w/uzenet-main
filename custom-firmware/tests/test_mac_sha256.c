#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <openssl/hmac.h>
#include "un_relay.h"
#include "mbedtls/md.h"
#include "../firmware/un_mac_sha256.h"

static unsigned allocations,frees,call,fail_at;
void *__real_calloc(size_t,size_t);
void __real_free(void *);
void *__wrap_calloc(size_t n,size_t size){allocations++;return __real_calloc(n,size);}
void __wrap_free(void *p){if(p)frees++;__real_free(p);}
int __real_mbedtls_sha256_starts(mbedtls_sha256_context *,int);
int __real_mbedtls_sha256_update(mbedtls_sha256_context *,const unsigned char *,size_t);
int __real_mbedtls_sha256_finish(mbedtls_sha256_context *,unsigned char *);
int __wrap_mbedtls_sha256_starts(mbedtls_sha256_context *c,int i){
    return ++call==fail_at?-1:__real_mbedtls_sha256_starts(c,i);
}
int __wrap_mbedtls_sha256_update(mbedtls_sha256_context *c,const unsigned char *p,size_t n){
    return ++call==fail_at?-1:__real_mbedtls_sha256_update(c,p,n);
}
int __wrap_mbedtls_sha256_finish(mbedtls_sha256_context *c,unsigned char *p){
    return ++call==fail_at?-1:__real_mbedtls_sha256_finish(c,p);
}
static void check(const unsigned char key[32],const unsigned char *message,size_t n,const char *hex){
    unsigned char fast[16],reference[32],openssl[32];unsigned olen=0;
    assert(n && n<=UN_MAC_MAX_BODY+1);
    allocations=frees=0;call=fail_at=0;
    assert(un_mac_sha256(key,message[0],message+1,n-1,fast));
    assert(!allocations && !frees);
    assert(!mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),key,32,message,n,reference));
    assert(allocations==2 && frees==2);
    assert(HMAC(EVP_sha256(),key,32,message,n,openssl,&olen) && olen==32);
    assert(!memcmp(fast,reference,16) && !memcmp(fast,openssl,16));
    if(hex)for(unsigned i=0;i<16;i++){unsigned value;assert(sscanf(hex+i*2,"%2x",&value)==1);assert(fast[i]==value);}
}
int main(void){
    unsigned char key[32]={0},message[UR_PACKET_MAX-15];
    /* RFC4231 cases1..5: zero-extending the shorter key to32 bytes preserves
     * its HMAC pad. Split the first message byte into the domain argument. */
    memset(key,0x0b,20);check(key,(const unsigned char *)"Hi There",8,"b0344c61d8db38535ca8afceaf0bf12b88");
    memset(key,0,32);memcpy(key,"Jefe",4);
    check(key,(const unsigned char *)"what do ya want for nothing?",28,"5bdcc146bf60754e6a042426089575c75a");
    memset(key,0,32);memset(key,0xaa,20);memset(message,0xdd,50);
    check(key,message,50,"773ea91e36800e46854db8ebd09181a729");
    memset(key,0,32);for(unsigned i=0;i<25;i++)key[i]=i+1;memset(message,0xcd,50);
    check(key,message,50,"82558a389a443c0ea4cc819899f2083a85");
    memset(key,0,32);memset(key,0x0c,20);
    check(key,(const unsigned char *)"Test With Truncation",20,"a3b6167473100ee06e0c796c2955552b");
    puts("PASS: RFC4231 cases1..5, including128-bit truncation");
    for(unsigned domain=0;domain<256;domain++)for(unsigned n=1;n<=sizeof message;n++){
        for(unsigned i=0;i<32;i++)key[i]=(uint8_t)(i*37+domain+n);
        for(unsigned i=0;i<n;i++)message[i]=(uint8_t)(i*19+domain+n);
        message[0]=domain;check(key,message,n,NULL);
    }
    puts("PASS: all256 domains and body lengths0..56 match SDK HMAC and OpenSSL; zero heap allocations vs2 per reference call");
    unsigned char tag[16];memset(tag,0xa5,16);call=0;fail_at=0;
    unsigned char big[UN_MAC_MAX_BODY+2];
    for(unsigned i=0;i<sizeof(big);i++)big[i]=(uint8_t)(i*17+3);
    check(key,big,271,NULL);
    check(key,big,UN_MAC_MAX_BODY+1,NULL);
    memset(tag,0xa5,16);call=0;fail_at=0;
    assert(!un_mac_sha256(key,0,big,UN_MAC_MAX_BODY+1,tag) && !call);
    for(unsigned i=0;i<16;i++)assert(tag[i]==0xa5);
    for(unsigned error=1;error<=9;error++){
        memset(tag,0xa5,16);call=0;fail_at=error;
        assert(!un_mac_sha256(key,1,message,32,tag) && call==error);
        for(unsigned i=0;i<16;i++)assert(tag[i]==0xa5);
    }
    puts("PASS: oversized body and every SHA operation failure leave the output tag untouched");
    return 0;
}
