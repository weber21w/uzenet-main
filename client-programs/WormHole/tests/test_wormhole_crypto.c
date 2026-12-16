#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_wormhole_crypto.h"
#include "../uw_wormhole_params.h"

static int hv(char c){ return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1; }
static int hexeq(const uint8_t *b,size_t n,const char *s){ size_t i; for(i=0;i<n;i++) if(b[i]!=(uint8_t)((hv(s[2*i])<<4)|hv(s[2*i+1]))) return 0; return 1; }
static int fail(const char *s){ fprintf(stderr,"FAIL: %s\n",s); return 1; }

int main(void){
    static const uint8_t code[]="123-purple-sausage";
    static const uint8_t appid[]=UW_WORMHOLE_FILE_APPID;
    static const char side_a[]="0123456789",side_b[]="abcdef0123";
    static const char *key_hex="9218e4899092f1e900e2dfcec114438a7000fd60e661b1e9307c645ebd1018b7";
    static const char *phase_key_hex="334d12dec669ba34ab0130b3cc7c02c234a2efb8b41aab92e2f3b4d41a027df1";
    static const char *verifier_hex="bc5d09f2fa6efe33148b752f597650d7698793a143b81dfac6d949b6396bd254";
    static const char *version_packet_hex=
        "000102030405060708090a0b0c0d0e0f1011121314151617"
        "aa69a6872f69447f949095ced4c86529"
        "ae3471c6d1861f9d82c38cae8a226aae733d5f9a";
    uint8_t ea[64],eb[64],pa[128],pb[128],va[128],vb[128],plain[128],tmp[128];
    uint8_t nonce_a[24],nonce_b[24],dk[32],ver[32];
    uw_wormhole_crypto a,b,c;
    size_t pan=0,pbn=0,van=0,vbn=0,pn=0,tn=0;
    int i;
    for(i=0;i<64;i++){ ea[i]=(uint8_t)i; eb[i]=(uint8_t)(63-i); }
    for(i=0;i<24;i++){ nonce_a[i]=(uint8_t)i; nonce_b[i]=(uint8_t)(24+i); }

    if(!uw_wormhole_begin(&a,side_a,code,sizeof(code)-1,ea,pa,sizeof(pa),&pan)) return fail("begin A");
    if(!uw_wormhole_begin(&b,side_b,code,sizeof(code)-1,eb,pb,sizeof(pb),&pbn)) return fail("begin B");
    if(pan!=UW_WORMHOLE_PAKE_BODY_BYTES||pbn!=UW_WORMHOLE_PAKE_BODY_BYTES) return fail("PAKE JSON length");
    if(!uw_wormhole_accept_pake(&a,code,sizeof(code)-1,appid,sizeof(appid)-1,pb,pbn,nonce_a,va,sizeof(va),&van)) return fail("accept A");
    if(!uw_wormhole_accept_pake(&b,code,sizeof(code)-1,appid,sizeof(appid)-1,pa,pan,nonce_b,vb,sizeof(vb),&vbn)) return fail("accept B");
    if(!hexeq(a.master_key,32,key_hex)||memcmp(a.master_key,b.master_key,32)) return fail("master key");
    if(van!=UW_WORMHOLE_VERSION_PACKET_BYTES || !hexeq(va,van,version_packet_hex)) return fail("Python version packet vector");
    if(!uw_wormhole_derive_phase_key(a.master_key,side_a,"version",dk)||!hexeq(dk,32,phase_key_hex)) return fail("phase key vector");
    if(!uw_wormhole_derive_verifier(a.master_key,ver)||!hexeq(ver,32,verifier_hex)) return fail("verifier vector");

    if(!uw_wormhole_open_phase(&a,side_b,"version",vb,vbn,plain,sizeof(plain),&pn)) return fail("A decrypt peer version");
    if(pn!=UW_WORMHOLE_VERSION_PLAINTEXT_BYTES || memcmp(plain,UW_WORMHOLE_VERSION_PLAINTEXT,pn)) return fail("A version plaintext");
    if(a.state!=UW_WORMHOLE_VERIFIED) return fail("A not verified");
    if(!uw_wormhole_open_phase(&b,side_a,"version",va,van,plain,sizeof(plain),&pn)) return fail("B decrypt peer version");
    if(b.state!=UW_WORMHOLE_VERIFIED) return fail("B not verified");

    /* Subsequent application phases use the exact same phase-key/SecretBox path. */
    if(!uw_wormhole_seal_phase(&a,"0",nonce_a,(const uint8_t *)"hello",5,tmp,sizeof(tmp),&tn)) return fail("seal phase 0");
    if(!uw_wormhole_open_phase(&b,side_a,"0",tmp,tn,plain,sizeof(plain),&pn)||pn!=5||memcmp(plain,"hello",5)) return fail("open phase 0");

    /* A malformed PAKE body is terminal/scared, matching Python Key. */
    if(!uw_wormhole_begin(&c,"1111111111",code,sizeof(code)-1,ea,pa,sizeof(pa),&pan)) return fail("begin malformed-PAKE C");
    if(uw_wormhole_accept_pake(&c,code,sizeof(code)-1,appid,sizeof(appid)-1,(const uint8_t *)"{}",2,nonce_a,tmp,sizeof(tmp),&tn)) return fail("malformed PAKE accepted");
    if(c.state!=UW_WORMHOLE_SCARED) return fail("malformed PAKE not terminal");

    /* A bad encrypted message after PAKE is terminal/scared, matching Python Receive. */
    if(!uw_wormhole_begin(&c,"1111111111",code,sizeof(code)-1,ea,pa,sizeof(pa),&pan)) return fail("begin C");
    if(!uw_wormhole_accept_pake(&c,code,sizeof(code)-1,appid,sizeof(appid)-1,pb,pbn,nonce_a,tmp,sizeof(tmp),&tn)) return fail("accept C");
    memcpy(tmp,vb,vbn); tmp[24]^=1u;
    if(uw_wormhole_open_phase(&c,side_b,"version",tmp,vbn,plain,sizeof(plain),&pn)) return fail("bad version accepted");
    if(c.state!=UW_WORMHOLE_SCARED) return fail("bad version not terminal");

    puts("PASS: Magic-Wormhole PAKE/version/key-confirmation state vectors");
    return 0;
}
