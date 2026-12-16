#include "uw_wormhole_crypto.h"
#include "uw_hkdf.h"
#include "uw_sha256.h"
#include "uw_wormhole_params.h"
#include <string.h>
#include "uw_progmem.h"

static int side_valid(const char *side){
    uint8_t i;
    if(!side) return 0;
    for(i=0;i<UW_WORMHOLE_SIDE_HEX_BYTES;i++){
        char c=side[i];
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f'))) return 0;
    }
    return side[UW_WORMHOLE_SIDE_HEX_BYTES]==0;
}
static int ascii_nonempty(const char *s){
    const uint8_t *p=(const uint8_t *)s;
    if(!p||!*p) return 0;
    while(*p){ if(*p>0x7fu) return 0; p++; }
    return 1;
}
static int hexv(uint8_t c){
    if(c>='0'&&c<='9') return c-'0';
    if(c>='a'&&c<='f') return c-'a'+10;
    if(c>='A'&&c<='F') return c-'A'+10;
    return -1;
}
static uint8_t hexch(uint8_t n){ static const char h[] UW_PROGMEM="0123456789abcdef"; return (uint8_t)uw_pgm_u8(h+(n&15u)); }

int __attribute__((noinline)) uw_wormhole_derive_phase_key(const uint8_t master_key[32],const char *side,
                                 const char *phase,uint8_t out[32]){
    static const uint8_t prefix[] UW_PROGMEM="wormhole:phase:";
    uint8_t purpose[(sizeof(prefix)-1u)+64u],d[32];
    size_t side_len,phase_len;
    if(!master_key||!side_valid(side)||!ascii_nonempty(phase)||!out) return 0;
    side_len=strlen(side); phase_len=strlen(phase);
    uw_pgm_copy(purpose,prefix,sizeof(prefix)-1u);
    uw_sha256((const uint8_t *)side,side_len,d);
    memcpy(purpose+sizeof(prefix)-1u,d,32);
    uw_sha256((const uint8_t *)phase,phase_len,d);
    memcpy(purpose+sizeof(prefix)-1u+32u,d,32);
    if(!uw_hkdf_sha256(master_key,32,0,0,purpose,sizeof(purpose),out,32)){
        memset(purpose,0,sizeof(purpose)); memset(d,0,sizeof(d)); return 0;
    }
    memset(purpose,0,sizeof(purpose)); memset(d,0,sizeof(d)); return 1;
}

int uw_wormhole_derive_verifier(const uint8_t master_key[32],uint8_t out[32]){
    static const uint8_t purpose[] UW_PROGMEM="wormhole:verifier";
    if(!master_key||!out) return 0;
    return uw_hkdf_sha256_pgm(master_key,32,0,0,purpose,sizeof(purpose)-1u,out,32);
}

int uw_wormhole_build_pake_body(const uint8_t msg[UW_SPAKE2_MSG_BYTES],
                                uint8_t *body,size_t cap,size_t *body_len){
    static const uint8_t a[] UW_PROGMEM="{\"pake_v1\": \"";
    static const uint8_t z[] UW_PROGMEM="\"}";
    size_t i,p=0;
    if(!msg||!body||cap<UW_WORMHOLE_PAKE_BODY_BYTES) return 0;
    uw_pgm_copy(body+p,a,sizeof(a)-1u); p+=sizeof(a)-1u;
    for(i=0;i<UW_SPAKE2_MSG_BYTES;i++){
        body[p++]=hexch((uint8_t)(msg[i]>>4)); body[p++]=hexch(msg[i]);
    }
    uw_pgm_copy(body+p,z,sizeof(z)-1u); p+=sizeof(z)-1u;
    if(body_len) *body_len=p;
    return p==UW_WORMHOLE_PAKE_BODY_BYTES;
}

int uw_wormhole_parse_pake_body(const uint8_t *body,size_t body_len,uint8_t msg[UW_SPAKE2_MSG_BYTES]){
    static const uint8_t key[] UW_PROGMEM="\"pake_v1\"";
    size_t i,p=0,start=(size_t)-1;
    if(!body||!msg) return 0;
    /* Tiny JSON recognizer: find the exact member name, then ':' whitespace '"'. */
    for(i=0;i+sizeof(key)-1u<=body_len;i++){
        if(!uw_memcmp_pgm(body+i,key,sizeof(key)-1u)){ p=i+sizeof(key)-1u; start=i; break; }
    }
    if(start==(size_t)-1) return 0;
    while(p<body_len&&(body[p]==' '||body[p]=='\t'||body[p]=='\r'||body[p]=='\n')) p++;
    if(p>=body_len||body[p++]!=':') return 0;
    while(p<body_len&&(body[p]==' '||body[p]=='\t'||body[p]=='\r'||body[p]=='\n')) p++;
    if(p>=body_len||body[p++]!='\"') return 0;
    if(body_len-p<2u*UW_SPAKE2_MSG_BYTES+1u) return 0;
    for(i=0;i<UW_SPAKE2_MSG_BYTES;i++){
        int hi=hexv(body[p++]),lo=hexv(body[p++]);
        if(hi<0||lo<0) return 0;
        msg[i]=(uint8_t)((hi<<4)|lo);
    }
    if(p>=body_len||body[p]!='\"') return 0;
    return 1;
}

