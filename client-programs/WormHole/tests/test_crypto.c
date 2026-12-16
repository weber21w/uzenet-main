#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_sha256.h"
#include "../uw_hkdf.h"

static int hexeq(const uint8_t *b,size_t n,const char *hex){
    static const char h[]="0123456789abcdef";
    size_t i;
    for(i=0;i<n;i++) if(h[b[i]>>4]!=hex[i*2] || h[b[i]&15]!=hex[i*2+1]) return 0;
    return 1;
}
static int fail(const char *s){ fprintf(stderr,"FAIL: %s\n",s); return 1; }
int main(void){
    uint8_t out[64];
    uint8_t key[20];
    uint8_t ikm[22],salt[13],info[10];
    size_t i;
    uw_sha256("abc",3,out);
    if(!hexeq(out,32,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")) return fail("SHA256 abc");
    memset(key,0x0b,sizeof(key));
    uw_hmac_sha256(key,sizeof(key),(const uint8_t*)"Hi There",8,out);
    if(!hexeq(out,32,"b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7")) return fail("HMAC RFC4231 #1");
    memset(ikm,0x0b,sizeof(ikm));
    for(i=0;i<13;i++) salt[i]=(uint8_t)i;
    for(i=0;i<10;i++) info[i]=(uint8_t)(0xf0+i);
    if(!uw_hkdf_sha256(ikm,sizeof(ikm),salt,sizeof(salt),info,sizeof(info),out,42)) return fail("HKDF call");
    if(!hexeq(out,42,"3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865")) return fail("HKDF RFC5869 #1");
    puts("PASS: SHA-256, HMAC-SHA256, HKDF-SHA256");
    return 0;
}
