#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_secretbox.h"

static int hv(char c){ return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1; }
static int hexeq(const uint8_t *b,size_t n,const char *s){ size_t i; for(i=0;i<n;i++) if(b[i]!=(uint8_t)((hv(s[2*i])<<4)|hv(s[2*i+1]))) return 0; return 1; }
static int fail(const char *s){ fprintf(stderr,"FAIL: %s\n",s); return 1; }

int main(void){
    uint8_t key[32],nonce[24],packet[128],plain[64],bad[128];
    static const uint8_t msg[]="{\"app_versions\": {}}";
    static const char *expect=
        "000102030405060708090a0b0c0d0e0f1011121314151617"
        "9ef2cdd56999d40e09e7407cec8c6aa8"
        "25dd593fb795d475c94fe65106fc68ad72de3ba2";
    size_t n=0,pn=0; int i;
    for(i=0;i<32;i++) key[i]=(uint8_t)i;
    for(i=0;i<24;i++) nonce[i]=(uint8_t)i;
    if(!uw_secretbox_seal(key,nonce,msg,sizeof(msg)-1,packet,sizeof(packet),&n)) return fail("seal");
    if(n!=60u || !hexeq(packet,n,expect)) return fail("libsodium vector");
    if(!uw_secretbox_open(key,packet,n,plain,sizeof(plain),&pn)) return fail("open");
    if(pn!=sizeof(msg)-1 || memcmp(plain,msg,pn)) return fail("roundtrip");
    memcpy(bad,packet,n); bad[24]^=1u;
    if(uw_secretbox_open(key,bad,n,plain,sizeof(plain),&pn)) return fail("modified MAC accepted");
    memcpy(bad,packet,n); bad[n-1]^=1u;
    if(uw_secretbox_open(key,bad,n,plain,sizeof(plain),&pn)) return fail("modified ciphertext accepted");
    memcpy(bad,packet,n); bad[0]^=1u;
    if(uw_secretbox_open(key,bad,n,plain,sizeof(plain),&pn)) return fail("modified nonce accepted");
    puts("PASS: XSalsa20-Poly1305 SecretBox matches libsodium vector");
    return 0;
}