int __attribute__((noinline)) uw_wormhole_begin(uw_wormhole_crypto *w,const char *side,
                      const uint8_t *code,size_t code_len,const uint8_t entropy64[UW_SPAKE2_RANDOM_BYTES],
                      uint8_t *pake_body,size_t pake_capacity,size_t *pake_len){
    uint8_t msg[UW_SPAKE2_MSG_BYTES];
    if(!w||!side_valid(side)||!code||!code_len||!entropy64||!pake_body) return 0;
    memset(w,0,sizeof(*w)); memcpy(w->side,side,UW_WORMHOLE_SIDE_HEX_BYTES+1u);
    if(!uw_spake2_start(&w->spake,code,code_len,entropy64,msg)) goto bad;
    if(!uw_wormhole_build_pake_body(msg,pake_body,pake_capacity,pake_len)) goto bad;
    w->state=UW_WORMHOLE_PAKE_SENT; memset(msg,0,sizeof(msg)); return 1;
bad:
    memset(msg,0,sizeof(msg)); uw_wormhole_crypto_wipe(w); return 0;
}

int __attribute__((noinline)) uw_wormhole_accept_pake(uw_wormhole_crypto *w,const uint8_t *code,size_t code_len,
                            const uint8_t *appid,size_t appid_len,const uint8_t *peer_pake,size_t peer_pake_len,
                            const uint8_t version_nonce[UW_SECRETBOX_NONCE_BYTES],uint8_t *version_packet,
                            size_t version_capacity,size_t *version_len){
    uint8_t msg[UW_SPAKE2_MSG_BYTES],phase_key[32];
    char phase[8];
    static const uint8_t version[] = UW_WORMHOLE_VERSION_PLAINTEXT;
    if(!w||w->state!=UW_WORMHOLE_PAKE_SENT||!code||!code_len||!appid||!appid_len||
       !peer_pake||!version_nonce||!version_packet||version_capacity<UW_WORMHOLE_VERSION_PACKET_BYTES) return 0;
    if(!uw_wormhole_parse_pake_body(peer_pake,peer_pake_len,msg)){
        uw_spake2_wipe(&w->spake); memset(w->master_key,0,sizeof(w->master_key));
        w->state=UW_WORMHOLE_SCARED; return 0;
    }
    if(!uw_spake2_finish(&w->spake,code,code_len,appid,appid_len,msg,w->master_key)){
        memset(w->master_key,0,sizeof(w->master_key));
        w->state=UW_WORMHOLE_SCARED; memset(msg,0,sizeof(msg)); return 0;
    }
    w->state=UW_WORMHOLE_KEY_READY;
    uw_pgm_copy((uint8_t*)phase,UW_PSTR("version"),sizeof(phase));
    uw_pgm_copy(version_packet+40u,version,sizeof(version)-1u);
    if(!uw_wormhole_derive_phase_key(w->master_key,w->side,phase,phase_key) ||
       !uw_secretbox_seal(phase_key,version_nonce,version_packet+40u,sizeof(version)-1u,
                          version_packet,version_capacity,version_len)){
        memset(phase_key,0,sizeof(phase_key)); memset(msg,0,sizeof(msg));
        uw_wormhole_crypto_wipe(w); return 0;
    }
    memset(phase_key,0,sizeof(phase_key)); memset(msg,0,sizeof(msg)); return 1;
}

int uw_wormhole_seal_phase(const uw_wormhole_crypto *w,const char *phase,const uint8_t nonce[24],
                           const uint8_t *plaintext,size_t plaintext_len,uint8_t *packet,size_t packet_capacity,
                           size_t *packet_len){
    uint8_t key[32]; int ok;
    if(!w||w->state<UW_WORMHOLE_KEY_READY||w->state==UW_WORMHOLE_SCARED||!phase||!nonce) return 0;
    if(!uw_wormhole_derive_phase_key(w->master_key,w->side,phase,key)) return 0;
    ok=uw_secretbox_seal(key,nonce,plaintext,plaintext_len,packet,packet_capacity,packet_len);
    memset(key,0,sizeof(key)); return ok;
}

int uw_wormhole_open_phase(uw_wormhole_crypto *w,const char *peer_side,const char *phase,
                           const uint8_t *packet,size_t packet_len,uint8_t *plaintext,
                           size_t plaintext_capacity,size_t *plaintext_len){
    uint8_t key[32]; int ok;
    if(!w||w->state<UW_WORMHOLE_KEY_READY||w->state==UW_WORMHOLE_SCARED||
       !side_valid(peer_side)||!phase||!packet||!plaintext) return 0;
    if(!uw_wormhole_derive_phase_key(w->master_key,peer_side,phase,key)) return 0;
    ok=uw_secretbox_open(key,packet,packet_len,plaintext,plaintext_capacity,plaintext_len);
    memset(key,0,sizeof(key));
    if(!ok){
        memset(w->master_key,0,sizeof(w->master_key));
        w->state=UW_WORMHOLE_SCARED; return 0;
    }
    if(w->state==UW_WORMHOLE_KEY_READY) w->state=UW_WORMHOLE_VERIFIED;
    return 1;
}

void uw_wormhole_crypto_wipe(uw_wormhole_crypto *w){
    if(w) memset(w,0,sizeof(*w));
}
