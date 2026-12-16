#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_spake2.h"
#include "../uw_ed25519.h"

static int hexval(char c){ return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1; }
static void fromhex(uint8_t *out,size_t n,const char *s){ size_t i; for(i=0;i<n;i++) out[i]=(uint8_t)((hexval(s[2*i])<<4)|hexval(s[2*i+1])); }
static int hexeq(const uint8_t *b,size_t n,const char *hex){ size_t i; for(i=0;i<n;i++){ char t[3]; static const char h[]="0123456789abcdef"; t[0]=h[b[i]>>4];t[1]=h[b[i]&15];t[2]=0;if(t[0]!=hex[2*i]||t[1]!=hex[2*i+1])return 0;}return 1; }
static int fail(const char *s){ fprintf(stderr,"FAIL: %s\n",s); return 1; }

int main(void){
    static const char *msg_a_hex="5306add75b7ae11f3a700d45f18feb031ff9da953d626bfd716ab0c969dbfa1550";
    static const char *msg_b_hex="53cf978aba3631d76f6b30c39ecb6b5dd89af08227d5962ce5c35e61eaf3048377";
    static const char *key_hex="9218e4899092f1e900e2dfcec114438a7000fd60e661b1e9307c645ebd1018b7";
    static const uint8_t code[]="123-purple-sausage";
    static const uint8_t appid[]="lothar.com/wormhole/text-or-file-xfer";
    uint8_t ea[64],eb[64],ma[33],mb[33],ka[32],kb[32],tmp[33];
    uw_spake2_state a,b;
    uw_ed25519_point p;
    uint8_t enc[32],s[32],reduced[32];
    int i;
    for(i=0;i<64;i++){ ea[i]=(uint8_t)i; eb[i]=(uint8_t)(63-i); }

    /* Basic point/scalar checks catch arithmetic failures before SPAKE2. */
    memset(s,0,sizeof(s)); s[0]=1;
    uw_ed25519_scalarmult_base(&p,s); uw_ed25519_encode(enc,&p);
    if(!hexeq(enc,32,"5866666666666666666666666666666666666666666666666666666666666666")) return fail("1*base encode");
    if(!uw_ed25519_decode(&p,enc)) return fail("decode base");
    uw_ed25519_encode(reduced,&p);
    if(memcmp(enc,reduced,32)) return fail("base decode/encode roundtrip");

    if(!uw_spake2_start(&a,code,sizeof(code)-1,ea,ma)) return fail("start A");
    if(!uw_spake2_start(&b,code,sizeof(code)-1,eb,mb)) return fail("start B");
    if(!hexeq(ma,33,msg_a_hex)) return fail("SPAKE2 message A vector");
    if(!hexeq(mb,33,msg_b_hex)) return fail("SPAKE2 message B vector");
    memcpy(tmp,mb,33);
    if(!uw_spake2_finish(&a,code,sizeof(code)-1,appid,sizeof(appid)-1,tmp,ka)) return fail("finish A");
    memcpy(tmp,ma,33);
    if(!uw_spake2_finish(&b,code,sizeof(code)-1,appid,sizeof(appid)-1,tmp,kb)) return fail("finish B");
    if(memcmp(ka,kb,32)) return fail("peer keys differ");
    if(!hexeq(ka,32,key_hex)) return fail("SPAKE2 key vector");

    /* Reflection must fail and wipe the state. */
    if(!uw_spake2_start(&a,code,sizeof(code)-1,ea,ma)) return fail("restart A");
    if(uw_spake2_finish(&a,code,sizeof(code)-1,appid,sizeof(appid)-1,ma,ka)) return fail("reflection accepted");
    if(a.started) return fail("failure did not wipe state");

    /* Identity and clearly invalid encodings must be rejected. */
    memset(enc,0,32); enc[0]=1; if(uw_ed25519_decode(&p,enc)) return fail("identity accepted");
    memset(enc,0xff,32); if(uw_ed25519_decode(&p,enc)) return fail("invalid encoding accepted");

    /* Scalar reducer sanity: L reduces to zero. */
    fromhex(enc,32,"1000000000000000000000000000000014def9dea2f79cd65812631a5cf5d3ed"); /* L, BE */
    uw_ed25519_scalar_reduce_be(enc,32,reduced);
    for(i=0;i<32;i++) if(reduced[i]) return fail("scalar L reduction");

    puts("PASS: AVR-oriented Ed25519 + Magic-Wormhole SPAKE2 vectors");
    return 0;
}
