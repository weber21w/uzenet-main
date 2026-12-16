#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_entropy.h"

uint8_t GetTrueRandomByte(uint8_t index){ return index & 31u; }
static int hexeq(const uint8_t *b,size_t n,const char *hex){
    static const char h[]="0123456789abcdef"; size_t i;
    for(i=0;i<n;i++) if(h[b[i]>>4]!=hex[2*i] || h[b[i]&15]!=hex[2*i+1]) return 0;
    return 1;
}
int main(void){
    uw_entropy_stream s,s2; uint8_t out[64],key1[32];
    uw_entropy_init(&s);
    if(!hexeq(s.key,32,"36f51bd980b5711512156615d79ed3524f5cb75b074d40e5abec1f07129b4926")) return 1;
    memcpy(key1,s.key,32);
    uw_entropy_read(&s,out,sizeof(out));
    if(!hexeq(out,64,"002f755d36efcb6880de3baec65160f1a7c9e7de214901b92b5ce0f424db9a029bc80f4a1a94efe9112541fe2049d7098d5a22c853f050bdd9e2eaaab800c740")) return 2;
    uw_entropy_init(&s2);
    if(!memcmp(key1,s2.key,32)) return 3; /* same boot must not replay session stream */
    uw_entropy_wipe(&s2);
    uw_entropy_wipe(&s);
    puts("PASS: startup-pool conditioner and 64-byte SPAKE2 entropy stream");
    return 0;
}
